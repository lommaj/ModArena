class_name HitboxProfile
extends RefCounted

# Standardized 12-bone humanoid skeleton layout, per-bone OBB hitbox dimensions,
# ragdoll joint metadata, and deterministic ray-vs-OBB intersection for server lag compensation.

# Each bone's local rest position is relative to its parent bone's origin.
# Standing root (hips) sits at Y = 0.96m above ground.
static func get_bone_defs() -> Array[Dictionary]:
	return [
		{
			"id": GameConstants.BoneId.HIPS,
			"name": "hips",
			"parent": -1,
			"rest_pos": Vector3(0.0, 0.96, 0.0),
			"center_offset": Vector3(0.0, 0.0, 0.0),
			"half_extents": Vector3(0.18, 0.11, 0.13),
			"mass": 14.0,
			"severable": false,
			"joint_type": "root",
			"stump_offset": Vector3.ZERO,
		},
		{
			"id": GameConstants.BoneId.SPINE,
			"name": "spine",
			"parent": GameConstants.BoneId.HIPS,
			"rest_pos": Vector3(0.0, 0.14, 0.0),
			"center_offset": Vector3(0.0, 0.10, 0.0),
			"half_extents": Vector3(0.16, 0.12, 0.12),
			"mass": 12.0,
			"severable": false,
			"joint_type": "cone",
			"stump_offset": Vector3.ZERO,
		},
		{
			"id": GameConstants.BoneId.CHEST,
			"name": "chest",
			"parent": GameConstants.BoneId.SPINE,
			"rest_pos": Vector3(0.0, 0.22, 0.0),
			"center_offset": Vector3(0.0, 0.12, 0.0),
			"half_extents": Vector3(0.22, 0.16, 0.14),
			"mass": 18.0,
			"severable": false,
			"joint_type": "cone",
			"stump_offset": Vector3.ZERO,
		},
		{
			"id": GameConstants.BoneId.HEAD,
			"name": "head",
			"parent": GameConstants.BoneId.CHEST,
			"rest_pos": Vector3(0.0, 0.30, 0.0),
			"center_offset": Vector3(0.0, 0.12, 0.0),
			"half_extents": Vector3(0.13, 0.14, 0.14),
			"mass": 5.5,
			"severable": true,
			"joint_type": "cone",
			"stump_offset": Vector3(0.0, 0.28, 0.0),
		},
		{
			"id": GameConstants.BoneId.UPPER_ARM_L,
			"name": "upper_arm_l",
			"parent": GameConstants.BoneId.CHEST,
			"rest_pos": Vector3(-0.26, 0.21, 0.0),
			"center_offset": Vector3(0.0, -0.15, 0.0),
			"half_extents": Vector3(0.075, 0.16, 0.075),
			"mass": 3.5,
			"severable": true,
			"joint_type": "cone",
			"stump_offset": Vector3(-0.23, 0.21, 0.0),
		},
		{
			"id": GameConstants.BoneId.LOWER_ARM_L,
			"name": "lower_arm_l",
			"parent": GameConstants.BoneId.UPPER_ARM_L,
			"rest_pos": Vector3(0.0, -0.31, 0.0),
			"center_offset": Vector3(0.0, -0.15, 0.0),
			"half_extents": Vector3(0.065, 0.16, 0.065),
			"mass": 2.5,
			"severable": true,
			"joint_type": "hinge",
			"stump_offset": Vector3(0.0, -0.30, 0.0),
		},
		{
			"id": GameConstants.BoneId.UPPER_ARM_R,
			"name": "upper_arm_r",
			"parent": GameConstants.BoneId.CHEST,
			"rest_pos": Vector3(0.26, 0.21, 0.0),
			"center_offset": Vector3(0.0, -0.15, 0.0),
			"half_extents": Vector3(0.075, 0.16, 0.075),
			"mass": 3.5,
			"severable": true,
			"joint_type": "cone",
			"stump_offset": Vector3(0.23, 0.21, 0.0),
		},
		{
			"id": GameConstants.BoneId.LOWER_ARM_R,
			"name": "lower_arm_r",
			"parent": GameConstants.BoneId.UPPER_ARM_R,
			"rest_pos": Vector3(0.0, -0.31, 0.0),
			"center_offset": Vector3(0.0, -0.15, 0.0),
			"half_extents": Vector3(0.065, 0.16, 0.065),
			"mass": 2.5,
			"severable": true,
			"joint_type": "hinge",
			"stump_offset": Vector3(0.0, -0.30, 0.0),
		},
		{
			"id": GameConstants.BoneId.UPPER_LEG_L,
			"name": "upper_leg_l",
			"parent": GameConstants.BoneId.HIPS,
			"rest_pos": Vector3(-0.11, -0.06, 0.0),
			"center_offset": Vector3(0.0, -0.22, 0.0),
			"half_extents": Vector3(0.095, 0.23, 0.095),
			"mass": 7.5,
			"severable": true,
			"joint_type": "cone",
			"stump_offset": Vector3(-0.11, -0.07, 0.0),
		},
		{
			"id": GameConstants.BoneId.LOWER_LEG_L,
			"name": "lower_leg_l",
			"parent": GameConstants.BoneId.UPPER_LEG_L,
			"rest_pos": Vector3(0.0, -0.45, 0.0),
			"center_offset": Vector3(0.0, -0.22, 0.0),
			"half_extents": Vector3(0.08, 0.23, 0.09),
			"mass": 5.5,
			"severable": true,
			"joint_type": "hinge",
			"stump_offset": Vector3(0.0, -0.44, 0.0),
		},
		{
			"id": GameConstants.BoneId.UPPER_LEG_R,
			"name": "upper_leg_r",
			"parent": GameConstants.BoneId.HIPS,
			"rest_pos": Vector3(0.11, -0.06, 0.0),
			"center_offset": Vector3(0.0, -0.22, 0.0),
			"half_extents": Vector3(0.095, 0.23, 0.095),
			"mass": 7.5,
			"severable": true,
			"joint_type": "cone",
			"stump_offset": Vector3(0.11, -0.07, 0.0),
		},
		{
			"id": GameConstants.BoneId.LOWER_LEG_R,
			"name": "lower_leg_r",
			"parent": GameConstants.BoneId.UPPER_LEG_R,
			"rest_pos": Vector3(0.0, -0.45, 0.0),
			"center_offset": Vector3(0.0, -0.22, 0.0),
			"half_extents": Vector3(0.08, 0.23, 0.09),
			"mass": 5.5,
			"severable": true,
			"joint_type": "hinge",
			"stump_offset": Vector3(0.0, -0.44, 0.0),
		},
	]

static func is_bone_severable(bone_id: int) -> bool:
	var defs: Array[Dictionary] = get_bone_defs()
	if bone_id < 0 or bone_id >= defs.size():
		return false
	return bool(defs[bone_id]["severable"])

static func get_bone_def(bone_id: int) -> Dictionary:
	var defs: Array[Dictionary] = get_bone_defs()
	if bone_id < 0 or bone_id >= defs.size():
		return defs[GameConstants.BoneId.CHEST]
	return defs[bone_id]

static func get_descendant_mask(bone_id: int) -> int:
	var mask: int = 1 << bone_id
	match bone_id:
		GameConstants.BoneId.UPPER_ARM_L:
			mask |= (1 << GameConstants.BoneId.LOWER_ARM_L)
		GameConstants.BoneId.UPPER_ARM_R:
			mask |= (1 << GameConstants.BoneId.LOWER_ARM_R)
		GameConstants.BoneId.UPPER_LEG_L:
			mask |= (1 << GameConstants.BoneId.LOWER_LEG_L)
		GameConstants.BoneId.UPPER_LEG_R:
			mask |= (1 << GameConstants.BoneId.LOWER_LEG_R)
	return mask

# Returns hit distance along ray [0..max_dist], or -1.0 if no intersection.
# Uses exact oriented bounding box slab test in the bone's local coordinate frame.
static func intersect_ray_obb(
	ray_origin: Vector3,
	ray_dir: Vector3,
	max_dist: float,
	obb_world_xform: Transform3D,
	half_extents: Vector3
) -> float:
	var inv_basis: Basis = obb_world_xform.basis.inverse()
	var local_origin: Vector3 = inv_basis * (ray_origin - obb_world_xform.origin)
	var local_dir: Vector3 = inv_basis * ray_dir

	var t_min: float = 0.0
	var t_max: float = max_dist

	for axis in range(3):
		var o: float = local_origin[axis]
		var d: float = local_dir[axis]
		var e: float = half_extents[axis]
		if absf(d) < 1e-6:
			if o < -e or o > e:
				return -1.0
		else:
			var inv_d: float = 1.0 / d
			var t1: float = (-e - o) * inv_d
			var t2: float = (e - o) * inv_d
			if t1 > t2:
				var tmp: float = t1
				t1 = t2
				t2 = tmp
			t_min = maxf(t_min, t1)
			t_max = minf(t_max, t2)
			if t_min > t_max:
				return -1.0

	if t_min >= 0.0 and t_min <= max_dist:
		return t_min
	return -1.0
