class_name Viewmodel
extends Node3D

# Procedural first-person weapon viewmodel for Railgun and Rocket Launcher.
# Handles velocity sway, firing recoil kick, and reload glow indicators.

const VIEWMODEL_RENDER_LAYER: int = 1 << 1 # Dedicated render layer 2 for 56-deg FOV overlay camera

var _railgun_mesh: RailgunMesh
var _rocket_mesh: RocketLauncherMesh
var _hands_root: Node3D
var _muzzle_light: OmniLight3D
var _active_weapon: String = GameConstants.WEAPON_RAILGUN
var _variant: String = "armored"

var _base_pos := Vector3(0.23, -0.19, -0.54)
var _recoil_z: float = 0.0
var _recoil_pitch: float = 0.0
var _switch_dip: float = 0.0
var _bob_time: float = 0.0
var _muzzle_flash_t: float = 0.0

func _ready() -> void:
	if DisplayServer.get_name() == "headless":
		return
	position = _base_pos
	_build_railgun()
	_build_rocket_launcher()
	_build_first_person_hands(_variant)
	_muzzle_light = OmniLight3D.new()
	_muzzle_light.position = Vector3(0.0, 0.04, -0.58)
	_muzzle_light.light_energy = 0.0
	_muzzle_light.omni_range = 3.0
	add_child(_muzzle_light)
	_assign_render_layer_recursive(self)
	set_weapon(GameConstants.WEAPON_RAILGUN)

func set_variant(variant_name: String) -> void:
	_variant = variant_name if not variant_name.is_empty() else "armored"
	if DisplayServer.get_name() == "headless" or not is_inside_tree():
		return
	_build_first_person_hands(_variant)
	_assign_render_layer_recursive(_hands_root)

func _build_first_person_hands(variant_name: String) -> void:
	if _hands_root != null and is_instance_valid(_hands_root):
		_hands_root.queue_free()
	_hands_root = Node3D.new()
	_hands_root.name = "FirstPersonHands"
	add_child(_hands_root)

	var mats := ArmorMeshBuilder.ArmorMaterials.create(Color(0.20, 0.90, 1.0))
	var forearm_mat: Material = mats.skin if variant_name == "commando" else mats.armor
	var glove_mat: Material = mats.leather_glove if variant_name == "commando" else mats.armor_dark

	# Right gloved hand & wrist gripping pistol grip
	var r_arm := MeshInstance3D.new()
	var rc := CylinderMesh.new()
	rc.top_radius = 0.036
	rc.bottom_radius = 0.044
	rc.height = 0.24
	rc.radial_segments = 12
	r_arm.mesh = rc
	r_arm.position = Vector3(0.035, -0.145, 0.285)
	r_arm.rotation_degrees = Vector3(68.0, -14.0, -10.0)
	r_arm.material_override = forearm_mat
	_hands_root.add_child(r_arm)

	var r_glove := MeshInstance3D.new()
	var rg := BoxMesh.new()
	rg.size = Vector3(0.068, 0.072, 0.088)
	r_glove.mesh = rg
	r_glove.position = Vector3(0.008, -0.105, 0.195)
	r_glove.rotation_degrees = Vector3(14.0, 0.0, 0.0)
	r_glove.material_override = glove_mat
	_hands_root.add_child(r_glove)

	# Left supporting forearm & gloved hand cradling under-barrel foregrip
	var l_arm := MeshInstance3D.new()
	var lc := CylinderMesh.new()
	lc.top_radius = 0.035
	lc.bottom_radius = 0.043
	lc.height = 0.30
	lc.radial_segments = 12
	l_arm.mesh = lc
	l_arm.position = Vector3(-0.145, -0.135, 0.035)
	l_arm.rotation_degrees = Vector3(62.0, 42.0, 18.0)
	l_arm.material_override = forearm_mat
	_hands_root.add_child(l_arm)

	var l_glove := MeshInstance3D.new()
	var lg := BoxMesh.new()
	lg.size = Vector3(0.072, 0.062, 0.092)
	l_glove.mesh = lg
	l_glove.position = Vector3(-0.025, -0.092, -0.115)
	l_glove.rotation_degrees = Vector3(-12.0, 18.0, 0.0)
	l_glove.material_override = glove_mat
	_hands_root.add_child(l_glove)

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

func _is_launcher_weapon(weapon_id: String) -> bool:
	var cfg: Dictionary = ModConfigLoader.get_weapon(weapon_id)
	var style: String = str(cfg.get("visual_style", ""))
	if style == "rocket" or style == "grenade_launcher":
		return true
	return weapon_id == GameConstants.WEAPON_ROCKET or weapon_id == "grenade_launcher"

func set_weapon(weapon_id: String) -> void:
	if _active_weapon != weapon_id:
		_switch_dip = 0.16
	_active_weapon = weapon_id
	var use_launcher: bool = _is_launcher_weapon(weapon_id)
	if _railgun_mesh != null:
		_railgun_mesh.visible = not use_launcher
		if weapon_id == "sniper_rifle":
			_railgun_mesh.scale = Vector3(0.72, 0.72, 0.94)
		elif weapon_id == "single_shotgun" or weapon_id == "super_shotgun":
			_railgun_mesh.scale = Vector3(0.86, 0.78, 0.66)
		elif weapon_id == "nailgun":
			_railgun_mesh.scale = Vector3(0.74, 0.74, 0.60)
		else:
			_railgun_mesh.scale = Vector3.ONE * 0.78
	if _rocket_mesh != null:
		_rocket_mesh.visible = use_launcher
		if weapon_id == "grenade_launcher":
			_rocket_mesh.scale = Vector3(0.84, 0.80, 0.62)
		else:
			_rocket_mesh.scale = Vector3.ONE * 0.74

func trigger_recoil(amount: float) -> void:
	_recoil_z = minf(_recoil_z + amount * 0.48, 0.22)
	_recoil_pitch = minf(_recoil_pitch + amount * 0.55, 0.28)
	_muzzle_flash_t = 0.09
	var use_launcher: bool = _is_launcher_weapon(_active_weapon)
	if _muzzle_light != null:
		var wcfg: Dictionary = ModConfigLoader.get_weapon(_active_weapon)
		var ac: Array = wcfg.get("accent_color", [])
		if ac.size() >= 3:
			_muzzle_light.light_color = Color(float(ac[0]), float(ac[1]), float(ac[2]))
		else:
			_muzzle_light.light_color = Color(1.0, 0.55, 0.16) if use_launcher else Color(0.22, 0.92, 1.0)
		_muzzle_light.light_energy = 7.0
	if not use_launcher and _railgun_mesh != null:
		_railgun_mesh.trigger_fire_flash()
	elif use_launcher and _rocket_mesh != null:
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

	if _muzzle_flash_t > 0.0 and _muzzle_light != null:
		_muzzle_flash_t = maxf(_muzzle_flash_t - delta, 0.0)
		_muzzle_light.light_energy = (_muzzle_flash_t / 0.09) * 7.0

	var charge_01: float = 1.0 - clampf(cooldown_ratio, 0.0, 1.0)
	var use_launcher: bool = _is_launcher_weapon(_active_weapon)
	if not use_launcher and _railgun_mesh != null:
		_railgun_mesh.set_charge(charge_01)
	elif use_launcher and _rocket_mesh != null:
		_rocket_mesh.set_charge(charge_01)
