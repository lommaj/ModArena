class_name HumanoidRig
extends Node3D

# Standardized 12-bone Skeleton3D humanoid character rig.
# Supports procedural animation, bone-scaling dismemberment with stump caps,
# per-bone hitbox world transform extraction, and optional debug hitbox display.

var skeleton: Skeleton3D
var accent_color: Color = Color(0.22, 0.85, 1.0)
var severed_mask: int = 0
var is_headless: bool = false

var _bone_defs: Array[Dictionary] = []
var _bone_attachments: Dictionary = {} # bone_id -> BoneAttachment3D
var _limb_visuals: Dictionary = {}     # bone_id -> Node3D
var _stump_caps: Dictionary = {}       # severable_bone_id -> MeshInstance3D (on parent bone)
var _hitbox_debug_meshes: Array[MeshInstance3D] = []
var _world_weapon_mesh: Node3D
var _world_railgun: RailgunMesh
var _world_rocket: Node3D
var _first_person_hidden: bool = false

var _mat_armor: StandardMaterial3D
var _mat_undersuit: StandardMaterial3D
var _mat_accent: StandardMaterial3D
var _mat_stump: StandardMaterial3D
var _mat_hitbox_debug: StandardMaterial3D

var _walk_phase: float = 0.0
var _debug_hitboxes_visible: bool = false

func setup(color: Color = Color(0.22, 0.85, 1.0), build_visuals: bool = true) -> void:
	accent_color = color
	is_headless = (not build_visuals) or (DisplayServer.get_name() == "headless")
	_bone_defs = HitboxProfile.get_bone_defs()

	skeleton = Skeleton3D.new()
	skeleton.name = "HumanoidSkeleton"
	add_child(skeleton)

	for def in _bone_defs:
		var idx: int = skeleton.add_bone(str(def["name"]))
		var parent_id: int = int(def["parent"])
		if parent_id >= 0:
			skeleton.set_bone_parent(idx, parent_id)
		var rest := Transform3D(Basis.IDENTITY, def["rest_pos"] as Vector3)
		skeleton.set_bone_rest(idx, rest)
		skeleton.set_bone_pose_position(idx, def["rest_pos"] as Vector3)
		skeleton.set_bone_pose_rotation(idx, Quaternion.IDENTITY)
		skeleton.set_bone_pose_scale(idx, Vector3.ONE)

	if not is_headless:
		_create_materials()
		_build_visual_attachments()

func _create_materials() -> void:
	_mat_armor = StandardMaterial3D.new()
	_mat_armor.albedo_color = Color(0.18, 0.21, 0.26)
	_mat_armor.metallic = 0.55
	_mat_armor.roughness = 0.38

	_mat_undersuit = StandardMaterial3D.new()
	_mat_undersuit.albedo_color = Color(0.08, 0.09, 0.11)
	_mat_undersuit.metallic = 0.15
	_mat_undersuit.roughness = 0.72

	_mat_accent = StandardMaterial3D.new()
	_mat_accent.albedo_color = accent_color
	_mat_accent.emission_enabled = true
	_mat_accent.emission = accent_color
	_mat_accent.emission_energy_multiplier = 1.85
	_mat_accent.roughness = 0.25

	_mat_stump = StandardMaterial3D.new()
	_mat_stump.albedo_color = Color(0.55, 0.04, 0.05)
	_mat_stump.roughness = 0.35
	_mat_stump.emission_enabled = true
	_mat_stump.emission = Color(0.32, 0.02, 0.02)
	_mat_stump.emission_energy_multiplier = 0.4

	_mat_hitbox_debug = StandardMaterial3D.new()
	_mat_hitbox_debug.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	_mat_hitbox_debug.albedo_color = Color(0.15, 1.0, 0.45, 0.22)
	_mat_hitbox_debug.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	_mat_hitbox_debug.cull_mode = BaseMaterial3D.CULL_DISABLED

func _build_visual_attachments() -> void:
	for def in _bone_defs:
		var bone_id: int = int(def["id"])
		var bone_name: String = str(def["name"])
		var attach := BoneAttachment3D.new()
		attach.name = "Attach_" + bone_name
		attach.bone_name = bone_name
		skeleton.add_child(attach)
		_bone_attachments[bone_id] = attach

		var holder := Node3D.new()
		holder.name = "Vis_" + bone_name
		attach.add_child(holder)
		_limb_visuals[bone_id] = holder

		var half: Vector3 = def["half_extents"]
		var center: Vector3 = def["center_offset"]

		var mesh_inst := MeshInstance3D.new()
		if bone_id == GameConstants.BoneId.HEAD:
			var helm := BoxMesh.new()
			helm.size = half * 1.9
			mesh_inst.mesh = helm
			mesh_inst.position = center
			mesh_inst.material_override = _mat_armor
			holder.add_child(mesh_inst)

			# Glowing tactical visor on front (-Z faces forward)
			var visor := MeshInstance3D.new()
			var vm := BoxMesh.new()
			vm.size = Vector3(half.x * 1.65, half.y * 0.48, 0.04)
			visor.mesh = vm
			visor.position = center + Vector3(0.0, 0.02, -half.z * 0.92)
			visor.material_override = _mat_accent
			holder.add_child(visor)
		elif bone_id == GameConstants.BoneId.CHEST:
			var chest_box := BoxMesh.new()
			chest_box.size = half * 1.92
			mesh_inst.mesh = chest_box
			mesh_inst.position = center
			mesh_inst.material_override = _mat_armor
			holder.add_child(mesh_inst)

			var core := MeshInstance3D.new()
			var cm := BoxMesh.new()
			cm.size = Vector3(0.14, 0.08, half.z * 2.02)
			core.mesh = cm
			core.position = center + Vector3(0.0, 0.02, 0.0)
			core.material_override = _mat_accent
			holder.add_child(core)
		else:
			var seg := BoxMesh.new()
			seg.size = half * 1.85
			mesh_inst.mesh = seg
			mesh_inst.position = center
			var is_lower: bool = (
				bone_id == GameConstants.BoneId.LOWER_ARM_L
				or bone_id == GameConstants.BoneId.LOWER_ARM_R
				or bone_id == GameConstants.BoneId.LOWER_LEG_L
				or bone_id == GameConstants.BoneId.LOWER_LEG_R
			)
			mesh_inst.material_override = _mat_armor if is_lower else _mat_undersuit
			holder.add_child(mesh_inst)

			if bone_id == GameConstants.BoneId.UPPER_ARM_L or bone_id == GameConstants.BoneId.UPPER_ARM_R:
				var pauldron := MeshInstance3D.new()
				var pm := BoxMesh.new()
				pm.size = Vector3(0.14, 0.10, 0.14)
				pauldron.mesh = pm
				pauldron.position = Vector3(0.0, -0.02, 0.0)
				pauldron.material_override = _mat_accent
				holder.add_child(pauldron)

		# Debug hitbox visualization overlay
		var dbg := MeshInstance3D.new()
		var dbg_box := BoxMesh.new()
		dbg_box.size = half * 2.0
		dbg.mesh = dbg_box
		dbg.position = center
		dbg.material_override = _mat_hitbox_debug
		dbg.visible = _debug_hitboxes_visible
		dbg.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		attach.add_child(dbg)
		_hitbox_debug_meshes.append(dbg)

	# Create hidden stump caps attached to each severable bone's parent
	for def in _bone_defs:
		if not bool(def["severable"]):
			continue
		var bone_id: int = int(def["id"])
		var parent_id: int = int(def["parent"])
		if not _bone_attachments.has(parent_id):
			continue
		var parent_attach: BoneAttachment3D = _bone_attachments[parent_id]
		var stump := MeshInstance3D.new()
		stump.name = "Stump_" + str(def["name"])
		var cyl := CylinderMesh.new()
		var radius: float = maxf((def["half_extents"] as Vector3).x * 0.78, 0.055)
		cyl.top_radius = radius
		cyl.bottom_radius = radius * 0.92
		cyl.height = 0.06
		stump.mesh = cyl
		stump.position = def["stump_offset"] as Vector3
		stump.material_override = _mat_stump
		stump.visible = false
		parent_attach.add_child(stump)
		_stump_caps[bone_id] = stump

	# Third-person world weapons mounted to right forearm
	if _bone_attachments.has(GameConstants.BoneId.LOWER_ARM_R):
		var hand_attach: BoneAttachment3D = _bone_attachments[GameConstants.BoneId.LOWER_ARM_R]
		_world_weapon_mesh = Node3D.new()
		_world_weapon_mesh.name = "WorldWeapon"
		_world_weapon_mesh.position = Vector3(0.0, -0.28, -0.14)
		hand_attach.add_child(_world_weapon_mesh)

		_world_railgun = RailgunMesh.new()
		_world_railgun.name = "WorldRailgun"
		_world_railgun.scale = Vector3.ONE * 0.85
		_world_weapon_mesh.add_child(_world_railgun)
		_world_railgun.build(false)

		_world_rocket = Node3D.new()
		_world_rocket.name = "WorldRocketLauncher"
		var tube := MeshInstance3D.new()
		var tc := CylinderMesh.new()
		tc.top_radius = 0.068
		tc.bottom_radius = 0.078
		tc.height = 0.64
		tube.mesh = tc
		tube.rotation.x = PI * 0.5
		tube.position = Vector3(0.0, 0.02, -0.18)
		tube.material_override = _mat_armor
		_world_rocket.add_child(tube)

		var collar := MeshInstance3D.new()
		var cc := CylinderMesh.new()
		cc.top_radius = 0.084
		cc.bottom_radius = 0.084
		cc.height = 0.07
		collar.mesh = cc
		collar.rotation.x = PI * 0.5
		collar.position = Vector3(0.0, 0.02, -0.40)
		var hmat := StandardMaterial3D.new()
		hmat.albedo_color = Color(1.0, 0.45, 0.12)
		hmat.emission_enabled = true
		hmat.emission = Color(1.0, 0.45, 0.12)
		hmat.emission_energy_multiplier = 1.6
		collar.material_override = hmat
		_world_rocket.add_child(collar)
		_world_rocket.visible = false
		_world_weapon_mesh.add_child(_world_rocket)

func set_world_weapon(weapon_id: String, charge_01: float = 1.0) -> void:
	if is_headless:
		return
	if _world_railgun != null:
		_world_railgun.visible = (weapon_id == GameConstants.WEAPON_RAILGUN)
		if _world_railgun.visible:
			_world_railgun.set_charge(charge_01)
	if _world_rocket != null:
		_world_rocket.visible = (weapon_id == GameConstants.WEAPON_ROCKET)

func set_accent_color(color: Color) -> void:
	accent_color = color
	if _mat_accent != null:
		_mat_accent.albedo_color = color
		_mat_accent.emission = color

func set_first_person_hidden(hidden: bool) -> void:
	_first_person_hidden = hidden
	if is_headless:
		return
	for bone_id in _limb_visuals.keys():
		var holder: Node3D = _limb_visuals[bone_id]
		holder.visible = (not hidden) and ((severed_mask & (1 << int(bone_id))) == 0)
	if _world_weapon_mesh != null:
		_world_weapon_mesh.visible = (not hidden) and ((severed_mask & (1 << GameConstants.BoneId.LOWER_ARM_R)) == 0)

func set_debug_hitboxes_visible(enabled: bool) -> void:
	_debug_hitboxes_visible = enabled
	for dbg in _hitbox_debug_meshes:
		if is_instance_valid(dbg):
			dbg.visible = enabled

func reset_dismemberment() -> void:
	severed_mask = 0
	for i in range(_bone_defs.size()):
		skeleton.set_bone_pose_scale(i, Vector3.ONE)
	if not is_headless:
		for bone_id in _limb_visuals.keys():
			(_limb_visuals[bone_id] as Node3D).visible = not _first_person_hidden
		for stump in _stump_caps.values():
			(stump as MeshInstance3D).visible = false
		if _world_weapon_mesh != null:
			_world_weapon_mesh.visible = not _first_person_hidden

func apply_severed_mask(new_mask: int) -> void:
	severed_mask = new_mask
	for i in range(_bone_defs.size()):
		var is_severed: bool = (severed_mask & (1 << i)) != 0
		if is_severed:
			skeleton.set_bone_pose_scale(i, Vector3(0.001, 0.001, 0.001))
		else:
			skeleton.set_bone_pose_scale(i, Vector3.ONE)

		if not is_headless and _limb_visuals.has(i):
			(_limb_visuals[i] as Node3D).visible = (not is_severed) and (not _first_person_hidden)

	if not is_headless:
		# Show stump cap ONLY on the root severed bone whose parent is still intact
		for bone_id in _stump_caps.keys():
			var bid: int = int(bone_id)
			var parent_id: int = int(_bone_defs[bid]["parent"])
			var self_severed: bool = (severed_mask & (1 << bid)) != 0
			var parent_severed: bool = parent_id >= 0 and ((severed_mask & (1 << parent_id)) != 0)
			(_stump_caps[bone_id] as MeshInstance3D).visible = self_severed and (not parent_severed) and (not _first_person_hidden)

		if _world_weapon_mesh != null:
			var arm_gone: bool = (severed_mask & (1 << GameConstants.BoneId.LOWER_ARM_R)) != 0
			_world_weapon_mesh.visible = (not arm_gone) and (not _first_person_hidden)

func update_pose(
	velocity: Vector3,
	on_floor: bool,
	pitch: float,
	crouch_alpha: float,
	dt: float
) -> void:
	var h_speed: float = Vector2(velocity.x, velocity.z).length()
	if on_floor and h_speed > 0.35:
		_walk_phase += dt * clampf(h_speed * 1.15, 4.0, 14.0)
	else:
		_walk_phase = lerpf(_walk_phase, 0.0, minf(dt * 8.0, 1.0))

	var stride: float = clampf(h_speed / 10.0, 0.0, 1.0)
	var swing: float = sin(_walk_phase) * 0.65 * stride if on_floor else 0.0
	var bob: float = absf(cos(_walk_phase)) * 0.05 * stride if on_floor else 0.0

	var hips_rest: Vector3 = _bone_defs[GameConstants.BoneId.HIPS]["rest_pos"]
	var hips_pos: Vector3 = hips_rest + Vector3(0.0, -crouch_alpha * 0.34 + bob, 0.0)
	skeleton.set_bone_pose_position(GameConstants.BoneId.HIPS, hips_pos)
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.HIPS, Quaternion.from_euler(Vector3(-crouch_alpha * 0.12, 0.0, 0.0)))

	# Upper torso follows pitch subtly
	var clamped_pitch: float = clampf(pitch, -1.2, 1.2)
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.SPINE, Quaternion.from_euler(Vector3(clamped_pitch * 0.15, 0.0, 0.0)))
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.CHEST, Quaternion.from_euler(Vector3(clamped_pitch * 0.25, 0.0, 0.0)))
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.HEAD, Quaternion.from_euler(Vector3(clamped_pitch * 0.55, 0.0, 0.0)))

	# Right arm aims weapon forward; left arm supports
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.UPPER_ARM_R, Quaternion.from_euler(Vector3(1.15 + clamped_pitch * 0.45, -0.15, 0.08)))
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.LOWER_ARM_R, Quaternion.from_euler(Vector3(0.32, 0.0, 0.0)))
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.UPPER_ARM_L, Quaternion.from_euler(Vector3(0.95 + clamped_pitch * 0.35, 0.42, -0.12)))
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.LOWER_ARM_L, Quaternion.from_euler(Vector3(0.45, 0.25, 0.0)))

	# Legs swing while running, tuck cleanly while airborne or crouching
	var leg_l_x: float = swing if on_floor else 0.45
	var leg_r_x: float = -swing if on_floor else -0.25
	var knee_l_x: float = -maxf(0.0, -swing) * 0.85 if on_floor else -0.75
	var knee_r_x: float = -maxf(0.0, swing) * 0.85 if on_floor else -0.45
	if crouch_alpha > 0.05:
		leg_l_x = lerpf(leg_l_x, 0.85, crouch_alpha)
		leg_r_x = lerpf(leg_r_x, 0.85, crouch_alpha)
		knee_l_x = lerpf(knee_l_x, -1.35, crouch_alpha)
		knee_r_x = lerpf(knee_r_x, -1.35, crouch_alpha)

	skeleton.set_bone_pose_rotation(GameConstants.BoneId.UPPER_LEG_L, Quaternion.from_euler(Vector3(leg_l_x, 0.0, 0.0)))
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.LOWER_LEG_L, Quaternion.from_euler(Vector3(knee_l_x, 0.0, 0.0)))
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.UPPER_LEG_R, Quaternion.from_euler(Vector3(leg_r_x, 0.0, 0.0)))
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.LOWER_LEG_R, Quaternion.from_euler(Vector3(knee_r_x, 0.0, 0.0)))

# Returns world-space OBB center Transform3D for every bone (index = GameConstants.BoneId).
func get_bone_hitbox_world_transforms() -> Array[Transform3D]:
	var result: Array[Transform3D] = []
	result.resize(_bone_defs.size())
	var skel_global: Transform3D = skeleton.global_transform
	for i in range(_bone_defs.size()):
		var bone_global: Transform3D = skel_global * skeleton.get_bone_global_pose(i)
		var center_offset: Vector3 = _bone_defs[i]["center_offset"]
		var obb_xform := Transform3D(bone_global.basis.orthonormalized(), bone_global * center_offset)
		result[i] = obb_xform
	return result

func get_bone_world_transform(bone_id: int) -> Transform3D:
	if bone_id < 0 or bone_id >= _bone_defs.size():
		return global_transform
	return skeleton.global_transform * skeleton.get_bone_global_pose(bone_id)

func capture_bone_poses() -> Array[Transform3D]:
	var poses: Array[Transform3D] = []
	poses.resize(_bone_defs.size())
	for i in range(_bone_defs.size()):
		poses[i] = skeleton.get_bone_pose(i)
	return poses

func restore_bone_poses(poses: Array[Transform3D]) -> void:
	for i in range(mini(poses.size(), _bone_defs.size())):
		skeleton.set_bone_pose_position(i, poses[i].origin)
		skeleton.set_bone_pose_rotation(i, poses[i].basis.get_rotation_quaternion())
		skeleton.set_bone_pose_scale(i, poses[i].basis.get_scale())
