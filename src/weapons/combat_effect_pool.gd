class_name CombatEffectPool
extends Node3D

const RAIL_CAPACITY: int = 16
const BLAST_CAPACITY: int = 12
const LIGHT_CAPACITY: int = 6
const LOW_RAIL_LIMIT: int = 8
const LOW_BLAST_LIMIT: int = 6
const LOW_LIGHT_LIMIT: int = 2

var rails: Array[RailEffect] = []
var blasts: Array[BlastEffect] = []
var lights: Array[OmniLight3D] = []
var detailed: bool = true
var recycled: int = 0
var culled: int = 0
var requests: int = 0
var _light_ages := PackedFloat32Array()
var _light_energy := PackedFloat32Array()
var _light_sequences := PackedInt64Array()
var _serial: int = 0

func _ready() -> void:
	if DisplayServer.get_name() == "headless":
		set_process(false)
		return
	var tube := CylinderMesh.new()
	tube.top_radius = 1.0
	tube.bottom_radius = 1.0
	tube.height = 1.0
	tube.radial_segments = 16
	tube.rings = 1
	tube.cap_top = false
	tube.cap_bottom = false
	for i in range(RAIL_CAPACITY):
		var effect := RailEffect.new()
		add_child(effect)
		effect.prepare(tube)
		rails.append(effect)
	var sprite := QuadMesh.new()
	sprite.size = Vector2(2.0, 2.0)
	var spark := BoxMesh.new()
	spark.size = Vector3.ONE
	for i in range(BLAST_CAPACITY):
		var effect := BlastEffect.new()
		add_child(effect)
		effect.prepare(sprite, spark)
		blasts.append(effect)
	for i in range(LIGHT_CAPACITY):
		var light := OmniLight3D.new()
		light.shadow_enabled = false
		light.visible = false
		add_child(light)
		lights.append(light)
		_light_ages.append(1.0)
		_light_energy.append(0.0)
		_light_sequences.append(0)

func set_quality(full: bool) -> void:
	detailed = full
	# Discard transient cosmetics when changing budgets; existing gameplay continues.
	for effect in rails:
		effect.reset()
	for effect in blasts:
		effect.reset()
	for light in lights:
		light.visible = false

func spawn_rail(from: Vector3, to: Vector3, core_color: Color, trail_color: Color, lifetime: float, radius: float, options: Dictionary = {}) -> bool:
	requests += 1
	if rails.is_empty() or from.distance_squared_to(to) < 0.0025:
		return false
	var camera := get_viewport().get_camera_3d()
	if camera != null:
		var segment: Vector3 = to - from
		var t: float = clampf((camera.global_position - from).dot(segment) / segment.length_squared(), 0.0, 1.0)
		if not _near_camera(from + segment * t):
			culled += 1
			return false
	var slot: RailEffect = _acquire(rails, RAIL_CAPACITY if detailed else LOW_RAIL_LIMIT)
	_serial += 1
	slot.sequence = _serial
	slot.start(from, to, core_color, trail_color, lifetime, clampf(radius, 0.0, 0.4), options, detailed)
	_flash(to, trail_color, 5.0, 6.0)
	return true

func spawn_blast(at: Vector3, radius: float, color: Color, normal: Vector3, options: Dictionary = {}) -> bool:
	requests += 1
	if blasts.is_empty():
		return false
	if not _near_camera(at):
		culled += 1
		return false
	var slot: BlastEffect = _acquire(blasts, BLAST_CAPACITY if detailed else LOW_BLAST_LIMIT)
	_serial += 1
	slot.sequence = _serial
	slot.start(at, normal, radius, color, options, detailed, _serial)
	_flash(at + normal * 0.2, color, 9.0, clampf(radius * 2.0, 2.0, 12.0))
	return true

func _acquire(pool: Array, limit: int) -> Node3D:
	var oldest: Node3D = pool[0]
	for i in range(limit):
		var effect: Node3D = pool[i]
		if not effect.active:
			return effect
		if effect.sequence < oldest.sequence:
			oldest = effect
	recycled += 1
	return oldest

func _near_camera(at: Vector3) -> bool:
	var camera := get_viewport().get_camera_3d()
	var distance: float = 180.0 if detailed else 120.0
	return camera == null or camera.global_position.distance_squared_to(at) <= distance * distance

func _flash(at: Vector3, color: Color, energy: float, radius: float) -> void:
	if not _near_camera(at):
		return
	var count: int = LIGHT_CAPACITY if detailed else LOW_LIGHT_LIMIT
	var slot: int = 0
	for i in range(count):
		if not lights[i].visible:
			slot = i
			break
		if _light_sequences[i] < _light_sequences[slot]:
			slot = i
	var light: OmniLight3D = lights[slot]
	light.global_position = at
	light.light_color = color
	light.light_energy = energy
	light.omni_range = radius
	light.visible = true
	_light_ages[slot] = 0.0
	_light_energy[slot] = energy
	_light_sequences[slot] = _serial

func _process(delta: float) -> void:
	advance(delta)

# A single clock also lets the preview capture an exact effect age.
func advance(delta: float) -> void:
	for effect in rails:
		effect.advance(delta)
	for effect in blasts:
		effect.advance(delta)
	for i in range(lights.size()):
		if lights[i].visible:
			_light_ages[i] += delta
			var fade: float = maxf(1.0 - _light_ages[i] / 0.18, 0.0)
			lights[i].light_energy = _light_energy[i] * fade * fade
			lights[i].visible = fade > 0.0

func stats() -> Dictionary:
	var active_rails: int = 0
	var active_blasts: int = 0
	var active_lights: int = 0
	var spark_count: int = 0
	for effect in rails:
		active_rails += int(effect.active)
	for effect in blasts:
		active_blasts += int(effect.active)
		if effect.active:
			spark_count += effect.sparks.multimesh.visible_instance_count
	for light in lights:
		active_lights += int(light.visible)
	return {
		"quality": "full" if detailed else "competitive",
		"rail_capacity": rails.size(),
		"blast_capacity": blasts.size(),
		"light_capacity": lights.size(),
		"rail_limit": mini(rails.size(), RAIL_CAPACITY if detailed else LOW_RAIL_LIMIT),
		"blast_limit": mini(blasts.size(), BLAST_CAPACITY if detailed else LOW_BLAST_LIMIT),
		"light_limit": mini(lights.size(), LIGHT_CAPACITY if detailed else LOW_LIGHT_LIMIT),
		"active_rails": active_rails,
		"active_blasts": active_blasts,
		"active_lights": active_lights,
		"active_sparks": spark_count,
		"recycled": recycled,
		"culled": culled,
		"requests": requests,
	}
