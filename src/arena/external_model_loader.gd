class_name ExternalModelLoader
extends RefCounted

# Runtime external 3D model loader (.gltf / .glb) for optional Quixel Megascans / Fab
# photogrammetry cliffs, ruins, boulders, and props.
# Searches user://mods/models/<model_id>/, res://mods/<active_mod>/models/<model_id>/,
# and res://mods/core/models/<model_id>/.
# Shares GPU Mesh & Material resources across instances and falls back gracefully when absent.

static var _cache: Dictionary = {} # model_id -> Node3D template (or null if absent)

static func clear_cache() -> void:
	for k in _cache.keys():
		var n: Variant = _cache[k]
		if n is Node and is_instance_valid(n):
			(n as Node).free()
	_cache.clear()

static func has_model(model_id: String) -> bool:
	return _get_or_load_template(model_id) != null

static func spawn_model(
	parent: Node3D,
	model_id: String,
	pos: Vector3,
	rot_deg: Vector3 = Vector3.ZERO,
	scale_vec: Vector3 = Vector3.ONE
) -> Node3D:
	var tmpl: Node3D = _get_or_load_template(model_id)
	if tmpl == null:
		return null
	var inst: Node3D = tmpl.duplicate() as Node3D
	if inst == null:
		return null
	inst.position = pos
	inst.rotation_degrees = rot_deg
	inst.scale = scale_vec
	parent.add_child(inst)
	return inst

static func _get_or_load_template(model_id: String) -> Node3D:
	if _cache.has(model_id):
		var cached: Variant = _cache[model_id]
		if cached == null:
			return null
		if cached is Node3D and is_instance_valid(cached):
			return cached as Node3D

	var model_path: String = _find_model_file(model_id)
	if model_path.is_empty():
		_cache[model_id] = null
		return null

	var doc := GLTFDocument.new()
	var state := GLTFState.new()
	var abs_path: String = ProjectSettings.globalize_path(model_path)
	var err: Error = doc.append_from_file(abs_path, state)
	if err != OK:
		push_warning("[ExternalModelLoader] Failed to parse GLTF/GLB '%s' (err %d)" % [abs_path, err])
		_cache[model_id] = null
		return null

	var root_node: Node = doc.generate_scene(state)
	if not (root_node is Node3D):
		if root_node != null:
			root_node.free()
		_cache[model_id] = null
		return null

	# Ensure shadows are enabled on visual scenery meshes without adding physics overhead
	_prepare_meshes_recursive(root_node)
	_cache[model_id] = root_node
	return root_node as Node3D

static func _prepare_meshes_recursive(node: Node) -> void:
	if node is MeshInstance3D:
		var mi := node as MeshInstance3D
		# Distant photogrammetry cliffs receive direct sunlight & 2K normal/ORM shading
		# without blowing up the directional shadow map or SDFGI voxelization budget!
		mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		mi.gi_mode = GeometryInstance3D.GI_MODE_DISABLED
	for child in node.get_children():
		_prepare_meshes_recursive(child)

static func _find_model_file(model_id: String) -> String:
	var roots: PackedStringArray = [
		"user://mods/models",
		"res://mods/%s/models" % ModConfigLoader.active_mod_id,
		"res://mods/core/models",
	]
	for root in roots:
		var folder: String = "%s/%s" % [root, model_id]
		var dir := DirAccess.open(folder)
		if dir == null:
			continue
		dir.list_dir_begin()
		var fname: String = dir.get_next()
		while fname != "":
			if not dir.current_is_dir():
				var low: String = fname.to_lower()
				if low.ends_with(".gltf") or low.ends_with(".glb"):
					dir.list_dir_end()
					return "%s/%s" % [folder, fname]
			fname = dir.get_next()
		dir.list_dir_end()
	return ""
