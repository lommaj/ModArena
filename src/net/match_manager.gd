class_name MatchManager
extends Node3D

# Authoritative server + client prediction/reconciliation + remote interpolation + minimal gore event protocol.
# Supports Dedicated Headless Server, Listen Server (Host+Play), and Remote Clients.

signal connection_state_changed(connected: bool, status_text: String)
signal loading_progress(progress_01: float, stage_text: String)
signal match_phase_changed(phase: int, winner_title: String, winner_subtitle: String)
signal lobby_updated()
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

# Authoritative Match Lifecycle state
var match_phase: int = GameConstants.MatchPhase.LOBBY
var phase_timer: float = 0.0
var fight_banner_timer: float = 0.0
var sudden_death: bool = false
var match_winner_title: String = ""
var match_winner_subtitle: String = ""
var match_winner_color: Color = Color(0.24, 0.92, 1.0)
var _last_countdown_sec: int = 0
var _clock_sync_accum: float = 0.0
var _intermission_elapsed: float = 0.0
var _intermission_cam: Camera3D
var _intermission_cam_t: float = 0.0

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
var team_scores: Dictionary = {
	GameConstants.TeamId.RED: 0,
	GameConstants.TeamId.BLUE: 0,
}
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
	ModConfigLoader.configs_rejected.connect(func(summary: String) -> void: mod_toast.emit(summary))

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

func start_dedicated_server(port: int, bot_count: int, wait_in_lobby: bool = false) -> Error:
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

	if wait_in_lobby:
		_server_enter_lobby()
	else:
		_server_begin_live_match(false)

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
	loading_progress.emit(1.0, "Entering Match Lobby...")
	await get_tree().process_frame

	connection_state_changed.emit(true, "Hosting arena on UDP :%d" % port)
	_server_enter_lobby()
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

	if is_instance_valid(_intermission_cam):
		_intermission_cam.queue_free()
		_intermission_cam = null

	lag_comp.clear()
	team_scores[GameConstants.TeamId.RED] = 0
	team_scores[GameConstants.TeamId.BLUE] = 0
	match_phase = GameConstants.MatchPhase.LOBBY
	phase_timer = 0.0
	fight_banner_timer = 0.0
	sudden_death = false
	_intermission_elapsed = 0.0
	match_winner_title = ""
	match_winner_subtitle = ""
	match_winner_color = Color(0.24, 0.92, 1.0)
	server_tick = 0
	client_tick = 0
	_estimated_server_tick = 0.0
	_server_tick_synced = false
	local_player_id = 0
	is_server = false
	is_dedicated_server = false

# ==============================================================================
# MATCH LIFECYCLE (LOBBY <-> WARMUP -> COUNTDOWN -> LIVE/OVERTIME -> ENDING -> POSTMATCH)
# Inspired by Quake 3 Arena's warmup, sudden-death tiebreaker, intermission delay,
# panoramic intermission camera, and ready-to-continue flow.
# ==============================================================================
func _set_scenic_camera_active(enabled: bool) -> void:
	if DisplayServer.get_name() == "headless":
		return
	var lp: PlayerCharacter = get_local_player()
	if enabled:
		if _intermission_cam == null or not is_instance_valid(_intermission_cam):
			_intermission_cam = Camera3D.new()
			_intermission_cam.name = "IntermissionOverviewCamera"
			_intermission_cam.fov = 76.0
			_intermission_cam.near = 0.1
			_intermission_cam.far = 360.0
			_intermission_cam.cull_mask = 0xFFFFF & ~Viewmodel.VIEWMODEL_RENDER_LAYER
			add_child(_intermission_cam)
		if arena != null and arena.intermission_camera_xform != Transform3D.IDENTITY:
			_intermission_cam.global_transform = arena.intermission_camera_xform
		else:
			_intermission_cam.global_transform = Transform3D(Basis.looking_at(Vector3(0.0, -0.35, 1.0).normalized(), Vector3.UP), Vector3(0.0, 10.0, -14.0))
		_intermission_cam.current = true
		if lp != null and lp.viewmodel_layer != null:
			lp.viewmodel_layer.visible = false
	else:
		if _intermission_cam != null and is_instance_valid(_intermission_cam):
			_intermission_cam.current = false
		if lp != null:
			if lp.camera != null:
				lp.camera.current = true
			if lp.viewmodel_layer != null:
				lp.viewmodel_layer.visible = lp.alive

func get_match_objective_summary() -> String:
	var gm: Dictionary = ModConfigLoader.get_gamemode()
	var mins: int = int(roundf(float(gm.get("time_limit_sec", 600.0)) / 60.0))
	if ModConfigLoader.is_ctf_mode():
		var cap_lim: int = int(gm.get("capture_limit", 5))
		var cap_pts: int = int(gm.get("capture_points", 10))
		return "%s  |  First to %d Caps (%d pts) or %d:00" % [str(gm.get("display_name", "CTF")), cap_lim, cap_lim * cap_pts, mins]
	var flim: int = int(gm.get("frag_limit", 25))
	return "%s  |  First to %d Frags or %d:00" % [str(gm.get("display_name", "FFA")), flim, mins]

func request_start_match() -> void:
	if is_server and _match_active:
		_server_begin_countdown()

func request_enter_warmup() -> void:
	if is_server and _match_active:
		_server_enter_warmup()

func request_return_to_lobby() -> void:
	if is_server and _match_active:
		_server_enter_lobby()

func request_end_match() -> void:
	if is_server and _match_active and match_phase == GameConstants.MatchPhase.LIVE:
		_server_queue_match_end("Match Ended by Host", true)

func request_toggle_ready() -> void:
	if not _match_active:
		return
	if match_phase != GameConstants.MatchPhase.LOBBY and match_phase != GameConstants.MatchPhase.POSTMATCH:
		return
	if is_server:
		_server_toggle_player_ready(local_player_id)
	elif multiplayer.multiplayer_peer != null and multiplayer.multiplayer_peer.get_connection_status() == MultiplayerPeer.CONNECTION_CONNECTED:
		rpc_id(1, "rpc_toggle_ready")

func request_team_change(new_team_id: int) -> void:
	if not ModConfigLoader.is_team_mode():
		return
	if new_team_id != GameConstants.TeamId.RED and new_team_id != GameConstants.TeamId.BLUE:
		return
	if is_server:
		_server_apply_team_change(local_player_id, new_team_id)
	elif multiplayer.multiplayer_peer != null and multiplayer.multiplayer_peer.get_connection_status() == MultiplayerPeer.CONNECTION_CONNECTED:
		rpc_id(1, "rpc_request_team_change", new_team_id)

func _server_toggle_player_ready(pid: int) -> void:
	if not players.has(pid):
		return
	var p: PlayerCharacter = players[pid]
	if not is_instance_valid(p) or p.is_bot:
		return
	p.is_ready = not p.is_ready
	rpc("rpc_player_lobby_state", pid, p.team_id, p.class_id, p.is_ready)

	var human_count: int = 0
	var ready_count: int = 0
	for k in players.keys():
		var pl: PlayerCharacter = players[k]
		if is_instance_valid(pl) and not pl.is_bot:
			human_count += 1
			if pl.is_ready:
				ready_count += 1
	if match_phase == GameConstants.MatchPhase.LOBBY:
		if human_count > 0 and ready_count == human_count and (is_dedicated_server or human_count > 1):
			_server_begin_countdown()
	elif match_phase == GameConstants.MatchPhase.POSTMATCH:
		# Q3 CheckIntermissionExit: minimum 2.5s view time, then immediate exit when all humans ready
		if human_count > 0 and ready_count == human_count and _intermission_elapsed >= 2.5:
			_server_begin_countdown()

func _server_apply_team_change(pid: int, new_team_id: int) -> void:
	if not players.has(pid):
		return
	var p: PlayerCharacter = players[pid]
	if not is_instance_valid(p) or p.team_id == new_team_id:
		return
	_server_drop_player_flag(p)
	p.set_team(new_team_id)
	var sp: Transform3D = _pick_best_spawn_point(p.team_id)
	p.spawn_at(sp)
	if pid == local_player_id:
		_local_yaw = p.yaw
		_local_pitch = 0.0
	rpc("rpc_player_lobby_state", pid, p.team_id, p.class_id, p.is_ready)
	rpc("rpc_player_respawned", pid, sp, p.class_id)

func _server_enter_lobby() -> void:
	match_phase = GameConstants.MatchPhase.LOBBY
	phase_timer = 0.0
	fight_banner_timer = 0.0
	sudden_death = false
	match_winner_title = ""
	match_winner_subtitle = ""
	match_winner_color = Color(0.24, 0.92, 1.0)
	_server_reset_match_entities()
	for pid in players.keys():
		var p: PlayerCharacter = players[pid]
		if is_instance_valid(p):
			p.is_ready = p.is_bot
	rpc("rpc_match_phase", match_phase, 0.0, "", "", match_winner_color, false)
	lobby_updated.emit()

func _server_enter_warmup() -> void:
	match_phase = GameConstants.MatchPhase.WARMUP
	phase_timer = 0.0
	fight_banner_timer = 0.0
	sudden_death = false
	match_winner_title = ""
	match_winner_subtitle = ""
	_server_reset_match_entities()
	rpc("rpc_match_phase", match_phase, 0.0, "", "", Color(0.24, 0.92, 1.0), false)

func _server_begin_countdown() -> void:
	var gm: Dictionary = ModConfigLoader.get_gamemode()
	var cd_sec: float = maxf(float(gm.get("countdown_sec", 3.0)), 1.0)
	match_phase = GameConstants.MatchPhase.COUNTDOWN
	phase_timer = cd_sec
	_last_countdown_sec = int(ceil(cd_sec)) + 1
	fight_banner_timer = 0.0
	sudden_death = false
	match_winner_title = ""
	match_winner_subtitle = ""
	_server_reset_match_entities()
	rpc("rpc_match_phase", match_phase, phase_timer, "", "", Color(0.24, 0.92, 1.0), false)

func _server_begin_live_match(announce: bool = true) -> void:
	var gm: Dictionary = ModConfigLoader.get_gamemode()
	match_phase = GameConstants.MatchPhase.LIVE
	phase_timer = maxf(float(gm.get("time_limit_sec", 600.0)), 30.0)
	fight_banner_timer = 1.6 if announce else 0.0
	sudden_death = false
	_clock_sync_accum = 0.0
	rpc("rpc_match_phase", match_phase, phase_timer, "FIGHT!" if announce else "", "", Color(0.28, 0.96, 0.62), false)
	if announce:
		rpc("rpc_play_global_sound", "flag_capture")

func _server_reset_match_entities() -> void:
	team_scores[GameConstants.TeamId.RED] = 0
	team_scores[GameConstants.TeamId.BLUE] = 0
	rpc("rpc_team_scores", 0, 0)

	for rid in _active_rockets.keys():
		if is_instance_valid(_active_rockets[rid]):
			_active_rockets[rid].queue_free()
	_active_rockets.clear()

	if arena != null:
		for item in arena.pickups:
			item.set_available(true)
			rpc("rpc_pickup_state", item.pickup_id, true)
		for flag in arena.flags:
			flag.set_home()
			rpc("rpc_flag_state", flag.team_id, flag.state, 0, flag.global_position, 0.0)

	for pid in players.keys():
		var p: PlayerCharacter = players[pid]
		if not is_instance_valid(p):
			continue
		p.frags = 0
		p.deaths = 0
		p.carrying_flag_team = 0
		_server_respawn_player(p)

func _is_score_tied() -> bool:
	if players.size() < 2:
		return false
	if ModConfigLoader.is_team_mode():
		return int(team_scores.get(GameConstants.TeamId.RED, 0)) == int(team_scores.get(GameConstants.TeamId.BLUE, 0))
	var top1: int = -99999
	var top2: int = -99999
	for pid in players.keys():
		var p: PlayerCharacter = players[pid]
		if not is_instance_valid(p):
			continue
		if p.frags >= top1:
			top2 = top1
			top1 = p.frags
		elif p.frags > top2:
			top2 = p.frags
	return top1 == top2

func _server_check_win_conditions() -> void:
	if not is_server or match_phase != GameConstants.MatchPhase.LIVE:
		return
	# In Sudden Death Overtime, any score breaking the tie immediately wins!
	if sudden_death:
		if not _is_score_tied():
			_server_queue_match_end("Sudden Death Overtime Victory!")
		return

	var gm: Dictionary = ModConfigLoader.get_gamemode()
	if ModConfigLoader.is_ctf_mode():
		var cap_lim: int = int(gm.get("capture_limit", 5))
		var cap_pts: int = int(gm.get("capture_points", 10))
		var target_score: int = cap_lim * cap_pts
		if target_score > 0:
			if int(team_scores.get(GameConstants.TeamId.RED, 0)) >= target_score or int(team_scores.get(GameConstants.TeamId.BLUE, 0)) >= target_score:
				_server_queue_match_end("Capture Limit Reached")
				return
	elif ModConfigLoader.is_team_mode():
		var flim_t: int = int(gm.get("frag_limit", 50))
		if flim_t > 0:
			if int(team_scores.get(GameConstants.TeamId.RED, 0)) >= flim_t or int(team_scores.get(GameConstants.TeamId.BLUE, 0)) >= flim_t:
				_server_queue_match_end("Score Limit Reached")
				return
	else:
		var flim: int = int(gm.get("frag_limit", 25))
		if flim > 0:
			for pid in players.keys():
				var p: PlayerCharacter = players[pid]
				if is_instance_valid(p) and p.frags >= flim:
					_server_queue_match_end("Frag Limit Reached (%d Frags)" % flim)
					return

func _compute_winner_summary(reason: String) -> Dictionary:
	var w_title: String = "MATCH COMPLETE"
	var w_sub: String = reason
	var w_col := Color(0.24, 0.92, 1.0)

	if ModConfigLoader.is_team_mode():
		var red_s: int = int(team_scores.get(GameConstants.TeamId.RED, 0))
		var blue_s: int = int(team_scores.get(GameConstants.TeamId.BLUE, 0))
		if red_s > blue_s:
			w_title = "RED TEAM WINS!"
			w_col = GameConstants.get_team_color(GameConstants.TeamId.RED)
		elif blue_s > red_s:
			w_title = "BLUE TEAM WINS!"
			w_col = GameConstants.get_team_color(GameConstants.TeamId.BLUE)
		else:
			w_title = "MATCH DRAW!"
			w_col = Color(1.0, 0.82, 0.28)
		w_sub = "RED %d  —  BLUE %d   |   %s" % [red_s, blue_s, reason]
	else:
		var best_p: PlayerCharacter = null
		var tied: bool = false
		for pid in players.keys():
			var p: PlayerCharacter = players[pid]
			if not is_instance_valid(p):
				continue
			if best_p == null or p.frags > best_p.frags:
				best_p = p
				tied = false
			elif p.frags == best_p.frags:
				tied = true
		if best_p != null and not tied:
			w_title = "%s WINS THE ARENA!" % best_p.display_name.to_upper()
			w_sub = "%d Frags / %d Deaths   |   %s" % [best_p.frags, best_p.deaths, reason]
			w_col = Color(1.0, 0.82, 0.24)
		else:
			w_title = "MATCH DRAW!"
			w_sub = reason
			w_col = Color(0.75, 0.86, 0.96)
	return {"title": w_title, "sub": w_sub, "color": w_col}

func _server_queue_match_end(reason: String, skip_delay: bool = false) -> void:
	if match_phase == GameConstants.MatchPhase.ENDING or match_phase == GameConstants.MatchPhase.POSTMATCH:
		return
	var summary: Dictionary = _compute_winner_summary(reason)
	match_winner_title = str(summary["title"])
	match_winner_subtitle = str(summary["sub"])
	match_winner_color = summary["color"] as Color
	sudden_death = false

	if skip_delay:
		_server_enter_postmatch()
		return

	# Q3 INTERMISSION_DELAY_TIME: let everyone witness the winning frag / flag capture for 2.5s!
	match_phase = GameConstants.MatchPhase.ENDING
	phase_timer = 2.5
	fight_banner_timer = 0.0
	rpc("rpc_match_phase", match_phase, phase_timer, match_winner_title, match_winner_subtitle, match_winner_color, false)
	rpc("rpc_play_global_sound", "flag_capture")

func _server_enter_postmatch() -> void:
	var gm: Dictionary = ModConfigLoader.get_gamemode()
	match_phase = GameConstants.MatchPhase.POSTMATCH
	phase_timer = maxf(float(gm.get("postmatch_sec", 12.0)), 5.0)
	_intermission_elapsed = 0.0
	fight_banner_timer = 0.0
	for pid in players.keys():
		var p: PlayerCharacter = players[pid]
		if is_instance_valid(p):
			p.is_ready = p.is_bot
	rpc("rpc_match_phase", match_phase, phase_timer, match_winner_title, match_winner_subtitle, match_winner_color, false)
	lobby_updated.emit()

func request_class_change(new_class_id: String) -> void:
	if not ModConfigLoader.uses_classes() or not ModConfigLoader.classes.has(new_class_id):
		return
	if is_server:
		_server_apply_class_change(local_player_id, new_class_id)
	elif multiplayer.multiplayer_peer != null and multiplayer.multiplayer_peer.get_connection_status() == MultiplayerPeer.CONNECTION_CONNECTED:
		rpc_id(1, "rpc_request_class_change", new_class_id)

func _server_apply_class_change(pid: int, new_class_id: String) -> void:
	if not players.has(pid):
		return
	var p: PlayerCharacter = players[pid]
	if not is_instance_valid(p):
		return
	p.pending_class_id = new_class_id
	var cdef: Dictionary = ModConfigLoader.get_class_def(new_class_id)
	var cname: String = str(cdef.get("display_name", new_class_id.to_upper()))
	if match_phase == GameConstants.MatchPhase.LOBBY:
		p.apply_class_config(new_class_id)
		rpc("rpc_player_lobby_state", pid, p.team_id, p.class_id, p.is_ready)
		return
	if p.alive and p.carrying_flag_team == 0:
		_server_respawn_player(p)
		rpc("rpc_killfeed", "%s switched to %s" % [p.display_name, cname], Color(0.65, 0.88, 1.0))
	else:
		if pid == local_player_id:
			mod_toast.emit("Next spawn class: %s" % cname)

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
	if weapon_effects != null:
		weapon_effects.set_graphics_preset(ultra_2026)

func _init_world() -> void:
	arena = MapLoader.load_map(self, active_map_id)
	arena.set_graphics_preset(ultra_graphics)

	weapon_effects = WeaponEffects.new()
	weapon_effects.name = "WeaponEffects"
	add_child(weapon_effects)
	weapon_effects.set_graphics_preset(ultra_graphics)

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
	weapon_effects.set_graphics_preset(ultra_graphics)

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
	elif event.is_action_pressed("weapon_3"):
		_local_weapon_request = 3
	elif event.is_action_pressed("weapon_next") or event.is_action_pressed("weapon_prev"):
		var lp: PlayerCharacter = get_local_player()
		if lp != null and lp.loadout_weapons.size() > 1:
			var cur_idx: int = lp.loadout_weapons.find(lp.active_weapon)
			var step: int = 1 if event.is_action_pressed("weapon_next") else -1
			var next_idx: int = posmod(cur_idx + step, lp.loadout_weapons.size())
			_local_weapon_request = next_idx + 1

func _process(delta: float) -> void:
	if not _match_active or is_dedicated_server:
		return
	if fight_banner_timer > 0.0:
		fight_banner_timer = maxf(fight_banner_timer - delta, 0.0)
	if not is_server and match_phase != GameConstants.MatchPhase.LOBBY and match_phase != GameConstants.MatchPhase.WARMUP and not sudden_death and phase_timer > 0.0:
		phase_timer = maxf(phase_timer - delta, 0.0)

	# Gentle scenic drift on panoramic intermission / lobby camera
	if (match_phase == GameConstants.MatchPhase.LOBBY or match_phase == GameConstants.MatchPhase.POSTMATCH) and _intermission_cam != null and is_instance_valid(_intermission_cam) and arena != null:
		_intermission_cam_t += delta * 0.28
		var base_xf: Transform3D = arena.intermission_camera_xform
		if base_xf != Transform3D.IDENTITY:
			var sway: Vector3 = base_xf.basis.x * (sin(_intermission_cam_t) * 2.4) + Vector3(0.0, cos(_intermission_cam_t * 0.7) * 0.6, 0.0)
			var cam_pos: Vector3 = base_xf.origin + sway
			var look_pt := Vector3(0.0, 2.4, 0.0)
			_intermission_cam.global_transform = Transform3D(Basis.looking_at((look_pt - cam_pos).normalized(), Vector3.UP), cam_pos)

	var lp: PlayerCharacter = get_local_player()
	if lp != null and lp.alive:
		lp.yaw = _local_yaw
		lp.pitch = _local_pitch
		var can_zoom: bool = (match_phase == GameConstants.MatchPhase.LIVE or match_phase == GameConstants.MatchPhase.WARMUP)
		var zooming: bool = can_zoom and Input.is_action_pressed("zoom") and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED
		lp.update_local_camera(delta, ModConfigLoader.get_weapon(lp.active_weapon), zooming)

	# Keep carried CTF flags visually locked to their carriers
	if arena != null:
		for f in arena.flags:
			if f.state == CtfFlag.FlagState.CARRIED and players.has(f.carrier_id):
				var c: PlayerCharacter = players[f.carrier_id]
				if is_instance_valid(c) and c.alive:
					f.global_position = c.global_position + Vector3(0.0, 1.55, 0.0)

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

	if match_phase == GameConstants.MatchPhase.LOBBY:
		return

	if match_phase == GameConstants.MatchPhase.POSTMATCH:
		_intermission_elapsed += dt
		phase_timer -= dt
		_clock_sync_accum += dt
		if _clock_sync_accum >= 0.5:
			_clock_sync_accum = 0.0
			if multiplayer.get_peers().size() > 0:
				rpc("rpc_match_clock", phase_timer)
		if phase_timer <= 0.0:
			_server_begin_countdown()
		return

	if match_phase == GameConstants.MatchPhase.ENDING:
		# Q3 Intermission Delay: keep 3D world alive briefly so everyone sees the winning frag/cap!
		phase_timer -= dt
		if phase_timer <= 0.0:
			_server_enter_postmatch()
		return

	if match_phase == GameConstants.MatchPhase.COUNTDOWN:
		phase_timer -= dt
		var cur_sec: int = int(ceil(maxf(phase_timer, 0.0)))
		if cur_sec < _last_countdown_sec and cur_sec > 0:
			_last_countdown_sec = cur_sec
			rpc("rpc_play_global_sound", "grenade_tick")
		_clock_sync_accum += dt
		if _clock_sync_accum >= 0.25:
			_clock_sync_accum = 0.0
			if multiplayer.get_peers().size() > 0:
				rpc("rpc_match_clock", phase_timer)
		if phase_timer <= 0.0:
			_server_begin_live_match(true)
		return

	# MatchPhase.LIVE: Tick match clock & handle Sudden Death Overtime when tied!
	if match_phase == GameConstants.MatchPhase.LIVE:
		if not sudden_death:
			phase_timer -= dt
			_clock_sync_accum += dt
			if _clock_sync_accum >= 0.5:
				_clock_sync_accum = 0.0
				if multiplayer.get_peers().size() > 0:
					rpc("rpc_match_clock", phase_timer)
			if phase_timer <= 0.0:
				phase_timer = 0.0
				if _is_score_tied():
					sudden_death = true
					rpc("rpc_match_phase", match_phase, 0.0, "SUDDEN DEATH!", "Next score wins!", Color(1.0, 0.34, 0.22), true)
					rpc("rpc_play_global_sound", "flag_pickup")
					rpc("rpc_killfeed", "TIME EXPIRED TIED — SUDDEN DEATH OVERTIME!", Color(1.0, 0.42, 0.20))
				else:
					_server_queue_match_end("Time Limit Reached")
					return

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

		# Safety void catch: prevent ever getting trapped falling beneath any map or community mod
		if p.global_position.y < -18.0:
			if p.carrying_flag_team != 0 and arena != null:
				var carried_flag: CtfFlag = arena.get_flag(p.carrying_flag_team)
				p.carrying_flag_team = 0
				if carried_flag != null:
					carried_flag.set_home()
					rpc("rpc_flag_state", carried_flag.team_id, carried_flag.state, 0, carried_flag.global_position, 0.0)
					rpc("rpc_killfeed", "%s FLAG returned from the void!" % GameConstants.get_team_name(carried_flag.team_id), GameConstants.get_team_color(carried_flag.team_id))
			_server_respawn_player(p)
			continue

		# Authoritative pickup collection (also resupplies grenades on armor/supply pickups in class mods)
		for item in arena.pickups:
			if item.is_point_inside(p.global_position):
				var picked: bool = false
				var max_hp_cap: float = maxf(p.max_health * 1.5, GameConstants.OVERSTACK_HEALTH if not ModConfigLoader.uses_classes() else p.max_health)
				if item.kind == PickupItem.PickupKind.MEGA_HEALTH and p.health < max_hp_cap:
					p.health = minf(p.health + item.amount, max_hp_cap)
					picked = true
				elif item.kind == PickupItem.PickupKind.ARMOR:
					if p.armor < p.max_armor:
						p.armor = minf(p.armor + item.amount, p.max_armor)
						picked = true
					if ModConfigLoader.uses_classes() and not p.grenade_type.is_empty():
						var cdef_pk: Dictionary = ModConfigLoader.get_class_def(p.class_id)
						var max_g: int = int(cdef_pk.get("grenade_count", 3))
						if p.grenade_count < max_g:
							p.grenade_count = mini(p.grenade_count + 2, max_g)
							picked = true
				if picked:
					item.set_available(false)
					rpc("rpc_pickup_state", item.pickup_id, false)
					if int(pid) == local_player_id:
						AudioSynth.play_2d("pickup", -5.0)
					elif not p.is_bot:
						rpc_id(int(pid), "rpc_play_local_sound", "pickup")

		# Authoritative weapon firing (data-driven across hitscan, pellet_spread, projectile, grenade_bounce)
		if cmd.is_button_pressed(GameConstants.BTN_FIRE) and p.weapon_cooldown <= 0.0:
			_server_fire_weapon(p, cmd)

		# Authoritative primed hand grenade (hold G/F to prime ticking fuse, release to throw, or pop in hand!)
		_server_tick_player_grenade(p, cmd, dt)

	# 2b. Authoritative CTF Flags & Capture Pads
	if ModConfigLoader.is_ctf_mode() and not arena.flags.is_empty():
		_server_tick_ctf_flags(dt)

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
	var can_move: bool = (match_phase == GameConstants.MatchPhase.LIVE or match_phase == GameConstants.MatchPhase.WARMUP)
	if lp == null or not lp.alive or not can_move:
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
		var snd_id: String = str(wcfg.get("sound_fire", "rail_fire" if lp.active_weapon == GameConstants.WEAPON_RAILGUN else "rocket_fire"))
		AudioSynth.play_2d(snd_id, -4.0)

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
	cmd.set_button(GameConstants.BTN_GRENADE, Input.is_action_pressed("grenade"))

	if _local_weapon_request == 1:
		cmd.set_button(GameConstants.BTN_WEAPON_1, true)
		_local_weapon_request = 0
	elif _local_weapon_request == 2:
		cmd.set_button(GameConstants.BTN_WEAPON_2, true)
		_local_weapon_request = 0
	elif _local_weapon_request == 3:
		cmd.set_button(GameConstants.BTN_WEAPON_3, true)
		_local_weapon_request = 0

	return cmd

# ==============================================================================
# AUTHORITATIVE WEAPON DISPATCHER (DATA-DRIVEN FIRE MODES)
# ==============================================================================
func _can_damage_victim(shooter: PlayerCharacter, victim: PlayerCharacter) -> bool:
	if shooter == null or victim == null:
		return true
	if shooter.player_id == victim.player_id:
		return true
	if ModConfigLoader.is_team_mode() and shooter.team_id != GameConstants.TeamId.NONE and shooter.team_id == victim.team_id:
		return bool(ModConfigLoader.get_gamemode().get("friendly_fire", false))
	return true

func _server_fire_weapon(shooter: PlayerCharacter, cmd: PlayerInput) -> void:
	var cfg: Dictionary = ModConfigLoader.get_weapon(shooter.active_weapon)
	var fmode: String = str(cfg.get("fire_mode", "hitscan"))
	match fmode:
		"pellet_spread":
			_server_fire_pellet_spread(shooter, cmd, cfg)
		"projectile", "grenade_bounce":
			_server_fire_projectile(shooter, cmd, cfg)
		_:
			_server_fire_hitscan(shooter, cmd, cfg)

# ==============================================================================
# HITSCAN (RAILGUN / SNIPER RIFLE: PIERCING + REWIND + LIMB SEVER)
# ==============================================================================
func _server_fire_hitscan(shooter: PlayerCharacter, cmd: PlayerInput, cfg: Dictionary) -> void:
	shooter.weapon_cooldown = float(cfg.get("fire_cooldown", 1.35))
	var wname: String = str(cfg.get("display_name", "RAILGUN")).to_upper()

	var eye_pos: Vector3 = shooter.get_eye_position()
	var aim_dir: Vector3 = shooter.get_aim_direction().normalized()
	var max_range: float = float(cfg.get("range", 220.0))

	# 1. World geometry raycast
	var space: PhysicsDirectSpaceState3D = get_world_3d().direct_space_state
	var world_q := PhysicsRayQueryParameters3D.create(eye_pos, eye_pos + aim_dir * max_range, GameConstants.LAYER_WORLD)
	var world_hit: Dictionary = space.intersect_ray(world_q)
	var world_dist: float = max_range
	var beam_end: Vector3 = eye_pos + aim_dir * max_range
	if not world_hit.is_empty():
		beam_end = world_hit["position"]
		world_dist = eye_pos.distance_to(beam_end)

	# 2. Lag-compensated per-bone hitscan against rewound player hitboxes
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

	var muzzle_pos: Vector3 = eye_pos + aim_dir * 0.45 + Vector3(0.0, -0.1, 0.0)
	rpc("rpc_rail_beam", shooter.player_id, muzzle_pos, beam_end, shooter.active_weapon)

	if shooter.player_id == local_player_id and not is_dedicated_server:
		if shooter.viewmodel != null:
			shooter.viewmodel.trigger_recoil(float(cfg.get("recoil_kick", 0.24)))

	var base_damage: float = float(cfg.get("damage", 100.0))
	var is_instagib: bool = bool(cfg.get("instagib", false))
	var instagib_torso_explode: bool = bool(cfg.get("instagib_torso_explode", false))
	var knockback: float = float(cfg.get("knockback_force", 15.0))
	var ragdoll_impulse: float = float(cfg.get("ragdoll_impulse", 40.0))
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
		if victim == null or not victim.alive or not _can_damage_victim(shooter, victim):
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

			var tag: String = "%s INSTAGIB" % wname if force_gib else (
				"%s HEADSHOT" % wname if bone_id == GameConstants.BoneId.HEAD else (
					"%s SEVER (%s)" % [wname, bone_name.to_upper()] if severed_now else "%s (%s)" % [wname, bone_name.to_upper()]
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
# PELLET SPREAD (SINGLE & SUPER SHOTGUN: MULTI-RAY LAG-COMPENSATED SPREAD)
# ==============================================================================
func _server_fire_pellet_spread(shooter: PlayerCharacter, cmd: PlayerInput, cfg: Dictionary) -> void:
	shooter.weapon_cooldown = float(cfg.get("fire_cooldown", 0.65))
	var wname: String = str(cfg.get("display_name", "SHOTGUN")).to_upper()
	var pellets: int = clampi(int(cfg.get("pellet_count", 8)), 1, 24)
	var spread_rad: float = deg_to_rad(float(cfg.get("spread_deg", 4.5)))
	var dmg_per_pellet: float = float(cfg.get("damage_per_pellet", 7.5))
	var max_range: float = float(cfg.get("range", 70.0))
	var knockback: float = float(cfg.get("knockback_force", 6.0))
	var ragdoll_impulse: float = float(cfg.get("ragdoll_impulse", 24.0))

	var eye_pos: Vector3 = shooter.get_eye_position()
	var aim_dir: Vector3 = shooter.get_aim_direction().normalized()
	var up_ref: Vector3 = Vector3.UP if absf(aim_dir.y) < 0.94 else Vector3.RIGHT
	var right_v: Vector3 = aim_dir.cross(up_ref).normalized()
	var up_v: Vector3 = right_v.cross(aim_dir).normalized()

	var use_lag_comp: bool = bool(cfg.get("lag_compensated", true)) and not shooter.is_bot and shooter.player_id != local_player_id
	var max_rewind_ms: float = float(cfg.get("max_rewind_ms", 250.0))
	var query_tick: float = cmd.interp_tick if use_lag_comp else float(server_tick)

	var space: PhysicsDirectSpaceState3D = get_world_3d().direct_space_state
	var victim_totals: Dictionary = {} # vid -> { "dmg": float, "pos": Vector3, "bone_id": int, "dir": Vector3 }
	var tracer_ends: PackedVector3Array = PackedVector3Array()

	for i in range(pellets):
		var ring_frac: float = sqrt(float(i + 1) / float(pellets))
		var ang: float = float(i) * 2.39996 + float(server_tick % 31) * 0.21
		var sx: float = cos(ang) * spread_rad * ring_frac * _rng.randf_range(0.75, 1.1)
		var sy: float = sin(ang) * spread_rad * ring_frac * _rng.randf_range(0.75, 1.1)
		var pdir: Vector3 = (aim_dir + right_v * sx + up_v * sy).normalized()

		var wq := PhysicsRayQueryParameters3D.create(eye_pos, eye_pos + pdir * max_range, GameConstants.LAYER_WORLD)
		var whit: Dictionary = space.intersect_ray(wq)
		var wdist: float = max_range
		var end_pt: Vector3 = eye_pos + pdir * max_range
		if not whit.is_empty():
			end_pt = whit["position"]
			wdist = eye_pos.distance_to(end_pt)

		var phits: Array[Dictionary] = lag_comp.raycast_piercing(
			shooter.player_id, eye_pos, pdir, wdist, query_tick, server_tick, max_rewind_ms, 1
		)
		if not phits.is_empty():
			var h: Dictionary = phits[0]
			end_pt = h["hit_pos"]
			var vid: int = int(h["player_id"])
			var victim: PlayerCharacter = players.get(vid, null)
			if victim != null and victim.alive and _can_damage_victim(shooter, victim):
				if not victim_totals.has(vid):
					victim_totals[vid] = {"dmg": 0.0, "pos": end_pt, "bone_id": int(h["bone_id"]), "dir": pdir}
				victim_totals[vid]["dmg"] = float(victim_totals[vid]["dmg"]) + dmg_per_pellet
		tracer_ends.append(end_pt)

	var muzzle_pos: Vector3 = eye_pos + aim_dir * 0.45 + Vector3(0.0, -0.1, 0.0)
	var snd_id: String = str(cfg.get("sound_fire", "shotgun_fire"))
	rpc("rpc_pellet_tracers", shooter.player_id, muzzle_pos, tracer_ends, snd_id)

	if shooter.player_id == local_player_id and not is_dedicated_server:
		if shooter.viewmodel != null:
			shooter.viewmodel.trigger_recoil(float(cfg.get("recoil_kick", 0.22)))

	var any_hit: bool = false
	var any_kill: bool = false
	for vid in victim_totals.keys():
		var victim: PlayerCharacter = players.get(int(vid), null)
		if victim == null or not victim.alive:
			continue
		var info: Dictionary = victim_totals[vid]
		var total_dmg: float = float(info["dmg"])
		var hit_dir: Vector3 = info["dir"]
		var lethal: bool = _server_apply_damage(victim, total_dmg, hit_dir * knockback)
		any_hit = true
		if lethal:
			any_kill = true
			_server_handle_kill(
				shooter,
				victim,
				int(info["bone_id"]),
				info["pos"] as Vector3,
				hit_dir,
				ragdoll_impulse,
				-55.0,
				0.0,
				wname
			)
	if any_hit:
		_notify_hit_confirm(shooter.player_id, any_kill, any_kill, "shotgun")

# ==============================================================================
# PROJECTILES (ROCKET LAUNCHER, NAILGUN, GRENADE LAUNCHER & PRIMED HAND GRENADES)
# ==============================================================================
func _server_fire_projectile(shooter: PlayerCharacter, _cmd: PlayerInput, cfg: Dictionary) -> void:
	shooter.weapon_cooldown = float(cfg.get("fire_cooldown", 0.8))

	var eye_pos: Vector3 = shooter.get_eye_position()
	var aim_dir: Vector3 = shooter.get_aim_direction().normalized()
	var start_pos: Vector3 = eye_pos + aim_dir * 0.55
	var speed: float = float(cfg.get("projectile_speed", 31.0))
	var radius: float = float(cfg.get("projectile_radius", 0.16))
	var max_life: float = float(cfg.get("projectile_lifetime", 6.0))
	var proj_kind: String = str(cfg.get("projectile_kind", "rocket"))
	var grav: float = float(cfg.get("gravity", 19.0 if proj_kind == "grenade" else 0.0))
	var bounce: float = float(cfg.get("bounciness", 0.52))
	var snd_id: String = str(cfg.get("sound_fire", "rocket_fire"))

	_server_spawn_projectile_internal(
		shooter, start_pos, aim_dir, speed, radius, max_life, proj_kind, shooter.active_weapon, grav, bounce, snd_id, float(cfg.get("recoil_kick", 0.18))
	)

func _server_spawn_projectile_internal(
	shooter: PlayerCharacter,
	start_pos: Vector3,
	aim_dir: Vector3,
	speed: float,
	radius: float,
	max_life: float,
	proj_kind: String,
	source_weapon_id: String,
	grav: float,
	bounce: float,
	snd_id: String,
	recoil_kick: float
) -> void:
	var rocket_id: int = _next_rocket_id
	_next_rocket_id += 1

	var rocket := ProjectileRocket.new()
	rocket.name = "Proj_%d" % rocket_id
	add_child(rocket)
	rocket.setup(rocket_id, shooter.player_id, start_pos, aim_dir, speed, radius, max_life, true, proj_kind, source_weapon_id, grav, bounce)
	rocket.detonated.connect(_on_server_rocket_detonated)
	_active_rockets[rocket_id] = rocket

	if shooter.player_id == local_player_id and not is_dedicated_server:
		if recoil_kick > 0.0 and shooter.viewmodel != null:
			shooter.viewmodel.trigger_recoil(recoil_kick)
		if not snd_id.is_empty():
			AudioSynth.play_2d(snd_id, -4.0)
	elif shooter.rig != null and recoil_kick > 0.0:
		shooter.rig.trigger_world_fire_recoil(source_weapon_id)

	for peer_id in multiplayer.get_peers():
		rpc_id(peer_id, "rpc_spawn_rocket", rocket_id, shooter.player_id, start_pos, aim_dir, speed, radius, max_life, proj_kind, source_weapon_id, grav, bounce, snd_id)

func _server_tick_player_grenade(p: PlayerCharacter, cmd: PlayerInput, dt: float) -> void:
	if p.grenade_type.is_empty():
		return
	var gcfg: Dictionary = ModConfigLoader.get_grenade(p.grenade_type)
	if gcfg.is_empty():
		return
	var holding: bool = cmd.is_button_pressed(GameConstants.BTN_GRENADE)
	if holding and not p.grenade_priming and p.grenade_count > 0:
		p.grenade_priming = true
		p.grenade_fuse_total = float(gcfg.get("fuse_sec", 3.0))
		p.grenade_fuse_remaining = p.grenade_fuse_total
		p.grenade_last_tick_sec = int(ceil(p.grenade_fuse_remaining))
		if p.player_id == local_player_id and not is_dedicated_server:
			AudioSynth.play_2d("grenade_tick", -5.0, 1.0)
		elif not p.is_bot:
			rpc_id(p.player_id, "rpc_play_local_sound", "grenade_tick")
		return

	if not p.grenade_priming:
		return

	p.grenade_fuse_remaining -= dt
	var cur_sec: int = int(ceil(maxf(p.grenade_fuse_remaining, 0.0)))
	if cur_sec < p.grenade_last_tick_sec and cur_sec > 0:
		p.grenade_last_tick_sec = cur_sec
		var pitch_beep: float = 1.0 + float(3 - cur_sec) * 0.16
		if p.player_id == local_player_id and not is_dedicated_server:
			AudioSynth.play_2d("grenade_tick", -4.0, pitch_beep)
		elif not p.is_bot:
			rpc_id(p.player_id, "rpc_play_local_sound", "grenade_tick")

	if not holding or p.grenade_fuse_remaining <= 0.0:
		p.grenade_priming = false
		p.grenade_count = maxi(p.grenade_count - 1, 0)
		var gkind: String = str(gcfg.get("kind", "hand_frag"))
		if p.grenade_fuse_remaining <= 0.0:
			# Hand-held detonation (classic Q3F conc-jump trick!)
			var det_pos: Vector3 = p.global_position + Vector3(0.0, 0.65, 0.0)
			_server_detonate_config(p.player_id, -1, gkind, p.grenade_type, det_pos, Vector3.UP, -1, gcfg)
		else:
			var eye_pos: Vector3 = p.get_eye_position()
			var aim_dir: Vector3 = (p.get_aim_direction() + Vector3(0.0, 0.16, 0.0)).normalized()
			var start_pos: Vector3 = eye_pos + aim_dir * 0.45
			_server_spawn_projectile_internal(
				p,
				start_pos,
				aim_dir,
				float(gcfg.get("throw_speed", 17.0)),
				0.12,
				maxf(p.grenade_fuse_remaining, 0.05),
				gkind,
				p.grenade_type,
				float(gcfg.get("gravity", 19.0)),
				float(gcfg.get("bounciness", 0.5)),
				"grenade_launch",
				0.0
			)

func _on_server_rocket_detonated(
	rocket: ProjectileRocket,
	hit_pos: Vector3,
	hit_normal: Vector3,
	direct_victim_id: int
) -> void:
	_active_rockets.erase(rocket.rocket_id)
	var cfg: Dictionary = ModConfigLoader.get_grenade(rocket.weapon_id) if (rocket.kind == "hand_frag" or rocket.kind == "hand_conc") else ModConfigLoader.get_weapon(rocket.weapon_id)
	_server_detonate_config(rocket.owner_id, rocket.rocket_id, rocket.kind, rocket.weapon_id, hit_pos, hit_normal, direct_victim_id, cfg)

func _server_detonate_config(
	owner_id: int,
	rocket_id: int,
	proj_kind: String,
	source_id: String,
	hit_pos: Vector3,
	hit_normal: Vector3,
	direct_victim_id: int,
	cfg: Dictionary
) -> void:
	var shooter: PlayerCharacter = players.get(owner_id, null)
	var splash_radius: float = float(cfg.get("splash_radius", 4.2))
	var direct_dmg: float = float(cfg.get("direct_damage", cfg.get("splash_damage", 95.0)))
	var splash_dmg: float = float(cfg.get("splash_damage", 90.0))
	var min_splash: float = float(cfg.get("min_splash_damage", 12.0))
	var knockback: float = float(cfg.get("knockback_force", 16.0))
	var self_dmg_scale: float = float(cfg.get("self_damage_scale", 0.45))
	var self_kb_scale: float = float(cfg.get("self_knockback_scale", 1.32))
	var self_up_boost: float = float(cfg.get("self_vertical_boost", 2.4))
	var ragdoll_impulse: float = float(cfg.get("ragdoll_impulse", 36.0))
	var joint_break_radius: float = float(cfg.get("joint_break_radius", 2.6))
	var overkill_gib: float = float(cfg.get("overkill_gib_threshold", -35.0))
	var is_conc: bool = (proj_kind == "hand_conc")
	var is_nail: bool = (proj_kind == "nail")

	rpc("rpc_detonate_rocket", rocket_id, hit_pos, hit_normal, splash_radius, proj_kind, source_id)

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
		var is_self: bool = (victim.player_id == owner_id)

		if is_nail and not is_direct:
			continue
		if not is_direct and dist > splash_radius:
			continue
		if not is_self and not _can_damage_victim(shooter, victim):
			continue

		var falloff: float = 1.0 if (is_direct or splash_radius <= 0.01) else clampf(1.0 - (dist / splash_radius), 0.0, 1.0)
		var push_dir: Vector3 = delta_vec.normalized() if dist > 0.05 else Vector3.UP
		var push_vec: Vector3 = (push_dir + Vector3(0.0, 0.28, 0.0)).normalized() * (knockback * maxf(falloff, 0.35))

		if is_conc:
			# Q3F Concussion Grenade: massive conc-jump impulse + enemy dizziness, zero damage!
			if is_self:
				var horiz_aim: Vector3 = victim.get_aim_direction()
				horiz_aim.y = 0.0
				if horiz_aim.length_squared() > 0.01:
					horiz_aim = horiz_aim.normalized()
				var conc_vel: Vector3 = (push_dir * 0.55 + horiz_aim * 0.45 + Vector3(0.0, 0.62, 0.0)).normalized() * (knockback * self_kb_scale * maxf(falloff, 0.65))
				conc_vel.y += self_up_boost * maxf(falloff, 0.65)
				victim.velocity += conc_vel
				victim.was_on_floor = false
			else:
				victim.velocity += push_vec * 0.9
				victim.was_on_floor = false
				victim.concussed_timer = maxf(victim.concussed_timer, float(cfg.get("conc_duration_sec", 4.2)))
				any_enemy_hit = true
			continue

		var dmg: float = direct_dmg if is_direct else lerpf(min_splash, splash_dmg, falloff)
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
			var is_gib: bool = (not is_nail) and ((victim.health <= overkill_gib) or (dmg >= gib_dmg_thresh))
			var tag: String = "NAILGUN" if is_nail else (
				"FRAG GRENADE" if proj_kind == "hand_frag" else (
					"GRENADE LAUNCHER" if proj_kind == "grenade" else (
						"ROCKET GIB" if is_gib else ("DIRECT ROCKET" if is_direct else "ROCKET SPLASH")
					)
				)
			)
			_server_handle_kill(
				shooter,
				victim,
				GameConstants.BoneId.CHEST,
				hit_pos,
				push_dir,
				ragdoll_impulse,
				1.0 if is_gib else overkill_gib,
				0.0 if is_nail else joint_break_radius,
				tag
			)

	if any_enemy_hit and shooter != null:
		_notify_hit_confirm(shooter.player_id, any_enemy_kill, any_enemy_kill, proj_kind)

# ==============================================================================
# AUTHORITATIVE CTF FLAG OBJECTIVES
# ==============================================================================
func _server_tick_ctf_flags(dt: float) -> void:
	var return_sec: float = float(ModConfigLoader.get_gamemode().get("flag_return_sec", 25.0))
	var cap_pts: int = int(ModConfigLoader.get_gamemode().get("capture_points", 10))

	for flag in arena.flags:
		if flag.state == CtfFlag.FlagState.DROPPED:
			flag.return_timer -= dt
			if flag.return_timer <= 0.0:
				flag.set_home()
				rpc("rpc_flag_state", flag.team_id, flag.state, 0, flag.global_position, 0.0)
				rpc("rpc_killfeed", "%s FLAG automatically returned to base!" % GameConstants.get_team_name(flag.team_id), GameConstants.get_team_color(flag.team_id))

		elif flag.state == CtfFlag.FlagState.CARRIED:
			var carrier: PlayerCharacter = players.get(flag.carrier_id, null)
			if carrier == null or not is_instance_valid(carrier) or not carrier.alive:
				var drop_p: Vector3 = flag.global_position
				if carrier != null and is_instance_valid(carrier):
					drop_p = carrier.global_position + Vector3(0.0, 0.1, 0.0)
					carrier.carrying_flag_team = 0
				flag.set_dropped(drop_p, return_sec)
				rpc("rpc_flag_state", flag.team_id, flag.state, 0, flag.global_position, return_sec)
				rpc("rpc_killfeed", "%s FLAG was dropped!" % GameConstants.get_team_name(flag.team_id), GameConstants.get_team_color(flag.team_id))
			else:
				flag.global_position = carrier.global_position + Vector3(0.0, 1.55, 0.0)
				# Check capture at carrier's home capture pad!
				if arena.capture_zones.has(carrier.team_id):
					var cap_pos: Vector3 = arena.capture_zones[carrier.team_id] as Vector3
					var flat_d: float = Vector2(carrier.global_position.x - cap_pos.x, carrier.global_position.z - cap_pos.z).length()
					if flat_d <= 2.3 and absf(carrier.global_position.y - cap_pos.y) <= 2.2:
						team_scores[carrier.team_id] = int(team_scores.get(carrier.team_id, 0)) + cap_pts
						carrier.frags += 5
						carrier.carrying_flag_team = 0
						flag.set_home()
						rpc("rpc_flag_state", flag.team_id, flag.state, 0, flag.global_position, 0.0)
						rpc("rpc_team_scores", int(team_scores[GameConstants.TeamId.RED]), int(team_scores[GameConstants.TeamId.BLUE]))
						rpc("rpc_killfeed", "%s CAPTURED the %s FLAG! (+%d %s)" % [
							carrier.display_name,
							GameConstants.get_team_name(flag.team_id),
							cap_pts,
							GameConstants.get_team_name(carrier.team_id),
						], GameConstants.get_team_color(carrier.team_id))
						rpc("rpc_play_global_sound", "flag_capture")
						_server_check_win_conditions()
						continue

		# Check player touch for pickup (enemy) or return (friendly dropped)
		if flag.state != CtfFlag.FlagState.CARRIED:
			for pid in players.keys():
				var p: PlayerCharacter = players[pid]
				if not is_instance_valid(p) or not p.alive or p.team_id == GameConstants.TeamId.NONE:
					continue
				if not flag.is_point_inside(p.global_position):
					continue
				if p.team_id != flag.team_id and p.carrying_flag_team == 0:
					flag.set_carried(p.player_id)
					p.carrying_flag_team = flag.team_id
					rpc("rpc_flag_state", flag.team_id, flag.state, p.player_id, flag.global_position, 0.0)
					rpc("rpc_killfeed", "%s STOLE the %s FLAG!" % [p.display_name, GameConstants.get_team_name(flag.team_id)], GameConstants.get_team_color(p.team_id))
					rpc("rpc_play_global_sound", "flag_pickup")
					break
				elif p.team_id == flag.team_id and flag.state == CtfFlag.FlagState.DROPPED:
					flag.set_home()
					rpc("rpc_flag_state", flag.team_id, flag.state, 0, flag.global_position, 0.0)
					rpc("rpc_killfeed", "%s RETURNED the %s FLAG!" % [p.display_name, GameConstants.get_team_name(flag.team_id)], GameConstants.get_team_color(flag.team_id))
					rpc("rpc_play_global_sound", "flag_pickup")
					break

func _server_drop_player_flag(victim: PlayerCharacter) -> void:
	if victim.carrying_flag_team == 0 or arena == null:
		return
	var flag: CtfFlag = arena.get_flag(victim.carrying_flag_team)
	victim.carrying_flag_team = 0
	if flag != null and flag.state == CtfFlag.FlagState.CARRIED and flag.carrier_id == victim.player_id:
		var return_sec: float = float(ModConfigLoader.get_gamemode().get("flag_return_sec", 25.0))
		flag.set_dropped(victim.global_position + Vector3(0.0, 0.1, 0.0), return_sec)
		rpc("rpc_flag_state", flag.team_id, flag.state, 0, flag.global_position, return_sec)
		rpc("rpc_killfeed", "%s DROPPED the %s FLAG!" % [victim.display_name, GameConstants.get_team_name(flag.team_id)], GameConstants.get_team_color(flag.team_id))

func _server_apply_damage(victim: PlayerCharacter, amount: float, knockback_impulse: Vector3) -> bool:
	var absorb_ratio: float = victim.armor_absorb
	var armor_absorb: float = minf(victim.armor, amount * absorb_ratio)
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
	victim.respawn_timer = float(ModConfigLoader.get_gamemode().get("respawn_delay_sec", GameConstants.RESPAWN_DELAY_SEC))
	_server_drop_player_flag(victim)

	var is_self_kill: bool = (shooter == null or shooter.player_id == victim.player_id)
	if is_self_kill:
		victim.frags -= 1
	else:
		shooter.frags += 1
		if ModConfigLoader.is_team_mode() and not ModConfigLoader.is_ctf_mode() and shooter.team_id != GameConstants.TeamId.NONE:
			team_scores[shooter.team_id] = int(team_scores.get(shooter.team_id, 0)) + 1
			rpc("rpc_team_scores", int(team_scores[GameConstants.TeamId.RED]), int(team_scores[GameConstants.TeamId.BLUE]))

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
	_server_check_win_conditions()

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
func _assign_balanced_team() -> int:
	if not ModConfigLoader.is_team_mode():
		return GameConstants.TeamId.NONE
	var red_cnt: int = 0
	var blue_cnt: int = 0
	for pid in players.keys():
		var p: PlayerCharacter = players[pid]
		if is_instance_valid(p):
			if p.team_id == GameConstants.TeamId.RED:
				red_cnt += 1
			elif p.team_id == GameConstants.TeamId.BLUE:
				blue_cnt += 1
	return GameConstants.TeamId.RED if red_cnt <= blue_cnt else GameConstants.TeamId.BLUE

func _server_add_player(pid: int, pname: String, is_bot_flag: bool, profile_id: String, variant: String = "armored") -> void:
	var assigned_team: int = _assign_balanced_team()
	var assigned_class: String = ""
	var color_idx: int = absi(pid) % PLAYER_PALETTE.size()
	var color: Color = GameConstants.get_team_color(assigned_team) if assigned_team != GameConstants.TeamId.NONE else PLAYER_PALETTE[color_idx]
	var chosen_variant: String = variant

	if ModConfigLoader.uses_classes():
		assigned_class = str(ModConfigLoader.get_gamemode().get("default_class", "soldier"))

	if is_bot_flag and not profile_id.is_empty():
		var bcfg: Dictionary = ModConfigLoader.get_bot(profile_id)
		chosen_variant = str(bcfg.get("variant", chosen_variant))
		if bcfg.has("class_id") and ModConfigLoader.uses_classes():
			assigned_class = str(bcfg["class_id"])
		if assigned_team == GameConstants.TeamId.NONE and bcfg.has("accent_color") and bcfg["accent_color"] is Array:
			var arr: Array = bcfg["accent_color"]
			if arr.size() >= 3:
				color = Color(float(arr[0]), float(arr[1]), float(arr[2]))

	var spawn_xform: Transform3D = _pick_best_spawn_point(assigned_team)
	_spawn_player_node(pid, pname, is_bot_flag, color, profile_id, spawn_xform, chosen_variant, assigned_team, assigned_class)

	if is_bot_flag:
		(players[pid] as PlayerCharacter).is_ready = true
		var ctrl := BotController.new(players[pid], profile_id)
		bots[pid] = ctrl

	for peer_id in multiplayer.get_peers():
		rpc_id(peer_id, "rpc_player_joined", pid, pname, is_bot_flag, color, spawn_xform, chosen_variant, assigned_team, assigned_class)
	lobby_updated.emit()

func _server_remove_player(pid: int) -> void:
	bots.erase(pid)
	_client_input_queues.erase(pid)
	_last_client_input.erase(pid)
	if players.has(pid):
		if is_instance_valid(players[pid]):
			_server_drop_player_flag(players[pid])
			players[pid].queue_free()
		players.erase(pid)
	for peer_id in multiplayer.get_peers():
		rpc_id(peer_id, "rpc_player_left", pid)
	lobby_updated.emit()

func _server_respawn_player(p: PlayerCharacter) -> void:
	var sp: Transform3D = _pick_best_spawn_point(p.team_id)
	p.spawn_at(sp)
	if p.player_id == local_player_id:
		_local_yaw = p.yaw
		_local_pitch = 0.0
	rpc("rpc_player_respawned", p.player_id, sp, p.class_id)

func _spawn_player_node(
	pid: int,
	pname: String,
	is_bot_flag: bool,
	color: Color,
	profile_id: String,
	spawn_xform: Transform3D,
	variant: String = "armored",
	assigned_team: int = GameConstants.TeamId.NONE,
	assigned_class: String = ""
) -> void:
	if players.has(pid) and is_instance_valid(players[pid]):
		players[pid].queue_free()

	var is_local: bool = (pid == local_player_id) and (not is_dedicated_server)
	var p := PlayerCharacter.new()
	add_child(p)
	p.setup(pid, pname, is_bot_flag, is_local, is_server, color, profile_id, variant, assigned_team, assigned_class)
	p.spawn_at(spawn_xform)
	if p.rig != null:
		p.rig.set_debug_hitboxes_visible(_debug_hitboxes)
	players[pid] = p

	if is_local:
		_local_yaw = p.yaw
		_local_pitch = 0.0

func _pick_best_spawn_point(team_id: int = GameConstants.TeamId.NONE) -> Transform3D:
	if arena == null or arena.spawn_points.is_empty():
		return Transform3D(Basis.IDENTITY, Vector3(0.0, 1.0, 0.0))

	var pool: Array = arena.spawn_points
	if team_id != GameConstants.TeamId.NONE and arena.team_spawn_points.has(team_id):
		var t_pool: Array = arena.team_spawn_points[team_id]
		if not t_pool.is_empty():
			pool = t_pool

	var best_sp: Transform3D = pool[0]
	var best_min_dist: float = -1.0
	for sp in pool:
		var sp_xf: Transform3D = sp
		var min_d: float = 999.0
		for pid in players.keys():
			var p: PlayerCharacter = players[pid]
			if is_instance_valid(p) and p.alive:
				min_d = minf(min_d, sp_xf.origin.distance_to(p.global_position))
		min_d += _rng.randf_range(0.0, 2.5)
		if min_d > best_min_dist:
			best_min_dist = min_d
			best_sp = sp_xf
	return best_sp

# ==============================================================================
# MULTIPLAYER SIGNALS
# ==============================================================================
func _on_peer_connected(peer_id: int) -> void:
	if not is_server:
		return
	print("[QuankFree] Peer connected: %d" % peer_id)
	rpc_id(peer_id, "rpc_sync_mod_configs", ModConfigLoader.export_synced_payload())
	rpc_id(peer_id, "rpc_team_scores", int(team_scores[GameConstants.TeamId.RED]), int(team_scores[GameConstants.TeamId.BLUE]))
	for pid in players.keys():
		var p: PlayerCharacter = players[pid]
		if is_instance_valid(p):
			var xf := Transform3D(Basis(Vector3.UP, p.yaw), p.global_position)
			rpc_id(peer_id, "rpc_player_joined", p.player_id, p.display_name, p.is_bot, p.accent_color, xf, p.character_variant, p.team_id, p.class_id)
			if not p.alive:
				rpc_id(peer_id, "rpc_force_dead", p.player_id)
	for item in arena.pickups:
		rpc_id(peer_id, "rpc_pickup_state", item.pickup_id, item.is_available)
	for flag in arena.flags:
		rpc_id(peer_id, "rpc_flag_state", flag.team_id, flag.state, flag.carrier_id, flag.global_position, flag.return_timer)
	rpc_id(peer_id, "rpc_match_phase", match_phase, phase_timer, match_winner_title, match_winner_subtitle, match_winner_color, sudden_death)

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

@rpc("any_peer", "call_remote", "reliable")
func rpc_request_class_change(new_class_id: String) -> void:
	if not is_server:
		return
	var sender: int = multiplayer.get_remote_sender_id()
	if ModConfigLoader.uses_classes() and ModConfigLoader.classes.has(new_class_id):
		_server_apply_class_change(sender, new_class_id)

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
func rpc_player_joined(
	pid: int,
	pname: String,
	is_bot_flag: bool,
	color: Color,
	spawn_xform: Transform3D,
	variant: String,
	assigned_team: int = GameConstants.TeamId.NONE,
	assigned_class: String = ""
) -> void:
	_spawn_player_node(pid, pname, is_bot_flag, color, "", spawn_xform, variant, assigned_team, assigned_class)
	if players.has(pid):
		(players[pid] as PlayerCharacter).is_ready = is_bot_flag
	lobby_updated.emit()

@rpc("authority", "call_remote", "reliable")
func rpc_player_left(pid: int) -> void:
	if players.has(pid):
		if is_instance_valid(players[pid]):
			players[pid].queue_free()
		players.erase(pid)
	lobby_updated.emit()

@rpc("authority", "call_remote", "reliable")
func rpc_force_dead(pid: int) -> void:
	if players.has(pid):
		(players[pid] as PlayerCharacter).set_dead_state()

@rpc("authority", "call_remote", "reliable")
func rpc_player_respawned(pid: int, spawn_xform: Transform3D, new_class_id: String = "") -> void:
	if players.has(pid):
		var p: PlayerCharacter = players[pid]
		if not new_class_id.is_empty():
			p.pending_class_id = new_class_id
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
		if r.size() >= 25:
			p.team_id = int(r[18])
			var snap_cid: String = str(r[19])
			if snap_cid != p.class_id and not snap_cid.is_empty():
				p.apply_class_config(snap_cid)
			p.grenade_count = int(r[20])
			p.carrying_flag_team = int(r[21])
			p.concussed_timer = float(r[22])
			p.grenade_priming = bool(r[23])
			p.grenade_fuse_remaining = float(r[24])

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
func rpc_rail_beam(shooter_id: int, start_pos: Vector3, end_pos: Vector3, weapon_id: String = GameConstants.WEAPON_RAILGUN) -> void:
	if DisplayServer.get_name() == "headless":
		return
	var cfg: Dictionary = ModConfigLoader.get_weapon(weapon_id)
	var b_arr: Array = cfg.get("beam_color", [0.22, 0.88, 1.0])
	var c_arr: Array = cfg.get("beam_core_color", [0.92, 0.98, 1.0])
	var spiral_col := Color(float(b_arr[0]), float(b_arr[1]), float(b_arr[2]))
	var core_col := Color(float(c_arr[0]), float(c_arr[1]), float(c_arr[2]))
	var life: float = float(cfg.get("beam_lifetime", 0.65))
	var rad: float = float(cfg.get("beam_spiral_radius", 0.11))
	var snd_id: String = str(cfg.get("sound_fire", "rail_fire"))

	weapon_effects.spawn_rail_beam(start_pos, end_pos, core_col, spiral_col, life, rad, cfg.get("effects", {}))
	if shooter_id == local_player_id:
		if is_server:
			AudioSynth.play_2d(snd_id, -4.0)
	else:
		AudioSynth.play_3d(snd_id, start_pos, self, -2.0)
		var sh: PlayerCharacter = players.get(shooter_id, null)
		if sh != null and sh.rig != null:
			sh.rig.trigger_world_fire_recoil(weapon_id)

@rpc("authority", "call_local", "reliable")
func rpc_pellet_tracers(shooter_id: int, start_pos: Vector3, end_points: PackedVector3Array, snd_id: String = "shotgun_fire") -> void:
	if DisplayServer.get_name() == "headless":
		return
	weapon_effects.spawn_pellet_tracers(start_pos, end_points)
	if shooter_id == local_player_id:
		if is_server:
			AudioSynth.play_2d(snd_id, -4.0)
	else:
		AudioSynth.play_3d(snd_id, start_pos, self, -2.0)
		var sh: PlayerCharacter = players.get(shooter_id, null)
		if sh != null and sh.rig != null:
			sh.rig.trigger_world_fire_recoil(sh.active_weapon)

@rpc("authority", "call_remote", "reliable")
func rpc_spawn_rocket(
	rocket_id: int,
	shooter_id: int,
	start_pos: Vector3,
	dir: Vector3,
	speed: float,
	radius: float,
	max_life: float,
	proj_kind: String = "rocket",
	source_weapon_id: String = GameConstants.WEAPON_ROCKET,
	grav: float = 0.0,
	bounce: float = 0.5,
	snd_id: String = "rocket_fire"
) -> void:
	if DisplayServer.get_name() == "headless":
		return
	var rocket := ProjectileRocket.new()
	rocket.name = "ClientProj_%d" % rocket_id
	add_child(rocket)
	rocket.setup(rocket_id, shooter_id, start_pos, dir, speed, radius, max_life, false, proj_kind, source_weapon_id, grav, bounce)
	_active_rockets[rocket_id] = rocket
	if shooter_id != local_player_id:
		AudioSynth.play_3d(snd_id, start_pos, self, -3.0)
		var sh: PlayerCharacter = players.get(shooter_id, null)
		if sh != null and sh.rig != null:
			sh.rig.trigger_world_fire_recoil(source_weapon_id)

@rpc("authority", "call_local", "reliable")
func rpc_detonate_rocket(
	rocket_id: int,
	hit_pos: Vector3,
	hit_normal: Vector3,
	splash_radius: float,
	proj_kind: String = "rocket",
	source_id: String = GameConstants.WEAPON_ROCKET
) -> void:
	if _active_rockets.has(rocket_id):
		var r: ProjectileRocket = _active_rockets[rocket_id]
		_active_rockets.erase(rocket_id)
		if is_instance_valid(r):
			r.queue_free()
	if DisplayServer.get_name() == "headless":
		return
	if proj_kind == "nail":
		weapon_effects.spawn_sever_sparks(hit_pos, hit_normal, Color(0.35, 1.0, 0.62))
		return
	if proj_kind == "hand_conc":
		weapon_effects.spawn_conc_wave(hit_pos, splash_radius)
		AudioSynth.play_3d("conc_explode", hit_pos, self, -1.0)
		var lp_c: PlayerCharacter = get_local_player()
		if lp_c != null and lp_c.alive and lp_c.global_position.distance_to(hit_pos) < splash_radius * 2.5:
			lp_c.add_camera_shake(0.55)
		return

	var cfg: Dictionary = ModConfigLoader.get_grenade(source_id) if proj_kind == "hand_frag" else ModConfigLoader.get_weapon(source_id)
	var ec: Array = cfg.get("explosion_color", [1.0, 0.45, 0.12])
	var col := Color(float(ec[0]), float(ec[1]), float(ec[2]))
	weapon_effects.spawn_explosion(hit_pos, splash_radius, col, hit_normal, cfg.get("effects", {}))
	AudioSynth.play_3d("rocket_explode", hit_pos, self, -1.0)
	var lp: PlayerCharacter = get_local_player()
	if lp != null and lp.alive:
		var dist: float = lp.global_position.distance_to(hit_pos)
		var shake_range: float = splash_radius * 3.4
		if dist < shake_range:
			lp.add_camera_shake(clampf(1.0 - (dist / shake_range), 0.15, 1.0) * 0.85)

@rpc("authority", "call_local", "reliable")
func rpc_team_scores(red_score: int, blue_score: int) -> void:
	team_scores[GameConstants.TeamId.RED] = red_score
	team_scores[GameConstants.TeamId.BLUE] = blue_score

@rpc("authority", "call_local", "reliable")
func rpc_flag_state(flag_team_id: int, new_state: int, carrier_id: int, pos: Vector3, return_t: float) -> void:
	if arena == null:
		return
	var flag: CtfFlag = arena.get_flag(flag_team_id)
	if flag == null:
		return
	if new_state == CtfFlag.FlagState.HOME:
		flag.set_home()
	elif new_state == CtfFlag.FlagState.CARRIED:
		flag.set_carried(carrier_id)
		flag.global_position = pos
	else:
		flag.set_dropped(pos, return_t)

@rpc("authority", "call_local", "unreliable")
func rpc_play_global_sound(sound_id: String) -> void:
	AudioSynth.play_2d(sound_id, -3.5)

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

@rpc("authority", "call_local", "reliable")
func rpc_match_phase(
	new_phase: int,
	timer_sec: float,
	winner_title: String,
	winner_subtitle: String,
	winner_color: Color,
	is_sudden_death: bool = false
) -> void:
	match_phase = new_phase
	phase_timer = timer_sec
	sudden_death = is_sudden_death
	if new_phase == GameConstants.MatchPhase.LIVE and (winner_title == "FIGHT!" or winner_title == "SUDDEN DEATH!"):
		fight_banner_timer = 2.0
	elif new_phase != GameConstants.MatchPhase.LIVE:
		fight_banner_timer = 0.0
	match_winner_title = winner_title
	match_winner_subtitle = winner_subtitle
	match_winner_color = winner_color
	var use_scenic: bool = (new_phase == GameConstants.MatchPhase.LOBBY or new_phase == GameConstants.MatchPhase.POSTMATCH)
	_set_scenic_camera_active(use_scenic)
	match_phase_changed.emit(new_phase, winner_title, winner_subtitle)

@rpc("authority", "call_remote", "unreliable")
func rpc_match_clock(timer_sec: float) -> void:
	phase_timer = timer_sec

@rpc("authority", "call_local", "reliable")
func rpc_player_lobby_state(pid: int, new_team: int, new_class: String, ready_flag: bool) -> void:
	if players.has(pid):
		var p: PlayerCharacter = players[pid]
		if is_instance_valid(p):
			if new_team != p.team_id:
				p.set_team(new_team)
			if not new_class.is_empty() and new_class != p.class_id:
				p.apply_class_config(new_class)
			p.is_ready = ready_flag
	lobby_updated.emit()

@rpc("any_peer", "call_remote", "reliable")
func rpc_toggle_ready() -> void:
	if not is_server:
		return
	if match_phase != GameConstants.MatchPhase.LOBBY and match_phase != GameConstants.MatchPhase.POSTMATCH:
		return
	_server_toggle_player_ready(multiplayer.get_remote_sender_id())

@rpc("any_peer", "call_remote", "reliable")
func rpc_request_team_change(new_team_id: int) -> void:
	if not is_server or not ModConfigLoader.is_team_mode():
		return
	if new_team_id == GameConstants.TeamId.RED or new_team_id == GameConstants.TeamId.BLUE:
		_server_apply_team_change(multiplayer.get_remote_sender_id(), new_team_id)
