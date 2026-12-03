class_name HitboxProfile
extends RefCounted

# Standardized 12-bone humanoid layout merged with data-driven rig JSON (mods/core/rigs/humanoid_combat_base.json).
# Provides per-bone hitbox specs, severing rules (sever_threshold, lethal_on_sever, cascade_children),
# ragdoll joint constraints, and deterministic ray-vs-OBB intersection for server lag compensation.

static func get_dismemberment_rules(rig_cfg: Dictionary = {}) -> Dictionary:
	var rules: Dictionary = rig_cfg.get("dismemberment_rules", {}) if rig_cfg is Dictionary else {}
	return {
		"full_gib_overkill_threshold": float(rules.get("full_gib_overkill_threshold", 120.0)),
		"full_gib_impulse_multiplier": float(rules.get("full_gib_impulse_multiplier", 1.35)),
		"detached_limb_lifetime_sec": float(rules.get("detached_limb_lifetime_sec", 12.0)),
		"max_active_gibs_per_client": int(rules.get("max_active_gibs_per_client", 48)),
	}

# Base skeletal topology & cut-plane offsets; overridden by `rig_cfg["bones"]` when loaded.
static func get_bone_defs(rig_cfg: Dictionary = {}) -> Array[Dictionary]:
	var defaults: Array[Dictionary] = [
		{
			"id": GameConstants.BoneId.HIPS,
			"name": "Pelvis",
			"parent": -1,
			"rest_pos": Vector3(0.0, 0.96, 0.0),
			"center_offset": Vector3(0.0, 0.0, 0.0),
			"half_extents": Vector3(0.17, 0.11, 0.12),
			"hitbox_shape": "box",
			"hitbox_radius": 0.14,
			"hitbox_height": 0.22,
			"damage_multiplier": 1.0,
			"mass": 14.0,
			"severable": false,
			"sever_threshold": 999.0,
			"lethal_on_sever": false,
			"stump_cap_mesh": "",
			"detached_mesh": "Armor_Pelvis",
			"vfx_socket": "",
			"cascade_children": [],
			"joint_type": "none",
			"swing_span_deg": 0.0,
			"angular_limit_deg": [0.0, 0.0],
			"stump_offset": Vector3.ZERO,
			"mesh_segment": "Armor_Pelvis",
		},
		{
			"id": GameConstants.BoneId.SPINE,
			"name": "Abdomen",
			"parent": GameConstants.BoneId.HIPS,
			"rest_pos": Vector3(0.0, 0.14, 0.0),
			"center_offset": Vector3(0.0, 0.11, 0.0),
			"half_extents": Vector3(0.16, 0.11, 0.11),
			"hitbox_shape": "box",
			"hitbox_radius": 0.14,
			"hitbox_height": 0.22,
			"damage_multiplier": 1.0,
			"mass": 12.0,
			"severable": false,
			"sever_threshold": 999.0,
			"lethal_on_sever": false,
			"stump_cap_mesh": "",
			"detached_mesh": "Armor_Abdomen",
			"vfx_socket": "",
			"cascade_children": [],
			"joint_type": "cone",
			"swing_span_deg": 25.0,
			"angular_limit_deg": [0.0, 0.0],
			"stump_offset": Vector3.ZERO,
			"mesh_segment": "Armor_Abdomen",
		},
		{
			"id": GameConstants.BoneId.CHEST,
			"name": "Chest",
			"parent": GameConstants.BoneId.SPINE,
			"rest_pos": Vector3(0.0, 0.22, 0.0),
			"center_offset": Vector3(0.0, 0.17, 0.0),
			"half_extents": Vector3(0.21, 0.17, 0.14),
			"hitbox_shape": "box",
			"hitbox_radius": 0.18,
			"hitbox_height": 0.34,
			"damage_multiplier": 1.0,
			"mass": 18.0,
			"severable": false,
			"sever_threshold": 999.0,
			"lethal_on_sever": false,
			"stump_cap_mesh": "",
			"detached_mesh": "Armor_Chest",
			"vfx_socket": "",
			"cascade_children": [],
			"joint_type": "cone",
			"swing_span_deg": 20.0,
			"angular_limit_deg": [0.0, 0.0],
			"stump_offset": Vector3.ZERO,
			"mesh_segment": "Armor_Chest",
		},
		{
			"id": GameConstants.BoneId.HEAD,
			"name": "Head",
			"parent": GameConstants.BoneId.CHEST,
			"rest_pos": Vector3(0.0, 0.30, 0.0),
			"center_offset": Vector3(0.0, 0.14, 0.0),
			"half_extents": Vector3(0.13, 0.14, 0.13),
			"hitbox_shape": "capsule",
			"hitbox_radius": 0.13,
			"hitbox_height": 0.28,
			"damage_multiplier": 2.0,
			"mass": 5.0,
			"severable": true,
			"sever_threshold": 75.0,
			"lethal_on_sever": true,
			"stump_cap_mesh": "Cap_Neck_Collar",
			"detached_mesh": "Gib_Helmet",
			"vfx_socket": "VFX_Neck_Sever",
			"cascade_children": [],
			"joint_type": "cone",
			"swing_span_deg": 35.0,
			"angular_limit_deg": [0.0, 0.0],
			"stump_offset": Vector3(0.0, 0.29, 0.0),
			"mesh_segment": "Armor_Helmet",
		},
		{
			"id": GameConstants.BoneId.UPPER_ARM_L,
			"name": "UpperArm_L",
			"parent": GameConstants.BoneId.CHEST,
			"rest_pos": Vector3(-0.26, 0.21, 0.0),
			"center_offset": Vector3(0.0, -0.15, 0.0),
			"half_extents": Vector3(0.08, 0.15, 0.08),
			"hitbox_shape": "capsule",
			"hitbox_radius": 0.08,
			"hitbox_height": 0.30,
			"damage_multiplier": 0.85,
			"mass": 3.5,
			"severable": true,
			"sever_threshold": 65.0,
			"lethal_on_sever": false,
			"stump_cap_mesh": "Cap_Shoulder_L",
			"detached_mesh": "Gib_FullArm_L",
			"vfx_socket": "VFX_Shoulder_L",
			"cascade_children": ["Forearm_L"],
			"joint_type": "cone",
			"swing_span_deg": 75.0,
			"angular_limit_deg": [0.0, 0.0],
			"stump_offset": Vector3(-0.23, 0.21, 0.0),
			"mesh_segment": "Armor_UpperArm_L",
		},
		{
			"id": GameConstants.BoneId.LOWER_ARM_L,
			"name": "Forearm_L",
			"parent": GameConstants.BoneId.UPPER_ARM_L,
			"rest_pos": Vector3(0.0, -0.31, 0.0),
			"center_offset": Vector3(0.0, -0.14, 0.0),
			"half_extents": Vector3(0.07, 0.14, 0.07),
			"hitbox_shape": "capsule",
			"hitbox_radius": 0.07,
			"hitbox_height": 0.28,
			"damage_multiplier": 0.75,
			"mass": 2.5,
			"severable": true,
			"sever_threshold": 50.0,
			"lethal_on_sever": false,
			"stump_cap_mesh": "Cap_Elbow_L",
			"detached_mesh": "Gib_Forearm_L",
			"vfx_socket": "VFX_Elbow_L",
			"cascade_children": [],
			"joint_type": "hinge",
			"swing_span_deg": 45.0,
			"angular_limit_deg": [0.0, 125.0],
			"stump_offset": Vector3(0.0, -0.30, 0.0),
			"mesh_segment": "Armor_Forearm_L",
		},
		{
			"id": GameConstants.BoneId.UPPER_ARM_R,
			"name": "UpperArm_R",
			"parent": GameConstants.BoneId.CHEST,
			"rest_pos": Vector3(0.26, 0.21, 0.0),
			"center_offset": Vector3(0.0, -0.15, 0.0),
			"half_extents": Vector3(0.08, 0.15, 0.08),
			"hitbox_shape": "capsule",
			"hitbox_radius": 0.08,
			"hitbox_height": 0.30,
			"damage_multiplier": 0.85,
			"mass": 3.5,
			"severable": true,
			"sever_threshold": 65.0,
			"lethal_on_sever": false,
			"stump_cap_mesh": "Cap_Shoulder_R",
			"detached_mesh": "Gib_FullArm_R",
			"vfx_socket": "VFX_Shoulder_R",
			"cascade_children": ["Forearm_R"],
			"joint_type": "cone",
			"swing_span_deg": 75.0,
			"angular_limit_deg": [0.0, 0.0],
			"stump_offset": Vector3(0.23, 0.21, 0.0),
			"mesh_segment": "Armor_UpperArm_R",
		},
		{
			"id": GameConstants.BoneId.LOWER_ARM_R,
			"name": "Forearm_R",
			"parent": GameConstants.BoneId.UPPER_ARM_R,
			"rest_pos": Vector3(0.0, -0.31, 0.0),
			"center_offset": Vector3(0.0, -0.14, 0.0),
			"half_extents": Vector3(0.07, 0.14, 0.07),
			"hitbox_shape": "capsule",
			"hitbox_radius": 0.07,
			"hitbox_height": 0.28,
			"damage_multiplier": 0.75,
			"mass": 2.5,
			"severable": true,
			"sever_threshold": 50.0,
			"lethal_on_sever": false,
			"stump_cap_mesh": "Cap_Elbow_R",
			"detached_mesh": "Gib_Forearm_R",
			"vfx_socket": "VFX_Elbow_R",
			"cascade_children": [],
			"joint_type": "hinge",
			"swing_span_deg": 45.0,
			"angular_limit_deg": [0.0, 125.0],
			"stump_offset": Vector3(0.0, -0.30, 0.0),
			"mesh_segment": "Armor_Forearm_R",
		},
		{
			"id": GameConstants.BoneId.UPPER_LEG_L,
			"name": "Thigh_L",
			"parent": GameConstants.BoneId.HIPS,
			"rest_pos": Vector3(-0.11, -0.06, 0.0),
			"center_offset": Vector3(0.0, -0.21, 0.0),
			"half_extents": Vector3(0.10, 0.21, 0.10),
			"hitbox_shape": "capsule",
			"hitbox_radius": 0.10,
			"hitbox_height": 0.42,
			"damage_multiplier": 0.9,
			"mass": 8.0,
			"severable": true,
			"sever_threshold": 80.0,
			"lethal_on_sever": true,
			"stump_cap_mesh": "Cap_Hip_L",
			"detached_mesh": "Gib_FullLeg_L",
			"vfx_socket": "VFX_Hip_L",
			"cascade_children": ["Shin_L"],
			"joint_type": "cone",
			"swing_span_deg": 60.0,
			"angular_limit_deg": [0.0, 0.0],
			"stump_offset": Vector3(-0.11, -0.07, 0.0),
			"mesh_segment": "Armor_Thigh_L",
		},
		{
			"id": GameConstants.BoneId.LOWER_LEG_L,
			"name": "Shin_L",
			"parent": GameConstants.BoneId.UPPER_LEG_L,
			"rest_pos": Vector3(0.0, -0.45, 0.0),
			"center_offset": Vector3(0.0, -0.21, 0.0),
			"half_extents": Vector3(0.08, 0.21, 0.08),
			"hitbox_shape": "capsule",
			"hitbox_radius": 0.08,
			"hitbox_height": 0.42,
			"damage_multiplier": 0.8,
			"mass": 5.5,
			"severable": true,
			"sever_threshold": 60.0,
			"lethal_on_sever": true,
			"stump_cap_mesh": "Cap_Knee_L",
			"detached_mesh": "Gib_Shin_L",
			"vfx_socket": "VFX_Knee_L",
			"cascade_children": [],
			"joint_type": "hinge",
			"swing_span_deg": 45.0,
			"angular_limit_deg": [-130.0, 0.0],
			"stump_offset": Vector3(0.0, -0.44, 0.0),
			"mesh_segment": "Armor_Shin_L",
		},
		{
			"id": GameConstants.BoneId.UPPER_LEG_R,
			"name": "Thigh_R",
			"parent": GameConstants.BoneId.HIPS,
			"rest_pos": Vector3(0.11, -0.06, 0.0),
			"center_offset": Vector3(0.0, -0.21, 0.0),
			"half_extents": Vector3(0.10, 0.21, 0.10),
			"hitbox_shape": "capsule",
			"hitbox_radius": 0.10,
			"hitbox_height": 0.42,
			"damage_multiplier": 0.9,
			"mass": 8.0,
			"severable": true,
			"sever_threshold": 80.0,
			"lethal_on_sever": true,
			"stump_cap_mesh": "Cap_Hip_R",
			"detached_mesh": "Gib_FullLeg_R",
			"vfx_socket": "VFX_Hip_R",
			"cascade_children": ["Shin_R"],
			"joint_type": "cone",
			"swing_span_deg": 60.0,
			"angular_limit_deg": [0.0, 0.0],
			"stump_offset": Vector3(0.11, -0.07, 0.0),
			"mesh_segment": "Armor_Thigh_R",
		},
		{
			"id": GameConstants.BoneId.LOWER_LEG_R,
			"name": "Shin_R",
			"parent": GameConstants.BoneId.UPPER_LEG_R,
			"rest_pos": Vector3(0.0, -0.45, 0.0),
			"center_offset": Vector3(0.0, -0.21, 0.0),
			"half_extents": Vector3(0.08, 0.21, 0.08),
			"hitbox_shape": "capsule",
			"hitbox_radius": 0.08,
			"hitbox_height": 0.42,
			"damage_multiplier": 0.8,
			"mass": 5.5,
			"severable": true,
			"sever_threshold": 60.0,
			"lethal_on_sever": true,
			"stump_cap_mesh": "Cap_Knee_R",
			"detached_mesh": "Gib_Shin_R",
			"vfx_socket": "VFX_Knee_R",
			"cascade_children": [],
			"joint_type": "hinge",
			"swing_span_deg": 45.0,
			"angular_limit_deg": [-130.0, 0.0],
			"stump_offset": Vector3(0.0, -0.44, 0.0),
			"mesh_segment": "Armor_Shin_R",
		},
	]

	if rig_cfg.is_empty() or not rig_cfg.has("bones") or not (rig_cfg["bones"] is Array):
		return defaults

	var json_bones: Array = rig_cfg["bones"]
	for jb in json_bones:
		if not (jb is Dictionary):
			continue
		var jbd: Dictionary = jb
		var bid_name: String = str(jbd.get("bone_id", ""))
		var idx: int = GameConstants.bone_index_from_name(bid_name)
		if idx < 0 or idx >= defaults.size():
			continue
		var entry: Dictionary = defaults[idx]
		entry["name"] = bid_name
		entry["mesh_segment"] = str(jbd.get("mesh_segment", entry["mesh_segment"]))
		entry["damage_multiplier"] = float(jbd.get("damage_multiplier", entry["damage_multiplier"]))
		entry["severable"] = bool(jbd.get("severable", entry["severable"]))
		entry["sever_threshold"] = float(jbd.get("sever_threshold", entry["sever_threshold"]))
		entry["lethal_on_sever"] = bool(jbd.get("lethal_on_sever", entry["lethal_on_sever"]))
		entry["stump_cap_mesh"] = str(jbd.get("stump_cap_mesh", entry["stump_cap_mesh"]))
		entry["detached_mesh"] = str(jbd.get("detached_mesh", entry["detached_mesh"]))
		entry["vfx_socket"] = str(jbd.get("vfx_socket", entry["vfx_socket"]))
		if jbd.has("cascade_children") and jbd["cascade_children"] is Array:
			entry["cascade_children"] = jbd["cascade_children"]

		if jbd.has("hitbox") and jbd["hitbox"] is Dictionary:
			var hb: Dictionary = jbd["hitbox"]
			var shape: String = str(hb.get("shape", "box"))
			entry["hitbox_shape"] = shape
			if hb.has("offset") and hb["offset"] is Array and (hb["offset"] as Array).size() >= 3:
				var off_arr: Array = hb["offset"]
				entry["center_offset"] = Vector3(float(off_arr[0]), float(off_arr[1]), float(off_arr[2]))
			if shape == "box" and hb.has("size") and hb["size"] is Array and (hb["size"] as Array).size() >= 3:
				var sz_arr: Array = hb["size"]
				entry["half_extents"] = Vector3(float(sz_arr[0]) * 0.5, float(sz_arr[1]) * 0.5, float(sz_arr[2]) * 0.5)
			elif shape == "capsule":
				var rad: float = float(hb.get("radius", entry["hitbox_radius"]))
				var h: float = float(hb.get("height", entry["hitbox_height"]))
				entry["hitbox_radius"] = rad
				entry["hitbox_height"] = h
				entry["half_extents"] = Vector3(rad, h * 0.5, rad)

		if jbd.has("ragdoll") and jbd["ragdoll"] is Dictionary:
			var rd: Dictionary = jbd["ragdoll"]
			entry["mass"] = float(rd.get("mass_kg", entry["mass"]))
			entry["joint_type"] = str(rd.get("joint_type", entry["joint_type"]))
			entry["swing_span_deg"] = float(rd.get("swing_span_deg", entry["swing_span_deg"]))
			if rd.has("angular_limit_deg") and rd["angular_limit_deg"] is Array and (rd["angular_limit_deg"] as Array).size() >= 2:
				var lim: Array = rd["angular_limit_deg"]
				entry["angular_limit_deg"] = [float(lim[0]), float(lim[1])]

	return defaults

static func is_bone_severable(bone_id: int, rig_cfg: Dictionary = {}) -> bool:
	var defs: Array[Dictionary] = get_bone_defs(rig_cfg)
	if bone_id < 0 or bone_id >= defs.size():
		return false
	return bool(defs[bone_id]["severable"])

static func get_bone_def(bone_id: int, rig_cfg: Dictionary = {}) -> Dictionary:
	var defs: Array[Dictionary] = get_bone_defs(rig_cfg)
	if bone_id < 0 or bone_id >= defs.size():
		return defs[GameConstants.BoneId.CHEST]
	return defs[bone_id]

static func get_descendant_mask(bone_id: int, rig_cfg: Dictionary = {}) -> int:
	var mask: int = 1 << bone_id
	var def: Dictionary = get_bone_def(bone_id, rig_cfg)
	var children: Array = def.get("cascade_children", [])
	for child_name in children:
		var cid: int = GameConstants.bone_index_from_name(str(child_name))
		mask |= (1 << cid)
	return mask

# Returns hit distance along ray [0..max_dist], or -1.0 if no intersection.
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
