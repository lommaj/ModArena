class_name LagCompensation
extends RefCounted

# Server-side 128Hz per-bone hitbox history ring buffer for lag-compensated hitscan weapons.
# Rewinds per-bone oriented bounding boxes in pure math (zero physics teleporting).

var _history: Dictionary = {} # tick: int -> Dictionary(player_id: int -> { "bones": Array[Transform3D], "severed_mask": int, "alive": bool })
var _tick_order: Array[int] = []
var _bone_defs: Array[Dictionary] = []

func _init() -> void:
	_bone_defs = HitboxProfile.get_bone_defs()

func record_tick(server_tick: int, players: Dictionary) -> void:
	var frame: Dictionary = {}
	for pid in players.keys():
		var p = players[pid]
		if not is_instance_valid(p) or not p.alive:
			continue
		frame[int(pid)] = {
			"bones": p.get_hitbox_world_transforms(),
			"severed_mask": p.severed_mask,
			"alive": true,
		}

	_history[server_tick] = frame
	_tick_order.append(server_tick)
	while _tick_order.size() > GameConstants.MAX_LAG_COMP_TICKS:
		var old_tick: int = _tick_order.pop_front()
		_history.erase(old_tick)

func clear() -> void:
	_history.clear()
	_tick_order.clear()

# Returns Dictionary: player_id -> { "bones": Array[Transform3D], "severed_mask": int }
func sample_rewound_state(requested_tick: float, current_tick: int, max_rewind_ms: float) -> Dictionary:
	if _tick_order.is_empty():
		return {}

	var max_rewind_ticks: float = clampf(max_rewind_ms * 0.001 * float(GameConstants.TICK_RATE), 0.0, float(GameConstants.MAX_LAG_COMP_TICKS - 1))
	var clamped_tick: float = clampf(requested_tick, float(current_tick) - max_rewind_ticks, float(current_tick))

	var t0: int = int(floor(clamped_tick))
	var t1: int = int(ceil(clamped_tick))
	var alpha: float = clampf(clamped_tick - float(t0), 0.0, 1.0)

	var f0: Dictionary = _find_nearest_frame(t0)
	var f1: Dictionary = _find_nearest_frame(t1)
	if f0.is_empty():
		return f1
	if f1.is_empty() or t0 == t1:
		return f0

	var blended: Dictionary = {}
	for pid in f0.keys():
		if not f1.has(pid):
			blended[pid] = f0[pid]
			continue
		var bones0: Array = f0[pid]["bones"]
		var bones1: Array = f1[pid]["bones"]
		var interp_bones: Array[Transform3D] = []
		var count: int = mini(bones0.size(), bones1.size())
		interp_bones.resize(count)
		for i in range(count):
			interp_bones[i] = (bones0[i] as Transform3D).interpolate_with(bones1[i] as Transform3D, alpha)
		blended[pid] = {
			"bones": interp_bones,
			"severed_mask": int(f1[pid]["severed_mask"]),
		}
	return blended

# Piercing ray-vs-per-bone-OBB hitscan against rewound player states.
# Returns hits sorted nearest-to-farthest: [{ "player_id", "bone_id", "bone_name", "distance", "hit_pos" }]
func raycast_piercing(
	shooter_id: int,
	ray_origin: Vector3,
	ray_dir: Vector3,
	max_dist: float,
	requested_tick: float,
	current_tick: int,
	max_rewind_ms: float,
	max_targets: int = 6
) -> Array[Dictionary]:
	_bone_defs = HitboxProfile.get_bone_defs(ModConfigLoader.get_rig())
	var rewound: Dictionary = sample_rewound_state(requested_tick, current_tick, max_rewind_ms)
	var hits: Array[Dictionary] = []

	for pid in rewound.keys():
		if int(pid) == shooter_id:
			continue
		var entry: Dictionary = rewound[pid]
		var bones: Array = entry["bones"]
		var sev_mask: int = int(entry["severed_mask"])

		var best_dist: float = max_dist + 1.0
		var best_bone_id: int = -1

		for i in range(mini(bones.size(), _bone_defs.size())):
			if (sev_mask & (1 << i)) != 0:
				continue
			var raw_half: Vector3 = _bone_defs[i]["half_extents"]
			var sc: Vector3 = GameConstants.CHARACTER_VISUAL_SCALE
			var half := Vector3(raw_half.x * sc.x, raw_half.y * sc.y, raw_half.z * sc.z)
			# Slight generous 6% arena-FPS hit tolerance on limbs/head at 128Hz
			var hit_t: float = HitboxProfile.intersect_ray_obb(
				ray_origin,
				ray_dir,
				best_dist,
				bones[i] as Transform3D,
				half * 1.06
			)
			if hit_t >= 0.0 and hit_t < best_dist:
				best_dist = hit_t
				best_bone_id = i

		if best_bone_id >= 0:
			hits.append({
				"player_id": int(pid),
				"bone_id": best_bone_id,
				"bone_name": GameConstants.bone_name_from_index(best_bone_id),
				"distance": best_dist,
				"hit_pos": ray_origin + ray_dir * best_dist,
			})

	hits.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
		return float(a["distance"]) < float(b["distance"])
	)
	if hits.size() > max_targets:
		hits.resize(max_targets)
	return hits

func _find_nearest_frame(target_tick: int) -> Dictionary:
	if _history.has(target_tick):
		return _history[target_tick]
	if _tick_order.is_empty():
		return {}
	var best_tick: int = _tick_order[0]
	var best_diff: int = absi(best_tick - target_tick)
	for t in _tick_order:
		var d: int = absi(t - target_tick)
		if d < best_diff:
			best_diff = d
			best_tick = t
	return _history.get(best_tick, {})
