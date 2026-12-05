extends Node

class FixtureLoader extends "res://src/modding/mod_config_loader.gd":
	var invalid_root: String
	func discover_mods() -> void:
		available_mods = {"core": {"id": "core", "default_gamemode": "ffa"}, "invalid": {"id": "invalid", "default_gamemode": "broken"}}
	func _get_active_roots() -> PackedStringArray:
		return PackedStringArray([CORE_ROOT, invalid_root]) if active_mod_id == "invalid" else PackedStringArray([CORE_ROOT])

var failures: int = 0
var checks: int = 0
var scratch: String
var root: Window

func _ready() -> void:
	root = get_tree().root
	call_deferred("_run")

func check(condition: bool, message: String) -> void:
	checks += 1
	if not condition:
		failures += 1
		printerr("FAIL: " + message)

func _write(path: String, value: Variant) -> void:
	var file := FileAccess.open(path, FileAccess.WRITE)
	file.store_string(JSON.stringify(value))
	file.close()

func _run() -> void:
	ModConfigLoader.set_process(false)
	scratch = "res://.godot/weapon-tests-%d" % OS.get_process_id()
	DirAccess.make_dir_recursive_absolute(scratch.path_join("weapons"))
	var definition := {"id": "test_pulse", "display_name": "TEST PULSE", "fire_mode": "projectile", "projectile_kind": "nail", "fire_cooldown": 0.2}
	check(WeaponDefinitions.validate(definition, "test.json").is_empty(), "valid definition")
	for invalid in [{"fire_cooldown": 0}, {"damage": "100"}, {"fire_mode": "beam"}, {"id": "../escape"}, {"pellet_count": 2.5}, {"accent_color": [1, 0]}, {"worldmodel_scale": [1, 0, 1]}, {"fire_cooldwon": 0.1}, {"damage": true}, {"schema_version": "2.0"}]:
		var changed: Dictionary = definition.duplicate(true)
		changed.merge(invalid, true)
		check(not WeaponDefinitions.validate(changed, "test.json").is_empty(), "reject %s" % JSON.stringify(invalid))
	check(not WeaponDefinitions.validate([], "test.json").is_empty(), "reject non-object JSON")
	var missing: Dictionary = definition.duplicate(true)
	missing.erase("id")
	check(not WeaponDefinitions.validate(missing, "test.json").is_empty(), "require an explicit id")
	check(WeaponDefinitions.load_layers(PackedStringArray(["res://mods/core", "res://mods/fortress"]), true)["errors"].is_empty(), "existing base and Fortress weapons validate")

	var path: String = scratch.path_join("weapons/pulse.json")
	_write(path, definition)
	var roots := PackedStringArray(["res://mods/core", scratch])
	ModConfigLoader.reload_all(false, roots)
	check(ModConfigLoader.weapons.has("test_pulse"), "valid reload adds a weapon")
	var before: Dictionary = ModConfigLoader.export_synced_payload()
	var revision: int = ModConfigLoader.weapon_revision
	var bad: Dictionary = definition.duplicate(true)
	bad["fire_cooldown"] = -1
	_write(path, bad)
	ModConfigLoader.reload_all(false, roots)
	check(ModConfigLoader.export_synced_payload() == before, "invalid reload preserves every synced config")
	check(ModConfigLoader.weapon_revision == revision, "invalid reload does not invalidate model caches")
	check(ModConfigLoader.last_weapon_errors[0]["field"] == "fire_cooldown", "diagnostic identifies exact field")
	var loader := FixtureLoader.new()
	loader.invalid_root = scratch
	root.add_child(loader)
	loader.set_process(false)
	check(not loader.set_active_mod("invalid"), "invalid mod switch fails")
	check(loader.active_mod_id == "core" and loader.active_gamemode_id == "ffa", "invalid mod switch retains active mod and mode")
	loader.free()
	var file := FileAccess.open(path, FileAccess.WRITE)
	file.store_string("{broken")
	file.close()
	ModConfigLoader.reload_all(false, roots)
	check(ModConfigLoader.export_synced_payload() == before, "malformed JSON preserves configs")
	_write(path, definition)
	_write(scratch.path_join("weapons/duplicate.json"), definition)
	check(not WeaponDefinitions.load_layers(roots)["errors"].is_empty(), "duplicate IDs in one layer fail")
	DirAccess.remove_absolute(scratch.path_join("weapons/duplicate.json"))
	ModConfigLoader.reload_all(false, roots)
	check(ModConfigLoader.last_weapon_errors.is_empty(), "corrected JSON can reload")
	DirAccess.remove_absolute(path)
	ModConfigLoader.reload_all(false, roots)
	check(not ModConfigLoader.weapons.has("test_pulse"), "deleted weapon is removed on successful reload")
	var override: Dictionary = definition.duplicate(true)
	override["id"] = "railgun"
	_write(path, override)
	var layered: Dictionary = WeaponDefinitions.load_layers(roots)
	check(layered["weapons"]["railgun"]["fire_mode"] == "projectile", "later layer wins")
	check(not layered["weapons"]["railgun"].has("damage"), "overrides replace the whole definition")
	check(layered["sources"]["railgun"] == path, "source report identifies winning layer")

	var asset_config: Dictionary = definition.duplicate(true)
	asset_config["viewmodel_glb"] = "../pulse.glb"
	asset_config["worldmodel_glb"] = "../pulse.glb"
	asset_config["muzzle_socket"] = "Muzzle"
	asset_config["fire_animation"] = "fire"
	asset_config["viewmodel_offset"] = [0.1, 0.2, 0.3]
	_write(path, asset_config)
	check(not WeaponDefinitions.load_layers(roots, true)["errors"].is_empty(), "missing GLB is reported")
	_make_model(scratch.path_join("pulse.glb"))
	var loaded: Dictionary = WeaponDefinitions.load_layers(roots, true)
	check(loaded["errors"].is_empty(), "GLB, sockets and animations validate")
	check(loaded["assets"].size() == 2 and loaded["assets"][0]["triangles"] > 0, "report includes geometry cost for both models")
	check(loaded["weapons"]["test_pulse"]["viewmodel_glb"] == scratch.path_join("pulse.glb"), "model paths resolve relative to definition")
	asset_config["muzzle_socket"] = "Missing"
	_write(path, asset_config)
	check(not WeaponDefinitions.load_layers(roots, true)["errors"].is_empty(), "missing socket is reported")
	asset_config["muzzle_socket"] = "Muzzle"
	asset_config["fire_animation"] = "missing"
	_write(path, asset_config)
	check(not WeaponDefinitions.load_layers(roots, true)["errors"].is_empty(), "missing animation is reported")

	var presentation := WeaponModel.new()
	root.add_child(presentation)
	var cfg: Dictionary = loaded["weapons"]["test_pulse"]
	presentation.configure("test_pulse", cfg, true, 1)
	check(presentation.imported, "custom id uses imported viewmodel")
	check(presentation.model.position.is_equal_approx(Vector3(0.1, 0.2, 0.3)), "viewmodel transform applied")
	check(presentation.muzzle_position(Vector3.ZERO).is_equal_approx(Vector3(0.1, 0.2, -0.7)), "muzzle socket follows model transform")
	presentation.trigger_fire()
	check(presentation._players[0].current_animation == "fire", "fire animation plays")
	var original_model: Node3D = presentation.model
	presentation.configure("rocket", ModConfigLoader.weapons["rocket_launcher"], true, 1)
	check(not presentation.imported and presentation.model is RocketLauncherMesh, "procedural launcher fallback")
	check(original_model.process_mode == Node.PROCESS_MODE_DISABLED, "hidden model processing is disabled")
	presentation.configure("test_pulse", cfg, true, 1)
	check(presentation.model == original_model, "switching reuses the existing model")
	check(original_model.process_mode == Node.PROCESS_MODE_INHERIT, "selected model processing resumes")
	check(not presentation.configure("test_pulse", cfg, true, 1), "steady-state updates do not rebuild models")
	presentation.configure("test_pulse", cfg, false, 2)
	check(presentation.imported and presentation.model.position == Vector3.ZERO, "world model uses its own transform")
	var absent: Dictionary = cfg.duplicate(true)
	absent["worldmodel_glb"] = scratch.path_join("missing.glb")
	presentation.configure("missing_asset", absent, false, 3)
	check(not presentation.imported and presentation.model is RailgunMesh, "missing art falls back without changing weapon behavior")
	var nail := {"fire_mode": "projectile", "projectile_kind": "nail"}
	check(not WeaponModel.is_launcher(nail), "nail archetype does not become a rocket launcher")
	presentation.prepare_loadout(PackedStringArray(["railgun", "rocket_launcher"]), ModConfigLoader.weapons, true, 4, "railgun")
	check(presentation._models.size() == 2 and presentation._weapon_id == "railgun", "loadout prepares models and restores active selection")
	presentation.free()
	if DisplayServer.get_name() != "headless":
		cfg["hide_viewmodel_hands"] = true
		ModConfigLoader.weapons["test_pulse"] = cfg
		ModConfigLoader.gamemodes["ffa"]["spawn_weapons"] = ["test_pulse", "rocket_launcher"]
		var player := PlayerCharacter.new()
		root.add_child(player)
		player.setup(99, "Weapon Test", false, true, true, Color.CYAN)
		player.spawn_at(Transform3D.IDENTITY)
		check(player.viewmodel._weapon_model.imported, "player equips custom first-person model")
		check(player.rig._weapon_model.imported, "player equips custom world model")
		check(not player.viewmodel._hands_root.visible, "authored hands can replace procedural hands")
		var visual_nodes: Array[Node] = [player.viewmodel._weapon_model]
		var layers_valid: bool = true
		while not visual_nodes.is_empty():
			var node: Node = visual_nodes.pop_back()
			if node is VisualInstance3D and node.layers != Viewmodel.VIEWMODEL_RENDER_LAYER:
				layers_valid = false
			for child in node.get_children():
				visual_nodes.append(child)
		check(layers_valid, "all cached viewmodel meshes use the first-person layer")
		player.viewmodel.trigger_recoil(0.1)
		check(player.viewmodel._weapon_model._players[0].current_animation == "fire", "player recoil triggers imported firing animation")
		player.rig.trigger_world_fire_recoil("rocket_launcher")
		check(player.rig._weapon_model.model is RocketLauncherMesh, "world firing event selects its weapon before animation")
		player.rig.trigger_world_fire_recoil("test_pulse")
		check(player.rig._weapon_model._players[0].current_animation == "fire", "world firing event animates a custom weapon id")
		player.free()
	WeaponModel.clear_cache()
	ModConfigLoader.reload_all(false, PackedStringArray(["res://mods/core"]))
	DirAccess.remove_absolute(path)
	DirAccess.remove_absolute(scratch.path_join("pulse.glb"))
	DirAccess.remove_absolute(scratch.path_join("weapons"))
	DirAccess.remove_absolute(scratch)
	await get_tree().process_frame
	print("Weapon modding: %d checks, %d failures" % [checks, failures])
	get_tree().quit(0 if failures == 0 else 1)

func _make_model(path: String) -> void:
	var scene := Node3D.new()
	scene.name = "Pulse"
	root.add_child(scene)
	var body := MeshInstance3D.new()
	body.name = "Body"
	body.mesh = BoxMesh.new()
	scene.add_child(body)
	body.owner = scene
	var muzzle := Node3D.new()
	muzzle.name = "Muzzle"
	muzzle.position.z = -1.0
	scene.add_child(muzzle)
	muzzle.owner = scene
	var player := AnimationPlayer.new()
	scene.add_child(player)
	player.owner = scene
	var library := AnimationLibrary.new()
	var animation := Animation.new()
	animation.length = 0.2
	var track: int = animation.add_track(Animation.TYPE_POSITION_3D)
	animation.track_set_path(track, "Body")
	animation.position_track_insert_key(track, 0.0, Vector3.ZERO)
	animation.position_track_insert_key(track, 0.1, Vector3(0, 0, 0.1))
	animation.position_track_insert_key(track, 0.2, Vector3.ZERO)
	library.add_animation("fire", animation)
	player.add_animation_library("", library)
	var doc := GLTFDocument.new()
	var state := GLTFState.new()
	check(doc.append_from_scene(scene, state) == OK, "export fixture scene")
	check(doc.write_to_filesystem(state, ProjectSettings.globalize_path(path)) == OK, "write fixture GLB")
	scene.free()
