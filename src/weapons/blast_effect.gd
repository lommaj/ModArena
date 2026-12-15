class_name BlastEffect
extends Node3D

const SPRITE_SHADER = preload("res://src/weapons/blast_sprite.gdshader")
const WAVE_SHADER = preload("res://src/weapons/blast_wave.gdshader")
const MAX_SPARKS: int = 32

var active: bool = false
var sequence: int = 0
var age: float = 0.0
var duration: float = 0.9
var fire: MeshInstance3D
var smoke: MeshInstance3D
var wave: MeshInstance3D
var sparks: MultiMeshInstance3D
var _fire_material: ShaderMaterial
var _smoke_material: ShaderMaterial
var _spark_material: StandardMaterial3D
var _wave_material: ShaderMaterial
var _velocities := PackedVector3Array()
var _size: float = 1.0
var _normal := Vector3.UP
var _rng := RandomNumberGenerator.new()

func prepare(sprite: QuadMesh, spark_mesh: BoxMesh) -> void:
	fire = MeshInstance3D.new()
	smoke = MeshInstance3D.new()
	_fire_material = ShaderMaterial.new()
	_fire_material.shader = SPRITE_SHADER
	_smoke_material = ShaderMaterial.new()
	_smoke_material.shader = SPRITE_SHADER
	_smoke_material.set_shader_parameter("smoke", true)
	for instance in [smoke, fire]:
		instance.mesh = sprite
		# The shader rotates these quads toward the camera, outside their flat bounds.
		instance.custom_aabb = AABB(Vector3(-1, -1, -1), Vector3(2, 2, 2))
		instance.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		add_child(instance)
	fire.material_override = _fire_material
	smoke.material_override = _smoke_material
	_smoke_material.render_priority = -1
	wave = MeshInstance3D.new()
	wave.mesh = sprite
	wave.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_wave_material = ShaderMaterial.new()
	_wave_material.shader = WAVE_SHADER
	wave.material_override = _wave_material
	add_child(wave)
	sparks = MultiMeshInstance3D.new()
	sparks.multimesh = MultiMesh.new()
	sparks.multimesh.transform_format = MultiMesh.TRANSFORM_3D
	sparks.multimesh.instance_count = MAX_SPARKS
	sparks.multimesh.mesh = spark_mesh
	# Bounds include the longest permitted ballistic spark and its gravity arc.
	sparks.multimesh.custom_aabb = AABB(Vector3(-24, -32, -24), Vector3(48, 56, 48))
	_spark_material = StandardMaterial3D.new()
	_spark_material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	_spark_material.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	_spark_material.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	sparks.material_override = _spark_material
	sparks.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(sparks)
	_velocities.resize(MAX_SPARKS)
	reset()

func start(at: Vector3, normal: Vector3, radius: float, color: Color, options: Dictionary, detailed: bool, seed_value: int) -> void:
	age = 0.0
	duration = clampf(float(options.get("explosion_lifetime", 0.9)), 0.2, 1.5)
	_size = clampf(float(options.get("explosion_size", radius * 0.65)), 0.5, 8.0)
	_normal = normal.normalized() if normal.length_squared() > 0.001 else Vector3.UP
	global_transform = Transform3D(Basis.IDENTITY, at + _normal * 0.08)
	_fire_material.set_shader_parameter("tint", color)
	_wave_material.set_shader_parameter("tint", color)
	wave.basis = Basis.looking_at(-_normal, Vector3.UP if absf(_normal.y) < 0.95 else Vector3.FORWARD)
	_fire_material.set_shader_parameter("seed_offset", float(seed_value % 4096))
	_smoke_material.set_shader_parameter("seed_offset", float(seed_value % 4096))
	_spark_material.albedo_color = color.lerp(Color(1.0, 0.85, 0.5), 0.6) * 2.0
	smoke.visible = detailed and bool(options.get("smoke", true))
	sparks.multimesh.visible_instance_count = clampi(int(options.get("spark_count", 24)), 0, MAX_SPARKS if detailed else 10)
	_rng.seed = seed_value
	for i in range(sparks.multimesh.visible_instance_count):
		var direction := Vector3(_rng.randf_range(-1.0, 1.0), _rng.randf_range(-1.0, 1.0), _rng.randf_range(-1.0, 1.0))
		if direction.dot(_normal) < 0.0:
			direction = direction.bounce(_normal)
		_velocities[i] = (direction + _normal * 0.4).normalized() * _rng.randf_range(3.5, 13.0)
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
	var progress: float = age / duration
	var fire_progress: float = minf(progress * 2.3, 1.0)
	var fire_size: float = _size * lerpf(0.12, 1.0, 1.0 - pow(1.0 - fire_progress, 3.0))
	fire.scale = Vector3.ONE * fire_size
	fire.visible = fire_progress < 1.0
	_fire_material.set_shader_parameter("progress", fire_progress)
	wave.visible = fire_progress < 1.0
	wave.scale = Vector3.ONE * _size * lerpf(0.3, 1.8, fire_progress)
	_wave_material.set_shader_parameter("progress", fire_progress)
	smoke.scale = Vector3.ONE * _size * lerpf(0.5, 1.5, progress)
	smoke.position = _normal * age * 0.6 + Vector3.UP * age * 0.8
	_smoke_material.set_shader_parameter("progress", progress)
	_spark_material.albedo_color.a = pow(1.0 - progress, 2.0)
	for i in range(sparks.multimesh.visible_instance_count):
		var velocity: Vector3 = _velocities[i] + Vector3.DOWN * age * 12.0
		var direction: Vector3 = velocity.normalized()
		var axes := Basis.looking_at(direction, Vector3.UP if absf(direction.y) < 0.95 else Vector3.RIGHT)
		var position: Vector3 = _velocities[i] * age + Vector3.DOWN * 6.0 * age * age
		sparks.multimesh.set_instance_transform(i, Transform3D(axes.scaled(Vector3(0.018, 0.018, lerpf(0.26, 0.04, progress))), position))

func reset() -> void:
	active = false
	visible = false
