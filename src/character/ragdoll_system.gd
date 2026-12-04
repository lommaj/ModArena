class_name RagdollSystem
extends Node3D

# 100% client-side ragdoll, limb-severing, linked 2-piece severed limbs,
# breakable-joint explosion, and full-body sculpted armor gib simulator.
# Uses WeakRef-safe cleanup timers, atomic linked-limb containers, and deferred bounce decals
# to stay lock-free and Jolt-safe under intense combat.

const MAX_ACTIVE_RAGDOLLS: int = 6
const HIGH_IMPULSE_SPLIT_THRESHOLD: float = 34.0

static var _organic_chunk_mesh: ArrayMesh

var weapon_effects: WeaponEffects
var _ragdolls: Array[Node3D] = []
var _debris: Array[Node] = []
var _rng := RandomNumberGenerator.new()

static func _get_organic_chunk_mesh() -> ArrayMesh:
	if _organic_chunk_mesh != null:
		return _organic_chunk_mesh
	var sphere := SphereMesh.new()
	sphere.radius = 0.085
	sphere.height = 0.145
	sphere.radial_segments = 10
	sphere.rings = 6
	var arrays: Array = sphere.get_mesh_arrays()
	var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
	for i in range(verts.size()):
		var v: Vector3 = verts[i]
		# Deterministic lumpy organic displacement so gib chunks never look like cubes or smooth balls
		var lump: float = 1.0 + 0.26 * sin(v.x * 28.0 + v.y * 19.0) * cos(v.z * 24.0 - v.y * 15.0)
		verts[i] = Vector3(v.x * lump * 1.15, v.y * lump * 0.85, v.z * lump)
	arrays[Mesh.ARRAY_VERTEX] = verts
	var st := SurfaceTool.new()
	st.create_from_arrays(arrays)
	st.generate_normals()
	_organic_chunk_mesh = st.commit()
	return _organic_chunk_mesh

func _ready() -> void:
	_rng.randomize()

func _get_rules() -> Dictionary:
	return HitboxProfile.get_dismemberment_rules(ModConfigLoader.get_rig())

func spawn_severed_limb(
	bone_id: int,
	bone_world_xform: Transform3D,
	inherited_vel: Vector3,
	hit_dir: Vector3,
	impulse_force: float,
	accent_color: Color,
	character_variant: String = "armored"
) -> void:
	if DisplayServer.get_name() == "headless":
		return

	var rig_cfg: Dictionary = ModConfigLoader.get_rig()
	var rules: Dictionary = HitboxProfile.get_dismemberment_rules(rig_cfg)
	var lifetime: float = float(rules["detached_limb_lifetime_sec"])
	var mats := ArmorMeshBuilder.ArmorMaterials.create(accent_color)

	# Group linked severed pieces under one container so cap eviction frees joints + bodies atomically
	var group := Node3D.new()
	group.name = "SeveredLimbGroup"
	add_child(group)
	_register_debris(group, lifetime)

	var def: Dictionary = HitboxProfile.get_bone_def(bone_id, rig_cfg)
	var upper_rb: RigidBody3D = _spawn_armor_segment_body(group, bone_id, bone_world_xform, def, mats, character_variant)
	upper_rb.linear_velocity = inherited_vel
	var impulse_vec: Vector3 = (hit_dir.normalized() + Vector3(0.0, 0.32, 0.0)).normalized() * impulse_force * 0.45
	upper_rb.apply_central_impulse(impulse_vec)
	upper_rb.apply_torque_impulse(Vector3(
		_rng.randf_range(-4.5, 4.5),
		_rng.randf_range(-4.5, 4.5),
		_rng.randf_range(-4.5, 4.5)
	))
	if weapon_effects != null:
		weapon_effects.spawn_arterial_fountain(upper_rb, Vector3.ZERO, 2.0)

	var cascade: Array = def.get("cascade_children", [])
	for child_name in cascade:
		var child_bid: int = GameConstants.bone_index_from_name(str(child_name))
		var cdef: Dictionary = HitboxProfile.get_bone_def(child_bid, rig_cfg)
		var child_rest_pos: Vector3 = cdef["rest_pos"] as Vector3
		var child_world_xform := Transform3D(
			bone_world_xform.basis.orthonormalized(),
			bone_world_xform * child_rest_pos
		)
		var lower_rb: RigidBody3D = _spawn_armor_segment_body(group, child_bid, child_world_xform, cdef, mats, character_variant)
		lower_rb.linear_velocity = inherited_vel

		if impulse_force < HIGH_IMPULSE_SPLIT_THRESHOLD:
			var joint := HingeJoint3D.new()
			joint.name = "SeveredLimbHinge"
			group.add_child(joint)
			joint.global_transform = child_world_xform
			joint.node_a = upper_rb.get_path()
			joint.node_b = lower_rb.get_path()
			joint.set_flag(HingeJoint3D.FLAG_USE_LIMIT, true)
			var limits: Array = cdef.get("angular_limit_deg", [0.0, 120.0])
			joint.set_param(HingeJoint3D.PARAM_LIMIT_LOWER, deg_to_rad(float(limits[0])))
			joint.set_param(HingeJoint3D.PARAM_LIMIT_UPPER, deg_to_rad(float(limits[1])))
			lower_rb.apply_central_impulse(impulse_vec * 0.65)
		else:
			lower_rb.apply_central_impulse(
				impulse_vec * 0.9 + Vector3(_rng.randf_range(-2.0, 2.0), 1.8, _rng.randf_range(-2.0, 2.0))
			)
			lower_rb.apply_torque_impulse(Vector3(
				_rng.randf_range(-6.0, 6.0),
				_rng.randf_range(-6.0, 6.0),
				_rng.randf_range(-6.0, 6.0)
			))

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
	joint_break_radius: float = 0.0,
	character_variant: String = "armored"
) -> void:
	if DisplayServer.get_name() == "headless":
		return

	_enforce_ragdoll_cap()
	var rig_cfg: Dictionary = ModConfigLoader.get_rig()
	var rules: Dictionary = HitboxProfile.get_dismemberment_rules(rig_cfg)
	var corpse_lifetime: float = float(rules["detached_limb_lifetime_sec"])

	var corpse_root := Node3D.new()
	corpse_root.name = "RagdollCorpse"
	add_child(corpse_root)
	# Orthonormalize so CHARACTER_VISUAL_SCALE (1.28x) is applied ONCE by rig.setup(), never doubled (1.64x)!
	corpse_root.global_transform = Transform3D(rig_world_xform.basis.orthonormalized(), rig_world_xform.origin)

	var rig := HumanoidRig.new()
	corpse_root.add_child(rig)
	# is_corpse = true skips Area3D hitboxes and heavy third-person weapon meshes
	rig.setup(accent_color, true, 0, GameConstants.DEFAULT_RIG_ID, character_variant, true)
	rig.restore_bone_poses(captured_poses)

	var bone_defs: Array[Dictionary] = HitboxProfile.get_bone_defs(rig_cfg)
	var final_severed_mask: int = severed_mask
	var detached_bones: Array[int] = []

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
				final_severed_mask |= HitboxProfile.get_descendant_mask(bid, rig_cfg)
				detached_bones.append(bid)

	rig.apply_severed_mask(final_severed_mask)
	rig.skeleton.force_update_all_bone_transforms()

	for broken_bid in detached_bones:
		var b_xform: Transform3D = rig.get_bone_world_transform(broken_bid)
		var blast_dir: Vector3 = (b_xform.origin - hit_pos).normalized()
		if blast_dir.length_squared() < 0.01:
			blast_dir = Vector3.UP
		spawn_severed_limb(broken_bid, b_xform, inherited_vel, blast_dir, impulse_force * 1.15, accent_color, character_variant)

	var sim := PhysicalBoneSimulator3D.new()
	sim.name = "PhysicalBoneSimulator3D"
	rig.skeleton.add_child(sim)

	var active_bone_names: PackedStringArray = []
	var physical_bones: Dictionary = {}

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
		pb.collision_mask = GameConstants.LAYER_WORLD

		var center_off: Vector3 = def["center_offset"]
		pb.body_offset = Transform3D(Basis.IDENTITY, center_off)

		var jtype: String = str(def["joint_type"])
		if bid == GameConstants.BoneId.HIPS or jtype == "none":
			pb.joint_type = PhysicalBone3D.JOINT_TYPE_NONE
		elif jtype == "hinge":
			pb.joint_type = PhysicalBone3D.JOINT_TYPE_HINGE
			var lim: Array = def.get("angular_limit_deg", [0.0, 125.0])
			pb.set("joint_constraints/angular_limit_enabled", true)
			pb.set("joint_constraints/angular_limit_lower", float(lim[0]))
			pb.set("joint_constraints/angular_limit_upper", float(lim[1]))
		else:
			pb.joint_type = PhysicalBone3D.JOINT_TYPE_CONE
			var span: float = float(def.get("swing_span_deg", 45.0))
			pb.set("joint_constraints/swing_span", span)
			pb.set("joint_constraints/twist_span", minf(span * 0.7, 35.0))

		var col := CollisionShape3D.new()
		if str(def.get("hitbox_shape", "box")) == "capsule":
			var cap := CapsuleShape3D.new()
			cap.radius = float(def.get("hitbox_radius", 0.08))
			cap.height = float(def.get("hitbox_height", 0.30))
			col.shape = cap
		else:
			var box := BoxShape3D.new()
			box.size = (def["half_extents"] as Vector3) * 1.9
			col.shape = box
		pb.add_child(col)

		sim.add_child(pb)
		active_bone_names.append(bname)
		physical_bones[bid] = pb

	sim.active = true
	sim.physical_bones_start_simulation(active_bone_names)
	rig.bind_ragdoll_simulator(sim, physical_bones)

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

	if weapon_effects != null and final_severed_mask != 0:
		var chest_pb: PhysicalBone3D = physical_bones.get(GameConstants.BoneId.CHEST, null)
		if chest_pb != null:
			weapon_effects.spawn_arterial_fountain(chest_pb, Vector3(0.0, 0.22, 0.0), 2.2)

	_ragdolls.append(corpse_root)
	var timer: SceneTreeTimer = get_tree().create_timer(corpse_lifetime)
	timer.timeout.connect(_cleanup_ragdoll.bind(weakref(corpse_root)))

func spawn_gib_explosion(
	bone_world_transforms: Array[Transform3D],
	severed_mask: int,
	blast_origin: Vector3,
	blast_force: float,
	accent_color: Color,
	inherited_vel: Vector3 = Vector3.ZERO,
	character_variant: String = "armored"
) -> void:
	if DisplayServer.get_name() == "headless":
		return

	var rig_cfg: Dictionary = ModConfigLoader.get_rig()
	var rules: Dictionary = HitboxProfile.get_dismemberment_rules(rig_cfg)
	var lifetime: float = float(rules["detached_limb_lifetime_sec"])
	var gib_mult: float = float(rules["full_gib_impulse_multiplier"])
	var bone_defs: Array[Dictionary] = HitboxProfile.get_bone_defs(rig_cfg)
	var mats := ArmorMeshBuilder.ArmorMaterials.create(accent_color)

	var gib_group := Node3D.new()
	gib_group.name = "GibExplosionGroup"
	add_child(gib_group)
	_register_debris(gib_group, lifetime)

	for i in range(mini(bone_defs.size(), bone_world_transforms.size())):
		if (severed_mask & (1 << i)) != 0:
			continue
		var def: Dictionary = bone_defs[i]
		var b_xf: Transform3D = bone_world_transforms[i]
		var rb: RigidBody3D = _spawn_armor_segment_body(gib_group, i, b_xf, def, mats, character_variant)
		rb.linear_velocity = inherited_vel

		var radial: Vector3 = (b_xf.origin - blast_origin)
		if radial.length_squared() < 0.04:
			radial = Vector3(_rng.randf_range(-1.0, 1.0), 0.75, _rng.randf_range(-1.0, 1.0))
		radial = (radial.normalized() + Vector3(
			_rng.randf_range(-0.4, 0.4),
			_rng.randf_range(0.35, 0.95),
			_rng.randf_range(-0.4, 0.4)
		)).normalized()
		rb.apply_central_impulse(radial * blast_force * gib_mult * _rng.randf_range(0.36, 0.62))
		rb.apply_torque_impulse(Vector3(
			_rng.randf_range(-10.0, 10.0),
			_rng.randf_range(-10.0, 10.0),
			_rng.randf_range(-10.0, 10.0)
		))
		if weapon_effects != null and (i == GameConstants.BoneId.HEAD or i == GameConstants.BoneId.CHEST):
			weapon_effects.spawn_arterial_fountain(rb, Vector3.ZERO, 1.6)

	var core_pos: Vector3 = bone_world_transforms[GameConstants.BoneId.CHEST].origin if bone_world_transforms.size() > GameConstants.BoneId.CHEST else blast_origin + Vector3(0.0, 1.0, 0.0)
	for k in range(6):
		var chunk_xf := Transform3D(
			Basis.from_euler(Vector3(_rng.randf_range(0.0, TAU), _rng.randf_range(0.0, TAU), _rng.randf_range(0.0, TAU))),
			core_pos + Vector3(_rng.randf_range(-0.2, 0.2), _rng.randf_range(-0.2, 0.2), _rng.randf_range(-0.2, 0.2))
		)
		var crb: RigidBody3D = _spawn_flesh_chunk(gib_group, chunk_xf, mats)
		var rdir: Vector3 = Vector3(_rng.randf_range(-1.0, 1.0), _rng.randf_range(0.4, 1.2), _rng.randf_range(-1.0, 1.0)).normalized()
		crb.apply_central_impulse(rdir * blast_force * gib_mult * _rng.randf_range(0.28, 0.56))
		crb.apply_torque_impulse(Vector3(_rng.randf_range(-12.0, 12.0), _rng.randf_range(-12.0, 12.0), _rng.randf_range(-12.0, 12.0)))

func _spawn_armor_segment_body(
	parent_node: Node3D,
	bone_id: int,
	bone_world_xform: Transform3D,
	def: Dictionary,
	mats: ArmorMeshBuilder.ArmorMaterials,
	character_variant: String = "armored"
) -> RigidBody3D:
	var rb := RigidBody3D.new()
	rb.name = str(def.get("detached_mesh", "Gib_" + str(def["name"])))
	rb.mass = float(def["mass"])
	rb.collision_layer = GameConstants.LAYER_RAGDOLL_DEBRIS
	# Collide with world arena only (prevents gib-vs-gib contact storms in Jolt)
	rb.collision_mask = GameConstants.LAYER_WORLD
	rb.linear_damp = 0.14
	rb.angular_damp = 0.26
	rb.contact_monitor = true
	rb.max_contacts_reported = 1

	var col := CollisionShape3D.new()
	col.position = def["center_offset"] as Vector3
	if str(def.get("hitbox_shape", "box")) == "capsule":
		var cap := CapsuleShape3D.new()
		cap.radius = float(def.get("hitbox_radius", 0.08))
		cap.height = float(def.get("hitbox_height", 0.30))
		col.shape = cap
	else:
		var box := BoxShape3D.new()
		box.size = (def["half_extents"] as Vector3) * 1.9
		col.shape = box
	rb.add_child(col)

	var visual_holder := Node3D.new()
	visual_holder.scale = GameConstants.CHARACTER_VISUAL_SCALE
	rb.add_child(visual_holder)

	# Prefer real Blender-sliced limb .glb (with original character UVs + crimson gore cut cap),
	# falling back seamlessly to procedural ArmorMeshBuilder when absent.
	var bone_name: String = str(def["name"])
	var sliced_limb: Node3D = ExternalModelLoader.spawn_gib_limb(visual_holder, character_variant, bone_name)
	if sliced_limb == null:
		ArmorMeshBuilder.populate_bone_visual(visual_holder, bone_id, mats, character_variant)
		if bool(def["severable"]):
			var cap_vis: Node3D = ArmorMeshBuilder.build_stump_cap(bone_id, mats, character_variant)
			visual_holder.add_child(cap_vis)

	# Defer bounce blood smear out of Jolt's physics callback to stay 100% deadlock-free
	rb.set_meta("splatters_left", 2)
	var rb_ref: WeakRef = weakref(rb)
	rb.body_entered.connect(func(_body: Node) -> void:
		call_deferred("_on_debris_bounce_deferred", rb_ref)
	)

	parent_node.add_child(rb)
	rb.global_transform = Transform3D(bone_world_xform.basis.orthonormalized(), bone_world_xform.origin)
	return rb

func _on_debris_bounce_deferred(rb_ref: WeakRef) -> void:
	if weapon_effects == null:
		return
	var obj: Variant = rb_ref.get_ref()
	if obj == null or not is_instance_valid(obj):
		return
	var rb := obj as RigidBody3D
	if not rb.is_inside_tree():
		return
	var left: int = int(rb.get_meta("splatters_left", 0))
	if left <= 0:
		rb.contact_monitor = false
		return
	rb.set_meta("splatters_left", left - 1)
	weapon_effects.spawn_bounce_blood_smear(rb.global_position)

func _spawn_flesh_chunk(
	parent_node: Node3D,
	world_xform: Transform3D,
	mats: ArmorMeshBuilder.ArmorMaterials
) -> RigidBody3D:
	var rb := RigidBody3D.new()
	rb.mass = 1.8
	rb.collision_layer = GameConstants.LAYER_RAGDOLL_DEBRIS
	rb.collision_mask = GameConstants.LAYER_WORLD
	rb.linear_damp = 0.16
	rb.angular_damp = 0.28

	var scale_f: float = _rng.randf_range(0.75, 1.35)
	var col := CollisionShape3D.new()
	var sh := SphereShape3D.new()
	sh.radius = 0.085 * scale_f
	col.shape = sh
	rb.add_child(col)

	var ok_chunk: Node3D = ExternalModelLoader.spawn_random_overkill_gib(rb, _rng)
	if ok_chunk != null:
		ok_chunk.scale = Vector3.ONE * scale_f
	else:
		var mi := MeshInstance3D.new()
		mi.mesh = _get_organic_chunk_mesh()
		mi.scale = Vector3.ONE * scale_f
		mi.material_override = mats.stump_flesh
		rb.add_child(mi)

	parent_node.add_child(rb)
	rb.global_transform = world_xform
	return rb

func _register_debris(node: Node, lifetime: float) -> void:
	var max_groups: int = maxi(int(_get_rules()["max_active_gibs_per_client"]) / 4, 8)
	while _debris.size() >= max_groups:
		var oldest: Node = _debris.pop_front()
		if is_instance_valid(oldest):
			oldest.queue_free()
	_debris.append(node)
	var timer: SceneTreeTimer = get_tree().create_timer(lifetime)
	timer.timeout.connect(_cleanup_debris.bind(weakref(node)))

func _enforce_ragdoll_cap() -> void:
	while _ragdolls.size() >= MAX_ACTIVE_RAGDOLLS:
		var oldest: Node3D = _ragdolls.pop_front()
		if is_instance_valid(oldest):
			oldest.queue_free()

func clear_all() -> void:
	for r in _ragdolls:
		if is_instance_valid(r):
			r.queue_free()
	_ragdolls.clear()
	for d in _debris:
		if is_instance_valid(d):
			d.queue_free()
	_debris.clear()

func _cleanup_ragdoll(ref: WeakRef) -> void:
	var obj: Variant = ref.get_ref()
	if obj == null or not is_instance_valid(obj):
		return
	var node := obj as Node3D
	_ragdolls.erase(node)
	node.queue_free()

func _cleanup_debris(ref: WeakRef) -> void:
	var obj: Variant = ref.get_ref()
	if obj == null or not is_instance_valid(obj):
		return
	var node := obj as Node
	_debris.erase(node)
	node.queue_free()
