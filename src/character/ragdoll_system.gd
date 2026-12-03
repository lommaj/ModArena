class_name RagdollSystem
extends Node3D

# 100% client-side ragdoll, limb-severing, breakable-joint explosion, and overkill gib simulator.
# Driven exclusively by compact server gore event packets. Never runs on dedicated headless servers.

const MAX_ACTIVE_RAGDOLLS: int = 8
const MAX_ACTIVE_DEBRIS: int = 44
const CORPSE_LIFETIME_SEC: float = 12.0
const DEBRIS_LIFETIME_SEC: float = 9.0

var _ragdolls: Array[Node3D] = []
var _debris: Array[RigidBody3D] = []
var _rng := RandomNumberGenerator.new()

func _ready() -> void:
	_rng.randomize()

func spawn_severed_limb(
	bone_id: int,
	bone_world_xform: Transform3D,
	inherited_vel: Vector3,
	hit_dir: Vector3,
	impulse_force: float,
	accent_color: Color
) -> void:
	if DisplayServer.get_name() == "headless":
		return
	var def: Dictionary = HitboxProfile.get_bone_def(bone_id)
	var half: Vector3 = def["half_extents"]
	var center_off: Vector3 = def["center_offset"]
	var mass: float = float(def["mass"])

	var rb := _create_debris_body(
		Transform3D(bone_world_xform.basis.orthonormalized(), bone_world_xform * center_off),
		half * 1.85,
		mass,
		accent_color,
		bone_id == GameConstants.BoneId.HEAD
	)
	rb.linear_velocity = inherited_vel
	var impulse_vec: Vector3 = (hit_dir.normalized() + Vector3(0.0, 0.35, 0.0)).normalized() * impulse_force * 0.45
	rb.apply_central_impulse(impulse_vec)
	rb.apply_torque_impulse(Vector3(
		_rng.randf_range(-4.0, 4.0),
		_rng.randf_range(-4.0, 4.0),
		_rng.randf_range(-4.0, 4.0)
	))

	# If an upper limb was severed, also spawn its attached lower limb segment flying off nearby
	var child_bone: int = -1
	match bone_id:
		GameConstants.BoneId.UPPER_ARM_L:
			child_bone = GameConstants.BoneId.LOWER_ARM_L
		GameConstants.BoneId.UPPER_ARM_R:
			child_bone = GameConstants.BoneId.LOWER_ARM_R
		GameConstants.BoneId.UPPER_LEG_L:
			child_bone = GameConstants.BoneId.LOWER_LEG_L
		GameConstants.BoneId.UPPER_LEG_R:
			child_bone = GameConstants.BoneId.LOWER_LEG_R

	if child_bone >= 0:
		var cdef: Dictionary = HitboxProfile.get_bone_def(child_bone)
		var child_origin: Vector3 = bone_world_xform * (cdef["rest_pos"] as Vector3 + cdef["center_offset"] as Vector3)
		var crb := _create_debris_body(
			Transform3D(bone_world_xform.basis.orthonormalized(), child_origin),
			(cdef["half_extents"] as Vector3) * 1.85,
			float(cdef["mass"]),
			accent_color,
			false
		)
		crb.linear_velocity = inherited_vel
		crb.apply_central_impulse(impulse_vec * 0.85 + Vector3(_rng.randf_range(-1.5, 1.5), 1.5, _rng.randf_range(-1.5, 1.5)))
		crb.apply_torque_impulse(Vector3(_rng.randf_range(-5.0, 5.0), _rng.randf_range(-5.0, 5.0), _rng.randf_range(-5.0, 5.0)))

func spawn_death_ragdoll(
	rig_world_xform: Transform3D,
	captured_poses: Array[Transform3D],
	severed_mask: int,
	accent_color: Color,
	inherited_vel: Vector3,
	hit_bone_id: int,
	hit_pos: Vector3,
	hit_dir: Vector3,
	impulse_force: float,
	joint_break_radius: float = 0.0
) -> void:
	if DisplayServer.get_name() == "headless":
		return

	_enforce_ragdoll_cap()

	var corpse_root := Node3D.new()
	corpse_root.name = "RagdollCorpse"
	add_child(corpse_root)
	corpse_root.global_transform = rig_world_xform

	var rig := HumanoidRig.new()
	corpse_root.add_child(rig)
	rig.setup(accent_color, true)
	rig.restore_bone_poses(captured_poses)

	var bone_defs: Array[Dictionary] = HitboxProfile.get_bone_defs()
	var final_severed_mask: int = severed_mask
	var detached_bones: Array[int] = []

	# Explosive joint-breaking: sever & detach limbs within joint_break_radius of blast
	if joint_break_radius > 0.0:
		for def in bone_defs:
			var bid: int = int(def["id"])
			if not bool(def["severable"]):
				continue
			if (final_severed_mask & (1 << bid)) != 0:
				continue
			var b_world: Transform3D = rig.get_bone_world_transform(bid)
			var b_center: Vector3 = b_world * (def["center_offset"] as Vector3)
			if b_center.distance_to(hit_pos) <= joint_break_radius:
				final_severed_mask |= HitboxProfile.get_descendant_mask(bid)
				detached_bones.append(bid)

	rig.apply_severed_mask(final_severed_mask)
	rig.skeleton.force_update_all_bone_transforms()

	# Spawn independent flying limbs for explosion-broken joints
	for broken_bid in detached_bones:
		var b_xform: Transform3D = rig.get_bone_world_transform(broken_bid)
		var blast_dir: Vector3 = (b_xform.origin - hit_pos).normalized()
		if blast_dir.length_squared() < 0.01:
			blast_dir = Vector3.UP
		spawn_severed_limb(broken_bid, b_xform, inherited_vel, blast_dir, impulse_force * 1.15, accent_color)

	# Build PhysicalBoneSimulator3D + PhysicalBone3D hierarchy for all remaining intact bones
	var sim := PhysicalBoneSimulator3D.new()
	sim.name = "PhysicalBoneSimulator3D"
	rig.skeleton.add_child(sim)

	var active_bone_names: PackedStringArray = []
	var physical_bones: Dictionary = {} # bone_id -> PhysicalBone3D

	for def in bone_defs:
		var bid: int = int(def["id"])
		if (final_severed_mask & (1 << bid)) != 0:
			continue
		var bname: String = str(def["name"])
		var pb := PhysicalBone3D.new()
		pb.name = "PB_" + bname
		pb.bone_name = bname
		pb.mass = float(def["mass"])
		pb.linear_damp = 0.25
		pb.angular_damp = 0.65
		pb.collision_layer = GameConstants.LAYER_RAGDOLL_DEBRIS
		pb.collision_mask = GameConstants.LAYER_WORLD | GameConstants.LAYER_RAGDOLL_DEBRIS

		var center_off: Vector3 = def["center_offset"]
		pb.body_offset = Transform3D(Basis.IDENTITY, center_off)

		var jtype: String = str(def["joint_type"])
		if bid == GameConstants.BoneId.HIPS:
			pb.joint_type = PhysicalBone3D.JOINT_TYPE_NONE
		elif jtype == "hinge":
			pb.joint_type = PhysicalBone3D.JOINT_TYPE_HINGE
			pb.set("joint_constraints/angular_limit_enabled", true)
			pb.set("joint_constraints/angular_limit_upper", 110.0)
			pb.set("joint_constraints/angular_limit_lower", -5.0)
		else:
			pb.joint_type = PhysicalBone3D.JOINT_TYPE_CONE
			pb.set("joint_constraints/swing_span", 48.0)
			pb.set("joint_constraints/twist_span", 35.0)

		var col := CollisionShape3D.new()
		var box := BoxShape3D.new()
		box.size = (def["half_extents"] as Vector3) * 1.8
		col.shape = box
		pb.add_child(col)

		sim.add_child(pb)
		active_bone_names.append(bname)
		physical_bones[bid] = pb

	sim.active = true
	sim.physical_bones_start_simulation(active_bone_names)

	# Apply inherited character momentum + directional/explosive death impulse
	for bid in physical_bones.keys():
		var pb: PhysicalBone3D = physical_bones[bid]
		pb.linear_velocity = inherited_vel
		if joint_break_radius > 0.0:
			var from_blast: Vector3 = pb.global_position - hit_pos
			var dist: float = maxf(from_blast.length(), 0.35)
			var dir: Vector3 = (from_blast / dist + Vector3(0.0, 0.45, 0.0)).normalized()
			var falloff: float = clampf(1.0 - dist / (joint_break_radius * 2.5), 0.25, 1.0)
			pb.apply_central_impulse(dir * impulse_force * falloff * 0.42)
		elif int(bid) == hit_bone_id:
			pb.apply_central_impulse(hit_dir.normalized() * impulse_force * 0.85 + Vector3(0.0, 2.2, 0.0))
		elif int(bid) == GameConstants.BoneId.CHEST or int(bid) == GameConstants.BoneId.HIPS:
			pb.apply_central_impulse(hit_dir.normalized() * impulse_force * 0.35)

	_ragdolls.append(corpse_root)
	var timer: SceneTreeTimer = get_tree().create_timer(CORPSE_LIFETIME_SEC)
	timer.timeout.connect(_cleanup_ragdoll.bind(corpse_root))

func spawn_gib_explosion(
	victim_pos: Vector3,
	blast_origin: Vector3,
	blast_force: float,
	accent_color: Color
) -> void:
	if DisplayServer.get_name() == "headless":
		return

	var gib_specs: Array[Dictionary] = [
		{"size": Vector3(0.24, 0.26, 0.24), "offset": Vector3(0.0, 1.62, 0.0), "mass": 4.5, "armor": true},
		{"size": Vector3(0.32, 0.28, 0.22), "offset": Vector3(0.0, 1.28, 0.0), "mass": 8.0, "armor": false},
		{"size": Vector3(0.26, 0.20, 0.20), "offset": Vector3(0.0, 0.94, 0.0), "mass": 6.0, "armor": false},
		{"size": Vector3(0.14, 0.32, 0.14), "offset": Vector3(-0.28, 1.25, 0.0), "mass": 3.0, "armor": true},
		{"size": Vector3(0.14, 0.32, 0.14), "offset": Vector3(0.28, 1.25, 0.0), "mass": 3.0, "armor": true},
		{"size": Vector3(0.16, 0.42, 0.16), "offset": Vector3(-0.14, 0.52, 0.0), "mass": 4.5, "armor": true},
		{"size": Vector3(0.16, 0.42, 0.16), "offset": Vector3(0.14, 0.52, 0.0), "mass": 4.5, "armor": true},
		{"size": Vector3(0.16, 0.14, 0.16), "offset": Vector3(0.10, 1.15, 0.12), "mass": 2.0, "armor": false},
		{"size": Vector3(0.15, 0.13, 0.15), "offset": Vector3(-0.12, 1.10, -0.10), "mass": 2.0, "armor": false},
		{"size": Vector3(0.18, 0.12, 0.14), "offset": Vector3(0.0, 1.38, -0.12), "mass": 2.2, "armor": false},
	]

	for spec in gib_specs:
		var pos: Vector3 = victim_pos + (spec["offset"] as Vector3)
		var xform := Transform3D(
			Basis.from_euler(Vector3(_rng.randf_range(0.0, TAU), _rng.randf_range(0.0, TAU), _rng.randf_range(0.0, TAU))),
			pos
		)
		var is_armor: bool = bool(spec["armor"])
		var rb := _create_debris_body(
			xform,
			spec["size"] as Vector3,
			float(spec["mass"]),
			accent_color if is_armor else Color(0.58, 0.04, 0.05),
			is_armor,
			not is_armor
		)
		var radial: Vector3 = (pos - blast_origin)
		if radial.length_squared() < 0.04:
			radial = Vector3(_rng.randf_range(-1.0, 1.0), 0.7, _rng.randf_range(-1.0, 1.0))
		radial = (radial.normalized() + Vector3(
			_rng.randf_range(-0.45, 0.45),
			_rng.randf_range(0.35, 0.95),
			_rng.randf_range(-0.45, 0.45)
		)).normalized()
		rb.apply_central_impulse(radial * blast_force * _rng.randf_range(0.32, 0.62))
		rb.apply_torque_impulse(Vector3(
			_rng.randf_range(-9.0, 9.0),
			_rng.randf_range(-9.0, 9.0),
			_rng.randf_range(-9.0, 9.0)
		))

func _create_debris_body(
	world_xform: Transform3D,
	size: Vector3,
	mass: float,
	color: Color,
	with_accent_strip: bool = false,
	is_flesh: bool = false
) -> RigidBody3D:
	_enforce_debris_cap()

	var rb := RigidBody3D.new()
	rb.mass = mass
	rb.collision_layer = GameConstants.LAYER_RAGDOLL_DEBRIS
	rb.collision_mask = GameConstants.LAYER_WORLD | GameConstants.LAYER_RAGDOLL_DEBRIS
	rb.linear_damp = 0.15
	rb.angular_damp = 0.25

	var col := CollisionShape3D.new()
	var shape := BoxShape3D.new()
	shape.size = size
	col.shape = shape
	rb.add_child(col)

	var mi := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = size
	mi.mesh = bm
	var mat := StandardMaterial3D.new()
	if is_flesh:
		mat.albedo_color = Color(0.55, 0.03, 0.04)
		mat.roughness = 0.28
		mat.metallic = 0.05
	else:
		mat.albedo_color = Color(0.18, 0.21, 0.26)
		mat.metallic = 0.55
		mat.roughness = 0.4
	mi.material_override = mat
	rb.add_child(mi)

	# Exposed crimson sever cap on one end
	var cap := MeshInstance3D.new()
	var cm := BoxMesh.new()
	cm.size = Vector3(size.x * 0.85, 0.04, size.z * 0.85)
	cap.mesh = cm
	cap.position = Vector3(0.0, size.y * 0.48, 0.0)
	var cap_mat := StandardMaterial3D.new()
	cap_mat.albedo_color = Color(0.62, 0.03, 0.04)
	cap_mat.roughness = 0.25
	cap.material_override = cap_mat
	rb.add_child(cap)

	if with_accent_strip:
		var strip := MeshInstance3D.new()
		var sm := BoxMesh.new()
		sm.size = Vector3(size.x * 1.02, size.y * 0.24, size.z * 0.32)
		strip.mesh = sm
		strip.position = Vector3(0.0, 0.0, -size.z * 0.36)
		var smat := StandardMaterial3D.new()
		smat.albedo_color = color
		smat.emission_enabled = true
		smat.emission = color
		smat.emission_energy_multiplier = 1.6
		strip.material_override = smat
		rb.add_child(strip)

	add_child(rb)
	rb.global_transform = world_xform
	_debris.append(rb)

	var timer: SceneTreeTimer = get_tree().create_timer(DEBRIS_LIFETIME_SEC)
	timer.timeout.connect(_cleanup_debris.bind(rb))
	return rb

func _enforce_ragdoll_cap() -> void:
	while _ragdolls.size() >= MAX_ACTIVE_RAGDOLLS:
		var oldest: Node3D = _ragdolls.pop_front()
		if is_instance_valid(oldest):
			oldest.queue_free()

func _enforce_debris_cap() -> void:
	while _debris.size() >= MAX_ACTIVE_DEBRIS:
		var oldest: RigidBody3D = _debris.pop_front()
		if is_instance_valid(oldest):
			oldest.queue_free()

func _cleanup_ragdoll(node: Node3D) -> void:
	_ragdolls.erase(node)
	if is_instance_valid(node):
		node.queue_free()

func _cleanup_debris(rb: RigidBody3D) -> void:
	_debris.erase(rb)
	if is_instance_valid(rb):
		rb.queue_free()
