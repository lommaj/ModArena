class_name WeaponModel
extends Node3D

static var _templates: Dictionary = {}

var model: Node3D
var imported: bool = false
var _weapon_id: String = ""
var _revision: int = -1
var _first_person: bool = false
var _config: Dictionary = {}
var _players: Array[AnimationPlayer] = []
var _models: Dictionary = {}
var _preview_root: String = ""
var _muzzle_node: Node3D

static func clear_cache() -> void:
	for template in _templates.values():
		if is_instance_valid(template):
			template.free()
	_templates.clear()

static func is_launcher(config: Dictionary) -> bool:
	var style: String = str(config.get("visual_style", ""))
	if not style.is_empty():
		return style in ["rocket", "grenade_launcher"]
	return str(config.get("fire_mode", "hitscan")) in ["projectile", "grenade_bounce"] and str(config.get("projectile_kind", "rocket")) != "nail"

func configure(weapon_id: String, config: Dictionary, first_person: bool, revision: int, preview_root: String = "") -> bool:
	if _weapon_id == weapon_id and _revision == revision and _first_person == first_person and _preview_root == preview_root:
		return false
	for player in _players:
		if not player.assigned_animation.is_empty():
			player.seek(0.0, true)
		player.stop()
	if _revision != revision or _first_person != first_person or _preview_root != preview_root:
		for entry in _models.values():
			remove_child(entry["node"])
			entry["node"].queue_free()
		_models.clear()
	elif model != null:
		model.visible = false
		model.process_mode = Node.PROCESS_MODE_DISABLED
	_weapon_id = weapon_id
	_revision = revision
	_first_person = first_person
	_preview_root = preview_root
	_config = config
	_players.clear()
	model = null
	_muzzle_node = null
	if _models.has(weapon_id):
		model = _models[weapon_id]["node"]
		imported = _models[weapon_id]["imported"]
		_muzzle_node = _models[weapon_id]["muzzle"]
		model.visible = true
		model.process_mode = Node.PROCESS_MODE_INHERIT
		_collect_players(model)
		_play_animation("idle_animation")
		return true
	var prefix: String = "viewmodel" if first_person else "worldmodel"
	var path: String = str(config.get(prefix + "_glb", ""))
	if not path.is_empty():
		model = _instantiate_glb(path, preview_root)
	imported = model != null
	if model == null:
		_build_fallback(config, first_person)
	else:
		add_child(model)
		_collect_players(model)
	model.position = _vector(config.get(prefix + "_offset", null), model.position)
	model.rotation_degrees = _vector(config.get(prefix + "_rotation_deg", null), model.rotation_degrees)
	model.scale = _vector(config.get(prefix + "_scale", null), model.scale)
	if imported:
		_muzzle_node = _find_muzzle(model, str(config.get("muzzle_socket", "")))
	_models[weapon_id] = {"node": model, "imported": imported, "muzzle": _muzzle_node}
	_play_animation("idle_animation")
	return true

func prepare_loadout(ids: PackedStringArray, definitions: Dictionary, first_person: bool, revision: int, active_id: String) -> void:
	for id in ids:
		if definitions.has(id):
			configure(id, definitions[id], first_person, revision)
	if definitions.has(active_id):
		configure(active_id, definitions[active_id], first_person, revision)

static func _instantiate_glb(path: String, preview_root: String = "") -> Node3D:
	if not WeaponDefinitions.is_runtime_model_path(path) and not WeaponDefinitions.is_preview_model_path(path, preview_root):
		push_warning("Weapon model path rejected: %s; using procedural fallback." % path)
		return null
	if not _templates.has(path):
		_templates[path] = null
		if not FileAccess.file_exists(path):
			push_warning("Weapon model missing: %s; using procedural fallback." % path)
			return null
		var doc := GLTFDocument.new()
		var state := GLTFState.new()
		if doc.append_from_file(ProjectSettings.globalize_path(path), state) != OK:
			push_warning("Cannot load weapon model: %s; using procedural fallback." % path)
			return null
		var scene: Node = doc.generate_scene(state)
		if not scene is Node3D:
			if scene != null:
				scene.free()
			return null
		_templates[path] = scene
	var template: Node3D = _templates[path]
	return template.duplicate() as Node3D if template != null else null

func _build_fallback(config: Dictionary, first_person: bool) -> void:
	var launcher: bool = is_launcher(config)
	if launcher:
		var rocket := RocketLauncherMesh.new()
		model = rocket
		add_child(model)
		rocket.build(first_person)
		model.scale = Vector3.ONE * (0.74 if first_person else 0.82)
	else:
		var rail := RailgunMesh.new()
		model = rail
		add_child(model)
		rail.build(first_person)
		model.scale = Vector3.ONE * (0.78 if first_person else 0.85)
	if first_person:
		model.rotation_degrees = Vector3(-1.0, 4.0 if launcher else 4.5, 0.0)
		if launcher:
			model.position = Vector3(0.02, 0.0, -0.02)
		match str(config.get("visual_style", "")):
			"sniper": model.scale = Vector3(0.72, 0.72, 0.94)
			"shotgun", "super_shotgun": model.scale = Vector3(0.86, 0.78, 0.66)
			"nailgun": model.scale = Vector3(0.74, 0.74, 0.60)
			"grenade_launcher": model.scale = Vector3(0.84, 0.80, 0.62)

static func _vector(value: Variant, fallback: Vector3) -> Vector3:
	if value is Array and value.size() == 3:
		return Vector3(float(value[0]), float(value[1]), float(value[2]))
	return fallback

func _collect_players(node: Node) -> void:
	if node is AnimationPlayer:
		_players.append(node)
		if not node.animation_finished.is_connected(_on_animation_finished):
			node.animation_finished.connect(_on_animation_finished)
	for child in node.get_children():
		_collect_players(child)

func _play_animation(field: String) -> void:
	var clip: String = str(_config.get(field, ""))
	if clip.is_empty():
		return
	for player in _players:
		if player.has_animation(clip):
			player.stop()
			player.play(clip)

func _on_animation_finished(clip: StringName) -> void:
	if str(clip) == str(_config.get("fire_animation", "")):
		_play_animation("idle_animation")

func trigger_fire() -> void:
	if imported:
		_play_animation("fire_animation")
	elif model is RailgunMesh:
		model.trigger_fire_flash()
	elif model is RocketLauncherMesh:
		model.trigger_fire_cycle()

func set_charge(charge: float) -> void:
	if model is RailgunMesh or model is RocketLauncherMesh:
		model.set_charge(charge)

func muzzle_position(fallback: Vector3) -> Vector3:
	return to_local(_muzzle_node.global_position) if is_instance_valid(_muzzle_node) else fallback

static func _find_muzzle(scene: Node, socket_name: String) -> Node3D:
	if socket_name.is_empty():
		return null
	var nodes: Array[Node] = [scene]
	while not nodes.is_empty():
		var node: Node = nodes.pop_back()
		if node is Node3D and str(node.name) == socket_name:
			return node
		for child in node.get_children():
			nodes.append(child)
	return null
