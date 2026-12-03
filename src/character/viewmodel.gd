class_name Viewmodel
extends Node3D

# Procedural first-person weapon viewmodel for Railgun and Rocket Launcher.
# Handles velocity sway, firing recoil kick, and reload glow indicators.

var _railgun_root: Node3D
var _rocket_root: Node3D
var _rail_coil_mat: StandardMaterial3D
var _active_weapon: String = GameConstants.WEAPON_RAILGUN

var _base_pos := Vector3(0.24, -0.22, -0.44)
var _recoil_z: float = 0.0
var _recoil_pitch: float = 0.0
var _switch_dip: float = 0.0
var _bob_time: float = 0.0

func _ready() -> void:
	if DisplayServer.get_name() == "headless":
		return
	position = _base_pos
	_build_railgun()
	_build_rocket_launcher()
	set_weapon(GameConstants.WEAPON_RAILGUN)

func _build_railgun() -> void:
	_railgun_root = Node3D.new()
	add_child(_railgun_root)

	var metal := StandardMaterial3D.new()
	metal.albedo_color = Color(0.16, 0.19, 0.24)
	metal.metallic = 0.72
	metal.roughness = 0.30

	_rail_coil_mat = StandardMaterial3D.new()
	_rail_coil_mat.albedo_color = Color(0.22, 0.88, 1.0)
	_rail_coil_mat.emission_enabled = true
	_rail_coil_mat.emission = Color(0.22, 0.88, 1.0)
	_rail_coil_mat.emission_energy_multiplier = 2.6

	var receiver := MeshInstance3D.new()
	var rbox := BoxMesh.new()
	rbox.size = Vector3(0.09, 0.11, 0.36)
	receiver.mesh = rbox
	receiver.material_override = metal
	_railgun_root.add_child(receiver)

	# Parallel twin electromagnetic rails
	for x_off in [-0.036, 0.036]:
		var rail := MeshInstance3D.new()
		var rb := BoxMesh.new()
		rb.size = Vector3(0.022, 0.036, 0.56)
		rail.mesh = rb
		rail.position = Vector3(x_off, 0.02, -0.28)
		rail.material_override = metal
		_railgun_root.add_child(rail)

	# Glowing capacitor core down the center
	var core := MeshInstance3D.new()
	var cm := BoxMesh.new()
	cm.size = Vector3(0.032, 0.024, 0.48)
	core.mesh = cm
	core.position = Vector3(0.0, 0.02, -0.25)
	core.material_override = _rail_coil_mat
	_railgun_root.add_child(core)

	# Capacitor rings
	for z_off in [-0.14, -0.28, -0.42]:
		var ring := MeshInstance3D.new()
		var rm := BoxMesh.new()
		rm.size = Vector3(0.105, 0.075, 0.022)
		ring.mesh = rm
		ring.position = Vector3(0.0, 0.02, z_off)
		ring.material_override = _rail_coil_mat
		_railgun_root.add_child(ring)

func _build_rocket_launcher() -> void:
	_rocket_root = Node3D.new()
	add_child(_rocket_root)

	var hull := StandardMaterial3D.new()
	hull.albedo_color = Color(0.22, 0.23, 0.25)
	hull.metallic = 0.65
	hull.roughness = 0.42

	var hazard := StandardMaterial3D.new()
	hazard.albedo_color = Color(1.0, 0.45, 0.12)
	hazard.emission_enabled = true
	hazard.emission = Color(1.0, 0.45, 0.12)
	hazard.emission_energy_multiplier = 1.6

	var tube := MeshInstance3D.new()
	var cyl := CylinderMesh.new()
	cyl.top_radius = 0.078
	cyl.bottom_radius = 0.088
	cyl.height = 0.68
	cyl.radial_segments = 14
	tube.mesh = cyl
	tube.rotation.x = PI * 0.5
	tube.position = Vector3(0.0, 0.02, -0.18)
	tube.material_override = hull
	_rocket_root.add_child(tube)

	var collar := MeshInstance3D.new()
	var col_cyl := CylinderMesh.new()
	col_cyl.top_radius = 0.095
	col_cyl.bottom_radius = 0.095
	col_cyl.height = 0.07
	collar.mesh = col_cyl
	collar.rotation.x = PI * 0.5
	collar.position = Vector3(0.0, 0.02, -0.42)
	collar.material_override = hazard
	_rocket_root.add_child(collar)

	var side_drum := MeshInstance3D.new()
	var dm := BoxMesh.new()
	dm.size = Vector3(0.16, 0.09, 0.26)
	side_drum.mesh = dm
	side_drum.position = Vector3(0.0, -0.05, -0.04)
	side_drum.material_override = hull
	_rocket_root.add_child(side_drum)

func set_weapon(weapon_id: String) -> void:
	if _active_weapon != weapon_id:
		_switch_dip = 0.16
	_active_weapon = weapon_id
	if _railgun_root != null:
		_railgun_root.visible = (weapon_id == GameConstants.WEAPON_RAILGUN)
	if _rocket_root != null:
		_rocket_root.visible = (weapon_id == GameConstants.WEAPON_ROCKET)

func trigger_recoil(amount: float) -> void:
	_recoil_z = minf(_recoil_z + amount * 0.48, 0.22)
	_recoil_pitch = minf(_recoil_pitch + amount * 0.55, 0.28)

func update_visual(velocity: Vector3, on_floor: bool, cooldown_ratio: float, delta: float) -> void:
	if DisplayServer.get_name() == "headless":
		return
	var h_speed: float = Vector2(velocity.x, velocity.z).length()
	if on_floor and h_speed > 0.5:
		_bob_time += delta * clampf(h_speed * 0.9, 4.0, 12.0)
	var bob_x: float = cos(_bob_time) * 0.012 * clampf(h_speed / 10.0, 0.0, 1.0)
	var bob_y: float = absf(sin(_bob_time)) * 0.014 * clampf(h_speed / 10.0, 0.0, 1.0)

	_recoil_z = lerpf(_recoil_z, 0.0, minf(delta * 11.0, 1.0))
	_recoil_pitch = lerpf(_recoil_pitch, 0.0, minf(delta * 10.0, 1.0))
	_switch_dip = lerpf(_switch_dip, 0.0, minf(delta * 12.0, 1.0))

	position = _base_pos + Vector3(bob_x, -bob_y - _switch_dip, _recoil_z)
	rotation = Vector3(_recoil_pitch - _switch_dip * 1.4, 0.0, 0.0)

	if _rail_coil_mat != null:
		var ready_charge: float = 1.0 - clampf(cooldown_ratio, 0.0, 1.0)
		_rail_coil_mat.emission_energy_multiplier = lerpf(0.35, 2.8, ready_charge)
