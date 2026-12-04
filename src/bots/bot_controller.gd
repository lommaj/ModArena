class_name BotController
extends RefCounted

# Server-only AI controller that navigates the baked NavMesh + off-mesh jump links
# and emits standard PlayerInput commands into the exact same 128Hz player pipeline.

var player: PlayerCharacter
var profile_id: String = "visor"
var profile: Dictionary = {}

var _rng := RandomNumberGenerator.new()
var _path: PackedVector3Array = PackedVector3Array()
var _path_idx: int = 0
var _repath_timer: float = 0.0
var _roam_goal: Vector3 = Vector3.ZERO
var _strafe_dir: float = 1.0
var _strafe_timer: float = 0.0
var _target_id: int = -1
var _target_seen_time: float = 0.0
var _aim_yaw: float = 0.0
var _aim_pitch: float = 0.0
var _rocket_jump_phase: float = 0.0
var _stuck_timer: float = 0.0
var _last_pos: Vector3 = Vector3.ZERO

func _init(controlled_player: PlayerCharacter, bot_profile_id: String) -> void:
	player = controlled_player
	profile_id = bot_profile_id
	_rng.randomize()
	reload_profile()
	_aim_yaw = player.yaw
	_last_pos = player.global_position

func reload_profile() -> void:
	profile = ModConfigLoader.get_bot(profile_id)
	if player.team_id == GameConstants.TeamId.NONE and profile.has("accent_color") and profile["accent_color"] is Array:
		var arr: Array = profile["accent_color"]
		if arr.size() >= 3:
			player.accent_color = Color(float(arr[0]), float(arr[1]), float(arr[2]))
			if player.rig != null:
				player.rig.set_accent_color(player.accent_color)

func build_input(
	server_tick: int,
	players: Dictionary,
	arena: ArenaBuilder,
	dt: float
) -> PlayerInput:
	var cmd := PlayerInput.new()
	cmd.tick = server_tick
	cmd.interp_tick = float(server_tick)
	cmd.yaw = player.yaw
	cmd.pitch = player.pitch

	if not player.alive:
		_target_id = -1
		_path.clear()
		return cmd

	var aim_skill: float = clampf(float(profile.get("aim_skill", 0.75)), 0.2, 0.99)
	var reaction_sec: float = float(profile.get("reaction_ms", 180.0)) * 0.001
	var strafe_skill: float = clampf(float(profile.get("strafe_jump_skill", 0.7)), 0.0, 1.0)
	var rail_min: float = float(profile.get("rail_range_min", 13.0))
	var rocket_max: float = float(profile.get("rocket_range_max", 20.0))
	var rj_chance: float = clampf(float(profile.get("rocket_jump_chance", 0.25)), 0.0, 0.9)
	var fov_cos: float = cos(deg_to_rad(float(profile.get("fov_deg", 115.0)) * 0.5))
	var dodge_rate: float = float(profile.get("dodge_strafe_rate", 1.3))

	# 1. Target acquisition with FOV + world line-of-sight check
	var enemy: PlayerCharacter = _find_best_target(players, fov_cos)
	if enemy != null:
		if _target_id != enemy.player_id:
			_target_id = enemy.player_id
			_target_seen_time = 0.0
		else:
			_target_seen_time += dt
	else:
		_target_id = -1
		_target_seen_time = 0.0

	# 2. Pathfinding via NavigationServer3D (NavMesh + NavigationLink3D off-mesh jump links)
	_repath_timer -= dt
	if _repath_timer <= 0.0:
		_repath_timer = _rng.randf_range(0.35, 0.65)
		var goal: Vector3 = _choose_navigation_goal(enemy, arena)
		_compute_nav_path(goal, arena)

	# Stuck recovery
	if player.global_position.distance_to(_last_pos) < 0.015 and player.was_on_floor:
		_stuck_timer += dt
		if _stuck_timer > 0.65:
			_stuck_timer = 0.0
			_repath_timer = 0.0
			_strafe_dir = -_strafe_dir
			cmd.set_button(GameConstants.BTN_JUMP, true)
	else:
		_stuck_timer = 0.0
	_last_pos = player.global_position

	# 3. Movement direction along path
	var move_world_dir: Vector3 = _sample_path_direction(arena)

	# Detect if next path segment goes up a ledge (trigger jump or occasional rocket-jump)
	var next_waypoint_higher: bool = false
	if _path_idx < _path.size():
		if (_path[_path_idx].y - player.global_position.y) > 1.35:
			next_waypoint_higher = true

	# Strafe toggle timer
	_strafe_timer -= dt
	if _strafe_timer <= 0.0:
		_strafe_timer = _rng.randf_range(0.45, 1.25) / maxf(dodge_rate, 0.5)
		_strafe_dir = -_strafe_dir

	# 4. Weapon selection & aiming (data-driven across class/gamemode loadout)
	var loadout: PackedStringArray = player.loadout_weapons
	var has_rocket: bool = loadout.has(GameConstants.WEAPON_ROCKET)
	var desired_weapon: String = loadout[0] if not loadout.is_empty() else GameConstants.WEAPON_RAILGUN
	var pref_w: String = str(profile.get("preferred_weapon", desired_weapon))
	if loadout.has(pref_w):
		desired_weapon = pref_w
	var wants_fire: bool = false
	var target_yaw: float = _aim_yaw
	var target_pitch: float = 0.0

	# Active rocket-jump sequence (only if bot actually carries a Rocket Launcher)
	if _rocket_jump_phase > 0.0 and has_rocket:
		_rocket_jump_phase -= dt
		desired_weapon = GameConstants.WEAPON_ROCKET
		target_pitch = -1.42
		cmd.set_button(GameConstants.BTN_JUMP, true)
		if _rocket_jump_phase <= 0.08 and player.active_weapon == GameConstants.WEAPON_ROCKET and player.weapon_cooldown <= 0.0:
			wants_fire = true
	elif enemy != null:
		var dist: float = player.global_position.distance_to(enemy.global_position)
		if loadout.size() >= 2:
			if loadout.has(GameConstants.WEAPON_RAILGUN) and loadout.has(GameConstants.WEAPON_ROCKET):
				if dist >= rail_min and (dist > rocket_max or pref_w == GameConstants.WEAPON_RAILGUN):
					desired_weapon = GameConstants.WEAPON_RAILGUN
				else:
					desired_weapon = GameConstants.WEAPON_ROCKET
			else:
				# Class-based loadout: use slot 0 at medium/long range, slot 1 up close or rapid-fire
				desired_weapon = loadout[1] if (dist < 9.5 and loadout[0] == "sniper_rifle") else (
					loadout[1] if (dist < 7.0 and loadout[0] == GameConstants.WEAPON_ROCKET) else (
						loadout[1] if (dist > 14.0 and loadout[0] == "single_shotgun") else loadout[0]
					)
				)

		var aim_point: Vector3 = _compute_aim_point(enemy, desired_weapon, aim_skill)
		var to_aim: Vector3 = aim_point - player.get_eye_position()
		var horiz_len: float = maxf(Vector2(to_aim.x, to_aim.z).length(), 0.001)
		target_yaw = atan2(-to_aim.x, -to_aim.z)
		target_pitch = clampf(atan2(to_aim.y, horiz_len), -1.45, 1.45)

		if _target_seen_time >= reaction_sec:
			var yaw_err: float = absf(angle_difference(_aim_yaw, target_yaw))
			var pitch_err: float = absf(_aim_pitch - target_pitch)
			var fire_cone: float = lerpf(0.26, 0.08, aim_skill)
			if yaw_err < fire_cone and pitch_err < fire_cone:
				wants_fire = true
	else:
		# Look smoothly along travel direction while roaming & strafe-jumping
		if move_world_dir.length_squared() > 0.01:
			target_yaw = atan2(-move_world_dir.x, -move_world_dir.z)
			if not player.was_on_floor and strafe_skill > 0.35:
				target_yaw += _strafe_dir * 0.24 * strafe_skill
		target_pitch = 0.0

		if has_rocket and next_waypoint_higher and player.was_on_floor and player.health > 65.0 and player.weapon_cooldown <= 0.0:
			if _rng.randf() < rj_chance * dt * 2.0:
				_rocket_jump_phase = 0.16

	# Smooth angular aim turn rate scaled by aim_skill
	var turn_speed: float = lerpf(6.0, 15.0, aim_skill)
	_aim_yaw = lerp_angle(_aim_yaw, target_yaw, minf(dt * turn_speed, 1.0))
	_aim_pitch = lerpf(_aim_pitch, target_pitch, minf(dt * turn_speed, 1.0))

	cmd.yaw = _aim_yaw
	cmd.pitch = _aim_pitch

	# Convert world travel vector into local forward/right inputs relative to _aim_yaw
	var forward_v := Vector3(-sin(_aim_yaw), 0.0, -cos(_aim_yaw))
	var right_v := Vector3(cos(_aim_yaw), 0.0, -sin(_aim_yaw))

	if move_world_dir.length_squared() > 0.01:
		var fwd_dot: float = clampf(move_world_dir.dot(forward_v), -1.0, 1.0)
		var right_dot: float = clampf(move_world_dir.dot(right_v), -1.0, 1.0)
		cmd.move_forward = fwd_dot
		cmd.move_right = right_dot
	else:
		cmd.move_forward = 0.0
		cmd.move_right = 0.0

	# Combat strafe-dodging
	if enemy != null:
		var dist_e: float = player.global_position.distance_to(enemy.global_position)
		cmd.move_right = clampf(cmd.move_right * 0.4 + _strafe_dir * 0.85, -1.0, 1.0)
		if dist_e < 6.5:
			cmd.move_forward = -0.65
		elif dist_e > 16.0:
			cmd.move_forward = 1.0
	else:
		# Strafe-jumping while traversing open arena lanes
		if strafe_skill > 0.3 and cmd.move_forward > 0.5:
			cmd.move_right = clampf(_strafe_dir * 0.85, -1.0, 1.0)
			if player.horizontal_speed > 5.0 and _rng.randf() < strafe_skill:
				cmd.set_button(GameConstants.BTN_JUMP, true)

	if next_waypoint_higher and player.was_on_floor:
		cmd.set_button(GameConstants.BTN_JUMP, true)

	# Weapon switch & fire flags (map desired_weapon to its loadout slot index)
	var slot_idx: int = loadout.find(desired_weapon)
	if slot_idx == 1:
		cmd.set_button(GameConstants.BTN_WEAPON_2, true)
	elif slot_idx == 2:
		cmd.set_button(GameConstants.BTN_WEAPON_3, true)
	else:
		cmd.set_button(GameConstants.BTN_WEAPON_1, true)

	if wants_fire:
		cmd.set_button(GameConstants.BTN_FIRE, true)

	return cmd

func _find_best_target(players: Dictionary, fov_cos: float) -> PlayerCharacter:
	var best: PlayerCharacter = null
	var best_score: float = 1e9
	var eye: Vector3 = player.get_eye_position()
	var look_dir: Vector3 = player.get_aim_direction()
	var space: PhysicsDirectSpaceState3D = player.get_world_3d().direct_space_state

	for pid in players.keys():
		var other: PlayerCharacter = players[pid]
		if not is_instance_valid(other) or other.player_id == player.player_id or not other.alive:
			continue
		if player.team_id != GameConstants.TeamId.NONE and other.team_id == player.team_id:
			continue
		var target_pos: Vector3 = other.global_position + Vector3(0.0, 1.15, 0.0)
		var delta: Vector3 = target_pos - eye
		var dist: float = delta.length()
		if dist > 68.0 or dist < 0.2:
			continue
		var dir: Vector3 = delta / dist
		if dist > 7.5 and look_dir.dot(dir) < fov_cos:
			continue

		var q := PhysicsRayQueryParameters3D.create(eye, target_pos, GameConstants.LAYER_WORLD)
		if not space.intersect_ray(q).is_empty():
			continue

		if dist < best_score:
			best_score = dist
			best = other
	return best

func _compute_aim_point(enemy: PlayerCharacter, weapon_id: String, aim_skill: float) -> Vector3:
	var jitter: float = (1.0 - aim_skill) * 0.42
	var offset := Vector3(
		_rng.randf_range(-jitter, jitter),
		_rng.randf_range(-jitter * 0.5, jitter * 0.5),
		_rng.randf_range(-jitter, jitter)
	)
	var wcfg: Dictionary = ModConfigLoader.get_weapon(weapon_id)
	var fmode: String = str(wcfg.get("fire_mode", "hitscan"))
	if fmode == "projectile" or fmode == "grenade_bounce":
		var proj_speed: float = maxf(float(wcfg.get("projectile_speed", 31.0)), 10.0)
		var dist: float = player.get_eye_position().distance_to(enemy.global_position)
		var travel_t: float = clampf(dist / proj_speed, 0.0, 0.9)
		var predicted_pos: Vector3 = enemy.global_position + enemy.velocity * travel_t
		if fmode == "grenade_bounce":
			# Arc grenades slightly upward so they drop on target
			predicted_pos.y += 1.0 + dist * 0.14
		elif str(wcfg.get("projectile_kind", "rocket")) == "nail":
			predicted_pos.y += 1.15
		elif enemy.was_on_floor:
			predicted_pos.y = enemy.global_position.y + 0.35
		else:
			predicted_pos.y += 0.95
		return predicted_pos + offset

	# Hitscan / Shotgun: aim for chest or head on higher skill bots
	var aim_h: float = 1.56 if (_rng.randf() < aim_skill * 0.45) else 1.24
	return enemy.global_position + Vector3(0.0, aim_h, 0.0) + offset * 0.65

func _choose_navigation_goal(enemy: PlayerCharacter, arena: ArenaBuilder) -> Vector3:
	# CTF Objective AI (highest priority when playing Fortress CTF!)
	if ModConfigLoader.is_ctf_mode() and player.team_id != GameConstants.TeamId.NONE and not arena.flags.is_empty():
		var enemy_team: int = GameConstants.TeamId.BLUE if player.team_id == GameConstants.TeamId.RED else GameConstants.TeamId.RED
		# 1. If carrying enemy flag, sprint straight back to our team's capture pad!
		if player.carrying_flag_team != 0 and arena.capture_zones.has(player.team_id):
			return arena.capture_zones[player.team_id] as Vector3

		# 2. If our own flag is dropped, go recover it immediately
		var our_flag: CtfFlag = arena.get_flag(player.team_id)
		if our_flag != null and our_flag.state == CtfFlag.FlagState.DROPPED:
			return our_flag.global_position

		# 3. Otherwise attack the enemy flag (or guard home if low aggression sniper)
		var enemy_flag: CtfFlag = arena.get_flag(enemy_team)
		if enemy_flag != null and enemy_flag.state != CtfFlag.FlagState.CARRIED:
			if player.class_id == "sniper" and arena.capture_zones.has(player.team_id) and _rng.randf() < 0.55:
				return (arena.capture_zones[player.team_id] as Vector3) + Vector3(0.0, 0.0, _rng.randf_range(-6.0, 6.0))
			return enemy_flag.global_position

	# Prioritize available health/armor pickups if injured
	if player.health < 55.0 or player.armor < 15.0:
		var best_pickup: PickupItem = null
		var best_d: float = 1e9
		for item in arena.pickups:
			if not item.is_available:
				continue
			if player.health < 65.0 and item.kind != PickupItem.PickupKind.MEGA_HEALTH:
				continue
			var d: float = player.global_position.distance_to(item.global_position)
			if d < best_d:
				best_d = d
				best_pickup = item
		if best_pickup != null:
			return best_pickup.global_position

	var aggression: float = float(profile.get("aggression", 0.75))
	if enemy != null and _rng.randf() < aggression:
		return enemy.global_position

	# Roam between pickups, jump pads, and upper overlooks
	if _roam_goal == Vector3.ZERO or player.global_position.distance_to(_roam_goal) < 3.2:
		var candidates: Array[Vector3] = []
		for p in arena.pickups:
			candidates.append(p.global_position)
		for jp in arena.jump_pads:
			candidates.append(jp.global_position)
		for sp in arena.spawn_points:
			candidates.append(sp.origin)
		if not candidates.is_empty():
			_roam_goal = candidates[_rng.randi() % candidates.size()]
	return _roam_goal

func _compute_nav_path(goal: Vector3, arena: ArenaBuilder) -> void:
	if arena == null or arena.nav_region == null:
		return
	var map_rid: RID = arena.get_world_3d().navigation_map
	if not map_rid.is_valid():
		return
	var p: PackedVector3Array = NavigationServer3D.map_get_path(
		map_rid,
		player.global_position,
		goal,
		true
	)
	if not p.is_empty():
		_path = p
		_path_idx = 1 if p.size() > 1 else 0

func _sample_path_direction(arena: ArenaBuilder) -> Vector3:
	if _path.is_empty() or _path_idx >= _path.size():
		return Vector3.ZERO

	# Advance past waypoints within horizontal reach
	while _path_idx < _path.size():
		var wp: Vector3 = _path[_path_idx]
		var flat_d: float = Vector2(wp.x - player.global_position.x, wp.z - player.global_position.z).length()
		var vert_d: float = absf(wp.y - player.global_position.y)
		if flat_d < 1.15 and vert_d < 1.8:
			_path_idx += 1
		else:
			break

	if _path_idx >= _path.size():
		return Vector3.ZERO

	var target_wp: Vector3 = _path[_path_idx]
	# If near a jump pad whose launch gets us closer to target_wp, steer onto pad center
	for pad in arena.jump_pads:
		if pad.global_position.distance_to(player.global_position) < 3.2 and target_wp.y > player.global_position.y + 2.0:
			if pad.target_point.distance_to(target_wp) < player.global_position.distance_to(target_wp):
				target_wp = pad.global_position
				break

	var d := Vector3(target_wp.x - player.global_position.x, 0.0, target_wp.z - player.global_position.z)
	if d.length_squared() < 1e-4:
		return Vector3.ZERO
	return d.normalized()
