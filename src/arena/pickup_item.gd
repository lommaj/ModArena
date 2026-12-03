class_name PickupItem
extends Node3D

# Respawning arena pickup (Mega Health or Armor). Server-authoritative state synced by ID.

enum PickupKind {
	MEGA_HEALTH = 0,
	ARMOR = 1,
}

var pickup_id: int = 0
var kind: int = PickupKind.MEGA_HEALTH
var amount: float = 50.0
var respawn_time: float = 16.0
var trigger_radius: float = 1.05

var is_available: bool = true
var _respawn_timer: float = 0.0
var _visual_root: Node3D
var _spin_t: float = 0.0

func setup(id: int, pos: Vector3, pickup_kind: int) -> void:
	pickup_id = id
	kind = pickup_kind
	position = pos
	if kind == PickupKind.MEGA_HEALTH:
		amount = 50.0
		respawn_time = 15.0
	else:
		amount = 75.0
		respawn_time = 18.0
	add_to_group("pickups")

	if DisplayServer.get_name() != "headless":
		_build_visual()

func _build_visual() -> void:
	var pad := MeshInstance3D.new()
	var pm := CylinderMesh.new()
	pm.top_radius = 0.62
	pm.bottom_radius = 0.72
	pm.height = 0.08
	pad.mesh = pm
	pad.position = Vector3(0.0, 0.04, 0.0)
	var pmat := StandardMaterial3D.new()
	pmat.albedo_color = Color(0.15, 0.17, 0.20)
	pmat.metallic = 0.65
	pmat.roughness = 0.4
	pad.material_override = pmat
	add_child(pad)

	_visual_root = Node3D.new()
	_visual_root.position = Vector3(0.0, 0.72, 0.0)
	add_child(_visual_root)

	var mat := StandardMaterial3D.new()
	if kind == PickupKind.MEGA_HEALTH:
		mat.albedo_color = Color(0.18, 0.95, 0.52)
		mat.emission_enabled = true
		mat.emission = Color(0.18, 0.95, 0.52)
		mat.emission_energy_multiplier = 2.4
		# Health cross
		var bar_v := MeshInstance3D.new()
		var bv := BoxMesh.new()
		bv.size = Vector3(0.16, 0.48, 0.16)
		bar_v.mesh = bv
		bar_v.material_override = mat
		_visual_root.add_child(bar_v)

		var bar_h := MeshInstance3D.new()
		var bh := BoxMesh.new()
		bh.size = Vector3(0.48, 0.16, 0.16)
		bar_h.mesh = bh
		bar_h.material_override = mat
		_visual_root.add_child(bar_h)
	else:
		mat.albedo_color = Color(1.0, 0.72, 0.14)
		mat.emission_enabled = true
		mat.emission = Color(1.0, 0.72, 0.14)
		mat.emission_energy_multiplier = 2.4
		var shield := MeshInstance3D.new()
		var sm := PrismMesh.new()
		sm.size = Vector3(0.46, 0.52, 0.22)
		shield.mesh = sm
		shield.material_override = mat
		_visual_root.add_child(shield)

func _process(delta: float) -> void:
	if _visual_root != null:
		_spin_t += delta
		_visual_root.rotation.y = _spin_t * 2.2
		_visual_root.position.y = 0.72 + sin(_spin_t * 3.0) * 0.08
		_visual_root.visible = is_available

func server_tick(dt: float) -> bool:
	if is_available:
		return false
	_respawn_timer -= dt
	if _respawn_timer <= 0.0:
		is_available = true
		return true
	return false

func set_available(avail: bool) -> void:
	is_available = avail
	if not avail:
		_respawn_timer = respawn_time

func is_point_inside(world_pos: Vector3) -> bool:
	if not is_available:
		return false
	var d: Vector3 = world_pos - global_position
	if absf(d.y) > 1.4:
		return false
	return (d.x * d.x + d.z * d.z) <= trigger_radius * trigger_radius
