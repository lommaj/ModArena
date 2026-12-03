class_name JumpPad
extends Node3D

# Deterministic ballistic jump pad.
# Evaluated directly inside the 128Hz movement tick so client prediction matches server physics.

@export var trigger_radius: float = 1.45
@export var trigger_height: float = 1.25
@export var target_point: Vector3 = Vector3(0.0, 4.6, -15.2)
@export var apex_clearance: float = 2.4

var _ring_mesh: MeshInstance3D
var _inner_ring: MeshInstance3D
var _pulse_time: float = 0.0

func setup(pad_pos: Vector3, launch_target: Vector3, clearance_above_target: float = 2.4, radius: float = 1.45) -> void:
	position = pad_pos
	target_point = launch_target
	apex_clearance = maxf(clearance_above_target, 1.4)
	trigger_radius = radius
	add_to_group("jump_pads")

	if DisplayServer.get_name() != "headless":
		_build_visual()

func _build_visual() -> void:
	var base := MeshInstance3D.new()
	var bc := CylinderMesh.new()
	bc.top_radius = trigger_radius
	bc.bottom_radius = trigger_radius * 1.14
	bc.height = 0.14
	base.mesh = bc
	base.position = Vector3(0.0, 0.07, 0.0)
	var bmat := StandardMaterial3D.new()
	bmat.albedo_color = Color(0.14, 0.17, 0.21)
	bmat.metallic = 0.72
	bmat.roughness = 0.34
	base.material_override = bmat
	add_child(base)

	var rmat := StandardMaterial3D.new()
	rmat.albedo_color = Color(0.15, 0.92, 1.0)
	rmat.emission_enabled = true
	rmat.emission = Color(0.15, 0.92, 1.0)
	rmat.emission_energy_multiplier = 3.2

	_ring_mesh = MeshInstance3D.new()
	var torus := TorusMesh.new()
	torus.inner_radius = trigger_radius * 0.68
	torus.outer_radius = trigger_radius * 0.94
	_ring_mesh.mesh = torus
	_ring_mesh.position = Vector3(0.0, 0.17, 0.0)
	_ring_mesh.material_override = rmat
	add_child(_ring_mesh)

	_inner_ring = MeshInstance3D.new()
	var t2 := TorusMesh.new()
	t2.inner_radius = trigger_radius * 0.34
	t2.outer_radius = trigger_radius * 0.50
	_inner_ring.mesh = t2
	_inner_ring.position = Vector3(0.0, 0.35, 0.0)
	_inner_ring.material_override = rmat
	add_child(_inner_ring)

	# Translucent vertical launch column beacon so jump pads read cleanly across the arena
	var beam := MeshInstance3D.new()
	var beam_cyl := CylinderMesh.new()
	beam_cyl.top_radius = trigger_radius * 0.58
	beam_cyl.bottom_radius = trigger_radius * 0.78
	beam_cyl.height = 2.6
	beam_cyl.radial_segments = 16
	beam.mesh = beam_cyl
	beam.position = Vector3(0.0, 1.4, 0.0)
	beam.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var beam_mat := StandardMaterial3D.new()
	beam_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	beam_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	beam_mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	beam_mat.albedo_color = Color(0.15, 0.92, 1.0, 0.14)
	beam.material_override = beam_mat
	add_child(beam)

	var light := OmniLight3D.new()
	light.light_color = Color(0.15, 0.92, 1.0)
	light.light_energy = 2.8
	light.omni_range = 7.0
	light.position = Vector3(0.0, 0.7, 0.0)
	add_child(light)

func _process(delta: float) -> void:
	if _ring_mesh == null:
		return
	_pulse_time += delta * 4.0
	_ring_mesh.position.y = 0.18 + sin(_pulse_time) * 0.05
	if _inner_ring != null:
		var cycle: float = fmod(_pulse_time * 0.5, 1.0)
		_inner_ring.position.y = lerpf(0.20, 1.55, cycle)
		var s: float = lerpf(1.0, 0.55, cycle)
		_inner_ring.scale = Vector3(s, 1.0, s)

func is_point_inside(world_pos: Vector3) -> bool:
	var local_offset: Vector3 = world_pos - global_position
	if local_offset.y < -0.35 or local_offset.y > trigger_height:
		return false
	var horiz_sq: float = local_offset.x * local_offset.x + local_offset.z * local_offset.z
	return horiz_sq <= trigger_radius * trigger_radius

# High-apex ballistic launch: shoots high above target_point.y first so players
# always clear upper-deck balcony edges cleanly without hitting ceilings.
func compute_launch_velocity(from_world_pos: Vector3, gravity: float) -> Vector3:
	var g: float = maxf(gravity, 1.0)
	var apex_y: float = maxf(from_world_pos.y, target_point.y) + apex_clearance
	var rise_h: float = maxf(apex_y - from_world_pos.y, 0.5)
	var drop_h: float = maxf(apex_y - target_point.y, 0.2)
	var vy: float = sqrt(2.0 * g * rise_h)
	var t_up: float = vy / g
	var t_down: float = sqrt(2.0 * drop_h / g)
	var total_t: float = maxf(t_up + t_down, 0.35)
	var vx: float = (target_point.x - from_world_pos.x) / total_t
	var vz: float = (target_point.z - from_world_pos.z) / total_t
	return Vector3(vx, vy, vz)
