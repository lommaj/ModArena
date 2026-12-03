class_name Viewmodel
extends Node3D

# Procedural first-person weapon viewmodel for Railgun and Rocket Launcher.
# Handles velocity sway, firing recoil kick, and reload glow indicators.

const VIEWMODEL_RENDER_LAYER: int = 1 << 1 # Dedicated render layer 2 for 56-deg FOV overlay camera

var _railgun_mesh: RailgunMesh
var _rocket_mesh: RocketLauncherMesh
var _active_weapon: String = GameConstants.WEAPON_RAILGUN

var _base_pos := Vector3(0.23, -0.19, -0.54)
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
	_assign_render_layer_recursive(self)
	set_weapon(GameConstants.WEAPON_RAILGUN)

func _build_railgun() -> void:
	_railgun_mesh = RailgunMesh.new()
	_railgun_mesh.name = "RailgunViewmodel"
	_railgun_mesh.scale = Vector3.ONE * 0.78
	_railgun_mesh.rotation_degrees = Vector3(-1.0, 4.5, 0.0)
	add_child(_railgun_mesh)
	_railgun_mesh.build(true)

func _build_rocket_launcher() -> void:
	_rocket_mesh = RocketLauncherMesh.new()
	_rocket_mesh.name = "RocketLauncherViewmodel"
	_rocket_mesh.scale = Vector3.ONE * 0.74
	_rocket_mesh.rotation_degrees = Vector3(-1.0, 4.0, 0.0)
	_rocket_mesh.position = Vector3(0.02, 0.0, -0.02)
	add_child(_rocket_mesh)
	_rocket_mesh.build(true)

func _assign_render_layer_recursive(node: Node) -> void:
	if node is VisualInstance3D:
		var vi := node as VisualInstance3D
		vi.layers = VIEWMODEL_RENDER_LAYER
		if vi is GeometryInstance3D:
			(vi as GeometryInstance3D).cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	elif node is Light3D:
		(node as Light3D).light_cull_mask = VIEWMODEL_RENDER_LAYER
	for child in node.get_children():
		_assign_render_layer_recursive(child)

func set_weapon(weapon_id: String) -> void:
	if _active_weapon != weapon_id:
		_switch_dip = 0.16
	_active_weapon = weapon_id
	if _railgun_mesh != null:
		_railgun_mesh.visible = (weapon_id == GameConstants.WEAPON_RAILGUN)
	if _rocket_mesh != null:
		_rocket_mesh.visible = (weapon_id == GameConstants.WEAPON_ROCKET)

func trigger_recoil(amount: float) -> void:
	_recoil_z = minf(_recoil_z + amount * 0.48, 0.22)
	_recoil_pitch = minf(_recoil_pitch + amount * 0.55, 0.28)
	if _active_weapon == GameConstants.WEAPON_RAILGUN and _railgun_mesh != null:
		_railgun_mesh.trigger_fire_flash()
	elif _active_weapon == GameConstants.WEAPON_ROCKET and _rocket_mesh != null:
		_rocket_mesh.trigger_fire_cycle()

func update_visual(velocity: Vector3, on_floor: bool, cooldown_ratio: float, delta: float, zoom_alpha: float = 0.0) -> void:
	if DisplayServer.get_name() == "headless":
		return
	var h_speed: float = Vector2(velocity.x, velocity.z).length()
	if on_floor and h_speed > 0.5:
		_bob_time += delta * clampf(h_speed * 0.9, 4.0, 12.0)
	var bob_scale: float = clampf(h_speed / 10.0, 0.0, 1.0) * lerpf(1.0, 0.25, zoom_alpha)
	var bob_x: float = cos(_bob_time) * 0.012 * bob_scale
	var bob_y: float = absf(sin(_bob_time)) * 0.014 * bob_scale

	_recoil_z = lerpf(_recoil_z, 0.0, minf(delta * 11.0, 1.0))
	_recoil_pitch = lerpf(_recoil_pitch, 0.0, minf(delta * 10.0, 1.0))
	_switch_dip = lerpf(_switch_dip, 0.0, minf(delta * 12.0, 1.0))

	# Subtly lower & tuck viewmodel out of center sightline when zoomed in
	var zoom_offset := Vector3(0.05 * zoom_alpha, -0.07 * zoom_alpha, 0.04 * zoom_alpha)
	position = _base_pos + zoom_offset + Vector3(bob_x, -bob_y - _switch_dip, _recoil_z)
	rotation = Vector3(_recoil_pitch - _switch_dip * 1.4, 0.0, 0.0)

	var charge_01: float = 1.0 - clampf(cooldown_ratio, 0.0, 1.0)
	if _railgun_mesh != null and _active_weapon == GameConstants.WEAPON_RAILGUN:
		_railgun_mesh.set_charge(charge_01)
	elif _rocket_mesh != null and _active_weapon == GameConstants.WEAPON_ROCKET:
		_rocket_mesh.set_charge(charge_01)
