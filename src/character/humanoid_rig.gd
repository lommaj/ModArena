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
var _ext_char_root: Node3D
var _ext_skeleton: Skeleton3D
var _ext_bone_map: Dictionary = {} # bone_id -> ext_skeleton bone idx
var _ext_neutral_rest: Dictionary = {} # bone_id -> Transform3D (A/T-pose calibrated to straight-down arms)
var _ext_rim_mat: ShaderMaterial
var _ragdoll_sim: PhysicalBoneSimulator3D
var _ragdoll_pbs: Dictionary = {} # bone_id -> PhysicalBone3D

var _armor_mats: ArmorMeshBuilder.ArmorMaterials
var _mat_hitbox_debug: StandardMaterial3D

var _walk_phase: float = 0.0
var _idle_time: float = 0.0
var _smooth_fwd: float = 0.0
var _smooth_right: float = 0.0
var _air_alpha: float = 0.0
var _was_grounded_anim: bool = true
var _land_squash: float = 0.0
var _fire_recoil: float = 0.0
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
	scale = GameConstants.CHARACTER_VISUAL_SCALE
	set_process(false)
	set_physics_process(false)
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
	# Check for an optional real sculpted/skinned external character .glb (from TRELLIS.2 + rig_character.py)
	var use_ext_mesh: bool = false
	_ext_char_root = ExternalModelLoader.spawn_character_glb(self, character_variant)
	if _ext_char_root != null:
		_ext_skeleton = _find_skeleton_recursive(_ext_char_root)
		if _ext_skeleton != null:
			for def in _bone_defs:
				var bid: int = int(def["id"])
				var bname: String = str(def["name"])
				var eidx: int = _ext_skeleton.find_bone(bname)
				if eidx >= 0:
					_ext_bone_map[bid] = eidx
			_build_ext_neutral_rest()
			_apply_team_rim_overlay(_ext_char_root)
			use_ext_mesh = true
		else:
			_ext_char_root.queue_free()
			_ext_char_root = null

	for def in _bone_defs:
		var bone_id: int = int(def["id"])
		var seg_name: String = str(def.get("mesh_segment", "Armor_" + str(def["name"])))
		var attach: BoneAttachment3D = _bone_attachments[bone_id]

		var holder := Node3D.new()
		holder.name = seg_name
		attach.add_child(holder)
		_limb_visuals[bone_id] = holder

		if not use_ext_mesh:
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

	# Third-person world weapons mounted cleanly on Chest shoulder-pocket (aim-aligned along -Z)
	if build_live_extras and _bone_attachments.has(GameConstants.BoneId.CHEST):
		var chest_attach: BoneAttachment3D = _bone_attachments[GameConstants.BoneId.CHEST]
		_world_weapon_mesh = Node3D.new()
		_world_weapon_mesh.name = "WorldWeapon"
		_world_weapon_mesh.position = Vector3(0.17, 0.14, -0.34)
		chest_attach.add_child(_world_weapon_mesh)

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

func trigger_world_fire_recoil(is_rocket: bool = false) -> void:
	if is_headless:
		return
	_fire_recoil = minf(_fire_recoil + 1.0, 1.35)
	if is_rocket and _world_rocket != null:
		_world_rocket.trigger_fire_cycle()
	elif not is_rocket and _world_railgun != null:
		_world_railgun.trigger_fire_flash()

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
	if _armor_mats != null:
		_armor_mats.apply_accent_color(color)
	elif team_accent_mat != null:
		team_accent_mat.albedo_color = color
		team_accent_mat.emission = color
	if _ext_rim_mat != null:
		_ext_rim_mat.set_shader_parameter("rim_color", color)

func set_first_person_hidden(hidden: bool) -> void:
	_first_person_hidden = hidden
	if is_headless:
		return
	if _ext_char_root != null and is_instance_valid(_ext_char_root):
		_ext_char_root.visible = not hidden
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
		if _ext_skeleton != null and _ext_bone_map.has(i):
			_ext_skeleton.set_bone_pose_scale(int(_ext_bone_map[i]), Vector3.ONE)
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
		var target_sc := Vector3(0.001, 0.001, 0.001) if is_severed else Vector3.ONE
		skeleton.set_bone_pose_scale(i, target_sc)
		if _ext_skeleton != null and _ext_bone_map.has(i):
			_ext_skeleton.set_bone_pose_scale(int(_ext_bone_map[i]), target_sc)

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
	_idle_time += dt
	_fire_recoil = lerpf(_fire_recoil, 0.0, minf(dt * 10.0, 1.0))

	# Trigger damped landing compression spring on touchdown
	if on_floor and not _was_grounded_anim:
		_land_squash = clampf(absf(velocity.y) / 14.0, 0.35, 1.0)
	_was_grounded_anim = on_floor
	_land_squash = lerpf(_land_squash, 0.0, minf(dt * 12.0, 1.0))

	# Smooth air/ground blend so jumping and landing never snap
	_air_alpha = lerpf(_air_alpha, 0.0 if on_floor else 1.0, minf(dt * 12.0, 1.0))

	# Decompose horizontal velocity into character-local forward (-Z) and right (+X)
	var yaw_rad: float = rotation.y
	var fwd_vec := Vector3(-sin(yaw_rad), 0.0, -cos(yaw_rad))
	var right_vec := Vector3(cos(yaw_rad), 0.0, -sin(yaw_rad))
	var raw_fwd: float = velocity.x * fwd_vec.x + velocity.z * fwd_vec.z
	var raw_right: float = velocity.x * right_vec.x + velocity.z * right_vec.z

	var smooth_rate: float = minf(dt * 14.0, 1.0)
	_smooth_fwd = lerpf(_smooth_fwd, raw_fwd, smooth_rate)
	_smooth_right = lerpf(_smooth_right, raw_right, smooth_rate)

	var h_speed: float = Vector2(_smooth_fwd, _smooth_right).length()
	var stride: float = clampf(h_speed / 9.5, 0.0, 1.0) * (1.0 - _air_alpha)
	var fwd_norm: float = clampf(_smooth_fwd / 10.0, -1.0, 1.0)
	var right_norm: float = clampf(_smooth_right / 10.0, -1.0, 1.0)

	if on_floor and h_speed > 0.35:
		var dir_sign: float = -1.0 if _smooth_fwd < -0.6 else 1.0
		_walk_phase = fmod(_walk_phase + dt * clampf(h_speed * 1.05, 4.8, 13.5) * dir_sign, TAU)
		if _walk_phase < 0.0:
			_walk_phase += TAU
	elif not on_floor:
		# Hold slight dynamic mid-air stride phase
		_walk_phase = lerp_angle(_walk_phase, 0.65, minf(dt * 4.0, 1.0))

	# Breathing & subtle athletic hip drop/bounce
	var breathe: float = sin(_idle_time * 2.4) * 0.014 * (1.0 - stride * 0.7)
	var run_bob: float = (-0.055 + absf(cos(_walk_phase)) * 0.052) * stride
	var idle_stance_drop: float = -0.042 * (1.0 - _air_alpha)
	var squash_drop: float = -0.14 * _land_squash
	var crouch_drop: float = -0.34 * crouch_alpha

	var hips_rest: Vector3 = _bone_defs[GameConstants.BoneId.HIPS]["rest_pos"]
	var hips_pos: Vector3 = hips_rest + Vector3(0.0, idle_stance_drop + run_bob + squash_drop + crouch_drop + breathe, 0.0)
	skeleton.set_bone_pose_position(GameConstants.BoneId.HIPS, hips_pos)

	# Pelvic twist & subtle roll during running
	var hip_twist: float = sin(_walk_phase) * 0.16 * stride
	var hip_roll: float = cos(_walk_phase) * 0.05 * stride
	var hip_pitch: float = -0.08 * crouch_alpha - 0.06 * _land_squash
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.HIPS, Quaternion.from_euler(Vector3(hip_pitch, hip_twist, hip_roll)))

	# Athletic tactical upper body: forward sprint lean, strafe bank, bladed combat shoulder stance
	var clamped_pitch: float = clampf(pitch, -1.25, 1.25)
	var blade_yaw: float = -0.24 # Right shoulder slightly back in tactical shooting stance
	var sprint_lean: float = -0.14 * maxf(fwd_norm, 0.0) + 0.06 * maxf(-fwd_norm, 0.0) - 0.10 * _air_alpha - 0.14 * crouch_alpha
	var strafe_bank: float = -0.12 * right_norm

	var spine_rx: float = sprint_lean * 0.65 + clamped_pitch * 0.15 + _fire_recoil * 0.06
	var spine_ry: float = -hip_twist * 0.55 + blade_yaw * 0.45
	var spine_rz: float = strafe_bank * 0.65 - hip_roll * 0.5
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.SPINE, Quaternion.from_euler(Vector3(spine_rx, spine_ry, spine_rz)))

	var chest_rx: float = sprint_lean * 0.35 + clamped_pitch * 0.30 + _fire_recoil * 0.10 + breathe * 0.6
	var chest_ry: float = -hip_twist * 0.45 + blade_yaw * 0.55
	var chest_rz: float = strafe_bank * 0.35
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.CHEST, Quaternion.from_euler(Vector3(chest_rx, chest_ry, chest_rz)))

	# Head counter-rotates blade_yaw so eyes & visor lock dead-straight on target
	var head_rx: float = -sprint_lean * 0.75 + clamped_pitch * 0.55 - _fire_recoil * 0.06
	var head_ry: float = -blade_yaw
	var head_rz: float = -strafe_bank * 0.65
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.HEAD, Quaternion.from_euler(Vector3(head_rx, head_ry, head_rz)))

	# Keep third-person weapon pointed dead-ahead at target with pitch + physical firing kick
	if _world_weapon_mesh != null:
		var wep_pitch: float = -sprint_lean + clamped_pitch * 0.55 + _fire_recoil * 0.18
		_world_weapon_mesh.rotation = Vector3(wep_pitch, -blade_yaw, -strafe_bank * 0.5)
		_world_weapon_mesh.position = Vector3(0.14, 0.11 + breathe * 0.5, -0.38 + _fire_recoil * 0.09)

	# Two-handed tactical weapon grip arms (solved via exact 2-bone IK below once chest pose updates)
	var aim_arm_pitch: float = clamped_pitch * 0.48 - sprint_lean * 0.5 + _fire_recoil * 0.16
	skeleton.set_bone_pose_rotation(
		GameConstants.BoneId.UPPER_ARM_R,
		Quaternion.from_euler(Vector3(0.55 + aim_arm_pitch, -0.25, -0.15))
	)
	skeleton.set_bone_pose_rotation(
		GameConstants.BoneId.LOWER_ARM_R,
		Quaternion.from_euler(Vector3(1.18 - _fire_recoil * 0.12, -0.18, 0.10))
	)
	skeleton.set_bone_pose_rotation(
		GameConstants.BoneId.UPPER_ARM_L,
		Quaternion.from_euler(Vector3(0.82 + aim_arm_pitch, -0.42, 0.28))
	)
	skeleton.set_bone_pose_rotation(
		GameConstants.BoneId.LOWER_ARM_L,
		Quaternion.from_euler(Vector3(0.95 - _fire_recoil * 0.10, -0.35, -0.12))
	)

	# Athletic directional leg kinematics (idle stance -> sprint/strafe -> airborne -> crouch/landing)
	var left_leg: Vector2 = _eval_leg_cycle(_walk_phase, stride)
	var right_leg: Vector2 = _eval_leg_cycle(_walk_phase + PI, stride)

	# Lateral strafe scissor abduction & wide athletic idle stance
	var lateral_ratio: float = clampf(absf(right_norm) / maxf(h_speed / 10.0, 0.25), 0.0, 1.0)
	var strafe_scissor: float = sin(_walk_phase) * 0.22 * stride * lateral_ratio
	var leg_l_z: float = -0.09 - maxf(0.0, strafe_scissor) + minf(0.0, strafe_scissor) * 0.4
	var leg_r_z: float = 0.09 + maxf(0.0, -strafe_scissor) - minf(0.0, -strafe_scissor) * 0.4

	# Blend in idle knee bend & landing compression squash
	var squash_thigh: float = 0.36 * _land_squash
	var squash_knee: float = -0.68 * _land_squash
	var leg_l_x: float = lerpf(0.16, left_leg.x, stride) + squash_thigh
	var leg_r_x: float = lerpf(0.14, right_leg.x, stride) + squash_thigh
	var knee_l_x: float = lerpf(-0.26, left_leg.y, stride) + squash_knee
	var knee_r_x: float = lerpf(-0.24, right_leg.y, stride) + squash_knee

	# Blend smooth airborne jump / fall pose (rising tuck vs falling brace)
	if _air_alpha > 0.01:
		var rise_t: float = clampf((velocity.y + 4.0) / 10.0, 0.0, 1.0)
		var air_l_x: float = lerpf(0.32, 0.86, rise_t)
		var air_r_x: float = lerpf(-0.12, -0.32, rise_t)
		var air_kl_x: float = lerpf(-0.48, -1.24, rise_t)
		var air_kr_x: float = lerpf(-0.36, -0.58, rise_t)
		leg_l_x = lerpf(leg_l_x, air_l_x, _air_alpha)
		leg_r_x = lerpf(leg_r_x, air_r_x, _air_alpha)
		knee_l_x = lerpf(knee_l_x, air_kl_x, _air_alpha)
		knee_r_x = lerpf(knee_r_x, air_kr_x, _air_alpha)
		leg_l_z = lerpf(leg_l_z, -0.14, _air_alpha)
		leg_r_z = lerpf(leg_r_z, 0.14, _air_alpha)

	# Blend tactical crouch pose
	if crouch_alpha > 0.01:
		leg_l_x = lerpf(leg_l_x, 0.92, crouch_alpha)
		leg_r_x = lerpf(leg_r_x, 0.72, crouch_alpha)
		knee_l_x = lerpf(knee_l_x, -1.42, crouch_alpha)
		knee_r_x = lerpf(knee_r_x, -1.28, crouch_alpha)

	skeleton.set_bone_pose_rotation(GameConstants.BoneId.UPPER_LEG_L, Quaternion.from_euler(Vector3(leg_l_x, 0.06, leg_l_z)))
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.LOWER_LEG_L, Quaternion.from_euler(Vector3(knee_l_x, 0.0, 0.0)))
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.UPPER_LEG_R, Quaternion.from_euler(Vector3(leg_r_x, -0.06, leg_r_z)))
	skeleton.set_bone_pose_rotation(GameConstants.BoneId.LOWER_LEG_R, Quaternion.from_euler(Vector3(knee_r_x, 0.0, 0.0)))

	# Mirror procedural bone poses onto optional external skinned character Skeleton3D
	if _ext_skeleton != null and is_instance_valid(_ext_skeleton):
		skeleton.force_update_all_bone_transforms()
		sync_external_from_physics_ragdoll(true)

static func _solve_two_bone_ik(shoulder: Vector3, target: Vector3, pole_dir: Vector3, len_upper: float, len_lower: float) -> Vector3:
	var to_target: Vector3 = target - shoulder
	var dist: float = clampf(to_target.length(), absf(len_upper - len_lower) + 0.02, (len_upper + len_lower) * 0.985)
	var fwd: Vector3 = to_target.normalized() if to_target.length_squared() > 1e-6 else Vector3.FORWARD
	var bend_dir: Vector3 = pole_dir - fwd * pole_dir.dot(fwd)
	if bend_dir.length_squared() < 1e-6:
		bend_dir = Vector3.DOWN
	bend_dir = bend_dir.normalized()
	var cos_a: float = clampf((len_upper * len_upper + dist * dist - len_lower * len_lower) / (2.0 * len_upper * dist), -1.0, 1.0)
	var sin_a: float = sqrt(maxf(0.0, 1.0 - cos_a * cos_a))
	return shoulder + fwd * (len_upper * cos_a) + bend_dir * (len_upper * sin_a)

func _build_ext_neutral_rest() -> void:
	_ext_neutral_rest.clear()
	if _ext_skeleton == null:
		return
	for bid in _ext_bone_map.keys():
		_ext_neutral_rest[int(bid)] = _ext_skeleton.get_bone_global_rest(int(_ext_bone_map[bid]))

func bind_ragdoll_simulator(sim: PhysicalBoneSimulator3D, physical_bones: Dictionary = {}) -> void:
	_ragdoll_sim = sim
	_ragdoll_pbs = physical_bones
	var active: bool = (_ragdoll_sim != null and _ext_skeleton != null and is_instance_valid(_ext_skeleton))
	set_process(active)
	set_physics_process(false)
	if active:
		sync_external_from_physics_ragdoll(false)

func _process(_delta: float) -> void:
	if _ragdoll_sim == null or not is_instance_valid(_ragdoll_sim) or _ext_skeleton == null or not is_instance_valid(_ext_skeleton):
		set_process(false)
		return
	sync_external_from_physics_ragdoll(false)

func sync_external_from_physics_ragdoll(use_weapon_arm_ik: bool = false) -> void:
	if _ext_skeleton == null or not is_instance_valid(_ext_skeleton):
		return
	var use_live_pbs: bool = not _ragdoll_pbs.is_empty()
	var skel_inv: Transform3D = _ext_skeleton.global_transform.affine_inverse() if use_live_pbs else Transform3D.IDENTITY

	# 1. Compute desired global pose (in _ext_skeleton space) for every mapped bone
	var live_s_cur: Dictionary = {}
	var target_globals: Dictionary = {} # ext_bone_idx -> Transform3D
	var bid_for_eidx: Dictionary = {}   # ext_bone_idx -> bone_id

	for def in _bone_defs:
		var b_id: int = int(def["id"])
		if not _ext_bone_map.has(b_id):
			continue
		var eidx: int = int(_ext_bone_map[b_id])
		bid_for_eidx[eidx] = b_id
		var s_rest: Transform3D = skeleton.get_bone_global_rest(b_id)
		var e_rest: Transform3D = _ext_skeleton.get_bone_global_rest(eidx)

		var s_cur: Transform3D
		if use_live_pbs and _ragdoll_pbs.has(b_id):
			var pb: PhysicalBone3D = _ragdoll_pbs[b_id] as PhysicalBone3D
			if pb != null and is_instance_valid(pb):
				var body_local: Transform3D = skel_inv * pb.global_transform
				body_local.basis = body_local.basis.orthonormalized()
				s_cur = body_local * pb.body_offset.affine_inverse()
			else:
				s_cur = skeleton.get_bone_global_pose(b_id)
		elif use_live_pbs and int(def["parent"]) >= 0 and live_s_cur.has(int(def["parent"])):
			var pid: int = int(def["parent"])
			var p_rest_inv: Transform3D = skeleton.get_bone_global_rest(pid).affine_inverse()
			s_cur = (live_s_cur[pid] as Transform3D) * (p_rest_inv * s_rest)
		else:
			s_cur = skeleton.get_bone_global_pose(b_id)

		live_s_cur[b_id] = s_cur
		var delta_xf: Transform3D = s_cur * s_rest.affine_inverse()
		target_globals[eidx] = delta_xf * e_rest

	# 2. For living characters holding a weapon, lock BOTH hands directly onto the actual
	#    pistol grip & under-barrel foregrip via exact 2-bone analytical IK (eliminates A-pose akimbo!).
	if use_weapon_arm_ik and not use_live_pbs and _world_weapon_mesh != null and _ext_bone_map.has(GameConstants.BoneId.CHEST):
		var chest_bid: int = GameConstants.BoneId.CHEST
		var chest_s_cur: Transform3D = live_s_cur[chest_bid] as Transform3D
		var chest_s_rest: Transform3D = skeleton.get_bone_global_rest(chest_bid)
		var chest_delta: Transform3D = chest_s_cur * chest_s_rest.affine_inverse()
		var wep_in_skel: Transform3D = chest_s_cur * _world_weapon_mesh.transform
		var grip_r: Vector3 = wep_in_skel * Vector3(0.01, -0.075, 0.16)
		var grip_l: Vector3 = wep_in_skel * Vector3(-0.025, -0.085, -0.11)

		var ik_arms := [
			[GameConstants.BoneId.UPPER_ARM_L, GameConstants.BoneId.LOWER_ARM_L, grip_l, Vector3(-0.65, -0.78, 0.28)],
			[GameConstants.BoneId.UPPER_ARM_R, GameConstants.BoneId.LOWER_ARM_R, grip_r, Vector3(0.65, -0.78, 0.28)],
		]
		for arm in ik_arms:
			var u_bid: int = int(arm[0])
			var l_bid: int = int(arm[1])
			if (severed_mask & (1 << u_bid)) != 0 or (severed_mask & (1 << l_bid)) != 0:
				continue
			if not (_ext_bone_map.has(u_bid) and _ext_bone_map.has(l_bid)):
				continue
			var u_eidx: int = int(_ext_bone_map[u_bid])
			var l_eidx: int = int(_ext_bone_map[l_bid])
			# Transform arm rest poses with the chest so shoulders follow torso twist/lean/breathe
			var u_base: Transform3D = chest_delta * _ext_skeleton.get_bone_global_rest(u_eidx)
			var l_base: Transform3D = chest_delta * _ext_skeleton.get_bone_global_rest(l_eidx)
			var shoulder_pos: Vector3 = u_base.origin
			var rest_u_vec: Vector3 = l_base.origin - u_base.origin
			var len_u: float = maxf(rest_u_vec.length(), 0.18)
			var len_l: float = len_u * 0.94
			var pole_w: Vector3 = (chest_delta.basis * (arm[3] as Vector3)).normalized()
			var target_hand: Vector3 = arm[2] as Vector3
			var elbow_pos: Vector3 = _solve_two_bone_ik(shoulder_pos, target_hand, pole_w, len_u, len_l)

			var u_dir_base: Vector3 = rest_u_vec.normalized()
			var u_dir_new: Vector3 = (elbow_pos - shoulder_pos).normalized()
			var q_u: Quaternion = Quaternion(u_dir_base, u_dir_new)
			var b_u: Basis = Basis(q_u)
			target_globals[u_eidx] = Transform3D(b_u * u_base.basis, shoulder_pos)

			var l_dir_after_u: Vector3 = (b_u * u_dir_base).normalized()
			var l_dir_new: Vector3 = (target_hand - elbow_pos).normalized()
			var q_l: Quaternion = Quaternion(l_dir_after_u, l_dir_new)
			target_globals[l_eidx] = Transform3D(Basis(q_l) * (b_u * l_base.basis), elbow_pos)

	# 3. Apply poses via set_bone_pose_position/rotation/scale (parents before children)
	#    NOTE: In Godot 4.3+, set_bone_global_pose() only persists inside a SkeletonModifier3D,
	#    so writing parent-relative local pose transforms guarantees 100% live skinning!
	var applied_globals: Dictionary = {}
	for eidx in range(_ext_skeleton.get_bone_count()):
		var tgt: Transform3D = target_globals.get(eidx, _ext_skeleton.get_bone_global_rest(eidx)) as Transform3D
		var p_eidx: int = _ext_skeleton.get_bone_parent(eidx)
		var local_xf: Transform3D
		if p_eidx >= 0 and applied_globals.has(p_eidx):
			local_xf = (applied_globals[p_eidx] as Transform3D).affine_inverse() * tgt
		else:
			local_xf = tgt
		_ext_skeleton.set_bone_pose_position(eidx, local_xf.origin)
		_ext_skeleton.set_bone_pose_rotation(eidx, local_xf.basis.orthonormalized().get_rotation_quaternion())
		var b_id: int = int(bid_for_eidx.get(eidx, -1))
		if b_id >= 0 and (severed_mask & (1 << b_id)) != 0:
			_ext_skeleton.set_bone_pose_scale(eidx, Vector3.ONE * 0.0001)
		else:
			_ext_skeleton.set_bone_pose_scale(eidx, Vector3.ONE)
		applied_globals[eidx] = tgt

func _find_skeleton_recursive(node: Node) -> Skeleton3D:
	if node is Skeleton3D:
		return node as Skeleton3D
	for ch in node.get_children():
		var found: Skeleton3D = _find_skeleton_recursive(ch)
		if found != null:
			return found
	return null

func _apply_team_rim_overlay(root: Node) -> void:
	var sh := Shader.new()
	sh.code = """
shader_type spatial;
render_mode blend_add, unshaded, cull_back, depth_draw_never;
uniform vec4 rim_color : source_color = vec4(1.0, 0.24, 0.20, 1.0);
uniform float rim_power = 2.6;
uniform float rim_strength = 0.72;
void fragment() {
	float fresnel = pow(1.0 - clamp(dot(normalize(NORMAL), normalize(VIEW)), 0.0, 1.0), rim_power);
	ALBEDO = rim_color.rgb * fresnel * rim_strength;
	ALPHA = fresnel * rim_strength;
}
"""
	_ext_rim_mat = ShaderMaterial.new()
	_ext_rim_mat.shader = sh
	_ext_rim_mat.set_shader_parameter("rim_color", accent_color)
	var stack: Array[Node] = [root]
	while not stack.is_empty():
		var cur: Node = stack.pop_back()
		if cur is MeshInstance3D:
			(cur as MeshInstance3D).material_overlay = _ext_rim_mat
		for ch in cur.get_children():
			stack.append(ch)

# Returns Vector2(thigh_pitch_x, knee_bend_x) for an asymmetric athletic running cycle.
static func _eval_leg_cycle(phase: float, stride: float) -> Vector2:
	var s: float = sin(phase)
	var c: float = cos(phase)
	# Forward drive reaches higher (+0.86) than rear extension (-0.64)
	var thigh_x: float = (s * 0.86 if s >= 0.0 else s * 0.64) * stride
	# Knee folds sharply during rear swing recovery (c < 0) and cushions slightly on stance contact
	var swing_fold: float = maxf(0.0, -c) * 1.12
	var stance_cushion: float = maxf(0.0, c) * 0.28 + 0.14
	var knee_x: float = -(swing_fold + stance_cushion) * stride
	return Vector2(thigh_x, knee_x)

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
