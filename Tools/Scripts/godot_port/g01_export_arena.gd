extends SceneTree
## Dumps the built Godot 3-lane arena (High look included) as raw arrays for g02_arena_gltf.py.
## Run from the Godot project with a window, because --headless loses MultiMesh transforms:
##   godot --path . -s <this file> -- <output folder>
## Nothing in the Godot project is written.

var out := ""
var manifest := { meshes = {}, instances = {} }


func _initialize() -> void:
	out = OS.get_cmdline_user_args()[0]
	DirAccess.make_dir_recursive_absolute(out)
	_run()


func _run() -> void:
	await process_frame
	var arena: Node3D = load("res://arena/arena_3lane.scn").instantiate()
	root.add_child(arena)
	for n in arena.get_children():
		if n is MeshInstance3D:
			_mesh(String(n.name), n.mesh, n.transform)
		elif n is MultiMeshInstance3D:
			_mesh(String(n.name), n.multimesh.mesh, Transform3D.IDENTITY)
			_many(String(n.name), n)
	manifest.crystals = []
	for c: Array in arena.get_meta(&"crystals", []):
		manifest.crystals.push_back([_v(c[0]), _v(c[1]), c[2], [c[3].r, c[3].g, c[3].b, c[3].a]])

	var ground: ArenaHeight = load("res://arena/arena_3lane_height.res")
	var grass := TallGrass.new()
	root.add_child(grass)
	grass.setup(ground)
	_mesh("GrassTuft", grass.get_child(0).multimesh.mesh, Transform3D.IDENTITY)
	for n in grass.get_children():
		var patch := grass.materials.find(n.material_override)
		_many("Grass_%02d" % patch, n)
	manifest.patches = Brush.PATCHES.map(func(p: Array) -> Array: return [p[0], p[1].map(func(v: Vector2) -> Array: return [v.x, v.y])])

	var look := HighLook.new()
	look._noise = NoiseTexture2D.new()
	look._noise.width = 512
	look._noise.height = 512
	look._noise.seamless = true
	look._noise.noise = FastNoiseLite.new()
	look._noise.noise.frequency = 0.012
	look._noise.noise.fractal_octaves = 5
	await look._noise.changed
	root.add_child(look)
	look._shore()
	for n in look.get_children():
		if n is MultiMeshInstance3D:
			var kind := "Boulder" if n.cast_shadow == GeometryInstance3D.SHADOW_CASTING_SETTING_ON else "LilyPad"
			if not manifest.meshes.has(kind):
				_mesh(kind, n.multimesh.mesh, Transform3D.IDENTITY)
			_many(kind, n)
	look._noise.get_image().save_png(out + "/noise.png")
	for r: Array in [["ripple_a", 3, 0.018], ["ripple_b", 8, 0.030]]:
		var t: NoiseTexture2D = look._ripples(r[1], r[2])
		await t.changed
		t.get_image().save_png(out + "/%s.png" % r[0])

	for n: String in ["cyan", "orange"]:
		_mesh("Tower_" + n, load("res://arena/towers/%s.res" % n), Transform3D.IDENTITY)
	var sky: Image = load("res://high/sky.exr").get_image()
	if sky.is_compressed():
		sky.decompress()
	sky.clear_mipmaps()
	sky.convert(Image.FORMAT_RGBF)
	manifest.sky = [sky.get_width(), sky.get_height()]
	_bin("sky.bin", sky.get_data())
	var f := FileAccess.open(out + "/manifest.json", FileAccess.WRITE)
	f.store_string(JSON.stringify(manifest))
	f.close()
	print("KWEXPORT done: %d meshes, %d instance sets" % [manifest.meshes.size(), manifest.instances.size()])
	quit()


func _v(v: Vector3) -> Array:
	return [v.x, v.y, v.z]


func _bin(file: String, data: PackedByteArray) -> void:
	var f := FileAccess.open(out + "/" + file, FileAccess.WRITE)
	f.store_buffer(data)
	f.close()


func _xf(t: Transform3D) -> Array:
	return [_v(t.basis.x), _v(t.basis.y), _v(t.basis.z), _v(t.origin)]


func _mesh(key: String, mesh: Mesh, at: Transform3D) -> void:
	var surfaces := []
	for s in mesh.get_surface_count():
		var a := mesh.surface_get_arrays(s)
		var info := { arrays = {}, material = {} }
		var m := mesh.surface_get_material(s)
		if m is ShaderMaterial:
			info.material.shader = m.shader.resource_path
			for p: StringName in [&"albedo_tex", &"cutoff"]:
				var v: Variant = m.get_shader_parameter(p)
				if v is Texture2D:
					v = v.resource_path
				info.material[p] = v
		for pair: Array in [["pos", Mesh.ARRAY_VERTEX], ["nrm", Mesh.ARRAY_NORMAL], ["col", Mesh.ARRAY_COLOR], ["uv", Mesh.ARRAY_TEX_UV], ["uv2", Mesh.ARRAY_TEX_UV2], ["cus", Mesh.ARRAY_CUSTOM0], ["idx", Mesh.ARRAY_INDEX]]:
			var v: Variant = a[pair[1]]
			if v == null or v.size() == 0:
				continue
			var file := "%s_%d_%s.bin" % [key, s, pair[0]]
			_bin(file, v if v is PackedByteArray else v.to_byte_array())
			info.arrays[pair[0]] = { file = file, type = type_string(typeof(v)), n = v.size() }
		surfaces.push_back(info)
	manifest.meshes[key] = { at = _xf(at), surfaces = surfaces }


func _many(key: String, n: MultiMeshInstance3D) -> void:
	var list: Array = manifest.instances.get_or_add(key, [])
	for i in n.multimesh.instance_count:
		var t := n.transform * n.multimesh.get_instance_transform(i)
		var row := _xf(t)
		if n.multimesh.use_colors:
			var c := n.multimesh.get_instance_color(i)
			row.push_back([c.r, c.g, c.b])
		list.push_back(row)
