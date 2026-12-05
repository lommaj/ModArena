class_name PlayerCharacter
extends CharacterBody3D

# Authoritative / Client-Predicted / Remote-Interpolated Arena FPS Player Character.
# Both human players and bots drive this class through identical PlayerInput frames at 128Hz.

var player_id: int = 0
var display_name: String = "Player"
var is_bot: bool = false
var bot_profile_id: String = ""
var is_local_player: bool = false
var is_server_sim: bool = false
var accent_color: Color = Color(0.22, 0.85, 1.0)
var character_variant: String = "armored"
var team_id: int = GameConstants.TeamId.NONE
var class_id: String = ""
var pending_class_id: String = ""
var is_ready: bool = false

# Authoritative gameplay state
var alive: bool = true
var max_health: float = GameConstants.MAX_HEALTH
var max_armor: float = GameConstants.MAX_ARMOR
var armor_absorb: float = 0.66
var speed_scale: float = 1.0
var health: float = GameConstants.MAX_HEALTH
var armor: float = 0.0
var frags: int = 0
var deaths: int = 0
var ping_ms: int = 0
var loadout_weapons: PackedStringArray = PackedStringArray([GameConstants.WEAPON_RAILGUN, GameConstants.WEAPON_ROCKET])
var active_weapon: String = GameConstants.WEAPON_RAILGUN
var weapon_cooldown: float = 0.0
var grenade_type: String = ""
var grenade_count: int = 0
var grenade_priming: bool = false
var grenade_fuse_remaining: float = 0.0
var grenade_fuse_total: float = 3.0
var grenade_last_tick_sec: int = 0
var concussed_timer: float = 0.0
var carrying_flag_team: int = 0
var severed_mask: int = 0
var respawn_timer: float = 0.0

# Movement & orientation state
var yaw: float = 0.0
var pitch: float = 0.0
var is_crouching: bool = false
var was_on_floor: bool = false
var jump_buffer_remaining: int = 0
var jump_pad_cooldown: float = 0.0
var last_processed_input_tick: int = 0
var horizontal_speed: float = 0.0
var is_ramp_sliding: bool = false
var last_alive_velocity: Vector3 = Vector3.ZERO

# Client-side prediction & reconciliation buffers (local player only)
var pending_inputs: Array[PlayerInput] = []
var predicted_states: Dictionary = {} # tick -> { "pos": Vector3, "vel": Vector3 }
var reconciliation_count: int = 0
var last_prediction_error: float = 0.0
var _cam_error_offset: Vector3 = Vector3.ZERO
var _crouch_alpha: float = 0.0

# Remote snapshot interpolation buffer (non-local players on client)
var _remote_snapshots: Array[Dictionary] = []

# Nodes
var collision_shape: CollisionShape3D
var capsule: CapsuleShape3D
var rig: HumanoidRig
var overhead_tag: Label3D
var camera_pivot: Node3D
var camera: Camera3D
var viewmodel_layer: CanvasLayer
var viewmodel_camera: Camera3D
var viewmodel: Viewmodel
var base_fov: float = 105.0
var zoom_fov: float = 42.0
var zoom_alpha: float = 0.0
var _cam_shake_trauma: float = 0.0
var _shake_time: float = 0.0

func get_player_id() -> int:
	return player_id

func setup(
	pid: int,
	pname: String,
	bot_flag: bool,
	local_flag: bool,
	server_flag: bool,
	color: Color,
	profile_id: String = "",
	variant: String = "armored",
	assigned_team: int = GameConstants.TeamId.NONE,
	assigned_class: String = ""
) -> void:
	player_id = pid
	display_name = pname
	is_bot = bot_flag
	is_local_player = local_flag
	is_server_sim = server_flag
	team_id = assigned_team
	accent_color = GameConstants.get_team_color(team_id) if team_id != GameConstants.TeamId.NONE else color
	bot_profile_id = profile_id
	character_variant = variant if not variant.is_empty() else "armored"
	class_id = assigned_class
	pending_class_id = assigned_class
	if ModConfigLoader.uses_classes():
		var cdef: Dictionary = ModConfigLoader.get_class_def(class_id)
		if not cdef.is_empty():
			class_id = str(cdef.get("id", class_id))
			pending_class_id = class_id
			var cvar: String = str(cdef.get("variant", ""))
			if not cvar.is_empty():
				character_variant = cvar

	name = "Player_%d" % pid
	add_to_group("players")

	collision_layer = GameConstants.LAYER_PLAYER
	collision_mask = GameConstants.LAYER_WORLD | GameConstants.LAYER_PLAYER

	capsule = CapsuleShape3D.new()
	capsule.radius = GameConstants.PLAYER_RADIUS
	capsule.height = GameConstants.PLAYER_STAND_HEIGHT
	collision_shape = CollisionShape3D.new()
	collision_shape.shape = capsule
	collision_shape.position = Vector3(0.0, GameConstants.PLAYER_STAND_HEIGHT * 0.5, 0.0)
	add_child(collision_shape)

	rig = HumanoidRig.new()
	rig.name = "HumanoidRig"
	add_child(rig)
	var build_visuals: bool = (DisplayServer.get_name() != "headless")
	rig.setup(accent_color, build_visuals, player_id, GameConstants.DEFAULT_RIG_ID, character_variant)
	if is_local_player and build_visuals:
		rig.set_first_person_hidden(true)
	elif build_visuals:
		overhead_tag = Label3D.new()
		overhead_tag.name = "OverheadTeamTag"
		overhead_tag.position = Vector3(0.0, 2.68, 0.0)
		overhead_tag.billboard = BaseMaterial3D.BILLBOARD_ENABLED
		overhead_tag.fixed_size = true
		overhead_tag.pixel_size = 0.00145
		overhead_tag.font_size = 34
		overhead_tag.outline_size = 14
		overhead_tag.outline_modulate = Color(0.03, 0.04, 0.06, 0.95)
		overhead_tag.no_depth_test = false
		overhead_tag.shaded = false
		overhead_tag.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		overhead_tag.visibility_range_end = 120.0
		add_child(overhead_tag)
		_refresh_overhead_tag()

	camera_pivot = Node3D.new()
	camera_pivot.name = "CameraPivot"
	camera_pivot.position = Vector3(0.0, GameConstants.PLAYER_EYE_STAND, 0.0)
	add_child(camera_pivot)

	if is_local_player and DisplayServer.get_name() != "headless":
		camera = Camera3D.new()
		camera.name = "FirstPersonCamera"
		camera.fov = 105.0
		camera.near = 0.05
		camera.far = 350.0
		# Exclude dedicated viewmodel layer (layer 2) from wide-FOV world camera
		camera.cull_mask = 0xFFFFF & ~Viewmodel.VIEWMODEL_RENDER_LAYER
		camera.current = true
		camera_pivot.add_child(camera)

		viewmodel = Viewmodel.new()
		viewmodel.name = "Viewmodel"
		camera.add_child(viewmodel)
		viewmodel.set_variant(character_variant)

		# Dedicated 56-deg FOV transparent SubViewport overlay sharing the same World3D lighting
		# Eliminates wide-FOV vanishing-point stretch and prevents weapon clipping into walls
		viewmodel_layer = CanvasLayer.new()
		viewmodel_layer.name = "ViewmodelOverlay"
		viewmodel_layer.layer = 1
		add_child(viewmodel_layer)

		var svc := SubViewportContainer.new()
		svc.set_anchors_preset(Control.PRESET_FULL_RECT)
		svc.stretch = true
		svc.mouse_filter = Control.MOUSE_FILTER_IGNORE
		viewmodel_layer.add_child(svc)

		var svp := SubViewport.new()
		svp.transparent_bg = true
		svp.own_world_3d = false
		svp.handle_input_locally = false
		svp.msaa_3d = Viewport.MSAA_DISABLED
		svp.scaling_3d_scale = 0.75
		svp.render_target_update_mode = SubViewport.UPDATE_ALWAYS
		svc.add_child(svp)

		# Lightweight dedicated Environment so the full-screen viewmodel SubViewport
		# never re-runs SDFGI, SSIL, SSR, SSAO, or Volumetric Fog a second time per frame!
		var vm_env := Environment.new()
		vm_env.background_mode = Environment.BG_CLEAR_COLOR
		vm_env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
		vm_env.ambient_light_color = Color(0.88, 0.90, 0.96)
		vm_env.ambient_light_energy = 0.65
		vm_env.tonemap_mode = Environment.TONE_MAPPER_ACES
		vm_env.tonemap_exposure = 1.08
		vm_env.sdfgi_enabled = false
		vm_env.ssil_enabled = false
		vm_env.ssr_enabled = false
		vm_env.ssao_enabled = false
		vm_env.volumetric_fog_enabled = false
		vm_env.glow_enabled = false

		viewmodel_camera = Camera3D.new()
		viewmodel_camera.name = "ViewmodelCamera"
		viewmodel_camera.fov = 56.0
		viewmodel_camera.near = 0.02
		viewmodel_camera.far = 12.0
		viewmodel_camera.cull_mask = Viewmodel.VIEWMODEL_RENDER_LAYER
		viewmodel_camera.environment = vm_env
		viewmodel_camera.current = true
		svp.add_child(viewmodel_camera)

func get_eye_position() -> Vector3:
	var eye_h: float = lerpf(GameConstants.PLAYER_EYE_STAND, GameConstants.PLAYER_EYE_CROUCH, _crouch_alpha)
	return global_position + Vector3(0.0, eye_h, 0.0)

func get_aim_direction() -> Vector3:
	var b := Basis(Vector3.UP, yaw) * Basis(Vector3.RIGHT, pitch)
	return -b.z

func get_hitbox_world_transforms() -> Array[Transform3D]:
	return rig.get_bone_hitbox_world_transforms()

func set_team(new_team_id: int) -> void:
	team_id = new_team_id
	if team_id != GameConstants.TeamId.NONE:
		accent_color = GameConstants.get_team_color(team_id)
		if rig != null:
			rig.set_accent_color(accent_color)
	_refresh_overhead_tag()

func _refresh_overhead_tag() -> void:
	if overhead_tag == null or not is_instance_valid(overhead_tag):
		return
	var col: Color = GameConstants.get_team_color(team_id) if team_id != GameConstants.TeamId.NONE else accent_color
	overhead_tag.modulate = col.lerp(Color.WHITE, 0.22)
	var parts: PackedStringArray = []
	if team_id != GameConstants.TeamId.NONE:
		parts.append("[%s]" % GameConstants.get_team_name(team_id))
	parts.append(display_name)
	if ModConfigLoader.uses_classes() and not class_id.is_empty():
		var cdef: Dictionary = ModConfigLoader.get_class_def(class_id)
		var cname: String = str(cdef.get("display_name", class_id.capitalize()))
		parts.append("(%s)" % cname)
	overhead_tag.text = "%s\n▼" % " ".join(parts)

func apply_class_config(new_class_id: String = "") -> void:
	if not ModConfigLoader.uses_classes():
		class_id = ""
		max_health = GameConstants.MAX_HEALTH
		max_armor = GameConstants.MAX_ARMOR
		armor_absorb = 0.66
		speed_scale = 1.0
		var gm: Dictionary = ModConfigLoader.get_gamemode()
		var sw: Array = gm.get("spawn_weapons", [GameConstants.WEAPON_RAILGUN, GameConstants.WEAPON_ROCKET])
		loadout_weapons = PackedStringArray()
		for w in sw:
			loadout_weapons.append(str(w))
		if loadout_weapons.is_empty():
			loadout_weapons = PackedStringArray([GameConstants.WEAPON_RAILGUN, GameConstants.WEAPON_ROCKET])
		grenade_type = ""
		grenade_count = 0
		return

	var target_cid: String = new_class_id if not new_class_id.is_empty() else (pending_class_id if not pending_class_id.is_empty() else class_id)
	var cdef: Dictionary = ModConfigLoader.get_class_def(target_cid)
	if cdef.is_empty():
		return
	class_id = str(cdef.get("id", target_cid))
	pending_class_id = class_id
	max_health = float(cdef.get("max_health", 100.0))
	max_armor = float(cdef.get("max_armor", 100.0))
	armor_absorb = clampf(float(cdef.get("armor_absorb", 0.60)), 0.1, 0.85)
	speed_scale = clampf(float(cdef.get("speed_scale", 1.0)), 0.5, 1.8)
	loadout_weapons = PackedStringArray()
	for w in (cdef.get("weapons", []) as Array):
		loadout_weapons.append(str(w))
	if loadout_weapons.is_empty():
		loadout_weapons = PackedStringArray([GameConstants.WEAPON_RAILGUN, GameConstants.WEAPON_ROCKET])
	grenade_type = str(cdef.get("grenade", ""))
	grenade_count = int(cdef.get("grenade_count", 0))
	var new_var: String = str(cdef.get("variant", character_variant))
	if not new_var.is_empty() and new_var != character_variant:
		character_variant = new_var
		if viewmodel != null:
			viewmodel.set_variant(character_variant)
	_refresh_overhead_tag()

func spawn_at(spawn_xform: Transform3D) -> void:
	apply_class_config(pending_class_id)
	var gm: Dictionary = ModConfigLoader.get_gamemode()
	var cdef: Dictionary = ModConfigLoader.get_class_def(class_id) if ModConfigLoader.uses_classes() else {}

	alive = true
	health = max_health if ModConfigLoader.uses_classes() else float(gm.get("spawn_health", GameConstants.MAX_HEALTH))
	armor = float(cdef.get("spawn_armor", 50.0)) if ModConfigLoader.uses_classes() else float(gm.get("spawn_armor", 25.0))
	weapon_cooldown = 0.0
	active_weapon = loadout_weapons[0] if not loadout_weapons.is_empty() else GameConstants.WEAPON_RAILGUN
	grenade_priming = false
	grenade_fuse_remaining = 0.0
	concussed_timer = 0.0
	carrying_flag_team = 0
	severed_mask = 0
	respawn_timer = 0.0
	velocity = Vector3.ZERO
	jump_buffer_remaining = 0
	jump_pad_cooldown = 0.0
	is_crouching = false
	_crouch_alpha = 0.0
	pending_inputs.clear()
	predicted_states.clear()
	_remote_snapshots.clear()

	global_position = spawn_xform.origin
	yaw = spawn_xform.basis.get_euler().y
	pitch = 0.0
	_apply_body_orientation()

	collision_shape.disabled = false
	visible = true
	rig.reset_dismemberment()
	rig.prepare_weapon_loadout(loadout_weapons, active_weapon)
	if is_local_player and DisplayServer.get_name() != "headless":
		rig.set_first_person_hidden(true)
	if viewmodel != null:
		viewmodel.visible = true
		viewmodel.prepare_loadout(loadout_weapons, active_weapon)
		viewmodel.set_weapon(active_weapon)
	if viewmodel_layer != null:
		viewmodel_layer.visible = true

func set_dead_state() -> void:
	alive = false
	velocity = Vector3.ZERO
	grenade_priming = false
	grenade_fuse_remaining = 0.0
	concussed_timer = 0.0
	carrying_flag_team = 0
	collision_shape.disabled = true
	visible = false
	if viewmodel != null:
		viewmodel.visible = false
	if viewmodel_layer != null:
		viewmodel_layer.visible = false
	pending_inputs.clear()
	predicted_states.clear()

func apply_severed_mask(new_mask: int) -> void:
	severed_mask = new_mask
	if rig != null:
		rig.apply_severed_mask(severed_mask)

func step_simulation(
	input: PlayerInput,
	move_params: Q3Movement.MoveParams,
	jump_pads: Array[JumpPad],
	dt: float,
	is_replay: bool = false
) -> Q3Movement.MoveResult:
	if not alive:
		return Q3Movement.MoveResult.new()

	yaw = input.yaw
	pitch = clampf(input.pitch, -1.52, 1.52)

	# Weapon switch buttons (data-driven across active class/gamemode loadout)
	if input.is_button_pressed(GameConstants.BTN_WEAPON_1) and loadout_weapons.size() >= 1:
		active_weapon = loadout_weapons[0]
	elif input.is_button_pressed(GameConstants.BTN_WEAPON_2) and loadout_weapons.size() >= 2:
		active_weapon = loadout_weapons[1]
	elif input.is_button_pressed(GameConstants.BTN_WEAPON_3) and loadout_weapons.size() >= 3:
		active_weapon = loadout_weapons[2]

	if weapon_cooldown > 0.0:
		weapon_cooldown = maxf(weapon_cooldown - dt, 0.0)
	if jump_pad_cooldown > 0.0:
		jump_pad_cooldown = maxf(jump_pad_cooldown - dt, 0.0)
	if concussed_timer > 0.0:
		concussed_timer = maxf(concussed_timer - dt, 0.0)

	# Update crouch collider height
	var want_crouch: bool = input.is_button_pressed(GameConstants.BTN_CROUCH)
	if want_crouch != is_crouching:
		if want_crouch:
			is_crouching = true
			capsule.height = GameConstants.PLAYER_CROUCH_HEIGHT
			collision_shape.position.y = GameConstants.PLAYER_CROUCH_HEIGHT * 0.5
		else:
			if _can_stand_up():
				is_crouching = false
				capsule.height = GameConstants.PLAYER_STAND_HEIGHT
				collision_shape.position.y = GameConstants.PLAYER_STAND_HEIGHT * 0.5

	_crouch_alpha = lerpf(_crouch_alpha, 1.0 if is_crouching else 0.0, minf(dt * 18.0, 1.0))

	# Step clean-room 128Hz Q3 movement (scaled by class speed_scale)
	var eff_params: Q3Movement.MoveParams = move_params.scaled(speed_scale)
	var out: Dictionary = Q3Movement.step_body(self, input, eff_params, jump_buffer_remaining, was_on_floor, dt)
	var move_res: Q3Movement.MoveResult = out["result"]
	jump_buffer_remaining = int(out["jump_buffer_remaining"])
	was_on_floor = move_res.on_floor
	horizontal_speed = move_res.horizontal_speed
	is_ramp_sliding = move_res.ramp_sliding

	if move_res.jumped and not is_replay and is_local_player:
		AudioSynth.play_2d("jump", -10.0, randf_range(0.95, 1.05))

	# Deterministic jump pad check inside the 128Hz tick
	if jump_pad_cooldown <= 0.0:
		for pad in jump_pads:
			if pad.is_point_inside(global_position):
				velocity = pad.compute_launch_velocity(global_position, move_params.gravity)
				was_on_floor = false
				jump_pad_cooldown = 0.28
				if not is_replay and is_local_player:
					AudioSynth.play_2d("jump_pad", -4.0)
				break

	_apply_body_orientation()
	rig.update_pose(velocity, was_on_floor, pitch, _crouch_alpha, dt)
	var wcfg_sim: Dictionary = ModConfigLoader.get_weapon(active_weapon)
	var cd_sim: float = maxf(float(wcfg_sim.get("fire_cooldown", 1.0)), 0.01)
	rig.set_world_weapon(active_weapon, 1.0 - clampf(weapon_cooldown / cd_sim, 0.0, 1.0))
	last_alive_velocity = velocity
	last_processed_input_tick = input.tick
	return move_res

func record_predicted_input(input: PlayerInput) -> void:
	pending_inputs.append(input.duplicate_input())
	predicted_states[input.tick] = {
		"pos": global_position,
		"vel": velocity,
	}
	# Cap history defensively
	while pending_inputs.size() > 160:
		var dropped: PlayerInput = pending_inputs.pop_front()
		predicted_states.erase(dropped.tick)

func reconcile_from_server(
	ack_tick: int,
	server_pos: Vector3,
	server_vel: Vector3,
	server_on_floor: bool,
	server_jump_pad_cd: float,
	move_params: Q3Movement.MoveParams,
	jump_pads: Array[JumpPad]
) -> void:
	if not alive:
		return

	# Discard acknowledged inputs
	while not pending_inputs.is_empty() and pending_inputs[0].tick <= ack_tick:
		var old_cmd: PlayerInput = pending_inputs.pop_front()
		if old_cmd.tick < ack_tick:
			predicted_states.erase(old_cmd.tick)

	var predicted: Dictionary = predicted_states.get(ack_tick, {})
	predicted_states.erase(ack_tick)

	var pos_err: float = 999.0
	var vel_err: float = 999.0
	if not predicted.is_empty():
		pos_err = (predicted["pos"] as Vector3).distance_to(server_pos)
		vel_err = (predicted["vel"] as Vector3).distance_to(server_vel)

	last_prediction_error = pos_err

	# Reconcile if diverged beyond tolerance (e.g. knockback, rocket jump, jump pad, or collision)
	if pos_err > 0.025 or vel_err > 0.25:
		var pre_reconcile_pos: Vector3 = global_position
		global_position = server_pos
		velocity = server_vel
		was_on_floor = server_on_floor
		jump_pad_cooldown = server_jump_pad_cd
		reconciliation_count += 1

		# Replay all unacknowledged inputs deterministically
		for cmd in pending_inputs:
			step_simulation(cmd, move_params, jump_pads, GameConstants.TICK_DT, true)
			predicted_states[cmd.tick] = {
				"pos": global_position,
				"vel": velocity,
			}

		var delta_fix: Vector3 = pre_reconcile_pos - global_position
		if delta_fix.length() < 1.5:
			_cam_error_offset += delta_fix
		else:
			_cam_error_offset = Vector3.ZERO

func push_remote_snapshot(
	server_tick: int,
	pos: Vector3,
	vel: Vector3,
	sn_yaw: float,
	sn_pitch: float,
	crouching: bool,
	on_floor: bool
) -> void:
	_remote_snapshots.append({
		"tick": server_tick,
		"pos": pos,
		"vel": vel,
		"yaw": sn_yaw,
		"pitch": sn_pitch,
		"crouch": crouching,
		"on_floor": on_floor,
	})
	while _remote_snapshots.size() > 32:
		_remote_snapshots.pop_front()

func interpolate_remote(render_tick: float, dt: float) -> void:
	if not alive or _remote_snapshots.is_empty():
		return

	if _remote_snapshots.size() == 1:
		_apply_remote_frame(_remote_snapshots[0], dt)
		return

	# Find bracketing snapshots [s0.tick <= render_tick <= s1.tick]
	var s0: Dictionary = _remote_snapshots[0]
	var s1: Dictionary = _remote_snapshots[_remote_snapshots.size() - 1]

	if render_tick <= float(s0["tick"]):
		_apply_remote_frame(s0, dt)
		return
	if render_tick >= float(s1["tick"]):
		# Slight bounded extrapolation up to 3 ticks if packet arrives slightly late
		var extra_ticks: float = clampf(render_tick - float(s1["tick"]), 0.0, 3.0)
		var extrap_pos: Vector3 = (s1["pos"] as Vector3) + (s1["vel"] as Vector3) * (extra_ticks * GameConstants.TICK_DT)
		var f: Dictionary = s1.duplicate()
		f["pos"] = extrap_pos
		_apply_remote_frame(f, dt)
		return

	for i in range(_remote_snapshots.size() - 1):
		var a: Dictionary = _remote_snapshots[i]
		var b: Dictionary = _remote_snapshots[i + 1]
		if render_tick >= float(a["tick"]) and render_tick <= float(b["tick"]):
			var span: float = maxf(float(b["tick"]) - float(a["tick"]), 1.0)
			var alpha: float = clampf((render_tick - float(a["tick"])) / span, 0.0, 1.0)
			var blended: Dictionary = {
				"pos": (a["pos"] as Vector3).lerp(b["pos"] as Vector3, alpha),
				"vel": (a["vel"] as Vector3).lerp(b["vel"] as Vector3, alpha),
				"yaw": lerp_angle(float(a["yaw"]), float(b["yaw"]), alpha),
				"pitch": lerpf(float(a["pitch"]), float(b["pitch"]), alpha),
				"crouch": bool(b["crouch"]),
				"on_floor": bool(b["on_floor"]),
			}
			_apply_remote_frame(blended, dt)
			return

func _apply_remote_frame(frame: Dictionary, dt: float) -> void:
	global_position = frame["pos"]
	velocity = frame["vel"]
	yaw = float(frame["yaw"])
	pitch = float(frame["pitch"])
	is_crouching = bool(frame["crouch"])
	was_on_floor = bool(frame["on_floor"])
	horizontal_speed = Vector2(velocity.x, velocity.z).length()
	last_alive_velocity = velocity
	_crouch_alpha = lerpf(_crouch_alpha, 1.0 if is_crouching else 0.0, minf(dt * 16.0, 1.0))
	_apply_body_orientation()
	rig.update_pose(velocity, was_on_floor, pitch, _crouch_alpha, dt)
	var wcfg_rem: Dictionary = ModConfigLoader.get_weapon(active_weapon)
	var cd_rem: float = maxf(float(wcfg_rem.get("fire_cooldown", 1.0)), 0.01)
	rig.set_world_weapon(active_weapon, 1.0 - clampf(weapon_cooldown / cd_rem, 0.0, 1.0))

func get_zoom_sensitivity_scale() -> float:
	if camera == null:
		return 1.0
	var cur_tan: float = tan(deg_to_rad(clampf(camera.fov, 20.0, 140.0) * 0.5))
	var base_tan: float = maxf(tan(deg_to_rad(clampf(base_fov, 60.0, 140.0) * 0.5)), 0.01)
	return clampf(cur_tan / base_tan, 0.15, 1.0)

func add_camera_shake(trauma: float) -> void:
	_cam_shake_trauma = clampf(_cam_shake_trauma + trauma, 0.0, 1.0)

func update_local_camera(delta: float, weapon_cfg: Dictionary, zooming: bool = false) -> void:
	if not is_local_player or camera_pivot == null:
		return
	var target_zoom: float = 1.0 if (zooming and alive) else 0.0
	zoom_alpha = lerpf(zoom_alpha, target_zoom, minf(delta * 18.0, 1.0))
	var eff_zoom_fov: float = float(weapon_cfg.get("zoom_fov", zoom_fov))
	if camera != null:
		camera.fov = lerpf(base_fov, eff_zoom_fov, zoom_alpha)

	_cam_shake_trauma = maxf(_cam_shake_trauma - delta * 3.2, 0.0)
	_shake_time += delta * 42.0
	var shake_mag: float = _cam_shake_trauma * _cam_shake_trauma
	var shake_rot := Vector3(
		sin(_shake_time * 1.3) * 0.045 * shake_mag,
		cos(_shake_time * 1.1) * 0.032 * shake_mag,
		sin(_shake_time * 1.7) * 0.055 * shake_mag
	)
	if concussed_timer > 0.0:
		var c_str: float = clampf(concussed_timer / 3.0, 0.0, 1.0)
		var ct: float = float(Time.get_ticks_msec()) * 0.0055
		shake_rot += Vector3(sin(ct * 1.4) * 0.055 * c_str, cos(ct * 1.1) * 0.065 * c_str, sin(ct * 0.9) * 0.14 * c_str)

	_cam_error_offset = _cam_error_offset.lerp(Vector3.ZERO, minf(delta * 22.0, 1.0))
	var eye_h: float = lerpf(GameConstants.PLAYER_EYE_STAND, GameConstants.PLAYER_EYE_CROUCH, _crouch_alpha)
	camera_pivot.position = Vector3(0.0, eye_h, 0.0) + _cam_error_offset
	camera_pivot.rotation = Vector3(pitch, yaw, 0.0) + shake_rot
	if viewmodel_camera != null and camera != null:
		viewmodel_camera.global_transform = camera.global_transform

	if viewmodel != null:
		viewmodel.set_weapon(active_weapon)
		var cd_max: float = maxf(float(weapon_cfg.get("fire_cooldown", 1.0)), 0.01)
		viewmodel.update_visual(velocity, was_on_floor, weapon_cooldown / cd_max, delta, zoom_alpha)

func _apply_body_orientation() -> void:
	rig.rotation = Vector3(0.0, yaw, 0.0)

func _can_stand_up() -> bool:
	var space: PhysicsDirectSpaceState3D = get_world_3d().direct_space_state
	var from_pt: Vector3 = global_position + Vector3(0.0, GameConstants.PLAYER_CROUCH_HEIGHT, 0.0)
	var to_pt: Vector3 = global_position + Vector3(0.0, GameConstants.PLAYER_STAND_HEIGHT + 0.05, 0.0)
	var q := PhysicsRayQueryParameters3D.create(from_pt, to_pt, GameConstants.LAYER_WORLD)
	var hit: Dictionary = space.intersect_ray(q)
	return hit.is_empty()

func pack_authoritative_state() -> Array:
	return [
		player_id,
		alive,
		global_position,
		velocity,
		yaw,
		pitch,
		is_crouching,
		was_on_floor,
		jump_pad_cooldown,
		health,
		armor,
		active_weapon,
		weapon_cooldown,
		severed_mask,
		frags,
		deaths,
		ping_ms,
		last_processed_input_tick,
		team_id,
		class_id,
		grenade_count,
		carrying_flag_team,
		concussed_timer,
		grenade_priming,
		grenade_fuse_remaining,
	]
