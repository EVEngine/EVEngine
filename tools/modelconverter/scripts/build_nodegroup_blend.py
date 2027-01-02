"""Build the demo geometry-node converter's .blend inside Blender.

Run once with your Blender:
    blender --background --python tools/modelconverter/scripts/build_nodegroup_blend.py

Creates `tools/modelconverter/converters/gn_displace/gn_displace.blend` containing a
Geometry Node group named `EVE_Displace` (displaces a mesh along its normals by
a seeded noise field). The `gn_displace` converter appends and applies it.
"""

from __future__ import annotations

import os
import sys

import bpy


def make_displace_group(name: str = "EVE_Displace") -> None:
    if name in bpy.data.node_groups:
        bpy.data.node_groups.remove(bpy.data.node_groups[name])

    group = bpy.data.node_groups.new(name=name, type="GeometryNodeTree")
    group.is_modifier = True
    # Keep the group in the saved file even though no object references it yet.
    group.use_fake_user = True

    group.interface.new_socket(name="Geometry", in_out="INPUT",
                               socket_type="NodeSocketGeometry")
    strength = group.interface.new_socket(name="Strength", in_out="INPUT",
                                          socket_type="NodeSocketFloat")
    seed = group.interface.new_socket(name="Seed", in_out="INPUT",
                                      socket_type="NodeSocketInt")
    group.interface.new_socket(name="Geometry", in_out="OUTPUT",
                               socket_type="NodeSocketGeometry")
    strength.default_value = 0.4
    seed.default_value = 1

    nodes = group.nodes
    group_input = nodes.new("NodeGroupInput")
    group_output = nodes.new("NodeGroupOutput")
    group_input.location = (-800, 0)
    group_output.location = (600, 0)

    normal = nodes.new("GeometryNodeInputNormal")
    normal.location = (-500, 200)

    noise = nodes.new("ShaderNodeTexNoise")
    noise.location = (-500, -40)
    noise.inputs["Scale"].default_value = 3.0
    noise.noise_dimensions = "4D"
    # Integer W and integer cube coordinates land on noise lattice points.
    # Offset the fourth dimension between lattice points for each seed.
    seed_offset = nodes.new("ShaderNodeMath")
    seed_offset.operation = "MULTIPLY"
    seed_offset.inputs[1].default_value = 0.61803398875

    # strength scalar = Strength * noise Fac
    mult = nodes.new("ShaderNodeMath")
    mult.operation = "MULTIPLY"
    mult.location = (-120, 20)

    # offset = surface normal scaled by strength scalar
    scale_vec = nodes.new("ShaderNodeVectorMath")
    scale_vec.operation = "SCALE"
    scale_vec.location = (140, 0)

    set_pos = nodes.new("GeometryNodeSetPosition")
    set_pos.location = (380, 0)

    links = group.links
    links.new(group_input.outputs["Geometry"], set_pos.inputs["Geometry"])
    links.new(normal.outputs["Normal"], scale_vec.inputs[0])
    links.new(noise.outputs["Fac"], mult.inputs[0])
    links.new(group_input.outputs["Strength"], mult.inputs[1])
    links.new(mult.outputs[0], scale_vec.inputs["Scale"])
    links.new(scale_vec.outputs[0], set_pos.inputs["Offset"])
    links.new(group_input.outputs["Seed"], seed_offset.inputs[0])
    links.new(seed_offset.outputs[0], noise.inputs["W"])
    links.new(set_pos.outputs["Geometry"], group_output.inputs["Geometry"])


def main() -> int:
    make_displace_group("EVE_Displace")

    here = os.path.dirname(os.path.abspath(__file__))
    converter_dir = os.path.abspath(
        os.path.join(here, os.pardir, "converters", "gn_displace"))
    os.makedirs(converter_dir, exist_ok=True)
    out = os.path.join(converter_dir, "gn_displace.blend")
    bpy.ops.wm.save_as_mainfile(filepath=out)
    print(f"wrote {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
