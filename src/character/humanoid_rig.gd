class_name HumanoidRig
extends Node3D

# Standardized 12-bone Skeleton3D humanoid combat rig driven by mods/core/rigs/humanoid_combat_base.json.
# Features:
# - 14 rigid sculpted PBR armor plates via ArmorMeshBuilder (zero skin-weight blending)
# - Single shared `team_accent_mat` tinting helmet visor, chest core, and rear power pack lights
# - Per-bone Area3D hitboxes on LAYER_HITBOX carrying `bone_id` metadata
# - Named cut-plane stump caps (Cap_Neck_Collar, Cap_Shoulder_L, ...) and VFX sockets
# - Built-in GLTFDocument exporter for generating res://mods/core/models/humanoid_combat.glb

var skeleton: Skeleton3D
var team_accent_mat: StandardMaterial3D
var accent_color: Color = Color(0.0, 0.898, 1.0) # #00E5FF default
var character_variant: String = "armored"
var severed_mask: int = 0
var is_headless: bool = false
var owner_player_id: int = 0

var _rig_cfg: Dictionary = {}
var _bone_defs: Array[Dictionary] = []
var _bone_attachments: Dictionary = {} # bone_id -> BoneAttachment3D
var _limb_visuals: Dictionary = {}     # bone_id -> Node3D
var _stump_caps: Dictionary = {}       # severable_bone_id -> Node3D (on parent bone)
var _vfx_sockets: Dictionary = {}      # severable_bone_id -> Marker3D (on parent bone)
var _hitbox_areas: Dictionary = {}     # bone_id -> Area3D
var _hitbox_debug_meshes: Array[MeshInstance3D] = []
var _world_weapon_mesh: Node3D
var _world_railgun: RailgunMesh
var _world_rocket: RocketLauncherMesh
var _first_person_hidden: bool = false

var _armor_mats: ArmorMeshBuilder.ArmorMaterials
var _mat_hitbox_debug: StandardMaterial3D

var _walk_phase: float = 0.0
var _debug_hitboxes_visible: bool = false

func setup(
	color: Color = Color(0.0, 0.898, 1.0),
	build_visuals: bool = true,
	player_id: int = 0,
	rig_id: String = GameConstants.DEFAULT_RIG_ID,
	variant: String = "armored",
	is_corpse: bool = false
) -> void:
	accent_color = color
	owner_player_id = player_id
	character_variant = variant if not variant.is_empty() else "armored"
	is_headless = (not build_visuals) or (DisplayServer.get_name() == "headless")
	_rig_cfg = ModConfigLoader.get_rig(rig_id)
	_bone_defs = HitboxProfile.get_bone_defs(_rig_cfg)

	skeleton = Skeleton3D.new()
	skeleton.name = str(_rig_cfg.get("skeleton_node", "Skeleton3D"))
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

	# Build BoneAttachments (skip Area3D hitboxes on ragdoll corpses)
	_build_attachments_and_hitboxes(not is_corpse)

	if not is_headless:
		_create_materials()
		_build_visual_armor_and_stumps(not is_corpse)

func _create_materials() -> void:
	_armor_mats = ArmorMeshBuilder.ArmorMaterials.create(accent_color)
	team_accent_mat = _armor_mats.team_accent
	team_accent_mat.resource_name = str(
		(_rig_cfg.get("materials", {}) as Dictionary).get("team_accent_slot", "team_accent_mat")
	)

	_mat_hitbox_debug = StandardMaterial3D.new()
	_mat_hitbox_debug.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	_mat_hitbox_debug.albedo_color = Color(0.15, 1.0, 0.45, 0.22)
	_mat_hitbox_debug.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	_mat_hitbox_debug.cull_mode = BaseMaterial3D.CULL_DISABLED

func _build_attachments_and_hitboxes(build_hitboxes: bool = true) -> void:
	for def in _bone_defs:
		var bone_id: int = int(def["id"])
		var bone_name: String = str(def["name"])
		var attach := BoneAttachment3D.new()
		attach.name = "Attach_" + bone_name
		attach.bone_name = bone_name
		skeleton.add_child(attach)
		_bone_attachments[bone_id] = attach

		if not build_hitboxes:
			continue

		# Per-bone Area3D hitbox on dedicated LAYER_HITBOX carrying bone_id metadata
		var area := Area3D.new()
		area.name = "Hitbox_" + bone_name
		area.collision_layer = GameConstants.LAYER_HITBOX
		area.collision_mask = 0
		area.monitoring = false
		area.monitorable = true
		area.set_meta("bone_id", bone_name)
		area.set_meta("bone_index", bone_id)
		area.set_meta("owner_player_id", owner_player_id)

		var col := CollisionShape3D.new()
		col.position = def["center_offset"] as Vector3
		var shape_kind: String = str(def.get("hitbox_shape", "box"))
		if shape_kind == "capsule":
			var cap := CapsuleShape3D.new()
			cap.radius = float(def.get("hitbox_radius", 0.09))
			cap.height = float(def.get("hitbox_height", 0.30))
			col.shape = cap
		else:
			var box := BoxShape3D.new()
			box.size = (def["half_extents"] as Vector3) * 2.0
			col.shape = box
		area.add_child(col)
		attach.add_child(area)
		_hitbox_areas[bone_id] = area

func _build_visual_armor_and_stumps(build_live_extras: bool = true) -> void:
	for def in _bone_defs:
		var bone_id: int = int(def["id"])
		var seg_name: String = str(def.get("mesh_segment", "Armor_" + str(def["name"])))
		var attach: BoneAttachment3D = _bone_attachments[bone_id]

		var holder := Node3D.new()
		holder.name = seg_name
		attach.add_child(holder)
		_limb_visuals[bone_id] = holder

		ArmorMeshBuilder.populate_bone_visual(holder, bone_id, _armor_mats, character_variant)

		if not build_live_extras:
			continue

		# Debug hitbox visualization overlay (toggled with F3)
		var dbg := MeshInstance3D.new()
		var shape_kind: String = str(def.get("hitbox_shape", "box"))
		if shape_kind == "capsule":
			var cm := CapsuleMesh.new()
			cm.radius = float(def.get("hitbox_radius", 0.09))
			cm.height = float(def.get("hitbox_height", 0.30))
			dbg.mesh = cm
		else:
			var bm := BoxMesh.new()
			bm.size = (def["half_extents"] as Vector3) * 2.0
			dbg.mesh = bm
		dbg.position = def["center_offset"] as Vector3
		dbg.material_override = _mat_hitbox_debug
		dbg.visible = _debug_hitboxes_visible
		dbg.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		attach.add_child(dbg)
		_hitbox_debug_meshes.append(dbg)

	# Named stump caps & VFX sockets attached to each severable bone's parent
	for def in _bone_defs:
		if not bool(def["severable"]):
			continue
		var bone_id: int = int(def["id"])
		var parent_id: int = int(def["parent"])
		if not _bone_attachments.has(parent_id):
			continue
		var parent_attach: BoneAttachment3D = _bone_attachments[parent_id]

		var stump: Node3D = ArmorMeshBuilder.build_stump_cap(bone_id, _armor_mats, character_variant)
		var cap_name: String = str(def.get("stump_cap_mesh", ""))
		if not cap_name.is_empty():
			stump.name = cap_name
		stump.position = def["stump_offset"] as Vector3
		stump.visible = false
		parent_attach.add_child(stump)
		_stump_caps[bone_id] = stump

		var vfx_socket := Marker3D.new()
		var vfx_name: String = str(def.get("vfx_socket", "VFX_" + str(def["name"])))
		vfx_socket.name = vfx_name
		vfx_socket.position = def["stump_offset"] as Vector3
		parent_attach.add_child(vfx_socket)
		_vfx_sockets[bone_id] = vfx_socket

	# Third-person world weapons mounted to right forearm gauntlet (live characters only, skipped on corpses)
	if build_live_extras and _bone_attachments.has(GameConstants.BoneId.LOWER_ARM_R):
		var hand_attach: BoneAttachment3D = _bone_attachments[GameConstants.BoneId.LOWER_ARM_R]
		_world_weapon_mesh = Node3D.new()
		_world_weapon_mesh.name = "WorldWeapon"
		_world_weapon_mesh.position = Vector3(0.0, -0.30, -0.14)
		hand_attach.add_child(_world_weapon_mesh)

		_world_railgun = RailgunMesh.new()
		_world_railgun.name = "WorldRailgun"
		_world_railgun.scale = Vector3.ONE * 0.85
		_world_weapon_mesh.add_child(_world_railgun)
		_world_railgun.build(false)

		_world_rocket = RocketLauncherMesh.new()
		_world_rocket.name = "WorldRocketLauncher"
		_world_rocket.scale = Vector3.ONE * 0.82
		_world_rocket.visible = false
		_world_weapon_mesh.add_child(_world_rocket)
		_world_rocket.build(false)

func set_world_weapon(weapon_id: String, charge_01: float = 1.0) -> void:
	if is_headless:
		return
	if _world_railgun != null:
		_world_railgun.visible = (weapon_id == GameConstants.WEAPON_RAILGUN)
		if _world_railgun.visible:
			_world_railgun.set_charge(charge_01)
	if _world_rocket != null:
		_world_rocket.visible = (weapon_id == GameConstants.WEAPON_ROCKET)
		if _world_rocket.visible:
			_world_rocket.set_charge(charge_01)

func set_accent_color(color: Color) -> void:
	accent_color = color
	if team_accent_mat != null:
		team_accent_mat.albedo_color = color
		team_accent_mat.emission = color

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

func get_vfx_socket_world_pos(bone_id: int) -> Vector3:
	if _vfx_sockets.has(bone_id):
		var m: Marker3D = _vfx_sockets[bone_id]
		if is_instance_valid(m):
			return m.global_position
	return get_bone_world_transform(bone_id).origin

func reset_dismemberment() -> void:
	severed_mask = 0
	for i in range(_bone_defs.size()):
		skeleton.set_bone_pose_scale(i, Vector3.ONE)
		if _hitbox_areas.has(i):
			(_hitbox_areas[i] as Area3D).monitorable = true
	if not is_headless:
		for bone_id in _limb_visuals.keys():
			(_limb_visuals[bone_id] as Node3D).visible = not _first_person_hidden
		for stump in _stump_caps.values():
			(stump as Node3D).visible = false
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

		if _hitbox_areas.has(i):
			(_hitbox_areas[i] as Area3D).monitorable = not is_severed

		if not is_headless and _limb_visuals.has(i):
			(_limb_visuals[i] as Node3D).visible = (not is_severed) and (not _first_person_hidden)

	if not is_headless:
		for bone_id in _stump_caps.keys():
			var bid: int = int(bone_id)
			var parent_id: int = int(_bone_defs[bid]["parent"])
			var self_severed: bool = (severed_mask & (1 << bid)) != 0
			var parent_severed: bool = parent_id >= 0 and ((severed_mask & (1 << parent_id)) != 0)
			(_stump_caps[bone_id] as Node3D).visible = self_severed and (not parent_severed) and (not _first_person_hidden)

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

	var clamped_pitch: float = clampf(pitch, -1.2, 1.2)
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.SPINE, Quaternion.from_euler(Vector3(clamped_pitch * 0.15, 0.0, 0.0)))
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.CHEST, Quaternion.from_euler(Vector3(clamped_pitch * 0.25, 0.0, 0.0)))
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.HEAD, Quaternion.from_euler(Vector3(clamped_pitch * 0.55, 0.0, 0.0)))

	# Right arm aims weapon forward; left arm supports
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.UPPER_ARM_R, Quaternion.from_euler(Vector3(1.15 + clamped_pitch * 0.45, -0.15, 0.08)))
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.LOWER_ARM_R, Quaternion.from_euler(Vector3(0.32, 0.0, 0.0)))
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.UPPER_ARM_L, Quaternion.from_euler(Vector3(0.95 + clamped_pitch * 0.35, 0.42, -0.12)))
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.LOWER_ARM_L, Quaternion.from_euler(Vector3(0.45, 0.25, 0.0)))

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

# Exports the standardized A-pose rigid-armor or commando Skeleton3D rig to a reusable .glb file for modders.
static func export_base_rig_glb(
	host_node: Node,
	out_res_path: String = "res://mods/core/models/humanoid_combat.glb",
	variant: String = "armored"
) -> Error:
	var export_root := Node3D.new()
	export_root.name = "HumanoidCommando" if variant == "commando" else "HumanoidCombatBase"
	host_node.add_child(export_root)

	var rig_cfg: Dictionary = ModConfigLoader.get_rig(GameConstants.DEFAULT_RIG_ID)
	var bone_defs: Array[Dictionary] = HitboxProfile.get_bone_defs(rig_cfg)
	var mats := ArmorMeshBuilder.ArmorMaterials.create(Color.html("#00E5FF"))
	mats.team_accent.resource_name = "team_accent_mat"

	var skel := Skeleton3D.new()
	skel.name = "Skeleton3D"
	export_root.add_child(skel)

	for def in bone_defs:
		var idx: int = skel.add_bone(str(def["name"]))
		var pid: int = int(def["parent"])
		if pid >= 0:
			skel.set_bone_parent(idx, pid)
		var rest := Transform3D(Basis.IDENTITY, def["rest_pos"] as Vector3)
		skel.set_bone_rest(idx, rest)
		skel.set_bone_pose_position(idx, def["rest_pos"] as Vector3)

	# Clean A-pose shoulder angle (~38 deg out)
	skel.set_bone_pose_rotation(GameConstants.BoneId.UPPER_ARM_L, Quaternion.from_euler(Vector3(0.0, 0.0, -0.66)))
	skel.set_bone_pose_rotation(GameConstants.BoneId.UPPER_ARM_R, Quaternion.from_euler(Vector3(0.0, 0.0, 0.66)))
	skel.force_update_all_bone_transforms()

	for def in bone_defs:
		var bid: int = int(def["id"])
		var seg := Node3D.new()
		seg.name = str(def.get("mesh_segment", "Armor_" + str(def["name"])))
		seg.transform = skel.get_bone_global_pose(bid)
		export_root.add_child(seg)
		ArmorMeshBuilder.populate_bone_visual(seg, bid, mats, variant)

	var abs_path: String = ProjectSettings.globalize_path(out_res_path)
	DirAccess.make_dir_recursive_absolute(abs_path.get_base_dir())

	var gltf := GLTFDocument.new()
	var state := GLTFState.new()
	var err: Error = gltf.append_from_scene(export_root, state)
	if err == OK:
		err = gltf.write_to_filesystem(state, abs_path)

	export_root.queue_free()
	return err
