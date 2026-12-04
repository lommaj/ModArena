class_name ExternalModelLoader
extends RefCounted

# Runtime external 3D model loader (.gltf / .glb) for:
# 1. Optional Quixel Megascans / Fab photogrammetry cliffs, ruins, boulders, and props
#    (user://mods/models/<model_id>/, res://mods/<mod>/models/<model_id>/)
# 2. Sliced per-character dismemberment gibs exported by tools/slice_character_gibs.py
#    (user://mods/gibs/<variant>/gib_<bone>.glb, res://mods/<mod>/models/gibs/<variant>/)
# 3. Generic overkill gore chunk packs (ribcage, skull fragments, flesh chunks)
#    (user://mods/gibs/overkill/*.glb, res://mods/<mod>/models/gibs/overkill/*.glb)
#
# Shares GPU Mesh & Material resources across instances and falls back gracefully when absent.

static var _cache: Dictionary = {} # cache_key -> Node3D template (or null if absent)
static var _overkill_paths_loaded: bool = false
static var _overkill_paths: PackedStringArray = PackedStringArray()

static func clear_cache() -> void:
	for k in _cache.keys():
		var n: Variant = _cache[k]
		if n is Node and is_instance_valid(n):
			(n as Node).free()
	_cache.clear()
	_overkill_paths_loaded = false
	_overkill_paths = PackedStringArray()

static func has_model(model_id: String) -> bool:
	return _get_or_load_model_template(model_id) != null

static func spawn_model(
	parent: Node3D,
	model_id: String,
	pos: Vector3,
	rot_deg: Vector3 = Vector3.ZERO,
	scale_vec: Vector3 = Vector3.ONE
) -> Node3D:
	var tmpl: Node3D = _get_or_load_model_template(model_id)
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

# --- SLICED CHARACTER LIMB GIBS ---
static func has_character_glb(variant: String) -> bool:
	return not _find_character_file(variant).is_empty()

static func spawn_character_glb(parent: Node3D, variant: String) -> Node3D:
	var path: String = _find_character_file(variant)
	if path.is_empty():
		return null
	var tmpl: Node3D = _load_template_from_path("char:%s" % path, path, true)
	if tmpl == null:
		return null
	var inst: Node3D = tmpl.duplicate() as Node3D
	if inst == null:
		return null
	parent.add_child(inst)
	return inst

static func has_gib_limb(variant: String, bone_name: String) -> bool:
	return not _find_gib_limb_file(variant, bone_name).is_empty()

static func spawn_gib_limb(parent: Node3D, variant: String, bone_name: String) -> Node3D:
	var path: String = _find_gib_limb_file(variant, bone_name)
	if path.is_empty():
		return null
	var tmpl: Node3D = _load_template_from_path("gib:%s" % path, path, true)
	if tmpl == null:
		return null
	var inst: Node3D = tmpl.duplicate() as Node3D
	if inst == null:
		return null
	parent.add_child(inst)
	return inst

# --- GENERIC OVERKILL GIB CHUNKS (RIBCAGE, SKULL, FLESH CHUNKS) ---
static func get_overkill_gib_paths() -> PackedStringArray:
	if _overkill_paths_loaded:
		return _overkill_paths
	_overkill_paths_loaded = true
	_overkill_paths = PackedStringArray()
	var roots: PackedStringArray = [
		"user://mods/gibs/overkill",
		"res://mods/%s/models/gibs/overkill" % ModConfigLoader.active_mod_id,
		"res://mods/core/models/gibs/overkill",
	]
	for folder in roots:
		var dir := DirAccess.open(folder)
		if dir == null:
			continue
		dir.list_dir_begin()
		var fname: String = dir.get_next()
		while fname != "":
			if not dir.current_is_dir():
				var low: String = fname.to_lower()
				if low.ends_with(".glb") or low.ends_with(".gltf"):
					_overkill_paths.append("%s/%s" % [folder, fname])
			fname = dir.get_next()
		dir.list_dir_end()
		if not _overkill_paths.is_empty():
			break
	return _overkill_paths

static func spawn_overkill_gib_by_path(parent: Node3D, path: String) -> Node3D:
	if path.is_empty():
		return null
	var tmpl: Node3D = _load_template_from_path("ok:%s" % path, path, true)
	if tmpl == null:
		return null
	var inst: Node3D = tmpl.duplicate() as Node3D
	if inst == null:
		return null
	parent.add_child(inst)
	return inst

static func spawn_random_overkill_gib(parent: Node3D, rng: RandomNumberGenerator) -> Node3D:
	var paths: PackedStringArray = get_overkill_gib_paths()
	if paths.is_empty():
		return null
	var idx: int = rng.randi_range(0, paths.size() - 1)
	return spawn_overkill_gib_by_path(parent, paths[idx])

# --- INTERNAL LOADERS ---
static func _get_or_load_model_template(model_id: String) -> Node3D:
	var key: String = "model:%s" % model_id
	if _cache.has(key):
		var cached: Variant = _cache[key]
		if cached is Node3D and is_instance_valid(cached):
			return cached as Node3D
		return null
	var model_path: String = _find_model_file(model_id)
	if model_path.is_empty():
		_cache[key] = null
		return null
	return _load_template_from_path(key, model_path, false)

static func _load_template_from_path(cache_key: String, model_path: String, cast_shadows: bool) -> Node3D:
	if _cache.has(cache_key):
		var cached: Variant = _cache[cache_key]
		if cached is Node3D and is_instance_valid(cached):
			return cached as Node3D
		return null

	var doc := GLTFDocument.new()
	var state := GLTFState.new()
	var abs_path: String = ProjectSettings.globalize_path(model_path)
	var err: Error = doc.append_from_file(abs_path, state)
	if err != OK:
		push_warning("[ExternalModelLoader] Failed to parse GLTF/GLB '%s' (err %d)" % [abs_path, err])
		_cache[cache_key] = null
		return null

	var root_node: Node = doc.generate_scene(state)
	if not (root_node is Node3D):
		if root_node != null:
			root_node.free()
		_cache[cache_key] = null
		return null

	_prepare_meshes_recursive(root_node, cast_shadows)
	_cache[cache_key] = root_node
	return root_node as Node3D

static func _prepare_meshes_recursive(node: Node, cast_shadows: bool) -> void:
	if node is MeshInstance3D:
		var mi := node as MeshInstance3D
		if cast_shadows:
			mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON
		else:
			# Distant photogrammetry cliffs receive direct sunlight & 2K normal/ORM shading
			# without blowing up the directional shadow map or SDFGI voxelization budget!
			mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			mi.gi_mode = GeometryInstance3D.GI_MODE_DISABLED

		# Enforce solid opaque depth-writing & double-sided rendering on imported AI/sculpted GLBs
		# so stray RGBA textures or marching-cubes face flips NEVER cause see-through holes!
		if mi.mesh != null:
			for surf_i in range(mi.mesh.get_surface_count()):
				var smat: Material = mi.mesh.surface_get_material(surf_i)
				if smat is BaseMaterial3D:
					var bm := smat as BaseMaterial3D
					bm.transparency = BaseMaterial3D.TRANSPARENCY_DISABLED
					bm.depth_draw_mode = BaseMaterial3D.DEPTH_DRAW_OPAQUE_ONLY
					bm.cull_mode = BaseMaterial3D.CULL_DISABLED
	for child in node.get_children():
		_prepare_meshes_recursive(child, cast_shadows)

static func _find_character_file(variant: String) -> String:
	var v_clean: String = variant.to_lower() if not variant.is_empty() else "armored"
	var roots: PackedStringArray = [
		"user://mods/characters/%s" % v_clean,
		"res://mods/%s/models/characters/%s" % [ModConfigLoader.active_mod_id, v_clean],
		"res://mods/core/models/characters/%s" % v_clean,
	]
	for folder in roots:
		for ext in ["glb", "gltf"]:
			var exact_p: String = "%s/character.%s" % [folder, ext]
			if FileAccess.file_exists(exact_p):
				return exact_p
		var dir := DirAccess.open(folder)
		if dir == null:
			continue
		dir.list_dir_begin()
		var fname: String = dir.get_next()
		while fname != "":
			if not dir.current_is_dir():
				var low: String = fname.to_lower()
				if low.ends_with(".glb") or low.ends_with(".gltf"):
					dir.list_dir_end()
					return "%s/%s" % [folder, fname]
			fname = dir.get_next()
		dir.list_dir_end()
	return ""

static func _find_gib_limb_file(variant: String, bone_name: String) -> String:
	var v_clean: String = variant.to_lower() if not variant.is_empty() else "armored"
	var b_clean: String = bone_name.to_lower()
	var roots: PackedStringArray = [
		"user://mods/gibs/%s" % v_clean,
		"res://mods/%s/models/gibs/%s" % [ModConfigLoader.active_mod_id, v_clean],
		"res://mods/core/models/gibs/%s" % v_clean,
	]
	for folder in roots:
		for ext in ["glb", "gltf"]:
			var p: String = "%s/gib_%s.%s" % [folder, b_clean, ext]
			if FileAccess.file_exists(p):
				return p
	return ""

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
