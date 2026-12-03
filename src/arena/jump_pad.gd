class_name JumpPad
extends Node3D

# Deterministic ballistic jump pad.
# Evaluated directly inside the 128Hz movement tick so client prediction matches server physics.

@export var trigger_radius: float = 1.35
@export var trigger_height: float = 1.1
@export var target_point: Vector3 = Vector3(0.0, 6.0, -8.0)
@export var flight_time: float = 0.88

var _ring_mesh: MeshInstance3D
var _pulse_time: float = 0.0

func setup(pad_pos: Vector3, launch_target: Vector3, duration: float = 0.88, radius: float = 1.35) -> void:
	position = pad_pos
	target_point = launch_target
	flight_time = maxf(duration, 0.35)
	trigger_radius = radius
	add_to_group("jump_pads")

	if DisplayServer.get_name() != "headless":
		_build_visual()

func _build_visual() -> void:
	var base := MeshInstance3D.new()
	var bc := CylinderMesh.new()
	bc.top_radius = trigger_radius
	bc.bottom_radius = trigger_radius * 1.12
	bc.height = 0.14
	base.mesh = bc
	base.position = Vector3(0.0, 0.07, 0.0)
	var bmat := StandardMaterial3D.new()
	bmat.albedo_color = Color(0.14, 0.17, 0.21)
	bmat.metallic = 0.7
	bmat.roughness = 0.35
	base.material_override = bmat
	add_child(base)

	_ring_mesh = MeshInstance3D.new()
	var torus := TorusMesh.new()
	torus.inner_radius = trigger_radius * 0.65
	torus.outer_radius = trigger_radius * 0.92
	_ring_mesh.mesh = torus
	_ring_mesh.position = Vector3(0.0, 0.16, 0.0)
	var rmat := StandardMaterial3D.new()
	rmat.albedo_color = Color(0.15, 0.92, 1.0)
	rmat.emission_enabled = true
	rmat.emission = Color(0.15, 0.92, 1.0)
	rmat.emission_energy_multiplier = 3.0
	_ring_mesh.material_override = rmat
	add_child(_ring_mesh)

	var light := OmniLight3D.new()
	light.light_color = Color(0.15, 0.92, 1.0)
	light.light_energy = 2.6
	light.omni_range = 6.0
	light.position = Vector3(0.0, 0.6, 0.0)
	add_child(light)

func _process(delta: float) -> void:
	if _ring_mesh == null:
		return
	_pulse_time += delta * 3.5
	_ring_mesh.position.y = 0.18 + sin(_pulse_time) * 0.05

func is_point_inside(world_pos: Vector3) -> bool:
	var local_offset: Vector3 = world_pos - global_position
	if local_offset.y < -0.35 or local_offset.y > trigger_height:
		return false
	var horiz_sq: float = local_offset.x * local_offset.x + local_offset.z * local_offset.z
	return horiz_sq <= trigger_radius * trigger_radius

func compute_launch_velocity(from_world_pos: Vector3, gravity: float) -> Vector3:
	var disp: Vector3 = target_point - from_world_pos
	var t: float = flight_time
	var vx: float = disp.x / t
	var vz: float = disp.z / t
	var vy: float = (disp.y + 0.5 * gravity * t * t) / t
	return Vector3(vx, vy, vz)
