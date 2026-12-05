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
	_test_paths(definition, path)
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
	var watched: Dictionary = loader._file_mtimes.duplicate()
	var reloads: int = loader.reload_count
	var notices: Array[String] = []
	loader.configs_reloaded.connect(func(summary: String) -> void: notices.append(summary))
	check(not loader.set_active_mod("invalid"), "invalid mod switch fails")
	check(loader.active_mod_id == "core" and loader.active_gamemode_id == "ffa", "invalid mod switch retains active mod and mode")
	check(loader._file_mtimes == watched, "invalid mod switch restores the active file watch list")
	loader._check_for_mod_changes()
	check(loader.reload_count == reloads and notices.is_empty(), "watcher emits no spurious reload or success notice after a rejected switch")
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
	_test_synced_payloads(cfg)
	presentation.trigger_fire()
	check(presentation._players[0].current_animation == "fire", "fire animation plays")
	presentation._players[0].advance(0.1)
	var body: Node3D = presentation.model.find_child("Body", true, false)
	check(body.position.z > 0.05, "fixture is visibly displaced mid-shot")
	var original_model: Node3D = presentation.model
	var original_muzzle: Node3D = presentation._muzzle_node
	presentation.configure("rocket", ModConfigLoader.weapons["rocket_launcher"], true, 1)
	check(not presentation.imported and presentation.model is RocketLauncherMesh, "procedural launcher fallback")
	check(presentation.muzzle_position(Vector3.ONE) == Vector3.ONE, "fallback does not retain the previous muzzle socket")
	check(original_model.process_mode == Node.PROCESS_MODE_DISABLED, "hidden model processing is disabled")
	presentation.configure("test_pulse", cfg, true, 1)
	check(presentation.model == original_model, "switching reuses the existing model")
	check(body.position.is_equal_approx(Vector3.ZERO), "switching back to a fire-only model restores its rest pose")
	check(not presentation._players[0].is_playing(), "cached fire-only model does not resume an interrupted shot")
	check(presentation._muzzle_node == original_muzzle, "cached model reuses its resolved muzzle socket")
	original_muzzle.position.z -= 0.2
	check(presentation.muzzle_position(Vector3.ZERO).is_equal_approx(Vector3(0.1, 0.2, -0.9)), "cached socket still follows animated transforms")
	check(original_model.process_mode == Node.PROCESS_MODE_INHERIT, "selected model processing resumes")
	check(not presentation.configure("test_pulse", cfg, true, 1), "steady-state updates do not rebuild models")
	presentation.configure("test_pulse", cfg, false, 2)
	check(presentation.imported and presentation.model.position == Vector3.ZERO, "world model uses its own transform")
	var absent: Dictionary = cfg.duplicate(true)
	absent["worldmodel_glb"] = scratch.path_join("missing.glb")
	presentation.configure("missing_asset", absent, false, 3)
	check(not presentation.imported and presentation.model is RailgunMesh, "missing art falls back without changing weapon behavior")
	var external: Dictionary = cfg.duplicate(true)
	external["viewmodel_glb"] = ProjectSettings.globalize_path(cfg["viewmodel_glb"])
	presentation.configure("external", external, true, 4, scratch)
	check(presentation.imported, "local preview can load an absolute path within its explicit root")
	presentation.configure("external", external, true, 4)
	check(not presentation.imported, "gameplay refuses an absolute path even after the preview cached it")
	presentation.configure("external", external, true, 4, scratch.path_join("weapons"))
	check(not presentation.imported, "preview refuses a path outside its explicit root")
	for unsafe in ["res://../outside.glb", "user://../outside.glb", "../pulse.glb", "https://example.com/model.glb", "res://mods/core/weapons/railgun.json"]:
		check(WeaponModel._instantiate_glb(unsafe) == null, "model loader refuses %s" % unsafe)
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

func _test_paths(definition: Dictionary, path: String) -> void:
	for unsafe in ["../../outside.glb", "../../%s-neighbor/model.glb" % scratch.get_file(), "../../../../../tmp/anything.glb", "res://../../outside.glb", "user://../outside.glb", "res://mods//model.glb", "res://mods/./model.glb", "res://mods\\model.glb", "/tmp/anything.glb", "C:/temp/anything.glb", "file:///tmp/anything.glb", "https://example.com/model.glb", "../model.gltf"]:
		var changed: Dictionary = definition.duplicate(true)
		changed["viewmodel_glb"] = unsafe
		_write(path, changed)
		var report: Dictionary = WeaponDefinitions.load_layers(PackedStringArray([scratch]), true)
		check(report["errors"].size() == 1 and report["errors"][0]["field"] == "viewmodel_glb" and report["assets"].is_empty(), "reject unsafe definition path before import: %s" % unsafe)
	for safe in ["../models/model.glb", "res://mods/core/models/model.glb", "user://mods/example/model.glb"]:
		check(not WeaponDefinitions.resolve_model_path(safe, path, scratch).is_empty(), "allow supported model reference: %s" % safe)
	for case in [{"accent_color": [1, 1]}, {"viewmodel_offset": [0, 0, 0, 0]}]:
		var changed: Dictionary = definition.duplicate(true)
		changed.merge(case, true)
		var errors := WeaponDefinitions.validate(changed, path)
		var bound: String = "at least" if case.has("accent_color") else "at most"
		check(errors[0]["message"].contains(bound), "array diagnostic describes the violated %s bound" % bound)

func _test_synced_payloads(config: Dictionary) -> void:
	var before: Dictionary = ModConfigLoader.export_synced_payload()
	var revision: int = ModConfigLoader.weapon_revision
	var reloads: int = ModConfigLoader.reload_count
	var template: Node3D = WeaponModel._templates[config["viewmodel_glb"]]
	var events := {"accepted": 0, "rejected": 0, "movement": 0, "weapons": 0}
	var on_accepted := func(_summary: String) -> void: events["accepted"] += 1
	var on_rejected := func(_summary: String) -> void: events["rejected"] += 1
	var on_movement := func() -> void: events["movement"] += 1
	var on_weapons := func() -> void: events["weapons"] += 1
	ModConfigLoader.configs_reloaded.connect(on_accepted)
	ModConfigLoader.configs_rejected.connect(on_rejected)
	ModConfigLoader.movement_reloaded.connect(on_movement)
	ModConfigLoader.weapons_reloaded.connect(on_weapons)
	var invalid: Array = [[], {"test_pulse": []}, {"wrong_id": config}]
	for fields in [{"fire_cooldown": -1}, {"viewmodel_glb": "/tmp/anything.glb"}, {"worldmodel_glb": "user://../outside.glb"}, {"viewmodel_glb": "res://../outside.glb"}, {"viewmodel_glb": "../pulse.glb"}, {"preview_root": "/tmp"}, {42: "invalid key"}]:
		var changed: Dictionary = config.duplicate(true)
		changed.merge(fields, true)
		invalid.append({"test_pulse": changed})
	for weapons in invalid:
		ModConfigLoader.apply_synced_payload({"active_mod_id": "rejected", "active_gamemode_id": "broken", "movement": {"speed": 999}, "weapons": weapons})
		check(ModConfigLoader.export_synced_payload() == before and ModConfigLoader.weapon_revision == revision and ModConfigLoader.reload_count == reloads, "invalid server weapons reject the whole update")
	check(is_instance_valid(template) and WeaponModel._templates.get(config["viewmodel_glb"]) == template, "rejected sync preserves model templates")
	check(events == {"accepted": 0, "rejected": invalid.size(), "movement": 0, "weapons": 0}, "rejected sync emits rejection only")
	var accepted: Dictionary = before.duplicate(true)
	accepted["weapons"]["test_pulse"] = config
	ModConfigLoader.apply_synced_payload(accepted)
	check(ModConfigLoader.weapons["test_pulse"] == config and ModConfigLoader.last_weapon_errors.is_empty(), "normalized server weapons are accepted")
	check(ModConfigLoader.weapon_revision == revision + 1 and events["accepted"] == 1 and events["weapons"] == 1 and events["movement"] == 1, "valid sync advances revision and notifies listeners")
	ModConfigLoader.apply_synced_payload(before)
	ModConfigLoader.configs_reloaded.disconnect(on_accepted)
	ModConfigLoader.configs_rejected.disconnect(on_rejected)
	ModConfigLoader.movement_reloaded.disconnect(on_movement)
	ModConfigLoader.weapons_reloaded.disconnect(on_weapons)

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
