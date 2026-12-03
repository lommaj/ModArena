class_name ProjectileRocket
extends Node3D

# Networked rocket projectile.
# Server runs deterministic swept-segment collision at 128Hz; clients extrapolate visuals
# until receiving the compact detonation event from the server.

signal detonated(rocket: ProjectileRocket, hit_pos: Vector3, hit_normal: Vector3, direct_victim_id: int)

var rocket_id: int = 0
var owner_id: int = 0
var velocity: Vector3 = Vector3.ZERO
var radius: float = 0.16
var lifetime: float = 6.0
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
	authoritative: bool
) -> void:
	rocket_id = id
	owner_id = shooter_id
	velocity = dir.normalized() * speed
	radius = proj_radius
	lifetime = max_life
	is_server_authoritative = authoritative

	global_position = start_pos
	var up_ref: Vector3 = Vector3.UP if absf(dir.y) < 0.95 else Vector3.RIGHT
	global_basis = Basis.looking_at(dir.normalized(), up_ref)

	if DisplayServer.get_name() != "headless":
		_build_visual()

func _build_visual() -> void:
	_mesh_root = Node3D.new()
	add_child(_mesh_root)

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

	# Lightweight exhaust smoke contrail streaming behind the rocket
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
	if _mesh_root != null:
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

		# Exclude shooter briefly right after muzzle exit so rocket never explodes inside shooter
		if _age < 0.08:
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
			_trigger_detonate(hit_pos, hit_normal, direct_vid)
			return

	global_position = next_pos

func _trigger_detonate(hit_pos: Vector3, hit_normal: Vector3, direct_victim_id: int) -> void:
	if _exploded:
		return
	_exploded = true
	global_position = hit_pos
	detonated.emit(self, hit_pos, hit_normal, direct_victim_id)
	queue_free()
