class_name WeaponDefinitions
extends RefCounted

const SCHEMA_PATH := "res://schemas/weapon.schema.json"
const MODEL_FIELDS := ["viewmodel_glb", "worldmodel_glb"]
static var _schema: Dictionary = {}

static func schema() -> Dictionary:
	if _schema.is_empty():
		_schema = JSON.parse_string(FileAccess.get_file_as_string(SCHEMA_PATH))
	return _schema

static func diagnostic(file: String, field: String, message: String) -> Dictionary:
	return {"file": file, "field": field, "message": message}

static func validate(value: Variant, file: String) -> Array[Dictionary]:
	var errors: Array[Dictionary] = []
	_validate_value(value, schema(), file, "", errors)
	return errors

# Implements the JSON Schema keywords used by the checked-in weapon schema.
# Keeping the schema as data also lets editors and external agents validate it.
static func _validate_value(value: Variant, rule: Dictionary, file: String, field: String, errors: Array[Dictionary]) -> void:
	if rule.has("$ref"):
		rule = schema()["$defs"][str(rule["$ref"]).get_file()]
	var kind: String = str(rule.get("type", ""))
	var numeric: bool = typeof(value) == TYPE_INT or typeof(value) == TYPE_FLOAT
	var valid_type: bool = true
	match kind:
		"object": valid_type = value is Dictionary
		"array": valid_type = value is Array
		"string": valid_type = value is String
		"boolean": valid_type = value is bool
		"number": valid_type = numeric and is_finite(float(value))
		"integer": valid_type = numeric and is_finite(float(value)) and float(value) == floor(float(value))
	if not valid_type:
		errors.append(diagnostic(file, field, "Expected %s." % kind))
		return
	if rule.has("enum") and not (rule["enum"] as Array).has(value):
		errors.append(diagnostic(file, field, "Expected one of %s." % JSON.stringify(rule["enum"])))
	if numeric:
		if rule.has("minimum") and value < rule["minimum"]:
			errors.append(diagnostic(file, field, "Must be >= %s." % rule["minimum"]))
		if rule.has("exclusiveMinimum") and value <= rule["exclusiveMinimum"]:
			errors.append(diagnostic(file, field, "Must be > %s." % rule["exclusiveMinimum"]))
		if rule.has("maximum") and value > rule["maximum"]:
			errors.append(diagnostic(file, field, "Must be <= %s." % rule["maximum"]))
	if value is String:
		if value.length() < int(rule.get("minLength", 0)):
			errors.append(diagnostic(file, field, "Must not be empty."))
		if rule.has("pattern"):
			var pattern := RegEx.create_from_string(str(rule["pattern"]))
			if pattern.search(value) == null:
				errors.append(diagnostic(file, field, "Must match %s." % rule["pattern"]))
	if value is Array:
		if value.size() < int(rule.get("minItems", 0)):
			errors.append(diagnostic(file, field, "Expected at least %s items." % rule["minItems"]))
		if value.size() > int(rule.get("maxItems", 2147483647)):
			errors.append(diagnostic(file, field, "Expected at most %s items." % rule["maxItems"]))
		for i in range(value.size()):
			_validate_value(value[i], rule.get("items", {}), file, "%s[%d]" % [field, i], errors)
	if value is Dictionary:
		for key in rule.get("required", []):
			if not value.has(key):
				errors.append(diagnostic(file, _field(field, key), "Required field is missing."))
		var properties: Dictionary = rule.get("properties", {})
		var extra: Variant = rule.get("additionalProperties", true)
		for key in value:
			if properties.has(key):
				_validate_value(value[key], properties[key], file, _field(field, key), errors)
			elif extra is Dictionary:
				_validate_value(value[key], extra, file, _field(field, key), errors)
			elif extra == false:
				errors.append(diagnostic(file, _field(field, str(key)), "Unknown field. See schemas/weapon.schema.json."))

static func _field(parent: String, key: String) -> String:
	return key if parent.is_empty() else parent + "." + key

static func _model_filename(path: String) -> bool:
	if path.get_extension().to_lower() != "glb" or path.contains("\\") or path.contains(":"):
		return false
	for byte in path.to_utf8_buffer():
		if byte < 32:
			return false
	return true

static func _clean_components(path: String) -> bool:
	for part in path.split("/", true):
		if part in ["", ".", ".."]:
			return false
	return true

static func _within_root(path: String, root: String) -> bool:
	var prefix: String = root if root.ends_with("/") else root + "/"
	return path.begins_with(prefix) and path.length() > prefix.length()

static func _has_link(path: String, root: String) -> bool:
	var current: String = root
	for part in path.trim_prefix(root).trim_prefix("/").split("/"):
		var dir := DirAccess.open(current)
		if dir != null and dir.is_link(part):
			return true
		current = current.path_join(part)
	return false

static func is_runtime_model_path(path: String) -> bool:
	var root: String = "res://" if path.begins_with("res://") else "user://"
	if not path.begins_with(root):
		return false
	var relative: String = path.trim_prefix(root)
	return _model_filename(relative) and _clean_components(relative) and not _has_link(path, root)

# Only the local preview tool supplies an external root; game and network paths
# must use res:// or user://. Check before consulting the shared model cache.
static func is_preview_model_path(path: String, root: String) -> bool:
	if root.is_empty() or not path.is_absolute_path():
		return false
	var absolute_root: String = ProjectSettings.globalize_path(root).simplify_path()
	var relative: String = path.trim_prefix(absolute_root).trim_prefix("/")
	return _within_root(path, absolute_root) and _model_filename(relative) and _clean_components(relative) and not _has_link(path, absolute_root)

static func resolve_model_path(reference: String, file: String, root: String) -> String:
	if reference.contains("://"):
		return reference if is_runtime_model_path(reference) else ""
	if reference.is_absolute_path() or not _model_filename(reference):
		return ""
	var path: String = file.get_base_dir().path_join(reference).simplify_path()
	if not _within_root(path, root.simplify_path()):
		return ""
	if is_runtime_model_path(path) or is_preview_model_path(path, root):
		return path
	return ""

static func validate_synced(value: Variant) -> Array[Dictionary]:
	var errors: Array[Dictionary] = []
	if not value is Dictionary:
		errors.append(diagnostic("server", "weapons", "Expected an object keyed by weapon id."))
		return errors
	for key in value:
		var file: String = "server/weapons/%s" % str(key)
		var issues := validate(value[key], file)
		errors.append_array(issues)
		if not issues.is_empty():
			continue
		var definition: Dictionary = value[key]
		if not key is String or key != definition["id"]:
			errors.append(diagnostic(file, "id", "Weapon id must match its dictionary key."))
		for field in MODEL_FIELDS:
			if definition.has(field) and not is_runtime_model_path(definition[field]):
				errors.append(diagnostic(file, field, "Expected a clean res:// or user:// .glb path without symbolic links."))
	return errors

static func load_layers(roots: PackedStringArray, inspect_assets: bool = false) -> Dictionary:
	var weapons: Dictionary = {}
	var sources: Dictionary = {}
	var errors: Array[Dictionary] = []
	var assets: Array[Dictionary] = []
	var file_count: int = 0
	for root in roots:
		var folder: String = root.path_join("weapons")
		if not DirAccess.dir_exists_absolute(folder):
			continue
		var files: PackedStringArray = DirAccess.get_files_at(folder)
		files.sort()
		var layer_ids: Dictionary = {}
		for filename in files:
			if not filename.ends_with(".json"):
				continue
			file_count += 1
			var path: String = folder.path_join(filename)
			var parsed := JSON.new()
			if parsed.parse(FileAccess.get_file_as_string(path)) != OK:
				errors.append(diagnostic(path, "", "Line %d: %s" % [parsed.get_error_line(), parsed.get_error_message()]))
				continue
			var issues := validate(parsed.data, path)
			errors.append_array(issues)
			if not issues.is_empty():
				continue
			var definition: Dictionary = parsed.data
			var id: String = definition["id"]
			if layer_ids.has(id):
				errors.append(diagnostic(path, "id", "Duplicate '%s' in this layer; also defined in %s." % [id, layer_ids[id]]))
			layer_ids[id] = path
			for model_field in MODEL_FIELDS:
				if definition.has(model_field):
					var resolved: String = resolve_model_path(definition[model_field], path, root)
					if resolved.is_empty():
						errors.append(diagnostic(path, model_field, "Use a .glb path within this mod directory, or a clean res:// or user:// path, without symbolic links."))
						continue
					definition[model_field] = resolved
					if inspect_assets:
						_inspect_model(definition, model_field, path, errors, assets)
			weapons[id] = definition
			sources[id] = path
	return {"weapons": weapons, "sources": sources, "errors": errors, "assets": assets, "files_checked": file_count}

static func _inspect_model(definition: Dictionary, field: String, file: String, errors: Array[Dictionary], assets: Array[Dictionary]) -> void:
	var path: String = definition[field]
	if not FileAccess.file_exists(path):
		errors.append(diagnostic(file, field, "Model does not exist: %s" % path))
		return
	var doc := GLTFDocument.new()
	var state := GLTFState.new()
	if doc.append_from_file(ProjectSettings.globalize_path(path), state) != OK:
		errors.append(diagnostic(file, field, "Cannot parse GLB: %s" % path))
		return
	var scene: Node = doc.generate_scene(state)
	if scene == null:
		errors.append(diagnostic(file, field, "GLB has no scene: %s" % path))
		return
	var nodes: Array[Node] = [scene]
	var socket_count: int = 0
	var animations: PackedStringArray = []
	var surfaces: int = 0
	var triangles: int = 0
	while not nodes.is_empty():
		var node: Node = nodes.pop_back()
		if node is Node3D and str(node.name) == str(definition.get("muzzle_socket", "")):
			socket_count += 1
		if node is AnimationPlayer:
			animations.append_array(node.get_animation_list())
		if node is MeshInstance3D and node.mesh != null:
			surfaces += node.mesh.get_surface_count()
			triangles += node.mesh.get_faces().size() / 3
		for child in node.get_children():
			nodes.append(child)
	if surfaces == 0:
		errors.append(diagnostic(file, field, "GLB contains no mesh surfaces."))
	if field == "viewmodel_glb" and definition.has("muzzle_socket") and socket_count != 1:
		errors.append(diagnostic(file, "muzzle_socket", "Expected one Node3D named '%s' in %s; found %d." % [definition["muzzle_socket"], path, socket_count]))
	for animation_field in ["idle_animation", "fire_animation"]:
		if definition.has(animation_field) and not animations.has(str(definition[animation_field])):
			errors.append(diagnostic(file, animation_field, "Animation '%s' is missing from %s." % [definition[animation_field], path]))
	assets.append({"path": path, "surfaces": surfaces, "triangles": triangles, "animations": animations})
	scene.free()
