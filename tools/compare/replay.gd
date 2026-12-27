extends SceneTree

## Gegenstueck zu src/platform/replay.cpp: spielt dieselbe Tastenfolge in der
## Godot-Fassung ab und legt Bildschirmfotos ab. Aufruf ueber compare.sh.

const AUTOLOADS: Array[String] = ["GameState", "OriginalAudio", "DeathFlow", "DisplayMode"]

var _script := ""
var _out := ""
var _clock: Object = null


func _initialize() -> void:
	seed(1)
	_clock = load("res://scripts/core/ddd_repeatable.gd")
	for argument in OS.get_cmdline_user_args():
		if argument.begins_with("--replay="):
			_script = argument.substr(9)
		elif argument.begins_with("--out="):
			_out = argument.substr(6)
	# Echte Tasten des Benutzers gehoeren nicht in den Vergleich
	DisplayServer.window_set_flag(DisplayServer.WINDOW_FLAG_NO_FOCUS, true)
	for name in AUTOLOADS:
		if root.get_node_or_null(name) == null:
			var path := String(ProjectSettings.get_setting("autoload/" + name)).trim_prefix("*")
			var node: Node = (load(path) as GDScript).new()
			node.name = name
			root.add_child(node)
	change_scene_to_file(String(ProjectSettings.get_setting("application/run/main_scene")))
	_play()


## Zaehlt die bildgenaue Uhr der Vergleichskopie weiter (siehe prepare.py).
func _process(_delta: float) -> bool:
	_clock.set("frame", int(_clock.get("frame")) + 1)
	return false


func _play() -> void:
	for line in FileAccess.get_file_as_string(_script).split("\n"):
		var words := line.strip_edges().split(" ", false)
		if words.is_empty():
			continue
		match words[0]:
			"wait":
				await _frames(int(words[1]))
			"key":
				_key(words[1], true)
				await _frames(2)
				_key(words[1], false)
				await _frames(1)
			"scene":
				change_scene_to_file(words[1])
			"newgame":
				root.get_node("GameState").call("reset_for_tests")
				root.get_node("GameState").call("begin_new_game")
			"world":
				root.get_node("GameState").set("player_map_position", Vector2i(int(words[1]), int(words[2])))
				change_scene_to_file("res://scenes/map/world_map.tscn")
			"enter":
				var at := Vector2i(int(words[2]), int(words[3]))
				root.get_node("GameState").set("player_map_position", at)
				var registry := load("res://scripts/locations/location_registry.gd") as GDScript
				var found: Variant = registry.call("lookup", int(words[1]), at)
				root.get_node("GameState").call("enter_location", found.area_id, found.local_start_position)
				change_scene_to_file(found.scene_path)
			"place":
				## Ort und Feld darin unmittelbar: Gebiet, Szene, Feld
				root.get_node("GameState").call("enter_location", int(words[1]), Vector2i(int(words[3]), int(words[4])))
				change_scene_to_file(words[2])
			"set":
				_set_state(words[1], _plain(JSON.parse_string(line.split(" ", false, 2)[2])))
			"call":
				## Methode des Spielzustands oder eines Teils davon, etwa `travel_state.acquire_vehicle`
				var parts := words[1].split(".")
				var target: Object = root.get_node("GameState")
				for i in parts.size() - 1:
					target = target.get(parts[i])
				target.callv(parts[-1], _plain(JSON.parse_string(line.split(" ", false, 2)[2])))
			"fight":
				var encounter: Object = load("res://scripts/world/world_encounter_data.gd").new("vergleich")
				var wanted: Dictionary = JSON.parse_string(line.split(" ", false, 1)[1])
				for key in wanted:
					encounter.set(key, _plain(wanted[key]))
				encounter.set("return_scene", "res://scenes/map/world_map.tscn")
				root.get_node("GameState").call("begin_encounter", encounter)
				change_scene_to_file("res://scenes/combat/combat_field.tscn")
			"save":
				var state: Variant = root.get_node("GameState")
				var snapshot: Variant = load("res://scripts/savegame/save_game_snapshot_service.gd").new().create_snapshot(state, state.character, int(words[1]))
				print("gespeichert ", load("res://scripts/savegame/save_game_repository.gd").new(_out).save(snapshot).success)
			"seed":
				_seed(root, int(words[1]))
			"shot":
				await _shot(words[1])
	print("Wiedergabe beendet")
	quit()


## Setzt einen Wert des Spielzustands, etwa `character.gold 500`. Felder werden an Ort und Stelle gefuellt, sie behalten ihre Art.
func _set_state(path: String, value: Variant) -> void:
	var owner: Object = root.get_node("GameState")
	var parts := path.split(".")
	for i in parts.size() - 1:
		owner = owner.get(parts[i])
	var old: Variant = owner.get(parts[-1])
	if old is Array:
		old.clear()
		for entry in value:
			old.append(entry)
	else:
		owner.set(parts[-1], value)


## JSON kennt nur Kommazahlen: ganze werden Ganzzahlen, {"x", "y"} wird ein Feld der Karte.
func _plain(value: Variant) -> Variant:
	if value is float and value == floorf(value):
		return int(value)
	if value is Array:
		return value.map(_plain)
	if value is Dictionary and value.has("x"):
		return Vector2i(int(value.x), int(value.y))
	return value


func _frames(count: int) -> void:
	for i in count:
		await process_frame


## Haelt den Baum an, waehrend das Bild fertig wird: das Foto darf keine
## Spielzeit kosten.
func _shot(name: String) -> void:
	await RenderingServer.frame_post_draw
	root.get_texture().get_image().save_png(_out + "/" + name + ".png")
	print(name, " zufall ", _clock.get("last_seed"))


func _key(name: String, pressed: bool) -> void:
	var event := InputEventKey.new()
	event.pressed = pressed
	event.keycode = OS.find_keycode_from_string(name)
	event.physical_keycode = event.keycode
	event.unicode = event.keycode if event.keycode < 256 else 0
	if event.keycode >= KEY_A and event.keycode <= KEY_Z:
		event.unicode += 32
	Input.parse_input_event(event)


func _seed(node: Node, value: int) -> void:
	var random := node.get("_rng") as RandomNumberGenerator
	if random != null:
		random.seed = value
	for child in node.get_children():
		_seed(child, value)
