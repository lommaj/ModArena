class_name MatchManager
extends Node3D

# Authoritative server + client prediction/reconciliation + remote interpolation + minimal gore event protocol.
# Supports Dedicated Headless Server, Listen Server (Host+Play), and Remote Clients.

signal connection_state_changed(connected: bool, status_text: String)
signal loading_progress(progress_01: float, stage_text: String)
signal killfeed_event(text: String, color: Color)
signal hit_confirmed(is_crit: bool, is_kill: bool, bone_name: String)
signal mod_toast(message: String)
signal match_ended()

var is_server: bool = false
var is_dedicated_server: bool = false
var local_player_id: int = 0
var local_player_name: String = "Ranger"
var local_player_variant: String = "armored"
var active_map_id: String = "dm_foundry"
var ultra_graphics: bool = true
var server_tick: int = 0
var client_tick: int = 0

# Estimated server tick on clients for smooth remote interpolation & lag-comp reporting
var _estimated_server_tick: float = 0.0
var _server_tick_synced: bool = false
var client_rtt_ms: int = 0
var last_rewind_ms: float = 0.0

var arena: ArenaBuilder
var ragdoll_system: RagdollSystem
var weapon_effects: WeaponEffects
var lag_comp: LagCompensation
var move_params: Q3Movement.MoveParams

var players: Dictionary = {}          # player_id: int -> PlayerCharacter
var bots: Dictionary = {}             # bot_id: int -> BotController
var _client_input_queues: Dictionary = {} # peer_id: int -> Array[PlayerInput]
var _last_client_input: Dictionary = {}   # peer_id: int -> PlayerInput
var _active_rockets: Dictionary = {}      # rocket_id: int -> ProjectileRocket

var _next_bot_id: int = -1
var _next_rocket_id: int = 1
var _ping_accum: float = 0.0
var _mouse_sensitivity: float = 0.0022
var _local_yaw: float = 0.0
var _local_pitch: float = 0.0
var _local_weapon_request: int = 0 # 0=none, 1=rail, 2=rocket
var _debug_hitboxes: bool = false
var _match_active: bool = false
var _is_loading: bool = false
var _rng := RandomNumberGenerator.new()

const PLAYER_PALETTE: Array[Color] = [
	Color(0.22, 0.88, 1.0),
	Color(1.0, 0.45, 0.16),
	Color(0.42, 0.98, 0.38),
	Color(1.0, 0.82, 0.22),
	Color(0.95, 0.32, 0.56),
	Color(0.62, 0.56, 1.0),
]

func _ready() -> void:
	_rng.randomize()
	lag_comp = LagCompensation.new()
	move_params = Q3Movement.MoveParams.from_dict(ModConfigLoader.movement)

	ModConfigLoader.movement_reloaded.connect(_on_movement_reloaded)
	ModConfigLoader.bots_reloaded.connect(_on_bots_reloaded)
	ModConfigLoader.configs_reloaded.connect(_on_configs_reloaded)

	multiplayer.peer_connected.connect(_on_peer_connected)
	multiplayer.peer_disconnected.connect(_on_peer_disconnected)
	multiplayer.connected_to_server.connect(_on_connected_to_server)
	multiplayer.connection_failed.connect(_on_connection_failed)
	multiplayer.server_disconnected.connect(_on_server_disconnected)

func _exit_tree() -> void:
	shutdown_match()

func set_mouse_sensitivity(sens: float) -> void:
	_mouse_sensitivity = clampf(sens, 0.0004, 0.01)

func set_local_fov(fov_deg: float) -> void:
	var lp: PlayerCharacter = get_local_player()
	if lp != null:
		lp.base_fov = clampf(fov_deg, 75.0, 125.0)
		if lp.camera != null and lp.zoom_alpha < 0.01:
			lp.camera.fov = lp.base_fov

func toggle_debug_hitboxes() -> bool:
	_debug_hitboxes = not _debug_hitboxes
	for pid in players.keys():
		var p: PlayerCharacter = players[pid]
		if is_instance_valid(p) and p.rig != null:
			p.rig.set_debug_hitboxes_visible(_debug_hitboxes)
	return _debug_hitboxes

func get_local_player() -> PlayerCharacter:
	if local_player_id != 0 and players.has(local_player_id):
		return players[local_player_id]
	return null

func start_dedicated_server(port: int, bot_count: int) -> Error:
	shutdown_match()
	var peer := ENetMultiplayerPeer.new()
	var err: Error = peer.create_server(port, GameConstants.MAX_PLAYERS)
	if err != OK:
		connection_state_changed.emit(false, "Failed to bind server port %d (err %d)" % [port, err])
		return err

	multiplayer.multiplayer_peer = peer
	is_server = true
	is_dedicated_server = true
	local_player_id = 0
	_init_world()
	_match_active = true

	for i in range(clampi(bot_count, 0, 8)):
		spawn_bot()

	var msg: String = "Dedicated headless server listening on UDP :%d with %d bots (128Hz)" % [port, bots.size()]
	print("[QuankFree] ", msg)
	connection_state_changed.emit(true, msg)
	return OK

func get_active_map_display_name() -> String:
	var cfg: Dictionary = ModConfigLoader.get_map(active_map_id)
	if not cfg.is_empty():
		return str(cfg.get("display_name", active_map_id.to_upper()))
	return active_map_id.to_upper()

func is_loading() -> bool:
	return _is_loading

func start_listen_server_async(port: int, host_name: String, bot_count: int, host_variant: String = "armored") -> Error:
	if _is_loading:
		return ERR_BUSY
	_is_loading = true
	shutdown_match()

	loading_progress.emit(0.05, "Opening UDP server socket on :%d..." % port)
	await get_tree().process_frame

	var peer := ENetMultiplayerPeer.new()
	var err: Error = peer.create_server(port, GameConstants.MAX_PLAYERS)
	if err != OK:
		_is_loading = false
		connection_state_changed.emit(false, "Failed to host on port %d (err %d)" % [port, err])
		return err

	multiplayer.multiplayer_peer = peer
	is_server = true
	is_dedicated_server = false
	local_player_id = 1
	local_player_name = host_name if not host_name.strip_edges().is_empty() else "Ranger"
	local_player_variant = host_variant if not host_variant.is_empty() else "armored"

	await _init_world_async(0.10, 0.72)

	loading_progress.emit(0.76, "Spawning player & weapon viewmodel...")
	await get_tree().process_frame
	_server_add_player(1, local_player_name, false, "", local_player_variant)

	var clamped_bots: int = clampi(bot_count, 0, 8)
	for i in range(clamped_bots):
		var bp: float = lerpf(0.80, 0.90, float(i + 1) / float(maxi(clamped_bots, 1)))
		loading_progress.emit(bp, "Spawning arena bot %d/%d..." % [i + 1, clamped_bots])
		await get_tree().process_frame
		spawn_bot("", true)

	loading_progress.emit(0.94, "Compiling shaders & global illumination...")
	# Allow 2 rendered frames behind the loading overlay so Forward+ Metal/Vulkan
	# shaders, SDFGI cascades, and ReflectionProbes initialize smoothly.
	await get_tree().process_frame
	await get_tree().process_frame

	_match_active = true
	_is_loading = false
	loading_progress.emit(1.0, "Entering Arena...")
	await get_tree().process_frame

	connection_state_changed.emit(true, "Hosting arena on UDP :%d" % port)
	return OK

func start_client_async(host_ip: String, port: int, player_name: String, player_variant: String = "armored") -> Error:
	if _is_loading:
		return ERR_BUSY
	_is_loading = true
	shutdown_match()

	loading_progress.emit(0.06, "Initializing client...")
	await get_tree().process_frame

	local_player_name = player_name if not player_name.strip_edges().is_empty() else "Ranger"
	local_player_variant = player_variant if not player_variant.is_empty() else "armored"

	await _init_world_async(0.10, 0.80)

	loading_progress.emit(0.86, "Compiling shaders & global illumination...")
	await get_tree().process_frame
	await get_tree().process_frame

	loading_progress.emit(0.92, "Connecting to %s:%d..." % [host_ip, port])
	await get_tree().process_frame

	var peer := ENetMultiplayerPeer.new()
	var err: Error = peer.create_client(host_ip, port)
	if err != OK:
		_is_loading = false
		shutdown_match()
		connection_state_changed.emit(false, "Failed to initiate connection to %s:%d" % [host_ip, port])
		return err

	multiplayer.multiplayer_peer = peer
	is_server = false
	is_dedicated_server = false
	_match_active = true
	_is_loading = false
	loading_progress.emit(0.96, "Waiting for server handshake (%s:%d)..." % [host_ip, port])
	return OK

func start_listen_server(port: int, host_name: String, bot_count: int, host_variant: String = "armored") -> Error:
	shutdown_match()
	var peer := ENetMultiplayerPeer.new()
	var err: Error = peer.create_server(port, GameConstants.MAX_PLAYERS)
	if err != OK:
		connection_state_changed.emit(false, "Failed to host on port %d (err %d)" % [port, err])
		return err

	multiplayer.multiplayer_peer = peer
	is_server = true
	is_dedicated_server = false
	local_player_id = 1
	local_player_name = host_name if not host_name.strip_edges().is_empty() else "Ranger"
	local_player_variant = host_variant if not host_variant.is_empty() else "armored"
	_init_world()
	_match_active = true

	_server_add_player(1, local_player_name, false, "", local_player_variant)
	for i in range(clampi(bot_count, 0, 8)):
		spawn_bot()

	connection_state_changed.emit(true, "Hosting arena on UDP :%d" % port)
	return OK

func start_client(host_ip: String, port: int, player_name: String, player_variant: String = "armored") -> Error:
	shutdown_match()
	var peer := ENetMultiplayerPeer.new()
	var err: Error = peer.create_client(host_ip, port)
	if err != OK:
		connection_state_changed.emit(false, "Failed to initiate connection to %s:%d" % [host_ip, port])
		return err

	multiplayer.multiplayer_peer = peer
	is_server = false
	is_dedicated_server = false
	local_player_name = player_name if not player_name.strip_edges().is_empty() else "Ranger"
	local_player_variant = player_variant if not player_variant.is_empty() else "armored"
	_init_world()
	_match_active = true
	connection_state_changed.emit(false, "Connecting to %s:%d..." % [host_ip, port])
	return OK

func shutdown_match() -> void:
	_match_active = false
	if multiplayer.multiplayer_peer != null:
		multiplayer.multiplayer_peer.close()
		multiplayer.multiplayer_peer = null

	for pid in players.keys():
		if is_instance_valid(players[pid]):
			players[pid].queue_free()
	players.clear()
	bots.clear()
	_client_input_queues.clear()
	_last_client_input.clear()

	for rid in _active_rockets.keys():
		if is_instance_valid(_active_rockets[rid]):
			_active_rockets[rid].queue_free()
	_active_rockets.clear()

	if is_instance_valid(arena):
		arena.queue_free()
		arena = null
	if is_instance_valid(ragdoll_system):
		ragdoll_system.queue_free()
		ragdoll_system = null
	if is_instance_valid(weapon_effects):
		weapon_effects.queue_free()
		weapon_effects = null

	lag_comp.clear()
	server_tick = 0
	client_tick = 0
	_estimated_server_tick = 0.0
	_server_tick_synced = false
	local_player_id = 0
	is_server = false
	is_dedicated_server = false

func spawn_bot(requested_profile: String = "", allow_during_load: bool = false) -> void:
	if not is_server or (not _match_active and not allow_during_load):
		return
	var bot_ids: PackedStringArray = ModConfigLoader.get_bot_ids()
	var profile_id: String = requested_profile
	if profile_id.is_empty() or not ModConfigLoader.bots.has(profile_id):
		if not bot_ids.is_empty():
			var idx: int = absi(_next_bot_id + 1) % bot_ids.size()
			profile_id = bot_ids[idx]
		else:
			profile_id = "visor"

	var cfg: Dictionary = ModConfigLoader.get_bot(profile_id)
	var bname: String = str(cfg.get("display_name", profile_id.to_upper()))
	var bvariant: String = str(cfg.get("variant", "armored"))
	var bot_id: int = _next_bot_id
	_next_bot_id -= 1
	_server_add_player(bot_id, bname, true, profile_id, bvariant)

func remove_one_bot() -> void:
	if not is_server or bots.is_empty():
		return
	var bot_keys: Array = bots.keys()
	var bid: int = int(bot_keys[bot_keys.size() - 1])
	_server_remove_player(bid)

func set_graphics_preset(ultra_2026: bool) -> void:
	ultra_graphics = ultra_2026
	if arena != null:
		arena.set_graphics_preset(ultra_2026)

func _init_world() -> void:
	arena = MapLoader.load_map(self, active_map_id)
	arena.set_graphics_preset(ultra_graphics)

	weapon_effects = WeaponEffects.new()
	weapon_effects.name = "WeaponEffects"
	add_child(weapon_effects)

	ragdoll_system = RagdollSystem.new()
	ragdoll_system.name = "RagdollSystem"
	ragdoll_system.weapon_effects = weapon_effects
	add_child(ragdoll_system)

func _init_world_async(progress_start: float, progress_end: float) -> void:
	var is_headless: bool = (DisplayServer.get_name() == "headless")
	var pbr_end: float = lerpf(progress_start, progress_end, 0.56)

	if not is_headless:
		var mat_ids: PackedStringArray = PbrTextureFactory.get_all_core_material_ids()
		var total_mats: int = maxi(mat_ids.size(), 1)
		for i in range(mat_ids.size()):
			var mid: String = mat_ids[i]
			var frac: float = float(i) / float(total_mats)
			loading_progress.emit(
				lerpf(progress_start, pbr_end, frac),
				"Baking PBR surface: %s (%d/%d)..." % [mid, i + 1, mat_ids.size()]
			)
			await get_tree().process_frame
			PbrTextureFactory.get_material(mid)

	var vfx_p: float = lerpf(progress_start, progress_end, 0.70)
	loading_progress.emit(vfx_p, "Preparing weapon VFX & gore systems...")
	await get_tree().process_frame

	weapon_effects = WeaponEffects.new()
	weapon_effects.name = "WeaponEffects"
	add_child(weapon_effects)

	ragdoll_system = RagdollSystem.new()
	ragdoll_system.name = "RagdollSystem"
	ragdoll_system.weapon_effects = weapon_effects
	add_child(ragdoll_system)

	var arena_p: float = lerpf(progress_start, progress_end, 0.84)
	loading_progress.emit(arena_p, "Building arena geometry, lighting & NavMesh...")
	await get_tree().process_frame

	arena = MapLoader.load_map(self, active_map_id)
	arena.set_graphics_preset(ultra_graphics)

	loading_progress.emit(progress_end, "Arena ready.")
	await get_tree().process_frame

func _unhandled_input(event: InputEvent) -> void:
	if not _match_active or is_dedicated_server:
		return
	if Input.mouse_mode != Input.MOUSE_MODE_CAPTURED:
		return

	if event is InputEventMouseMotion:
		var mm := event as InputEventMouseMotion
		var lp_m: PlayerCharacter = get_local_player()
		var zoom_scale: float = lp_m.get_zoom_sensitivity_scale() if lp_m != null else 1.0
		_local_yaw -= mm.relative.x * _mouse_sensitivity * zoom_scale
		_local_pitch = clampf(_local_pitch - mm.relative.y * _mouse_sensitivity * zoom_scale, -1.52, 1.52)
	elif event.is_action_pressed("weapon_1"):
		_local_weapon_request = 1
	elif event.is_action_pressed("weapon_2"):
		_local_weapon_request = 2
	elif event.is_action_pressed("weapon_next") or event.is_action_pressed("weapon_prev"):
		var lp: PlayerCharacter = get_local_player()
		if lp != null:
			_local_weapon_request = 2 if lp.active_weapon == GameConstants.WEAPON_RAILGUN else 1

func _process(delta: float) -> void:
	if not _match_active or is_dedicated_server:
		return
	var lp: PlayerCharacter = get_local_player()
	if lp != null and lp.alive:
		lp.yaw = _local_yaw
		lp.pitch = _local_pitch
		var zooming: bool = Input.is_action_pressed("zoom") and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED
		lp.update_local_camera(delta, ModConfigLoader.get_weapon(lp.active_weapon), zooming)

	# Smoothly interpolate remote players & bots on pure clients
	if not is_server and _server_tick_synced:
		_estimated_server_tick += delta * float(GameConstants.TICK_RATE)
		var render_tick: float = _estimated_server_tick - float(GameConstants.INTERP_DELAY_TICKS)
		for pid in players.keys():
			if int(pid) == local_player_id:
				continue
			var p: PlayerCharacter = players[pid]
			if is_instance_valid(p) and p.alive:
				p.interpolate_remote(render_tick, delta)

func _physics_process(delta: float) -> void:
	if not _match_active:
		return

	if is_server:
		_server_physics_tick(delta)
	else:
		_client_physics_tick(delta)

# ==============================================================================
# AUTHORITATIVE 128Hz SERVER TICK
# ==============================================================================
func _server_physics_tick(dt: float) -> void:
	server_tick += 1

	# 1. Tick pickups & respawns
	for item in arena.pickups:
		if item.server_tick(dt):
			rpc("rpc_pickup_state", item.pickup_id, true)

	for pid in players.keys():
		var p: PlayerCharacter = players[pid]
		if not is_instance_valid(p):
			continue
		if not p.alive:
			p.respawn_timer -= dt
			if p.respawn_timer <= 0.0:
				_server_respawn_player(p)

	# 2. Gather & apply inputs for every player (host human, remote human, and bots via same pipeline)
	for pid in players.keys():
		var p: PlayerCharacter = players[pid]
		if not is_instance_valid(p) or not p.alive:
			continue

		var cmd: PlayerInput = null
		if p.is_bot:
			var bot_ctrl: BotController = bots.get(pid, null)
			if bot_ctrl != null:
				cmd = bot_ctrl.build_input(server_tick, players, arena, dt)
		elif int(pid) == local_player_id and not is_dedicated_server:
			cmd = _sample_local_input(server_tick, float(server_tick))
		else:
			var queue: Array = _client_input_queues.get(pid, [])
			if not queue.is_empty():
				cmd = queue.pop_front()
				_last_client_input[pid] = cmd
			elif _last_client_input.has(pid):
				# Repeat directional movement on dropped packet (never repeat fire button)
				cmd = (_last_client_input[pid] as PlayerInput).duplicate_input()
				cmd.set_button(GameConstants.BTN_FIRE, false)
			else:
				cmd = PlayerInput.new()
				cmd.tick = server_tick
				cmd.yaw = p.yaw
				cmd.pitch = p.pitch

		if cmd == null:
			continue

		p.step_simulation(cmd, move_params, arena.jump_pads, dt, false)

		# Authoritative pickup collection
		for item in arena.pickups:
			if item.is_point_inside(p.global_position):
				var picked: bool = false
				if item.kind == PickupItem.PickupKind.MEGA_HEALTH and p.health < GameConstants.OVERSTACK_HEALTH:
					p.health = minf(p.health + item.amount, GameConstants.OVERSTACK_HEALTH)
					picked = true
				elif item.kind == PickupItem.PickupKind.ARMOR and p.armor < GameConstants.MAX_ARMOR:
					p.armor = minf(p.armor + item.amount, GameConstants.MAX_ARMOR)
					picked = true
				if picked:
					item.set_available(false)
					rpc("rpc_pickup_state", item.pickup_id, false)
					if int(pid) == local_player_id:
						AudioSynth.play_2d("pickup", -5.0)
					elif not p.is_bot:
						rpc_id(int(pid), "rpc_play_local_sound", "pickup")

		# Authoritative weapon firing
		if cmd.is_button_pressed(GameConstants.BTN_FIRE) and p.weapon_cooldown <= 0.0:
			if p.active_weapon == GameConstants.WEAPON_RAILGUN:
				_server_fire_railgun(p, cmd)
			else:
				_server_fire_rocket(p, cmd)

	# 3. Record per-bone world hitboxes for server-side lag compensation
	lag_comp.record_tick(server_tick, players)

	# 4. Broadcast compact authoritative state snapshots at 64Hz
	if (server_tick % GameConstants.SNAPSHOT_SEND_INTERVAL_TICKS) == 0:
		var packed_players: Array = []
		for pid in players.keys():
			var p: PlayerCharacter = players[pid]
			if is_instance_valid(p):
				packed_players.append(p.pack_authoritative_state())
		if multiplayer.get_peers().size() > 0:
			rpc("rpc_world_snapshot", server_tick, packed_players)

# ==============================================================================
# CLIENT 128Hz PREDICTION TICK
# ==============================================================================
func _client_physics_tick(dt: float) -> void:
	client_tick += 1

	_ping_accum += dt
	if _ping_accum >= 1.0 and multiplayer.multiplayer_peer != null and multiplayer.multiplayer_peer.get_connection_status() == MultiplayerPeer.CONNECTION_CONNECTED:
		_ping_accum = 0.0
		rpc_id(1, "rpc_ping", Time.get_ticks_msec())

	var lp: PlayerCharacter = get_local_player()
	if lp == null or not lp.alive:
		return

	var render_tick: float = _estimated_server_tick - float(GameConstants.INTERP_DELAY_TICKS)
	var cmd: PlayerInput = _sample_local_input(client_tick, render_tick)

	# Immediate client-side prediction at 128Hz
	lp.step_simulation(cmd, move_params, arena.jump_pads, dt, false)
	lp.record_predicted_input(cmd)

	# Predict local recoil feedback immediately when pressing fire off cooldown
	if cmd.is_button_pressed(GameConstants.BTN_FIRE) and lp.weapon_cooldown <= 0.0:
		var wcfg: Dictionary = ModConfigLoader.get_weapon(lp.active_weapon)
		lp.weapon_cooldown = float(wcfg.get("fire_cooldown", 1.0))
		if lp.viewmodel != null:
			lp.viewmodel.trigger_recoil(float(wcfg.get("recoil_kick", 0.2)))
		AudioSynth.play_2d("rail_fire" if lp.active_weapon == GameConstants.WEAPON_RAILGUN else "rocket_fire", -4.0)

	# Send input frame to server
	if multiplayer.multiplayer_peer != null and multiplayer.multiplayer_peer.get_connection_status() == MultiplayerPeer.CONNECTION_CONNECTED:
		rpc_id(1, "rpc_submit_input", cmd.to_packed_array())

func _sample_local_input(tick_num: int, interp_tick_val: float) -> PlayerInput:
	var cmd := PlayerInput.new()
	cmd.tick = tick_num
	cmd.interp_tick = interp_tick_val
	cmd.yaw = _local_yaw
	cmd.pitch = _local_pitch

	if Input.mouse_mode != Input.MOUSE_MODE_CAPTURED:
		return cmd

	cmd.move_forward = Input.get_axis("move_back", "move_forward")
	cmd.move_right = Input.get_axis("move_left", "move_right")
	cmd.set_button(GameConstants.BTN_JUMP, Input.is_action_pressed("jump"))
	cmd.set_button(GameConstants.BTN_CROUCH, Input.is_action_pressed("crouch"))
	cmd.set_button(GameConstants.BTN_FIRE, Input.is_action_pressed("fire"))

	if _local_weapon_request == 1:
		cmd.set_button(GameConstants.BTN_WEAPON_1, true)
		_local_weapon_request = 0
	elif _local_weapon_request == 2:
		cmd.set_button(GameConstants.BTN_WEAPON_2, true)
		_local_weapon_request = 0

	return cmd

# ==============================================================================
# AUTHORITATIVE WEAPONS: RAILGUN (HITSCAN + PIERCING + REWIND + LIMB SEVER)
# ==============================================================================
func _server_fire_railgun(shooter: PlayerCharacter, cmd: PlayerInput) -> void:
	var cfg: Dictionary = ModConfigLoader.get_weapon(GameConstants.WEAPON_RAILGUN)
	shooter.weapon_cooldown = float(cfg.get("fire_cooldown", 1.35))

	var eye_pos: Vector3 = shooter.get_eye_position()
	var aim_dir: Vector3 = shooter.get_aim_direction().normalized()
	var max_range: float = float(cfg.get("range", 220.0))

	# 1. World geometry raycast (stops the piercing rail beam at solid arena walls)
	var space: PhysicsDirectSpaceState3D = get_world_3d().direct_space_state
	var world_q := PhysicsRayQueryParameters3D.create(eye_pos, eye_pos + aim_dir * max_range, GameConstants.LAYER_WORLD)
	var world_hit: Dictionary = space.intersect_ray(world_q)
	var world_dist: float = max_range
	var beam_end: Vector3 = eye_pos + aim_dir * max_range
	if not world_hit.is_empty():
		beam_end = world_hit["position"]
		world_dist = eye_pos.distance_to(beam_end)

	# 2. Lag-compensated per-bone piercing hitscan against rewound player hitboxes
	var use_lag_comp: bool = bool(cfg.get("lag_compensated", true)) and not shooter.is_bot and shooter.player_id != local_player_id
	var max_rewind_ms: float = float(cfg.get("max_rewind_ms", 250.0))
	var query_tick: float = cmd.interp_tick if use_lag_comp else float(server_tick)
	if use_lag_comp:
		last_rewind_ms = clampf((float(server_tick) - query_tick) * GameConstants.TICK_DT * 1000.0, 0.0, max_rewind_ms)

	var max_targets: int = int(cfg.get("max_pierce_targets", 6)) if bool(cfg.get("piercing", true)) else 1
	var hits: Array[Dictionary] = lag_comp.raycast_piercing(
		shooter.player_id,
		eye_pos,
		aim_dir,
		world_dist,
		query_tick,
		server_tick,
		max_rewind_ms,
		max_targets
	)

	# Broadcast rail beam visuals + muzzle recoil
	var muzzle_pos: Vector3 = eye_pos + aim_dir * 0.45 + Vector3(0.0, -0.1, 0.0)
	rpc("rpc_rail_beam", shooter.player_id, muzzle_pos, beam_end)

	if shooter.player_id == local_player_id and not is_dedicated_server:
		if shooter.viewmodel != null:
			shooter.viewmodel.trigger_recoil(float(cfg.get("recoil_kick", 0.24)))

	var base_damage: float = float(cfg.get("damage", 350.0))
	var is_instagib: bool = bool(cfg.get("instagib", true))
	var instagib_torso_explode: bool = bool(cfg.get("instagib_torso_explode", true))
	var knockback: float = float(cfg.get("knockback_force", 15.0))
	var ragdoll_impulse: float = float(cfg.get("ragdoll_impulse", 42.0))
	var default_sever_thresh: float = float(cfg.get("sever_damage_threshold", 65.0))
	var sever_on_lethal: bool = bool(cfg.get("sever_on_lethal", true))
	var overkill_gib: float = float(cfg.get("overkill_gib_threshold", -100.0))
	var bone_mults: Dictionary = cfg.get("bone_damage_multipliers", {})
	var rig_cfg: Dictionary = ModConfigLoader.get_rig()
	var rig_rules: Dictionary = HitboxProfile.get_dismemberment_rules(rig_cfg)
	var full_gib_dmg_thresh: float = float(rig_rules["full_gib_overkill_threshold"])

	for hit in hits:
		var vid: int = int(hit["player_id"])
		var victim: PlayerCharacter = players.get(vid, null)
		if victim == null or not victim.alive:
			continue

		var bone_id: int = int(hit["bone_id"])
		var bone_name: String = str(hit["bone_name"])
		var hit_pos: Vector3 = hit["hit_pos"]
		var bone_def: Dictionary = HitboxProfile.get_bone_def(bone_id, rig_cfg)
		var mult: float = float(bone_mults.get(bone_name, float(bone_def.get("damage_multiplier", 1.0))))
		var final_dmg: float = base_damage * mult

		var was_lethal: bool = _server_apply_damage(victim, final_dmg, aim_dir * knockback)
		if is_instagib:
			victim.health = minf(victim.health, -120.0 if (not bool(bone_def["severable"]) and instagib_torso_explode) else 0.0)
			was_lethal = true

		var severed_now: bool = false
		var bone_sever_thresh: float = float(bone_def.get("sever_threshold", default_sever_thresh))
		if bool(bone_def["severable"]) and ((victim.severed_mask & (1 << bone_id)) == 0):
			if final_dmg >= bone_sever_thresh or (sever_on_lethal and was_lethal):
				victim.severed_mask |= HitboxProfile.get_descendant_mask(bone_id, rig_cfg)
				victim.apply_severed_mask(victim.severed_mask)
				severed_now = true
				if bool(bone_def.get("lethal_on_sever", false)):
					victim.health = minf(victim.health, 0.0)
					was_lethal = true
				rpc(
					"rpc_gore_event",
					GameConstants.GoreEventType.LIMB_SEVER,
					victim.player_id,
					bone_id,
					hit_pos,
					aim_dir,
					ragdoll_impulse,
					victim.severed_mask,
					0.0
				)

		var is_crit: bool = is_instagib or (bone_id == GameConstants.BoneId.HEAD) or severed_now
		_notify_hit_confirm(shooter.player_id, is_crit, was_lethal, bone_name)

		if was_lethal:
			var force_gib: bool = false
			if is_instagib and (not bool(bone_def["severable"])) and instagib_torso_explode:
				force_gib = true
			elif (final_dmg >= full_gib_dmg_thresh) and (not bool(bone_def["severable"])):
				force_gib = true

			var tag: String = "RAIL INSTAGIB" if force_gib else (
				"INSTAGIB SEVER (%s)" % bone_name.to_upper() if (is_instagib and severed_now) else (
					"RAIL SEVER (%s)" % bone_name.to_upper() if severed_now else "RAILGUN (%s)" % bone_name.to_upper()
				)
			)
			_server_handle_kill(
				shooter,
				victim,
				bone_id,
				hit_pos,
				aim_dir,
				ragdoll_impulse,
				1.0 if force_gib else (-9999.0 if severed_now else overkill_gib),
				0.0,
				tag
			)

# ==============================================================================
# AUTHORITATIVE WEAPONS: ROCKET LAUNCHER (PROJECTILE + SPLASH + ROCKET JUMP + GIBS)
# ==============================================================================
func _server_fire_rocket(shooter: PlayerCharacter, _cmd: PlayerInput) -> void:
	var cfg: Dictionary = ModConfigLoader.get_weapon(GameConstants.WEAPON_ROCKET)
	shooter.weapon_cooldown = float(cfg.get("fire_cooldown", 0.8))

	var eye_pos: Vector3 = shooter.get_eye_position()
	var aim_dir: Vector3 = shooter.get_aim_direction().normalized()
	var start_pos: Vector3 = eye_pos + aim_dir * 0.55
	var speed: float = float(cfg.get("projectile_speed", 31.0))
	var radius: float = float(cfg.get("projectile_radius", 0.16))
	var max_life: float = float(cfg.get("projectile_lifetime", 6.0))

	var rocket_id: int = _next_rocket_id
	_next_rocket_id += 1

	var rocket := ProjectileRocket.new()
	rocket.name = "Rocket_%d" % rocket_id
	add_child(rocket)
	rocket.setup(rocket_id, shooter.player_id, start_pos, aim_dir, speed, radius, max_life, true)
	rocket.detonated.connect(_on_server_rocket_detonated)
	_active_rockets[rocket_id] = rocket

	if shooter.player_id == local_player_id and not is_dedicated_server:
		if shooter.viewmodel != null:
			shooter.viewmodel.trigger_recoil(float(cfg.get("recoil_kick", 0.18)))
		AudioSynth.play_2d("rocket_fire", -4.0)
	elif shooter.rig != null:
		shooter.rig.trigger_world_fire_recoil(true)

	# Replicate lightweight spawn event to remote clients (skip host which already has the projectile node)
	for peer_id in multiplayer.get_peers():
		rpc_id(peer_id, "rpc_spawn_rocket", rocket_id, shooter.player_id, start_pos, aim_dir, speed, radius, max_life)

func _on_server_rocket_detonated(
	rocket: ProjectileRocket,
	hit_pos: Vector3,
	hit_normal: Vector3,
	direct_victim_id: int
) -> void:
	_active_rockets.erase(rocket.rocket_id)
	var cfg: Dictionary = ModConfigLoader.get_weapon(GameConstants.WEAPON_ROCKET)

	var splash_radius: float = float(cfg.get("splash_radius", 4.2))
	var direct_dmg: float = float(cfg.get("direct_damage", 100.0))
	var splash_dmg: float = float(cfg.get("splash_damage", 95.0))
	var min_splash: float = float(cfg.get("min_splash_damage", 12.0))
	var knockback: float = float(cfg.get("knockback_force", 16.5))
	var self_dmg_scale: float = float(cfg.get("self_damage_scale", 0.45))
	var self_kb_scale: float = float(cfg.get("self_knockback_scale", 1.32))
	var self_up_boost: float = float(cfg.get("self_vertical_boost", 2.4))
	var ragdoll_impulse: float = float(cfg.get("ragdoll_impulse", 36.0))
	var joint_break_radius: float = float(cfg.get("joint_break_radius", 2.6))
	var overkill_gib: float = float(cfg.get("overkill_gib_threshold", -35.0))

	rpc("rpc_detonate_rocket", rocket.rocket_id, hit_pos, hit_normal, splash_radius)

	var shooter: PlayerCharacter = players.get(rocket.owner_id, null)
	var any_enemy_hit: bool = false
	var any_enemy_kill: bool = false

	for pid in players.keys():
		var victim: PlayerCharacter = players[pid]
		if not is_instance_valid(victim) or not victim.alive:
			continue

		var victim_center: Vector3 = victim.global_position + Vector3(0.0, 0.92, 0.0)
		var delta_vec: Vector3 = victim_center - hit_pos
		var dist: float = delta_vec.length()
		var is_direct: bool = (victim.player_id == direct_victim_id)

		if not is_direct and dist > splash_radius:
			continue

		var falloff: float = 1.0 if is_direct else clampf(1.0 - (dist / splash_radius), 0.0, 1.0)
		var dmg: float = direct_dmg if is_direct else lerpf(min_splash, splash_dmg, falloff)
		var push_dir: Vector3 = delta_vec.normalized() if dist > 0.05 else Vector3.UP
		var push_vec: Vector3 = (push_dir + Vector3(0.0, 0.28, 0.0)).normalized() * (knockback * maxf(falloff, 0.35))

		# Rocket-jumping tuning for self-splash
		var is_self: bool = (victim.player_id == rocket.owner_id)
		if is_self:
			dmg *= self_dmg_scale
			push_vec = (push_dir + Vector3(0.0, 0.42, 0.0)).normalized() * (knockback * self_kb_scale * maxf(falloff, 0.45))
			push_vec.y += self_up_boost * maxf(falloff, 0.5)

		var lethal: bool = _server_apply_damage(victim, dmg, push_vec)
		if not is_self:
			any_enemy_hit = true
			if lethal:
				any_enemy_kill = true

		if lethal:
			var rig_rules: Dictionary = HitboxProfile.get_dismemberment_rules(ModConfigLoader.get_rig())
			var gib_dmg_thresh: float = float(rig_rules["full_gib_overkill_threshold"])
			var is_gib: bool = (victim.health <= overkill_gib) or (dmg >= gib_dmg_thresh)
			var tag: String = "ROCKET GIB" if is_gib else ("DIRECT ROCKET" if is_direct else "ROCKET SPLASH")
			_server_handle_kill(
				shooter,
				victim,
				GameConstants.BoneId.CHEST,
				hit_pos,
				push_dir,
				ragdoll_impulse,
				1.0 if is_gib else overkill_gib,
				joint_break_radius,
				tag
			)

	if any_enemy_hit and shooter != null:
		_notify_hit_confirm(shooter.player_id, any_enemy_kill, any_enemy_kill, "rocket")

func _server_apply_damage(victim: PlayerCharacter, amount: float, knockback_impulse: Vector3) -> bool:
	var armor_absorb: float = minf(victim.armor, amount * 0.66)
	victim.armor = maxf(victim.armor - armor_absorb, 0.0)
	var hp_dmg: float = amount - armor_absorb
	victim.health -= hp_dmg
	victim.velocity += knockback_impulse
	if knockback_impulse.y > 2.0:
		victim.was_on_floor = false
	return victim.health <= 0.0

func _server_handle_kill(
	shooter: PlayerCharacter,
	victim: PlayerCharacter,
	hit_bone_id: int,
	hit_pos: Vector3,
	hit_dir: Vector3,
	ragdoll_impulse: float,
	overkill_gib_threshold: float,
	joint_break_radius: float,
	method_tag: String
) -> void:
	victim.deaths += 1
	victim.respawn_timer = GameConstants.RESPAWN_DELAY_SEC

	var is_self_kill: bool = (shooter == null or shooter.player_id == victim.player_id)
	if is_self_kill:
		victim.frags -= 1
	else:
		shooter.frags += 1

	var is_gib: bool = victim.health <= overkill_gib_threshold
	var event_type: int = GameConstants.GoreEventType.GIB_EXPLOSION if is_gib else GameConstants.GoreEventType.DEATH_RAGDOLL

	rpc(
		"rpc_gore_event",
		event_type,
		victim.player_id,
		hit_bone_id,
		hit_pos,
		hit_dir,
		ragdoll_impulse,
		victim.severed_mask,
		joint_break_radius
	)

	victim.set_dead_state()

	var killer_name: String = shooter.display_name if shooter != null else "ARENA"
	var kf_text: String = "%s blew themselves up" % victim.display_name if is_self_kill else "%s [%s] %s" % [killer_name, method_tag, victim.display_name]
	var kf_col: Color = Color(1.0, 0.35, 0.25) if is_gib else Color(0.92, 0.96, 1.0)
	rpc("rpc_killfeed", kf_text, kf_col)

	if shooter != null and not is_self_kill:
		if shooter.player_id == local_player_id and not is_dedicated_server:
			AudioSynth.play_2d("frag", -4.0)
		elif not shooter.is_bot:
			rpc_id(shooter.player_id, "rpc_play_local_sound", "frag")

func _notify_hit_confirm(shooter_id: int, is_crit: bool, is_kill: bool, bone_name: String) -> void:
	if shooter_id < 0:
		return
	if shooter_id == local_player_id and not is_dedicated_server:
		_apply_local_hit_confirm(is_crit, is_kill, bone_name)
	else:
		rpc_id(shooter_id, "rpc_hit_confirm", is_crit, is_kill, bone_name)

func _apply_local_hit_confirm(is_crit: bool, is_kill: bool, bone_name: String) -> void:
	AudioSynth.play_2d("hit_crit" if is_crit else "hit_beep", -4.0)
	hit_confirmed.emit(is_crit, is_kill, bone_name)

# ==============================================================================
# PLAYER LIFECYCLE & SPAWNING
# ==============================================================================
func _server_add_player(pid: int, pname: String, is_bot_flag: bool, profile_id: String, variant: String = "armored") -> void:
	var color_idx: int = absi(pid) % PLAYER_PALETTE.size()
	var color: Color = PLAYER_PALETTE[color_idx]
	var chosen_variant: String = variant
	if is_bot_flag and not profile_id.is_empty():
		var bcfg: Dictionary = ModConfigLoader.get_bot(profile_id)
		chosen_variant = str(bcfg.get("variant", chosen_variant))
		if bcfg.has("accent_color") and bcfg["accent_color"] is Array:
			var arr: Array = bcfg["accent_color"]
			if arr.size() >= 3:
				color = Color(float(arr[0]), float(arr[1]), float(arr[2]))

	var spawn_xform: Transform3D = _pick_best_spawn_point()
	_spawn_player_node(pid, pname, is_bot_flag, color, profile_id, spawn_xform, chosen_variant)

	if is_bot_flag:
		var ctrl := BotController.new(players[pid], profile_id)
		bots[pid] = ctrl

	for peer_id in multiplayer.get_peers():
		rpc_id(peer_id, "rpc_player_joined", pid, pname, is_bot_flag, color, spawn_xform, chosen_variant)

func _server_remove_player(pid: int) -> void:
	bots.erase(pid)
	_client_input_queues.erase(pid)
	_last_client_input.erase(pid)
	if players.has(pid):
		if is_instance_valid(players[pid]):
			players[pid].queue_free()
		players.erase(pid)
	for peer_id in multiplayer.get_peers():
		rpc_id(peer_id, "rpc_player_left", pid)

func _server_respawn_player(p: PlayerCharacter) -> void:
	var sp: Transform3D = _pick_best_spawn_point()
	p.spawn_at(sp)
	if p.player_id == local_player_id:
		_local_yaw = p.yaw
		_local_pitch = 0.0
	rpc("rpc_player_respawned", p.player_id, sp)

func _spawn_player_node(
	pid: int,
	pname: String,
	is_bot_flag: bool,
	color: Color,
	profile_id: String,
	spawn_xform: Transform3D,
	variant: String = "armored"
) -> void:
	if players.has(pid) and is_instance_valid(players[pid]):
		players[pid].queue_free()

	var is_local: bool = (pid == local_player_id) and (not is_dedicated_server)
	var p := PlayerCharacter.new()
	add_child(p)
	p.setup(pid, pname, is_bot_flag, is_local, is_server, color, profile_id, variant)
	p.spawn_at(spawn_xform)
	if p.rig != null:
		p.rig.set_debug_hitboxes_visible(_debug_hitboxes)
	players[pid] = p

	if is_local:
		_local_yaw = p.yaw
		_local_pitch = 0.0

func _pick_best_spawn_point() -> Transform3D:
	if arena == null or arena.spawn_points.is_empty():
		return Transform3D(Basis.IDENTITY, Vector3(0.0, 1.0, 0.0))

	var best_sp: Transform3D = arena.spawn_points[0]
	var best_min_dist: float = -1.0
	for sp in arena.spawn_points:
		var min_d: float = 999.0
		for pid in players.keys():
			var p: PlayerCharacter = players[pid]
			if is_instance_valid(p) and p.alive:
				min_d = minf(min_d, sp.origin.distance_to(p.global_position))
		min_d += _rng.randf_range(0.0, 2.5)
		if min_d > best_min_dist:
			best_min_dist = min_d
			best_sp = sp
	return best_sp

# ==============================================================================
# MULTIPLAYER SIGNALS
# ==============================================================================
func _on_peer_connected(peer_id: int) -> void:
	if not is_server:
		return
	print("[QuankFree] Peer connected: %d" % peer_id)
	# Sync current hot-reloadable JSON mod configs immediately
	rpc_id(peer_id, "rpc_sync_mod_configs", ModConfigLoader.export_synced_payload())
	# Send existing roster & pickup states
	for pid in players.keys():
		var p: PlayerCharacter = players[pid]
		if is_instance_valid(p):
			var xf := Transform3D(Basis(Vector3.UP, p.yaw), p.global_position)
			rpc_id(peer_id, "rpc_player_joined", p.player_id, p.display_name, p.is_bot, p.accent_color, xf, p.character_variant)
			if not p.alive:
				rpc_id(peer_id, "rpc_force_dead", p.player_id)
	for item in arena.pickups:
		rpc_id(peer_id, "rpc_pickup_state", item.pickup_id, item.is_available)

func _on_peer_disconnected(peer_id: int) -> void:
	if not is_server:
		return
	print("[QuankFree] Peer disconnected: %d" % peer_id)
	_server_remove_player(peer_id)

func _on_connected_to_server() -> void:
	local_player_id = multiplayer.get_unique_id()
	rpc_id(1, "rpc_register_player", local_player_name, local_player_variant)
	connection_state_changed.emit(true, "Connected (peer #%d)" % local_player_id)

func _on_connection_failed() -> void:
	connection_state_changed.emit(false, "Connection to server failed.")
	shutdown_match()
	match_ended.emit()

func _on_server_disconnected() -> void:
	connection_state_changed.emit(false, "Disconnected from server.")
	shutdown_match()
	match_ended.emit()

# ==============================================================================
# MOD HOT-RELOAD HOOKS
# ==============================================================================
func _on_movement_reloaded() -> void:
	move_params = Q3Movement.MoveParams.from_dict(ModConfigLoader.movement)

func _on_bots_reloaded() -> void:
	for bid in bots.keys():
		(bots[bid] as BotController).reload_profile()

func _on_configs_reloaded(summary: String) -> void:
	mod_toast.emit(summary)
	if is_server and _match_active and multiplayer.get_peers().size() > 0:
		rpc("rpc_sync_mod_configs", ModConfigLoader.export_synced_payload())

# ==============================================================================
# RPC PROTOCOL
# ==============================================================================
@rpc("any_peer", "call_remote", "reliable")
func rpc_register_player(pname: String, variant: String) -> void:
	if not is_server:
		return
	var sender: int = multiplayer.get_remote_sender_id()
	var clean_name: String = pname.strip_edges().left(20)
	if clean_name.is_empty():
		clean_name = "Player_%d" % sender
	var clean_variant: String = "commando" if variant == "commando" else "armored"
	_server_add_player(sender, clean_name, false, "", clean_variant)

@rpc("any_peer", "call_remote", "unreliable_ordered")
func rpc_submit_input(packed_cmd: Array) -> void:
	if not is_server:
		return
	var sender: int = multiplayer.get_remote_sender_id()
	if not players.has(sender):
		return
	var cmd: PlayerInput = PlayerInput.from_packed_array(packed_cmd)
	if not _client_input_queues.has(sender):
		_client_input_queues[sender] = []
	var q: Array = _client_input_queues[sender]
	q.append(cmd)
	while q.size() > 24:
		q.pop_front()

@rpc("any_peer", "call_remote", "unreliable")
func rpc_ping(client_msec: int) -> void:
	if not is_server:
		return
	var sender: int = multiplayer.get_remote_sender_id()
	rpc_id(sender, "rpc_pong", client_msec, server_tick)

@rpc("authority", "call_remote", "unreliable")
func rpc_pong(client_msec: int, srv_tick: int) -> void:
	var rtt: int = maxi(Time.get_ticks_msec() - client_msec, 1)
	client_rtt_ms = int(lerpf(float(client_rtt_ms if client_rtt_ms > 0 else rtt), float(rtt), 0.35))
	var half_rtt_ticks: float = (float(client_rtt_ms) * 0.5 * 0.001) * float(GameConstants.TICK_RATE)
	var target_srv_tick: float = float(srv_tick) + half_rtt_ticks
	if not _server_tick_synced or absf(_estimated_server_tick - target_srv_tick) > 12.0:
		_estimated_server_tick = target_srv_tick
		_server_tick_synced = true
	else:
		_estimated_server_tick = lerpf(_estimated_server_tick, target_srv_tick, 0.2)
	rpc_id(1, "rpc_report_ping", client_rtt_ms)

@rpc("any_peer", "call_remote", "unreliable")
func rpc_report_ping(rtt_ms: int) -> void:
	if not is_server:
		return
	var sender: int = multiplayer.get_remote_sender_id()
	if players.has(sender):
		(players[sender] as PlayerCharacter).ping_ms = clampi(rtt_ms, 0, 999)

@rpc("authority", "call_remote", "reliable")
func rpc_sync_mod_configs(payload: Dictionary) -> void:
	ModConfigLoader.apply_synced_payload(payload)

@rpc("authority", "call_remote", "reliable")
func rpc_player_joined(pid: int, pname: String, is_bot_flag: bool, color: Color, spawn_xform: Transform3D, variant: String) -> void:
	_spawn_player_node(pid, pname, is_bot_flag, color, "", spawn_xform, variant)

@rpc("authority", "call_remote", "reliable")
func rpc_player_left(pid: int) -> void:
	if players.has(pid):
		if is_instance_valid(players[pid]):
			players[pid].queue_free()
		players.erase(pid)

@rpc("authority", "call_remote", "reliable")
func rpc_force_dead(pid: int) -> void:
	if players.has(pid):
		(players[pid] as PlayerCharacter).set_dead_state()

@rpc("authority", "call_remote", "reliable")
func rpc_player_respawned(pid: int, spawn_xform: Transform3D) -> void:
	if players.has(pid):
		var p: PlayerCharacter = players[pid]
		p.spawn_at(spawn_xform)
		if pid == local_player_id:
			_local_yaw = p.yaw
			_local_pitch = 0.0

@rpc("authority", "call_remote", "unreliable_ordered")
func rpc_world_snapshot(srv_tick: int, packed_players: Array) -> void:
	if not _server_tick_synced:
		_estimated_server_tick = float(srv_tick)
		_server_tick_synced = true
	else:
		if absf(_estimated_server_tick - float(srv_tick)) > 16.0:
			_estimated_server_tick = float(srv_tick)

	for row in packed_players:
		if not (row is Array) or (row as Array).size() < 18:
			continue
		var r: Array = row
		var pid: int = int(r[0])
		if not players.has(pid):
			continue
		var p: PlayerCharacter = players[pid]
		var srv_alive: bool = bool(r[1])
		var srv_pos: Vector3 = r[2]
		var srv_vel: Vector3 = r[3]
		var srv_yaw: float = float(r[4])
		var srv_pitch: float = float(r[5])
		var srv_crouch: bool = bool(r[6])
		var srv_floor: bool = bool(r[7])
		var srv_jp_cd: float = float(r[8])

		p.health = float(r[9])
		p.armor = float(r[10])
		p.active_weapon = str(r[11])
		p.weapon_cooldown = float(r[12])
		var sev_mask: int = int(r[13])
		if sev_mask != p.severed_mask:
			p.apply_severed_mask(sev_mask)
		p.frags = int(r[14])
		p.deaths = int(r[15])
		p.ping_ms = int(r[16])
		var ack_tick: int = int(r[17])

		if srv_alive and not p.alive:
			p.spawn_at(Transform3D(Basis(Vector3.UP, srv_yaw), srv_pos))
		elif not srv_alive and p.alive:
			p.set_dead_state()
			continue

		if not srv_alive:
			continue

		if pid == local_player_id:
			p.reconcile_from_server(ack_tick, srv_pos, srv_vel, srv_floor, srv_jp_cd, move_params, arena.jump_pads)
		else:
			p.push_remote_snapshot(srv_tick, srv_pos, srv_vel, srv_yaw, srv_pitch, srv_crouch, srv_floor)

@rpc("authority", "call_local", "reliable")
func rpc_rail_beam(shooter_id: int, start_pos: Vector3, end_pos: Vector3) -> void:
	if DisplayServer.get_name() == "headless":
		return
	var cfg: Dictionary = ModConfigLoader.get_weapon(GameConstants.WEAPON_RAILGUN)
	var b_arr: Array = cfg.get("beam_color", [0.22, 0.88, 1.0])
	var c_arr: Array = cfg.get("beam_core_color", [0.92, 0.98, 1.0])
	var spiral_col := Color(float(b_arr[0]), float(b_arr[1]), float(b_arr[2]))
	var core_col := Color(float(c_arr[0]), float(c_arr[1]), float(c_arr[2]))
	var life: float = float(cfg.get("beam_lifetime", 0.65))
	var rad: float = float(cfg.get("beam_spiral_radius", 0.11))

	weapon_effects.spawn_rail_beam(start_pos, end_pos, core_col, spiral_col, life, rad)
	if shooter_id == local_player_id:
		if is_server:
			AudioSynth.play_2d("rail_fire", -4.0)
	else:
		AudioSynth.play_3d("rail_fire", start_pos, self, -2.0)
		var sh: PlayerCharacter = players.get(shooter_id, null)
		if sh != null and sh.rig != null:
			sh.rig.trigger_world_fire_recoil(false)

@rpc("authority", "call_remote", "reliable")
func rpc_spawn_rocket(
	rocket_id: int,
	shooter_id: int,
	start_pos: Vector3,
	dir: Vector3,
	speed: float,
	radius: float,
	max_life: float
) -> void:
	if DisplayServer.get_name() == "headless":
		return
	var rocket := ProjectileRocket.new()
	rocket.name = "ClientRocket_%d" % rocket_id
	add_child(rocket)
	rocket.setup(rocket_id, shooter_id, start_pos, dir, speed, radius, max_life, false)
	_active_rockets[rocket_id] = rocket
	if shooter_id != local_player_id:
		AudioSynth.play_3d("rocket_fire", start_pos, self, -3.0)
		var sh: PlayerCharacter = players.get(shooter_id, null)
		if sh != null and sh.rig != null:
			sh.rig.trigger_world_fire_recoil(true)

@rpc("authority", "call_local", "reliable")
func rpc_detonate_rocket(rocket_id: int, hit_pos: Vector3, hit_normal: Vector3, splash_radius: float) -> void:
	if _active_rockets.has(rocket_id):
		var r: ProjectileRocket = _active_rockets[rocket_id]
		_active_rockets.erase(rocket_id)
		if is_instance_valid(r):
			r.queue_free()
	if DisplayServer.get_name() == "headless":
		return
	var cfg: Dictionary = ModConfigLoader.get_weapon(GameConstants.WEAPON_ROCKET)
	var ec: Array = cfg.get("explosion_color", [1.0, 0.45, 0.12])
	var col := Color(float(ec[0]), float(ec[1]), float(ec[2]))
	weapon_effects.spawn_explosion(hit_pos, splash_radius, col, hit_normal)
	AudioSynth.play_3d("rocket_explode", hit_pos, self, -1.0)
	var lp: PlayerCharacter = get_local_player()
	if lp != null and lp.alive:
		var dist: float = lp.global_position.distance_to(hit_pos)
		var shake_range: float = splash_radius * 3.4
		if dist < shake_range:
			lp.add_camera_shake(clampf(1.0 - (dist / shake_range), 0.15, 1.0) * 0.85)

@rpc("authority", "call_local", "reliable")
func rpc_gore_event(
	event_type: int,
	victim_id: int,
	bone_id: int,
	hit_pos: Vector3,
	hit_dir: Vector3,
	impulse_force: float,
	victim_severed_mask: int,
	joint_break_radius: float
) -> void:
	if DisplayServer.get_name() == "headless":
		return
	var victim: PlayerCharacter = players.get(victim_id, null)
	if victim == null:
		return

	match event_type:
		GameConstants.GoreEventType.LIMB_SEVER:
			victim.apply_severed_mask(victim_severed_mask)
			var bone_xf: Transform3D = victim.rig.get_bone_world_transform(bone_id)
			var vfx_pos: Vector3 = victim.rig.get_vfx_socket_world_pos(bone_id)
			ragdoll_system.spawn_severed_limb(
				bone_id,
				bone_xf,
				victim.last_alive_velocity,
				hit_dir,
				impulse_force,
				victim.accent_color,
				victim.character_variant
			)
			# Heavy arterial blood spray + exit-wound wall/floor decals + metallic sever sparks
			weapon_effects.spawn_blood_burst(vfx_pos, hit_dir, true, 1)
			weapon_effects.spawn_sever_sparks(vfx_pos, hit_dir, victim.accent_color.lerp(Color(1.0, 0.78, 0.30), 0.65))
			if victim.alive:
				weapon_effects.spawn_arterial_fountain(victim.rig, victim.rig.to_local(vfx_pos), 1.8)
			AudioSynth.play_3d("sever", vfx_pos, self, -2.0)

		GameConstants.GoreEventType.DEATH_RAGDOLL:
			var poses: Array[Transform3D] = victim.rig.capture_bone_poses()
			ragdoll_system.spawn_death_ragdoll(
				victim.rig.global_transform,
				poses,
				victim_severed_mask,
				victim.accent_color,
				victim.last_alive_velocity,
				bone_id,
				hit_pos,
				hit_dir,
				impulse_force,
				joint_break_radius,
				victim.character_variant
			)
			weapon_effects.spawn_blood_burst(hit_pos, hit_dir, joint_break_radius > 0.0, 1)

		GameConstants.GoreEventType.GIB_EXPLOSION:
			var bone_world_xforms: Array[Transform3D] = []
			bone_world_xforms.resize(GameConstants.BONE_NAMES.size())
			for bi in range(GameConstants.BONE_NAMES.size()):
				bone_world_xforms[bi] = victim.rig.get_bone_world_transform(bi)
			ragdoll_system.spawn_gib_explosion(
				bone_world_xforms,
				victim_severed_mask,
				hit_pos,
				impulse_force,
				victim.accent_color,
				victim.last_alive_velocity,
				victim.character_variant
			)
			weapon_effects.spawn_blood_burst(victim.global_position + Vector3(0.0, 1.0, 0.0), Vector3.UP, true, 2)
			weapon_effects.spawn_sever_sparks(victim.global_position + Vector3(0.0, 1.0, 0.0), Vector3.UP)
			AudioSynth.play_3d("gib", victim.global_position, self, -1.0)

@rpc("authority", "call_local", "reliable")
func rpc_pickup_state(pickup_id: int, available: bool) -> void:
	if arena == null:
		return
	for item in arena.pickups:
		if item.pickup_id == pickup_id:
			item.set_available(available)
			break

@rpc("authority", "call_local", "reliable")
func rpc_killfeed(text: String, color: Color) -> void:
	killfeed_event.emit(text, color)

@rpc("authority", "call_remote", "reliable")
func rpc_hit_confirm(is_crit: bool, is_kill: bool, bone_name: String) -> void:
	_apply_local_hit_confirm(is_crit, is_kill, bone_name)

@rpc("authority", "call_remote", "unreliable")
func rpc_play_local_sound(sound_id: String) -> void:
	AudioSynth.play_2d(sound_id, -4.0)
