class_name Q3Movement
extends RefCounted

# Clean-room 128Hz Quake 3 / CPMA-inspired movement solver for CharacterBody3D.
# Written from first-principles vector projection math (no GPL code).
# Executed identically on the authoritative server and in client prediction/reconciliation.

class MoveParams extends RefCounted:
	var ups_scale: float = 32.0
	var gravity: float = 24.0
	var jump_velocity: float = 8.6
	var ground_max_speed: float = 10.0
	var crouch_max_speed: float = 5.2
	var ground_accel: float = 10.5
	var ground_friction: float = 6.0
	var stop_speed: float = 3.125
	var air_accel: float = 1.15
	var air_strafe_accel: float = 58.0
	var air_strafe_wish_cap: float = 0.95
	var air_control: float = 150.0
	var ramp_slide_min_normal_y: float = 0.45
	var ramp_launch_up_speed: float = 4.2
	var step_height: float = 0.52
	var max_slope_deg: float = 46.0
	var jump_buffer_ticks: int = 10
	var max_speed_cap: float = 42.0

	static func from_dict(d: Dictionary) -> MoveParams:
		var p := MoveParams.new()
		p.ups_scale = float(d.get("ups_scale", p.ups_scale))
		p.gravity = float(d.get("gravity", p.gravity))
		p.jump_velocity = float(d.get("jump_velocity", p.jump_velocity))
		p.ground_max_speed = float(d.get("ground_max_speed", p.ground_max_speed))
		p.crouch_max_speed = float(d.get("crouch_max_speed", p.crouch_max_speed))
		p.ground_accel = float(d.get("ground_accel", p.ground_accel))
		p.ground_friction = float(d.get("ground_friction", p.ground_friction))
		p.stop_speed = float(d.get("stop_speed", p.stop_speed))
		p.air_accel = float(d.get("air_accel", p.air_accel))
		p.air_strafe_accel = float(d.get("air_strafe_accel", p.air_strafe_accel))
		p.air_strafe_wish_cap = float(d.get("air_strafe_wish_cap", p.air_strafe_wish_cap))
		p.air_control = float(d.get("air_control", p.air_control))
		p.ramp_slide_min_normal_y = float(d.get("ramp_slide_min_normal_y", p.ramp_slide_min_normal_y))
		p.ramp_launch_up_speed = float(d.get("ramp_launch_up_speed", p.ramp_launch_up_speed))
		p.step_height = float(d.get("step_height", p.step_height))
		p.max_slope_deg = float(d.get("max_slope_deg", p.max_slope_deg))
		p.jump_buffer_ticks = int(d.get("jump_buffer_ticks", p.jump_buffer_ticks))
		p.max_speed_cap = float(d.get("max_speed_cap", p.max_speed_cap))
		return p

	func scaled(speed_mult: float) -> MoveParams:
		if absf(speed_mult - 1.0) < 0.005:
			return self
		var p := MoveParams.new()
		p.ups_scale = ups_scale
		p.gravity = gravity
		p.jump_velocity = jump_velocity
		p.ground_max_speed = ground_max_speed * speed_mult
		p.crouch_max_speed = crouch_max_speed * speed_mult
		p.ground_accel = ground_accel
		p.ground_friction = ground_friction
		p.stop_speed = stop_speed
		p.air_accel = air_accel
		p.air_strafe_accel = air_strafe_accel
		p.air_strafe_wish_cap = air_strafe_wish_cap
		p.air_control = air_control
		p.ramp_slide_min_normal_y = ramp_slide_min_normal_y
		p.ramp_launch_up_speed = ramp_launch_up_speed
		p.step_height = step_height
		p.max_slope_deg = max_slope_deg
		p.jump_buffer_ticks = jump_buffer_ticks
		p.max_speed_cap = max_speed_cap * maxf(speed_mult, 1.0)
		return p

class MoveResult extends RefCounted:
	var jumped: bool = false
	var landed: bool = false
	var on_floor: bool = false
	var ramp_sliding: bool = false
	var horizontal_speed: float = 0.0

static func compute_wish_direction(yaw: float, move_forward: float, move_right: float) -> Vector3:
	var forward := Vector3(-sin(yaw), 0.0, -cos(yaw))
	var right := Vector3(cos(yaw), 0.0, -sin(yaw))
	var wish: Vector3 = forward * move_forward + right * move_right
	var len_sq: float = wish.length_squared()
	if len_sq > 1e-6:
		return wish / sqrt(len_sq)
	return Vector3.ZERO

static func accelerate(vel: Vector3, wish_dir: Vector3, wish_speed: float, accel: float, dt: float) -> Vector3:
	if wish_dir.length_squared() < 1e-6 or wish_speed <= 0.0:
		return vel
	var current_speed: float = vel.x * wish_dir.x + vel.z * wish_dir.z
	var add_speed: float = wish_speed - current_speed
	if add_speed <= 0.0:
		return vel
	var accel_speed: float = minf(accel * wish_speed * dt, add_speed)
	return Vector3(
		vel.x + wish_dir.x * accel_speed,
		vel.y,
		vel.z + wish_dir.z * accel_speed
	)

static func apply_ground_friction(vel: Vector3, params: MoveParams, dt: float) -> Vector3:
	var horiz := Vector2(vel.x, vel.z)
	var speed: float = horiz.length()
	if speed < 0.005:
		return Vector3(0.0, vel.y, 0.0)
	var control: float = maxf(speed, params.stop_speed)
	var drop: float = control * params.ground_friction * dt
	var new_speed: float = maxf(speed - drop, 0.0)
	var scale: float = new_speed / speed
	return Vector3(vel.x * scale, vel.y, vel.z * scale)

static func apply_air_control(vel: Vector3, wish_dir: Vector3, move_forward: float, params: MoveParams, dt: float) -> Vector3:
	if absf(move_forward) < 0.05:
		return vel
	var horiz := Vector3(vel.x, 0.0, vel.z)
	var speed: float = horiz.length()
	if speed < 0.05:
		return vel
	var dir: Vector3 = horiz / speed
	var dot: float = dir.dot(wish_dir)
	if dot <= 0.0:
		return vel
	var steer_weight: float = 32.0 * params.air_control * dot * dot * dt * 0.015
	var blended: Vector3 = (dir * speed + wish_dir * steer_weight).normalized() * speed
	return Vector3(blended.x, vel.y, blended.z)

static func step_body(
	body: CharacterBody3D,
	input: PlayerInput,
	params: MoveParams,
	jump_buffer_remaining: int,
	was_on_floor: bool,
	dt: float
) -> Dictionary:
	var res := MoveResult.new()
	var crouching: bool = input.is_button_pressed(GameConstants.BTN_CROUCH)
	var jump_held: bool = input.is_button_pressed(GameConstants.BTN_JUMP)

	if jump_held:
		jump_buffer_remaining = params.jump_buffer_ticks
	elif jump_buffer_remaining > 0:
		jump_buffer_remaining -= 1

	body.floor_max_angle = deg_to_rad(params.max_slope_deg)
	body.floor_stop_on_slope = false
	body.floor_constant_speed = false
	body.floor_block_on_wall = false
	body.wall_min_slide_angle = 0.0

	var vel: Vector3 = body.velocity
	var grounded: bool = body.is_on_floor() and vel.y <= params.ramp_launch_up_speed
	var wish_dir: Vector3 = compute_wish_direction(input.yaw, input.move_forward, input.move_right)
	var max_speed: float = params.crouch_max_speed if crouching else params.ground_max_speed

	if grounded:
		# Check for queued jump (skipping friction on touchdown preserves strafe-jump speed)
		if jump_buffer_remaining > 0:
			vel.y = maxf(vel.y, 0.0) + params.jump_velocity
			# Project slight upward slope assist if jumping off an incline
			var fn: Vector3 = body.get_floor_normal()
			if fn.y < 0.99 and fn.y >= params.ramp_slide_min_normal_y:
				var up_slope_dot: float = Vector3(vel.x, 0.0, vel.z).dot(Vector3(-fn.x, 0.0, -fn.z))
				if up_slope_dot > 0.0:
					vel.y += minf(up_slope_dot * 0.18, 2.2)
			jump_buffer_remaining = 0
			grounded = false
			res.jumped = true
			body.floor_snap_length = 0.0
		else:
			vel = apply_ground_friction(vel, params, dt)
			vel = accelerate(vel, wish_dir, max_speed, params.ground_accel, dt)

			# Ramp-launch check: if horizontal speed pushes hard up a ramp, detach cleanly
			var floor_n: Vector3 = body.get_floor_normal()
			if floor_n.y < 0.985 and floor_n.y >= params.ramp_slide_min_normal_y:
				var planar := Vector3(vel.x, 0.0, vel.z)
				var slide_vec: Vector3 = planar.slide(floor_n)
				if slide_vec.y > params.ramp_launch_up_speed:
					vel = slide_vec
					body.floor_snap_length = 0.0
					res.ramp_sliding = true
				else:
					body.floor_snap_length = 0.25
			else:
				body.floor_snap_length = 0.25
	else:
		body.floor_snap_length = 0.0

	if not grounded:
		# Air movement: Q3 strafe-jump + CPMA pure-strafe curve + forward air control
		var pure_strafe: bool = absf(input.move_forward) < 0.05 and absf(input.move_right) > 0.1
		if pure_strafe:
			vel = accelerate(vel, wish_dir, params.air_strafe_wish_cap, params.air_strafe_accel, dt)
		else:
			vel = accelerate(vel, wish_dir, max_speed, params.air_accel, dt)
			if absf(input.move_right) < 0.05 and absf(input.move_forward) > 0.1:
				vel = apply_air_control(vel, wish_dir, input.move_forward, params, dt)

		# Half-gravity pre-step (symplectic midpoint integration for 128Hz precision)
		vel.y -= params.gravity * 0.5 * dt

	# Clamp extreme horizontal speed
	var h_vel := Vector2(vel.x, vel.z)
	if h_vel.length() > params.max_speed_cap:
		h_vel = h_vel.normalized() * params.max_speed_cap
		vel.x = h_vel.x
		vel.z = h_vel.y

	# Save pre-move velocity for ramp-slide & step-up recovery
	var pre_pos: Vector3 = body.global_position
	var pre_vel: Vector3 = vel
	body.velocity = vel
	body.move_and_slide()
	vel = body.velocity

	# Deterministic step-up over low arena curbs when grounded
	if grounded and body.is_on_wall() and Vector2(pre_vel.x, pre_vel.z).length() > 0.5:
		var stepped: bool = _try_step_up(body, pre_pos, pre_vel, params.step_height, dt)
		if stepped:
			vel = body.velocity

	# Ramp sliding detection when airborne against sloped surfaces
	if not grounded:
		for i in range(body.get_slide_collision_count()):
			var col: KinematicCollision3D = body.get_slide_collision(i)
			var n: Vector3 = col.get_normal()
			if n.y >= params.ramp_slide_min_normal_y and n.y < 0.96:
				# Slide smoothly along ramp if velocity has upward/tangential momentum
				var projected: Vector3 = pre_vel.slide(n)
				if projected.y > params.ramp_launch_up_speed * 0.65:
					vel = projected
					res.ramp_sliding = true
					break
		# Complete second half-gravity step
		vel.y -= params.gravity * 0.5 * dt
		body.velocity = vel

	res.on_floor = body.is_on_floor() and vel.y <= params.ramp_launch_up_speed
	res.landed = (not was_on_floor) and res.on_floor
	res.horizontal_speed = Vector2(vel.x, vel.z).length()

	return {
		"result": res,
		"jump_buffer_remaining": jump_buffer_remaining,
	}

static func _try_step_up(
	body: CharacterBody3D,
	pre_pos: Vector3,
	pre_vel: Vector3,
	step_height: float,
	dt: float
) -> bool:
	var horiz_motion := Vector3(pre_vel.x, 0.0, pre_vel.z) * dt
	if horiz_motion.length_squared() < 1e-6:
		return false

	var post_pos: Vector3 = body.global_position
	var post_vel: Vector3 = body.velocity
	var moved_horiz_sq: float = Vector2(post_pos.x - pre_pos.x, post_pos.z - pre_pos.z).length_squared()

	# Test lifting up by step_height from pre_pos, advancing horizontally, then snapping down
	var up_xform: Transform3D = body.global_transform
	up_xform.origin = pre_pos
	if body.test_move(up_xform, Vector3(0.0, step_height, 0.0)):
		return false

	up_xform.origin = pre_pos + Vector3(0.0, step_height, 0.0)
	if body.test_move(up_xform, horiz_motion):
		return false

	up_xform.origin += horiz_motion
	var down_col := KinematicCollision3D.new()
	if not body.test_move(up_xform, Vector3(0.0, -step_height - 0.05, 0.0), down_col):
		return false

	if down_col.get_normal().y < 0.7:
		return false

	var candidate_origin: Vector3 = up_xform.origin + down_col.get_travel()
	var step_horiz_sq: float = Vector2(candidate_origin.x - pre_pos.x, candidate_origin.z - pre_pos.z).length_squared()
	if step_horiz_sq > moved_horiz_sq + 1e-5:
		body.global_position = candidate_origin
		body.velocity = Vector3(pre_vel.x, maxf(post_vel.y, 0.0), pre_vel.z)
		return true
	return false
