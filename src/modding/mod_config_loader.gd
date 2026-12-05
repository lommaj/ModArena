extends Node

# Data-driven JSON loader with mod discovery, layered overrides, and runtime hot-reloading.
# Layer order (lowest -> highest):
#   1. res://mods/core/                   (built-in base game)
#   2. res://mods/<active_mod_id>/        (built-in selectable example/total-conversion mod)
#   3. user://mods/<active_mod_id>/       (user-installed mod or local mod override)
#   4. user://mods/                       (global user overrides)

signal configs_reloaded(summary: String)
signal configs_rejected(summary: String)
signal active_mod_changed(mod_id: String)
signal weapons_reloaded()
signal bots_reloaded()
signal movement_reloaded()
signal rigs_reloaded()
signal classes_reloaded()
signal gamemodes_reloaded()

const MODS_ROOT: String = "res://mods"
const CORE_ROOT: String = "res://mods/core"
const USER_OVERRIDE_ROOT: String = "user://mods"
const WATCH_INTERVAL_SEC: float = 0.5

var available_mods: Dictionary = {}   # mod_id -> mod.json dict (plus "_root")
var active_mod_id: String = "core"
var active_gamemode_id: String = "ffa"

var weapons: Dictionary = {}
var bots: Dictionary = {}
var rigs: Dictionary = {}
var maps: Dictionary = {}
var skins: Dictionary = {}
var classes: Dictionary = {}
var gamemodes: Dictionary = {}
var grenades: Dictionary = {}
var movement: Dictionary = {}
var reload_count: int = 0
var weapon_revision: int = 0
var last_weapon_errors: Array[Dictionary] = []
var weapon_sources: Dictionary = {}

var _file_mtimes: Dictionary = {}
var _watch_accum: float = 0.0

func _ready() -> void:
	discover_mods()
	# Establish a working baseline before trying user overrides on first launch.
	reload_all(false, PackedStringArray([CORE_ROOT]))
	reload_all(false)

func _process(delta: float) -> void:
	_watch_accum += delta
	if _watch_accum >= WATCH_INTERVAL_SEC:
		_watch_accum = 0.0
		_check_for_mod_changes()

func _exit_tree() -> void:
	WeaponModel.clear_cache()

func discover_mods() -> void:
	available_mods.clear()
	for base_root in [MODS_ROOT, USER_OVERRIDE_ROOT]:
		var dir := DirAccess.open(base_root)
		if dir == null:
			continue
		dir.list_dir_begin()
		var entry: String = dir.get_next()
		while entry != "":
			if dir.current_is_dir() and not entry.begins_with("."):
				var mod_dir: String = base_root + "/" + entry
				var manifest_path: String = mod_dir + "/mod.json"
				if FileAccess.file_exists(manifest_path):
					var parsed: Variant = _read_json_file(manifest_path)
					if parsed is Dictionary:
						var d: Dictionary = (parsed as Dictionary).duplicate(true)
						var mid: String = str(d.get("id", entry))
						d["id"] = mid
						d["_root"] = mod_dir
						available_mods[mid] = d
			entry = dir.get_next()
		dir.list_dir_end()

	if not available_mods.has("core"):
		available_mods["core"] = {
			"id": "core",
			"name": "QuankFree Arena (Base)",
			"description": "Classic 128Hz Free-For-All arena.",
			"default_map": "dm_foundry",
			"default_gamemode": "ffa",
			"_root": CORE_ROOT,
		}

func get_mod_ids() -> PackedStringArray:
	var ids: PackedStringArray = ["core"]
	var extras: Array[String] = []
	for k in available_mods.keys():
		var s: String = str(k)
		if s != "core":
			extras.append(s)
	extras.sort()
	for e in extras:
		ids.append(e)
	return ids

func get_mod_manifest(mod_id: String = "") -> Dictionary:
	var id_use: String = active_mod_id if mod_id.is_empty() else mod_id
	if available_mods.has(id_use):
		return available_mods[id_use]
	return available_mods.get("core", {})

func set_active_mod(mod_id: String, emit_notice: bool = false) -> bool:
	discover_mods()
	var target_id: String = mod_id if available_mods.has(mod_id) else "core"
	var previous_mod: String = active_mod_id
	var previous_mode: String = active_gamemode_id
	var previous_mtimes: Dictionary = _file_mtimes.duplicate()
	active_mod_id = target_id
	var manifest: Dictionary = get_mod_manifest(active_mod_id)
	active_gamemode_id = str(manifest.get("default_gamemode", "ffa"))
	reload_all(emit_notice)
	if not last_weapon_errors.is_empty():
		active_mod_id = previous_mod
		active_gamemode_id = previous_mode
		_file_mtimes = previous_mtimes
		return false
	active_mod_changed.emit(active_mod_id)
	return active_mod_id == mod_id

func get_default_map_for_active_mod() -> String:
	var manifest: Dictionary = get_mod_manifest(active_mod_id)
	return str(manifest.get("default_map", "dm_foundry"))

func _get_active_roots() -> PackedStringArray:
	var roots: PackedStringArray = [CORE_ROOT]
	if active_mod_id != "core":
		var res_mod: String = MODS_ROOT + "/" + active_mod_id
		if DirAccess.dir_exists_absolute(res_mod):
			roots.append(res_mod)
		var user_mod: String = USER_OVERRIDE_ROOT + "/" + active_mod_id
		if DirAccess.dir_exists_absolute(user_mod):
			roots.append(user_mod)
		elif available_mods.has(active_mod_id):
			var custom_r: String = str((available_mods[active_mod_id] as Dictionary).get("_root", ""))
			if not custom_r.is_empty() and not roots.has(custom_r):
				roots.append(custom_r)
	roots.append(USER_OVERRIDE_ROOT)
	return roots

func reload_all(emit_notice: bool = true, roots_override: PackedStringArray = PackedStringArray()) -> String:
	var roots: PackedStringArray = _get_active_roots() if roots_override.is_empty() else roots_override
	var candidate: Dictionary = WeaponDefinitions.load_layers(roots)
	last_weapon_errors.assign(candidate["errors"])
	_file_mtimes.clear()
	# Remember rejected edits too, so the watcher retries only after another edit.
	for path in _enumerate_all_json_files(roots):
		_file_mtimes[path] = FileAccess.get_modified_time(path)
	if not last_weapon_errors.is_empty():
		var rejected: String = "Weapon reload rejected; keeping the previous configuration."
		for issue in last_weapon_errors:
			push_warning("%s: %s: %s" % [issue["file"], issue["field"], issue["message"]])
		if emit_notice:
			configs_rejected.emit(rejected)
		return rejected
	weapons = candidate["weapons"]
	weapon_sources = candidate["sources"]
	weapon_revision += 1
	WeaponModel.clear_cache()

	_load_movement_config(roots)
	# If active mod defines its own bots/, use the mod's bot roster instead of mixing FFA bots
	var mod_has_bots: bool = false
	if active_mod_id != "core":
		for r in roots:
			if r != CORE_ROOT and r != USER_OVERRIDE_ROOT and _dir_has_json(r + "/bots"):
				mod_has_bots = true
				break
	_load_directory_configs(roots, "bots", bots, "id", mod_has_bots)
	_load_directory_configs(roots, "rigs", rigs, "rig_id", false)
	_load_directory_configs(roots, "classes", classes, "id", false)
	_load_directory_configs(roots, "gamemodes", gamemodes, "id", false)
	_load_directory_configs(roots, "grenades", grenades, "id", false)
	_load_nested_configs(roots, "maps", "map.json", maps)
	_load_nested_configs(roots, "skins", "skin.json", skins)

	# Snapshot exact mtimes for all watched files in active roots so hot-reload only fires on real edits
	for watched_path in _enumerate_all_json_files(roots):
		_file_mtimes[watched_path] = FileAccess.get_modified_time(watched_path)

	_ensure_fallback_defaults()

	var manifest: Dictionary = get_mod_manifest(active_mod_id)
	var default_gm: String = str(manifest.get("default_gamemode", "ffa"))
	if not gamemodes.has(active_gamemode_id):
		active_gamemode_id = default_gm if gamemodes.has(default_gm) else "ffa"

	reload_count += 1

	movement_reloaded.emit()
	weapons_reloaded.emit()
	bots_reloaded.emit()
	rigs_reloaded.emit()
	classes_reloaded.emit()
	gamemodes_reloaded.emit()

	var summary: String = "[%s] %d weapons, %d classes, %d bots, %d maps (rev #%d)" % [
		str(manifest.get("name", active_mod_id)),
		weapons.size(),
		classes.size(),
		bots.size(),
		maps.size(),
		reload_count,
	]
	if emit_notice:
		configs_reloaded.emit(summary)
	return summary

func get_gamemode(gm_id: String = "") -> Dictionary:
	var key: String = active_gamemode_id if gm_id.is_empty() else gm_id
	if gamemodes.has(key):
		return gamemodes[key]
	if gamemodes.has("ffa"):
		return gamemodes["ffa"]
	return {}

func is_team_mode() -> bool:
	return bool(get_gamemode().get("teams", false))

func uses_classes() -> bool:
	return bool(get_gamemode().get("uses_classes", false)) and not classes.is_empty()

func is_ctf_mode() -> bool:
	return bool(get_gamemode().get("ctf_enabled", false))

func get_class_ids() -> PackedStringArray:
	var list: Array[Dictionary] = []
	for k in classes.keys():
		var d: Dictionary = classes[k]
		list.append({"id": str(k), "order": int(d.get("order", 99))})
	list.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
		if int(a["order"]) != int(b["order"]):
			return int(a["order"]) < int(b["order"])
		return str(a["id"]) < str(b["id"])
	)
	var out: PackedStringArray = []
	for row in list:
		out.append(str(row["id"]))
	return out

func get_class_def(class_id: String = "") -> Dictionary:
	if not class_id.is_empty() and classes.has(class_id):
		return classes[class_id]
	var def_id: String = str(get_gamemode().get("default_class", ""))
	if not def_id.is_empty() and classes.has(def_id):
		return classes[def_id]
	var ids: PackedStringArray = get_class_ids()
	if not ids.is_empty():
		return classes[ids[0]]
	return {}

func get_grenade(grenade_id: String) -> Dictionary:
	if grenades.has(grenade_id):
		return grenades[grenade_id]
	return {}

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

func get_map_ids() -> PackedStringArray:
	var ids: PackedStringArray = []
	var def_id: String = get_default_map_for_active_mod()
	if maps.has(def_id):
		ids.append(def_id)
	var rest: Array[String] = []
	for k in maps.keys():
		var s: String = str(k)
		if s != def_id:
			rest.append(s)
	rest.sort()
	for r in rest:
		ids.append(r)
	return ids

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
		"active_mod_id": active_mod_id,
		"active_gamemode_id": active_gamemode_id,
		"movement": movement.duplicate(true),
		"weapons": weapons.duplicate(true),
		"rigs": rigs.duplicate(true),
		"classes": classes.duplicate(true),
		"gamemodes": gamemodes.duplicate(true),
		"grenades": grenades.duplicate(true),
	}

func apply_synced_payload(payload: Dictionary) -> void:
	if payload.has("weapons"):
		last_weapon_errors = WeaponDefinitions.validate_synced(payload["weapons"])
		if not last_weapon_errors.is_empty():
			configs_rejected.emit("Server weapon configuration rejected; keeping the previous configuration.")
			return
	if payload.has("active_mod_id"):
		active_mod_id = str(payload["active_mod_id"])
	if payload.has("active_gamemode_id"):
		active_gamemode_id = str(payload["active_gamemode_id"])
	if payload.has("movement") and payload["movement"] is Dictionary:
		movement = (payload["movement"] as Dictionary).duplicate(true)
		movement_reloaded.emit()
	if payload.has("weapons") and payload["weapons"] is Dictionary:
		weapons = (payload["weapons"] as Dictionary).duplicate(true)
		weapon_revision += 1
		WeaponModel.clear_cache()
		weapons_reloaded.emit()
	if payload.has("rigs") and payload["rigs"] is Dictionary:
		rigs = (payload["rigs"] as Dictionary).duplicate(true)
		rigs_reloaded.emit()
	if payload.has("classes") and payload["classes"] is Dictionary:
		classes = (payload["classes"] as Dictionary).duplicate(true)
		classes_reloaded.emit()
	if payload.has("gamemodes") and payload["gamemodes"] is Dictionary:
		gamemodes = (payload["gamemodes"] as Dictionary).duplicate(true)
		gamemodes_reloaded.emit()
	if payload.has("grenades") and payload["grenades"] is Dictionary:
		grenades = (payload["grenades"] as Dictionary).duplicate(true)
	reload_count += 1
	configs_reloaded.emit("Synced server mod '%s' (rev #%d)" % [active_mod_id, reload_count])

func _check_for_mod_changes() -> void:
	var any_changed: bool = false
	var current_files: PackedStringArray = _enumerate_all_json_files(_get_active_roots())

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

func _dir_has_json(dir_path: String) -> bool:
	var dir := DirAccess.open(dir_path)
	if dir == null:
		return false
	dir.list_dir_begin()
	var entry: String = dir.get_next()
	while entry != "":
		if not dir.current_is_dir() and entry.ends_with(".json"):
			dir.list_dir_end()
			return true
		entry = dir.get_next()
	dir.list_dir_end()
	return false

func _enumerate_all_json_files(roots: PackedStringArray) -> PackedStringArray:
	var files: PackedStringArray = []
	for root in roots:
		var mv_path: String = root + "/movement.json"
		if FileAccess.file_exists(mv_path):
			files.append(mv_path)
		for sub in ["weapons", "bots", "rigs", "classes", "gamemodes", "grenades"]:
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

func _load_movement_config(roots: PackedStringArray) -> bool:
	var loaded: bool = false
	for root in roots:
		var path: String = root + "/movement.json"
		if not FileAccess.file_exists(path):
			continue
		var parsed: Variant = _read_json_file(path)
		if parsed is Dictionary:
			for k in (parsed as Dictionary).keys():
				movement[k] = parsed[k]
			loaded = true
	return loaded

func _load_directory_configs(
	roots: PackedStringArray,
	subfolder: String,
	target_dict: Dictionary,
	id_key: String = "id",
	skip_core_root: bool = false
) -> bool:
	target_dict.clear()
	var loaded: bool = false
	for root in roots:
		if skip_core_root and root == CORE_ROOT:
			continue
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

func _load_nested_configs(roots: PackedStringArray, subfolder: String, filename: String, target_dict: Dictionary) -> bool:
	target_dict.clear()
	var loaded: bool = false
	for root in roots:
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
	if not gamemodes.has("ffa"):
		gamemodes["ffa"] = {
			"id": "ffa",
			"display_name": "Free For All",
			"teams": false,
			"uses_classes": false,
			"ctf_enabled": false,
			"friendly_fire": true,
			"respawn_delay_sec": 2.4,
			"spawn_health": 100.0,
			"spawn_armor": 25.0,
			"spawn_weapons": [GameConstants.WEAPON_RAILGUN, GameConstants.WEAPON_ROCKET],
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
