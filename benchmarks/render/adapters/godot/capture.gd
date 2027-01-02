extends SceneTree

func _initialize():
    run.call_deferred()

func run():
    var args := OS.get_cmdline_user_args()
    if args.size() != 3:
        quit(2)
        return
    var scene = JSON.parse_string(FileAccess.get_file_as_string(args[0]))
    if scene.protocol != "cornell-v1" or root.size != Vector2i(scene.size, scene.size):
        quit(3)
        return
    RenderingServer.set_default_clear_color(Color.BLACK)
    var camera := Camera3D.new()
    camera.position = Vector3(scene.eye[0], scene.eye[1], scene.eye[2])
    camera.fov = scene.fov
    root.add_child(camera)
    var materials := []
    for group in scene.groups:
        var vertices := PackedVector3Array()
        for index in group.indices:
            var p = scene.vertices[int(index)]
            vertices.append(Vector3(p[0], p[1], p[2]))
        var arrays := []
        arrays.resize(Mesh.ARRAY_MAX)
        arrays[Mesh.ARRAY_VERTEX] = vertices
        var node := MeshInstance3D.new()
        node.mesh = ArrayMesh.new()
        node.mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
        var mat := StandardMaterial3D.new()
        mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
        mat.cull_mode = BaseMaterial3D.CULL_DISABLED
        mat.albedo_color = Color(group.Kd[0], group.Kd[1], group.Kd[2]).linear_to_srgb()
        node.material_override = mat
        materials.append(mat)
        root.add_child(node)
    for frame in 4:
        await RenderingServer.frame_post_draw
    if root.get_texture().get_image().save_png(args[1]) != OK:
        quit(4)
        return
    for i in materials.size():
        var id := i + 1
        materials[i].albedo_color = Color8((id & 1) * 255, ((id >> 1) & 1) * 255, (id >> 2) * 127)
    for frame in 4:
        await RenderingServer.frame_post_draw
    quit(root.get_texture().get_image().save_png(args[2]))
