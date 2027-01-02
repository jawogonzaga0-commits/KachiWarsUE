extends SceneTree
## Which clip each Godot hero plays for what (match/hero_anims.gd) and its colour and speed (match/hero_data.gd) -> JSON.
## godot --headless --path <KachiWar Godo> -s <this file> -- <out file>

func _initialize() -> void:
	var anims: GDScript = load("res://match/hero_anims.gd")
	var data: GDScript = load("res://match/hero_data.gd")
	var heroes: Dictionary = {}
	for name: String in data.get_script_constant_map():
		var v: Variant = data.get_script_constant_map()[name]
		if v is Dictionary and v.has(&"kachi") and v[&"kachi"] is Dictionary and v[&"kachi"].has("height"):
			heroes = v
	var out := {}
	for id: StringName in anims.BASIC:
		var skills := []
		for slot in 6: skills.push_back(anims.skill(id, slot))
		var h: Dictionary = heroes.get(id, {})
		out[id] = { "basic": anims.BASIC[id], "basic_rate": 1.15 if anims.has_gun(id) else 1.25, "skills": skills, "victory": anims.victory(id), "color": h.color.to_html(false) if h.has("color") else "", "speed": h.get("speed", 0.0), "height": h.get("height", 0.0) }
	var clips := {}
	for c: StringName in anims.CLIPS: clips[c] = anims.CLIPS[c]
	var f := FileAccess.open(OS.get_cmdline_user_args()[0], FileAccess.WRITE)
	f.store_string(JSON.stringify({ "heroes": out, "clips": clips }, "\t"))
	print("PLAYS ", out.size(), " heroes, ", clips.size(), " clips, speed of kachi ", out[&"kachi"].speed)
	quit()
