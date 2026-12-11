"""Run the imported-model scene in Godot with the EVE highpoly case matrix."""
import argparse
import hashlib
import json
import shutil
import subprocess
import tempfile
from pathlib import Path

SCRIPT = r'''extends Node3D

var samples: Array[float] = []
var ticks := 0
var last_tick := 0
var warmup := 60
var count := 1
var frames := 600

func _ready() -> void:
    count = int(OS.get_environment("BENCH_COUNT"))
    frames = int(OS.get_environment("BENCH_FRAMES"))
    var source: PackedScene = load("res://model.glb")
    if source == null:
        push_error("Model import failed")
        get_tree().quit(2)
        return
    # Flatten the imported hierarchy into one mesh, like EVE's Assimp path.
    var root = source.instantiate()
    add_child(root)
    var surfaces = SurfaceTool.new()
    surfaces.begin(Mesh.PRIMITIVE_TRIANGLES)
    var source_triangles := 0
    for node in root.find_children("*", "MeshInstance3D", true, false):
        if node.mesh == null:
            continue
        for surface in node.mesh.get_surface_count():
            if node.mesh.surface_get_primitive_type(surface) != Mesh.PRIMITIVE_TRIANGLES:
                continue
            var arrays = node.mesh.surface_get_arrays(surface)
            var indices: PackedInt32Array = arrays[Mesh.ARRAY_INDEX]
            source_triangles += (indices.size() if not indices.is_empty() else arrays[Mesh.ARRAY_VERTEX].size()) / 3
            surfaces.append_from(node.mesh, surface, root.global_transform.affine_inverse() * node.global_transform)
    var shared_mesh = surfaces.commit()
    root.queue_free()
    if shared_mesh == null or source_triangles == 0:
        push_error("Model contains no triangles")
        get_tree().quit(2)
        return
    var bounds = shared_mesh.get_aabb()
    var extent = maxf(bounds.size.x, maxf(bounds.size.y, bounds.size.z))
    if extent <= 0:
        push_error("Model bounds are empty")
        get_tree().quit(2)
        return
    var center = bounds.position + bounds.size * 0.5
    var material = StandardMaterial3D.new()
    material.albedo_color = Color(0.85, 0.9, 1.0)
    material.metallic = 0.05
    material.roughness = 0.55
    var side = ceili(sqrt(float(count)))
    var spacing = 1.6
    var origin = -float(side - 1) * spacing * 0.5
    for i in count:
        var instance = MeshInstance3D.new()
        instance.mesh = shared_mesh
        instance.material_override = material
        instance.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON if OS.get_environment("BENCH_SHADOWS") == "1" else GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
        add_child(instance)
        instance.scale = Vector3.ONE / extent
        instance.position = Vector3(origin + float(i % side) * spacing, 0, origin + float(i / side) * spacing) - center / extent
    print("GODOT_SCENE_JSON=" + JSON.stringify({"meshTriangles": source_triangles, "instances": count, "meshSurfaces": shared_mesh.get_surface_count()}))
    var span = float(side) * spacing
    var camera = Camera3D.new()
    add_child(camera)
    camera.position = Vector3(0, span * 0.85, span * 1.15)
    camera.look_at(Vector3.ZERO)
    camera.far = maxf(80, span * 4)
    camera.current = true
    var environment = WorldEnvironment.new()
    var settings = Environment.new()
    settings.background_mode = Environment.BG_COLOR
    settings.background_color = Color.BLACK
    settings.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
    settings.ambient_light_color = Color(0.08, 0.09, 0.11)
    environment.environment = settings
    add_child(environment)
    var light = DirectionalLight3D.new()
    add_child(light)
    light.rotation = Vector3(-0.35, 0.25, 0)
    light.light_energy = 2.4
    light.shadow_enabled = OS.get_environment("BENCH_SHADOWS") == "1"

func _process(_delta: float) -> void:
    # Consecutive frame boundary intervals include presentation and pacing.
    var now = Time.get_ticks_usec()
    if ticks > warmup:
        samples.append(float(now - last_tick) / 1000.0)
    last_tick = now
    ticks += 1
    if samples.size() >= frames:
        samples.sort()
        var sum = 0.0
        for value in samples:
            sum += value
        print("GODOT_BENCHMARK_JSON=" + JSON.stringify({"frames": frames, "meanMs": sum / frames, "p95Ms": samples[ceili(frames * 0.95) - 1], "avgFps": 1000.0 * frames / sum}))
        get_tree().quit()
'''


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('model', type=Path, help='GLB model, also passed to EVE --model')
    p.add_argument('--godot', default='godot')
    p.add_argument('--output', type=Path, default=Path('artifacts/godot-model'))
    p.add_argument('--frames', type=int, default=600)
    p.add_argument('--width', type=int, default=1920)
    p.add_argument('--height', type=int, default=1080)
    p.add_argument('--timeout', type=int, default=180)
    p.add_argument('--headless-smoke', action='store_true', help='Validate scene setup without real rendering; timings are invalid')
    args = p.parse_args()
    if args.model.suffix.lower() != '.glb' or args.frames < 9:
        p.error('a .glb model and at least 9 frames are required')
    model = args.model.resolve(strict=True)
    exe = shutil.which(args.godot)
    if not exe:
        p.error('Godot executable not found')
    args.output.mkdir(parents=True, exist_ok=True)
    report = {'schema': 'godot.imported-model-benchmark', 'godot': subprocess.check_output([exe, '--version'], text=True).strip(), 'modelSha256': hashlib.sha256(model.read_bytes()).hexdigest(), 'headlessSmoke': args.headless_smoke, 'cases': []}
    with tempfile.TemporaryDirectory() as tmp:
        project = Path(tmp)
        shutil.copy2(model, project / 'model.glb')
        (project / 'project.godot').write_text('[application]\nrun/main_scene="res://main.tscn"\n[display]\nwindow/vsync/vsync_mode=0\n[rendering]\nrenderer/rendering_method="forward_plus"\n', encoding='utf-8')
        (project / 'main.tscn').write_text('[gd_scene load_steps=2 format=3]\n[ext_resource type="Script" path="res://bench.gd" id="1"]\n[node name="Benchmark" type="Node3D"]\nscript = ExtResource("1")\n', encoding='utf-8')
        (project / 'bench.gd').write_text(SCRIPT, encoding='utf-8')
        import os
        env_base = os.environ.copy()
        env_base['XDG_DATA_HOME'] = str(project / 'data')
        env_base['XDG_CACHE_HOME'] = str(project / 'cache')
        env_base['XDG_CONFIG_HOME'] = str(project / 'config')
        imported = subprocess.run([exe, '--headless', '--path', str(project), '--editor', '--quit'], env=env_base, capture_output=True, text=True, timeout=args.timeout)
        (args.output / 'import.log').write_text(imported.stdout + imported.stderr, encoding='utf-8')
        if imported.returncode:
            raise RuntimeError('Godot import failed; see import.log')
        for count, shadows in [(1, False), (4, False), (16, False), (16, True)]:
            name = f'count-{count}-shadows-{int(shadows)}'
            env = env_base.copy()
            env.update(BENCH_COUNT=str(count), BENCH_SHADOWS=str(int(shadows)), BENCH_FRAMES=str(args.frames))
            run = subprocess.run([exe, *(['--headless'] if args.headless_smoke else []), '--path', str(project), '--resolution', f'{args.width}x{args.height}'], env=env, capture_output=True, text=True, timeout=args.timeout)
            log = run.stdout + run.stderr
            (args.output / f'{name}.log').write_text(log, encoding='utf-8')
            scenes = [json.loads(line.split('=', 1)[1]) for line in log.splitlines() if line.startswith('GODOT_SCENE_JSON=')]
            rows = [json.loads(s.split('=', 1)[1]) for s in log.splitlines() if s.startswith('GODOT_BENCHMARK_JSON=')]
            entry = {'name': name, 'status': 'ok' if run.returncode == 0 and len(rows) == 1 and len(scenes) == 1 else 'failed', 'scene': scenes[0] if len(scenes) == 1 else None, 'metrics': rows[0] if len(rows) == 1 else None}
            report['cases'].append(entry)
            (args.output / 'results.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
            print(name, entry['status'], entry['metrics'])
            if entry['status'] != 'ok':
                raise RuntimeError(f'{name} failed; see log')


if __name__ == '__main__':
    main()
