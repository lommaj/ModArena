class_name ProjectileRocket
extends Node3D

# Unified networked projectile node supporting:
# - "rocket"    : straight high-speed warhead with splash & smoke trail
# - "nail"      : fast needle projectile, direct-hit only
# - "grenade"   : gravity + elastic bounces, detonates on direct enemy hit or fuse expiry
# - "hand_frag" : primed throwable frag grenade (bounces until fuse expires)
# - "hand_conc" : primed throwable concussion grenade (bounces until fuse expires -> conc-jump shockwave)

signal detonated(rocket: ProjectileRocket, hit_pos: Vector3, hit_normal: Vector3, direct_victim_id: int)

var rocket_id: int = 0
var owner_id: int = 0
var weapon_id: String = GameConstants.WEAPON_ROCKET
var kind: String = "rocket"
var velocity: Vector3 = Vector3.ZERO
var radius: float = 0.16
var lifetime: float = 6.0
var gravity_accel: float = 0.0
var bounciness: float = 0.5
var is_server_authoritative: bool = false

var _age: float = 0.0
var _exploded: bool = false
var _mesh_root: Node3D

func setup(
	id: int,
	shooter_id: int,
	start_pos: Vector3,
	dir: Vector3,
	speed: float,
	proj_radius: float,
	max_life: float,
	authoritative: bool,
	proj_kind: String = "rocket",
	source_weapon_id: String = GameConstants.WEAPON_ROCKET,
	grav: float = 0.0,
	bounce: float = 0.5
) -> void:
	rocket_id = id
	owner_id = shooter_id
	kind = proj_kind if not proj_kind.is_empty() else "rocket"
	weapon_id = source_weapon_id if not source_weapon_id.is_empty() else GameConstants.WEAPON_ROCKET
	velocity = dir.normalized() * speed
	radius = proj_radius
	lifetime = maxf(max_life, 0.02)
	gravity_accel = grav
	bounciness = clampf(bounce, 0.1, 0.88)
	is_server_authoritative = authoritative

	global_position = start_pos
	var d_norm: Vector3 = dir.normalized()
	if d_norm.length_squared() < 0.01:
		d_norm = Vector3.FORWARD
	var up_ref: Vector3 = Vector3.UP if absf(d_norm.y) < 0.95 else Vector3.RIGHT
	global_basis = Basis.looking_at(d_norm, up_ref)

	if DisplayServer.get_name() != "headless":
		_build_visual()

func _is_bouncing_kind() -> bool:
	return kind == "grenade" or kind == "hand_frag" or kind == "hand_conc"

func _build_visual() -> void:
	_mesh_root = Node3D.new()
	add_child(_mesh_root)

	if kind == "nail":
		var needle := MeshInstance3D.new()
		var cyl := CylinderMesh.new()
		cyl.top_radius = 0.014
		cyl.bottom_radius = 0.022
		cyl.height = 0.42
		cyl.radial_segments = 6
		needle.mesh = cyl
		needle.rotation.x = PI * 0.5
		var nmat := StandardMaterial3D.new()
		nmat.albedo_color = Color(0.35, 1.0, 0.65)
		nmat.emission_enabled = true
		nmat.emission = Color(0.28, 0.96, 0.58)
		nmat.emission_energy_multiplier = 3.2
		needle.material_override = nmat
		_mesh_root.add_child(needle)
		return

	if _is_bouncing_kind():
		var is_conc: bool = (kind == "hand_conc")
		var glow_col: Color = Color(0.22, 0.90, 1.0) if is_conc else Color(1.0, 0.36, 0.12)
		var shell := MeshInstance3D.new()
		var cyl := CylinderMesh.new()
		cyl.top_radius = 0.085
		cyl.bottom_radius = 0.085
		cyl.height = 0.22
		cyl.radial_segments = 10
		shell.mesh = cyl
		var smat := StandardMaterial3D.new()
		smat.albedo_color = Color(0.16, 0.24, 0.30) if is_conc else Color(0.22, 0.25, 0.22)
		smat.metallic = 0.72
		smat.roughness = 0.36
		shell.material_override = smat
		_mesh_root.add_child(shell)

		var band := MeshInstance3D.new()
		var bc := CylinderMesh.new()
		bc.top_radius = 0.092
		bc.bottom_radius = 0.092
		bc.height = 0.06
		bc.radial_segments = 10
		band.mesh = bc
		var bmat := StandardMaterial3D.new()
		bmat.albedo_color = glow_col
		bmat.emission_enabled = true
		bmat.emission = glow_col
		bmat.emission_energy_multiplier = 3.6
		band.material_override = bmat
		_mesh_root.add_child(band)

		var glight := OmniLight3D.new()
		glight.light_color = glow_col
		glight.light_energy = 2.6
		glight.omni_range = 5.5
		add_child(glight)
		return

	# Default Rocket visual
	var body := MeshInstance3D.new()
	var cyl := CylinderMesh.new()
	cyl.top_radius = 0.055
	cyl.bottom_radius = 0.07
	cyl.height = 0.44
	cyl.radial_segments = 10
	body.mesh = cyl
	body.rotation.x = PI * 0.5
	var bmat := StandardMaterial3D.new()
	bmat.albedo_color = Color(0.24, 0.27, 0.31)
	bmat.metallic = 0.7
	bmat.roughness = 0.32
	body.material_override = bmat
	_mesh_root.add_child(body)

	var warhead := MeshInstance3D.new()
	var nose := SphereMesh.new()
	nose.radius = 0.06
	nose.height = 0.12
	warhead.mesh = nose
	warhead.position = Vector3(0.0, 0.0, -0.22)
	var wmat := StandardMaterial3D.new()
	wmat.albedo_color = Color(1.0, 0.42, 0.12)
	wmat.emission_enabled = true
	wmat.emission = Color(1.0, 0.42, 0.12)
	wmat.emission_energy_multiplier = 2.6
	warhead.material_override = wmat
	_mesh_root.add_child(warhead)

	var exhaust := MeshInstance3D.new()
	var em := SphereMesh.new()
	em.radius = 0.09
	em.height = 0.20
	exhaust.mesh = em
	exhaust.position = Vector3(0.0, 0.0, 0.24)
	var emat := StandardMaterial3D.new()
	emat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	emat.albedo_color = Color(1.0, 0.72, 0.22)
	exhaust.material_override = emat
	_mesh_root.add_child(exhaust)

	var light := OmniLight3D.new()
	light.light_color = Color(1.0, 0.55, 0.18)
	light.light_energy = 3.4
	light.light_volumetric_fog_energy = 1.8
	light.omni_range = 7.5
	add_child(light)

	var trail := CPUParticles3D.new()
	var puff := SphereMesh.new()
	puff.radius = 0.085
	puff.height = 0.17
	puff.radial_segments = 6
	puff.rings = 4
	var pmat := StandardMaterial3D.new()
	pmat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	pmat.albedo_color = Color(0.65, 0.62, 0.58, 0.42)
	pmat.roughness = 0.92
	puff.material = pmat
	trail.mesh = puff
	trail.position = Vector3(0.0, 0.0, 0.28)
	trail.amount = 24
	trail.lifetime = 0.42
	trail.local_coords = false
	trail.direction = Vector3(0.0, 0.0, 1.0)
	trail.spread = 18.0
	trail.initial_velocity_min = 0.5
	trail.initial_velocity_max = 1.6
	trail.gravity = Vector3(0.0, 1.4, 0.0)
	trail.scale_amount_min = 0.65
	trail.scale_amount_max = 1.85
	trail.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(trail)

func _physics_process(delta: float) -> void:
	if _exploded:
		return
	_age += delta
	if gravity_accel > 0.0:
		velocity.y -= gravity_accel * delta

	if _mesh_root != null:
		if _is_bouncing_kind():
			_mesh_root.rotate_x(delta * 9.0)
			_mesh_root.rotate_z(delta * 6.0)
		else:
			_mesh_root.rotate_z(delta * 11.0)

	var next_pos: Vector3 = global_position + velocity * delta

	if is_server_authoritative:
		if _age >= lifetime:
			_trigger_detonate(global_position, Vector3.UP, -1)
			return

		var space: PhysicsDirectSpaceState3D = get_world_3d().direct_space_state
		var query := PhysicsRayQueryParameters3D.create(global_position, next_pos)
		query.collision_mask = GameConstants.LAYER_WORLD | GameConstants.LAYER_PLAYER
		query.collide_with_areas = false
		query.collide_with_bodies = true

		if _age < 0.10 or kind == "hand_frag" or kind == "hand_conc":
			var exclude_rids: Array[RID] = []
			for n in get_tree().get_nodes_in_group("players"):
				if n.has_method("get_player_id") and int(n.get_player_id()) == owner_id and n is CollisionObject3D:
					exclude_rids.append((n as CollisionObject3D).get_rid())
			query.exclude = exclude_rids

		var hit: Dictionary = space.intersect_ray(query)
		if not hit.is_empty():
			var hit_pos: Vector3 = hit["position"]
			var hit_normal: Vector3 = hit["normal"]
			var direct_vid: int = -1
			var collider: Object = hit["collider"]
			if collider != null and collider.has_method("get_player_id"):
				direct_vid = int(collider.get_player_id())

			if _is_bouncing_kind():
				# Grenade Launcher detonates immediately on direct enemy hit; hand grenades always bounce
				if kind == "grenade" and direct_vid != -1 and direct_vid != owner_id:
					_trigger_detonate(hit_pos, hit_normal, direct_vid)
					return
				# Elastic world bounce
				global_position = hit_pos + hit_normal * maxf(radius * 0.5, 0.06)
				velocity = velocity.bounce(hit_normal) * bounciness
				if absf(velocity.y) < 1.2 and hit_normal.y > 0.7:
					velocity.y = 0.0
					velocity.x *= 0.82
					velocity.z *= 0.82
				return

			_trigger_detonate(hit_pos, hit_normal, direct_vid)
			return
	elif _is_bouncing_kind():
		# Client-side visual bounce extrapolation against world geometry
		var space_c: PhysicsDirectSpaceState3D = get_world_3d().direct_space_state
		var q_c := PhysicsRayQueryParameters3D.create(global_position, next_pos, GameConstants.LAYER_WORLD)
		var h_c: Dictionary = space_c.intersect_ray(q_c)
		if not h_c.is_empty():
			var hn: Vector3 = h_c["normal"]
			global_position = (h_c["position"] as Vector3) + hn * 0.06
			velocity = velocity.bounce(hn) * bounciness
			return

	global_position = next_pos

func _trigger_detonate(hit_pos: Vector3, hit_normal: Vector3, direct_victim_id: int) -> void:
	if _exploded:
		return
	_exploded = true
	global_position = hit_pos
	detonated.emit(self, hit_pos, hit_normal, direct_victim_id)
	queue_free()
