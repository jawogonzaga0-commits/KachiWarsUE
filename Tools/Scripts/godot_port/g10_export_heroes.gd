extends SceneTree
## Godot heroes -> raw arrays for Blender (g11_heroes_fbx.py). Reads only; writes to the folder given after --.
## godot --headless --path <KachiWar Godo> -s <this file> -- <out dir> [ids]
## All positions are in metres of the hero as drawn (the scale of Skeleton3D is baked in), Godot's axes.

const Anims := preload("res://match/hero_anims.gd")
const FPS := 30.0
const BARE: Array[String] = ["vanguard"] ## the user wants no weapon on these: the body before tools/build_weapons.gd put its fists on, with the built one's places for the effects
var _f: FileAccess
var _at := 0


func _initialize() -> void:
	_run.call_deferred()


func _blob(raw: PackedByteArray) -> Array:
	_f.store_buffer(raw)
	_at += raw.size()
	return [_at - raw.size(), raw.size()]


func _v(v: Vector3) -> Array:
	return [v.x, v.y, v.z]


func _xf(t: Transform3D) -> Array:
	return [_v(t.basis.x), _v(t.basis.y), _v(t.basis.z), _v(t.origin)]


func _plain(x: Variant) -> Variant:
	match typeof(x):
		TYPE_VECTOR3: return _v(x)
		TYPE_TRANSFORM3D: return _xf(x)
		TYPE_BASIS: return _xf(Transform3D(x, Vector3.ZERO))
		TYPE_COLOR: return [x.r, x.g, x.b, x.a]
		TYPE_DICTIONARY:
			var d := {}
			for k: Variant in x: d[str(k)] = _plain(x[k])
			return d
		TYPE_ARRAY: return x.map(_plain)
	return x


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var out := args[0].trim_suffix("/") + "/"
	DirAccess.make_dir_recursive_absolute(out)
	var ids := args.slice(1)
	if ids.is_empty():
		for d in DirAccess.get_directories_at("res://heroes"):
			if ResourceLoader.exists("res://heroes/%s/hero.scn" % d): ids.push_back(d)
	for id in ids: _hero(id, out)
	quit()


func _hero(id: String, out: String) -> void:
	var from := ("res://source_art/heroes/%s/" if id in BARE else "res://heroes/%s/") % id
	var model: Node3D = load(from + "hero.scn").instantiate()
	if id in BARE:
		var armed: Node3D = load("res://heroes/%s/hero.scn" % id).instantiate()
		var arms: Dictionary = armed.get_meta(&"arms").duplicate(true)
		arms.tip = arms.grip + (arms.tip - arms.grip) * 0.35 # the knuckles of the bare hand, not of the big fist
		for g: Array in arms.glows:
			g[1] *= 0.4
			g[2] *= 0.4
			g[3] *= 0.5
		model.set_meta(&"arms", arms)
		armed.free()
	var sk: Skeleton3D = model.get_node("Skeleton3D")
	var body: MeshInstance3D = sk.get_node("Body")
	_f = FileAccess.open(out + id + ".bin", FileAccess.WRITE)
	_at = 0
	var k := sk.transform.basis.get_scale().x
	var bones := []
	for i in sk.get_bone_count():
		bones.push_back({ "name": sk.get_bone_name(i), "parent": sk.get_bone_parent(i), "rest": _xf(sk.get_bone_rest(i)) })
	var binds := []
	for i in body.skin.get_bind_count():
		var b := body.skin.get_bind_bone(i)
		binds.push_back([b if b >= 0 else sk.find_bone(body.skin.get_bind_name(i)), _xf(body.skin.get_bind_pose(i))])
	var surfaces := []
	for s in body.mesh.get_surface_count():
		var a := body.mesh.surface_get_arrays(s)
		var e := {}
		for p: Array in [["pos", Mesh.ARRAY_VERTEX], ["nrm", Mesh.ARRAY_NORMAL], ["uv", Mesh.ARRAY_TEX_UV], ["col", Mesh.ARRAY_COLOR], ["bones", Mesh.ARRAY_BONES], ["weights", Mesh.ARRAY_WEIGHTS], ["idx", Mesh.ARRAY_INDEX]]:
			if a[p[1]] != null: e[p[0]] = _blob(a[p[1]].to_byte_array())
		surfaces.push_back(e)
	var clips := {}
	for p in Anims.paths(id):
		var clip: Animation = load(p)
		if not clip:
			push_error("no clip " + p)
			continue
		var n := p.get_file().get_basename().trim_suffix("_" + id)
		var frames := maxi(1, roundi(clip.length * FPS))
		var tracks := []
		for t in clip.get_track_count():
			var bone := sk.find_bone(String(clip.track_get_path(t).get_concatenated_subnames()))
			var kind := clip.track_get_type(t)
			if bone < 0 or kind not in [Animation.TYPE_ROTATION_3D, Animation.TYPE_POSITION_3D]:
				continue
			var vals := PackedFloat32Array()
			for f in frames + 1:
				var at := minf(f / FPS, clip.length)
				if kind == Animation.TYPE_ROTATION_3D:
					var q := clip.rotation_track_interpolate(t, at).normalized()
					vals.append_array([q.x, q.y, q.z, q.w])
				else:
					var v := clip.position_track_interpolate(t, at) * sk.motion_scale
					vals.append_array([v.x, v.y, v.z])
			tracks.push_back([bone, "r" if kind == Animation.TYPE_ROTATION_3D else "p", _blob(vals.to_byte_array())])
		clips[n] = { "length": clip.length, "frames": frames, "loop": clip.loop_mode != Animation.LOOP_NONE, "tracks": tracks }
	_f.close()
	var info := { "id": id, "scale": k, "turn": _xf(sk.transform.orthonormalized()), "motion_scale": sk.motion_scale, "body": _xf(body.transform), "bones": bones, "binds": binds, "surfaces": surfaces,
		"arms": _plain(model.get_meta(&"arms")), "clips": clips }
	var j := FileAccess.open(out + id + ".json", FileAccess.WRITE)
	j.store_string(JSON.stringify(info))
	j.close()
	DirAccess.copy_absolute(ProjectSettings.globalize_path(from + "albedo.png"), out + id + "_albedo.png")
	print("HERO %s: %d bones, %d surfaces, %d clips, scale %.3f, turn %s, %d kB" % [id, bones.size(), surfaces.size(), clips.size(), k, sk.transform.basis.orthonormalized().get_euler() * 57.3, _at / 1024])
	model.free()
