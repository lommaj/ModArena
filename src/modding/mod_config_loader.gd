extends Node

# Data-driven JSON loader with runtime hot-reloading for weapons, bots, and movement.
# Scans res://mods/core/ first, then overlays optional overrides from user://mods/.

signal configs_reloaded(summary: String)
signal weapons_reloaded()
signal bots_reloaded()
signal movement_reloaded()
signal rigs_reloaded()

const CORE_ROOT: String = "res://mods/core"
const USER_OVERRIDE_ROOT: String = "user://mods"
const WATCH_INTERVAL_SEC: float = 0.5

var weapons: Dictionary = {}
var bots: Dictionary = {}
var rigs: Dictionary = {}
var maps: Dictionary = {}
var skins: Dictionary = {}
var movement: Dictionary = {}
var reload_count: int = 0

var _file_mtimes: Dictionary = {}
var _watch_accum: float = 0.0

func _ready() -> void:
	reload_all(false)

func _process(delta: float) -> void:
	_watch_accum += delta
	if _watch_accum >= WATCH_INTERVAL_SEC:
		_watch_accum = 0.0
		_check_for_mod_changes()

func reload_all(emit_notice: bool = true) -> String:
	var changed_sections: PackedStringArray = []
	_file_mtimes.clear()

	if _load_movement_config():
		changed_sections.append("movement")
	if _load_directory_configs("weapons", weapons):
		changed_sections.append("weapons")
	if _load_directory_configs("bots", bots):
		changed_sections.append("bots")
	if _load_directory_configs("rigs", rigs, "rig_id"):
		changed_sections.append("rigs")
	if _load_nested_configs("maps", "map.json", maps):
		changed_sections.append("maps")
	if _load_nested_configs("skins", "skin.json", skins):
		changed_sections.append("skins")

	_ensure_fallback_defaults()
	reload_count += 1

	movement_reloaded.emit()
	weapons_reloaded.emit()
	bots_reloaded.emit()
	rigs_reloaded.emit()

	var summary: String = "Loaded %d weapons, %d bots, %d rigs, %d maps, %d skins (rev #%d)" % [
		weapons.size(),
		bots.size(),
		rigs.size(),
		maps.size(),
		skins.size(),
		reload_count,
	]
	if emit_notice:
		configs_reloaded.emit(summary)
	return summary

func get_weapon(weapon_id: String) -> Dictionary:
	if weapons.has(weapon_id):
		return weapons[weapon_id]
	if weapons.has(GameConstants.WEAPON_RAILGUN):
		return weapons[GameConstants.WEAPON_RAILGUN]
	return {}

func get_bot_ids() -> PackedStringArray:
	var ids: PackedStringArray = []
	for k in bots.keys():
		ids.append(str(k))
	ids.sort()
	return ids

func get_bot(bot_id: String) -> Dictionary:
	if bots.has(bot_id):
		return bots[bot_id]
	var ids: PackedStringArray = get_bot_ids()
	if not ids.is_empty():
		return bots[ids[0]]
	return {}

func get_rig(rig_id: String = GameConstants.DEFAULT_RIG_ID) -> Dictionary:
	if rigs.has(rig_id):
		return rigs[rig_id]
	if rigs.has(GameConstants.DEFAULT_RIG_ID):
		return rigs[GameConstants.DEFAULT_RIG_ID]
	return {}

func get_map(map_id: String = "dm_foundry") -> Dictionary:
	if maps.has(map_id):
		return maps[map_id]
	if maps.has("dm_foundry"):
		return maps["dm_foundry"]
	return {}

func get_skin(skin_id: String = "armored") -> Dictionary:
	if skins.has(skin_id):
		return skins[skin_id]
	if skins.has("armored"):
		return skins["armored"]
	return {}

func export_synced_payload() -> Dictionary:
	return {
		"movement": movement.duplicate(true),
		"weapons": weapons.duplicate(true),
		"rigs": rigs.duplicate(true),
	}

func apply_synced_payload(payload: Dictionary) -> void:
	if payload.has("movement") and payload["movement"] is Dictionary:
		movement = (payload["movement"] as Dictionary).duplicate(true)
		movement_reloaded.emit()
	if payload.has("weapons") and payload["weapons"] is Dictionary:
		weapons = (payload["weapons"] as Dictionary).duplicate(true)
		weapons_reloaded.emit()
	if payload.has("rigs") and payload["rigs"] is Dictionary:
		rigs = (payload["rigs"] as Dictionary).duplicate(true)
		rigs_reloaded.emit()
	reload_count += 1
	configs_reloaded.emit("Synced server mod configs (rev #%d)" % reload_count)

func _check_for_mod_changes() -> void:
	var any_changed: bool = false
	var current_files: PackedStringArray = _enumerate_all_json_files()

	if current_files.size() != _file_mtimes.size():
		any_changed = true
	else:
		for path in current_files:
			var mtime: int = FileAccess.get_modified_time(path)
			if not _file_mtimes.has(path) or int(_file_mtimes[path]) != mtime:
				any_changed = true
				break

	if any_changed:
		var summary: String = reload_all(true)
		print("[ModConfigLoader] Hot-reloaded: ", summary)

func _enumerate_all_json_files() -> PackedStringArray:
	var files: PackedStringArray = []
	for root in [CORE_ROOT, USER_OVERRIDE_ROOT]:
		var mv_path: String = root + "/movement.json"
		if FileAccess.file_exists(mv_path):
			files.append(mv_path)
		for sub in ["weapons", "bots", "rigs"]:
			var dir_path: String = root + "/" + sub
			var dir := DirAccess.open(dir_path)
			if dir == null:
				continue
			dir.list_dir_begin()
			var entry: String = dir.get_next()
			while entry != "":
				if not dir.current_is_dir() and entry.ends_with(".json"):
					files.append(dir_path + "/" + entry)
				entry = dir.get_next()
			dir.list_dir_end()
		for pair in [["maps", "map.json"], ["skins", "skin.json"]]:
			var base_p: String = root + "/" + str(pair[0])
			var base_d := DirAccess.open(base_p)
			if base_d == null:
				continue
			base_d.list_dir_begin()
			var sub_dir: String = base_d.get_next()
			while sub_dir != "":
				if base_d.current_is_dir() and not sub_dir.begins_with("."):
					var cand: String = base_p + "/" + sub_dir + "/" + str(pair[1])
					if FileAccess.file_exists(cand):
						files.append(cand)
				sub_dir = base_d.get_next()
			base_d.list_dir_end()
	return files

func _load_movement_config() -> bool:
	var loaded: bool = false
	for root in [CORE_ROOT, USER_OVERRIDE_ROOT]:
		var path: String = root + "/movement.json"
		if not FileAccess.file_exists(path):
			continue
		var parsed: Variant = _read_json_file(path)
		if parsed is Dictionary:
			for k in (parsed as Dictionary).keys():
				movement[k] = parsed[k]
			loaded = true
	return loaded

func _load_directory_configs(subfolder: String, target_dict: Dictionary, id_key: String = "id") -> bool:
	target_dict.clear()
	var loaded: bool = false
	for root in [CORE_ROOT, USER_OVERRIDE_ROOT]:
		var dir_path: String = root + "/" + subfolder
		var dir := DirAccess.open(dir_path)
		if dir == null:
			continue
		dir.list_dir_begin()
		var entry: String = dir.get_next()
		while entry != "":
			if not dir.current_is_dir() and entry.ends_with(".json"):
				var full_path: String = dir_path + "/" + entry
				var parsed: Variant = _read_json_file(full_path)
				if parsed is Dictionary:
					var d: Dictionary = parsed
					var item_id: String = str(d.get(id_key, entry.get_basename()))
					d[id_key] = item_id
					target_dict[item_id] = d
					loaded = true
			entry = dir.get_next()
		dir.list_dir_end()
	return loaded

func _load_nested_configs(subfolder: String, filename: String, target_dict: Dictionary) -> bool:
	target_dict.clear()
	var loaded: bool = false
	for root in [CORE_ROOT, USER_OVERRIDE_ROOT]:
		var base_p: String = root + "/" + subfolder
		var dir := DirAccess.open(base_p)
		if dir == null:
			continue
		dir.list_dir_begin()
		var entry: String = dir.get_next()
		while entry != "":
			if dir.current_is_dir() and not entry.begins_with("."):
				var full_path: String = base_p + "/" + entry + "/" + filename
				if FileAccess.file_exists(full_path):
					var parsed: Variant = _read_json_file(full_path)
					if parsed is Dictionary:
						var d: Dictionary = parsed
						var item_id: String = str(d.get("id", entry))
						d["id"] = item_id
						d["_dir"] = base_p + "/" + entry
						if d.has("geometry") and not str(d["geometry"]).is_empty() and not str(d["geometry"]).contains("://"):
							d["geometry"] = base_p + "/" + entry + "/" + str(d["geometry"])
						target_dict[item_id] = d
						loaded = true
			entry = dir.get_next()
		dir.list_dir_end()
	return loaded

func _read_json_file(path: String) -> Variant:
	_file_mtimes[path] = FileAccess.get_modified_time(path)
	var text: String = FileAccess.get_file_as_string(path)
	if text.is_empty():
		push_warning("[ModConfigLoader] Empty JSON file: %s" % path)
		return null
	var json := JSON.new()
	var err: Error = json.parse(text)
	if err != OK:
		push_warning("[ModConfigLoader] JSON parse error in %s line %d: %s" % [
			path,
			json.get_error_line(),
			json.get_error_message(),
		])
		return null
	return json.data

func _ensure_fallback_defaults() -> void:
	if movement.is_empty():
		movement = {
			"ups_scale": 32.0,
			"gravity": 24.0,
			"jump_velocity": 8.6,
			"ground_max_speed": 10.0,
			"crouch_max_speed": 5.2,
			"ground_accel": 10.5,
			"ground_friction": 6.0,
			"stop_speed": 3.125,
			"air_accel": 1.15,
			"air_strafe_accel": 58.0,
			"air_strafe_wish_cap": 0.95,
			"air_control": 150.0,
			"ramp_slide_min_normal_y": 0.45,
			"ramp_launch_up_speed": 4.2,
			"step_height": 0.52,
			"max_slope_deg": 46.0,
			"jump_buffer_ticks": 10,
			"max_speed_cap": 42.0,
		}
	if not weapons.has(GameConstants.WEAPON_RAILGUN):
		weapons[GameConstants.WEAPON_RAILGUN] = {
			"id": GameConstants.WEAPON_RAILGUN,
			"slot": 1,
			"display_name": "RAILGUN",
			"fire_mode": "hitscan",
			"damage": 90.0,
			"fire_cooldown": 1.35,
			"range": 220.0,
			"piercing": true,
			"max_pierce_targets": 6,
			"lag_compensated": true,
			"max_rewind_ms": 250.0,
			"knockback_force": 11.5,
			"ragdoll_impulse": 28.0,
			"sever_damage_threshold": 65.0,
			"sever_on_lethal": true,
			"overkill_gib_threshold": -85.0,
		}
	if not weapons.has(GameConstants.WEAPON_ROCKET):
		weapons[GameConstants.WEAPON_ROCKET] = {
			"id": GameConstants.WEAPON_ROCKET,
			"slot": 2,
			"display_name": "ROCKET LAUNCHER",
			"fire_mode": "projectile",
			"direct_damage": 100.0,
			"splash_damage": 95.0,
			"min_splash_damage": 12.0,
			"splash_radius": 4.2,
			"projectile_speed": 31.0,
			"projectile_radius": 0.16,
			"projectile_lifetime": 6.0,
			"fire_cooldown": 0.8,
			"knockback_force": 16.5,
			"self_damage_scale": 0.45,
			"self_knockback_scale": 1.32,
			"self_vertical_boost": 2.4,
			"ragdoll_impulse": 36.0,
			"joint_break_radius": 2.6,
			"overkill_gib_threshold": -35.0,
		}
	if bots.is_empty():
		bots["visor"] = {
			"id": "visor",
			"display_name": "VISOR",
			"accent_color": [0.2, 0.85, 1.0],
			"aim_skill": 0.8,
			"reaction_ms": 170.0,
			"strafe_jump_skill": 0.7,
			"preferred_weapon": GameConstants.WEAPON_RAILGUN,
			"rail_range_min": 11.0,
			"rocket_range_max": 18.0,
			"rocket_jump_chance": 0.25,
			"aggression": 0.7,
			"fov_deg": 115.0,
			"dodge_strafe_rate": 1.4,
		}
