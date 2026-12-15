class_name RailEffect
extends Node3D

const TRAIL_SHADER = preload("res://src/weapons/rail_trail.gdshader")

var active: bool = false
var sequence: int = 0
var age: float = 0.0
var duration: float = 0.5
var core: MeshInstance3D
var spiral: MeshInstance3D
var halo: MeshInstance3D
var _core_material: ShaderMaterial
var _spiral_material: ShaderMaterial
var _halo_material: ShaderMaterial

func prepare(mesh: CylinderMesh) -> void:
	core = MeshInstance3D.new()
	spiral = MeshInstance3D.new()
	halo = MeshInstance3D.new()
	_core_material = ShaderMaterial.new()
	_core_material.shader = TRAIL_SHADER
	_spiral_material = ShaderMaterial.new()
	_spiral_material.shader = TRAIL_SHADER
	_spiral_material.set_shader_parameter("spiral", true)
	_halo_material = ShaderMaterial.new()
	_halo_material.shader = TRAIL_SHADER
	_halo_material.set_shader_parameter("halo", true)
	for instance in [core, spiral, halo]:
		instance.mesh = mesh
		instance.rotation.x = PI * 0.5
		instance.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		add_child(instance)
	core.material_override = _core_material
	spiral.material_override = _spiral_material
	halo.material_override = _halo_material
	reset()

func start(from: Vector3, to: Vector3, core_color: Color, trail_color: Color, lifetime: float, radius: float, options: Dictionary, detailed: bool) -> void:
	age = 0.0
	duration = clampf(lifetime, 0.05, 1.5)
	var distance: float = from.distance_to(to)
	var direction: Vector3 = (to - from) / distance
	global_transform = Transform3D(Basis.looking_at(direction, Vector3.UP if absf(direction.y) < 0.95 else Vector3.RIGHT), from)
	var width: float = clampf(float(options.get("beam_width", 0.022)), 0.005, 0.08)
	core.scale = Vector3(width, distance, width)
	halo.scale = Vector3(width * 4.0, distance, width * 4.0)
	spiral.scale = Vector3(maxf(radius, 0.001), distance, maxf(radius, 0.001))
	core.position.z = -distance * 0.5
	spiral.position.z = -distance * 0.5
	halo.position.z = -distance * 0.5
	halo.visible = detailed
	spiral.visible = detailed and radius > 0.0
	_core_material.set_shader_parameter("tint", core_color)
	_spiral_material.set_shader_parameter("tint", trail_color)
	_halo_material.set_shader_parameter("tint", trail_color)
	_spiral_material.set_shader_parameter("beam_length", distance)
	_spiral_material.set_shader_parameter("turns_per_meter", clampf(float(options.get("beam_turns_per_meter", 0.65)), 0.0, 2.0))
	active = true
	visible = true
	advance(0.0)

func advance(delta: float) -> void:
	if not active:
		return
	age += delta
	if age >= duration:
		reset()
		return
	var fade: float = pow(1.0 - age / duration, 1.6)
	_core_material.set_shader_parameter("fade", fade)
	_spiral_material.set_shader_parameter("fade", fade)
	_halo_material.set_shader_parameter("fade", fade)
	_spiral_material.set_shader_parameter("age", age)

func reset() -> void:
	active = false
	visible = false
