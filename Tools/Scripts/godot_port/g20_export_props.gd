extends SceneTree
## Power runes and boss drops of the Godot version (match/shop_props.gd) as one JSON for g21_props.py. Writes nothing into the Godot project.
##   godot --headless --path . -s <this file> -- <output folder>

func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var out := OS.get_cmdline_user_args()[0]
	DirAccess.make_dir_recursive_absolute(out)
	var props: GDScript = load("res://match/shop_props.gd")
	var runes: GDScript = load("res://match/runes.gd")
	var jungle: GDScript = load("res://match/jungle.gd")
	var all := {}
	for i in 4:
		all["Rune_" + ["double_damage", "haste", "regen", "invisible"][i]] = _dump(props.rune(runes.COLORS[i]), runes.COLORS[i])
	for i in 3:
		all["Drop_" + ["aegis", "cheese", "refresher"][i]] = _dump(props.boss_drop(jungle.DROP_COLORS[i], i), jungle.DROP_COLORS[i])
	var f := FileAccess.open(out + "/props.json", FileAccess.WRITE)
	f.store_string(JSON.stringify(all))
	f.close()
	for n: String in ["albedo", "surface"]:
		DirAccess.copy_absolute(ProjectSettings.globalize_path("res://match/props/%s.png" % n), out + "/%s.png" % n)
	print("KWEXPORT props ", all.size())
	quit()


func _dump(n: MeshInstance3D, glow: Color) -> Dictionary:
	var a := n.mesh.surface_get_arrays(0)
	var d := { glow = [glow.r, glow.g, glow.b], idx = Array(a[Mesh.ARRAY_INDEX]), pos = [], nrm = [], uv = [], uv2 = [], col = [] }
	for v: Vector3 in a[Mesh.ARRAY_VERTEX]: d.pos.push_back([v.x, v.y, v.z])
	for v: Vector3 in a[Mesh.ARRAY_NORMAL]: d.nrm.push_back([v.x, v.y, v.z])
	for v: Vector2 in a[Mesh.ARRAY_TEX_UV]: d.uv.push_back([v.x, v.y])
	for v: Vector2 in a[Mesh.ARRAY_TEX_UV2]: d.uv2.push_back([v.x, v.y])
	for c: Color in a[Mesh.ARRAY_COLOR]: d.col.push_back([c.r, c.g, c.b, c.a])
	n.free()
	return d
