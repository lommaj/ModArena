class_name MapLoader
extends RefCounted

# Loads maps conforming to docs/MODDING_ARCHITECTURE.md:
# - Built-in procedural arenas ("procedural": true) via ArenaBuilder
# - External Blender / TrenchBroom maps ("procedural": false, geometry.glb + map.json)
#   loaded safely via GLTFDocument (zero script execution) with automatic *_col/*_nocol
#   Jolt static collider generation and headless-safe NavigationMesh baking.

static func load_map(parent: Node3D, map_id: String = "dm_foundry") -> ArenaBuilder:
	var cfg: Dictionary = ModConfigLoader.get_map(map_id)
	var arena := ArenaBuilder.new()
	arena.name = "Arena"
	parent.add_child(arena)

	if cfg.is_empty() or bool(cfg.get("procedural", true)):
		var layout_name: String = str(cfg.get("layout", "foundry"))
		arena.build_arena(layout_name)
		return arena

	var geo_path: String = str(cfg.get("geometry", ""))
	if geo_path.is_empty() or not FileAccess.file_exists(geo_path):
		push_warning("[MapLoader] External map geometry missing ('%s'), falling back to procedural arena." % geo_path)
		arena.build_arena()
		return arena

	var ok: bool = _build_external_glb_arena(arena, cfg, geo_path)
	if not ok:
		push_warning("[MapLoader] Failed to parse GLB map '%s', falling back to procedural arena." % geo_path)
		arena.build_arena()
	return arena

static func _build_external_glb_arena(arena: ArenaBuilder, cfg: Dictionary, glb_path: String) -> bool:
	var gltf := GLTFDocument.new()
	var state := GLTFState.new()
	var abs_path: String = ProjectSettings.globalize_path(glb_path)
	if gltf.append_from_file(abs_path, state) != OK:
		return false

	var imported_scene: Node = gltf.generate_scene(state)
	if imported_scene == null or not (imported_scene is Node3D):
		return false

	var is_headless: bool = (DisplayServer.get_name() == "headless")
	if not is_headless:
		arena._setup_environment()
		arena._setup_reflection_probes()

	arena.nav_region = NavigationRegion3D.new()
	arena.nav_region.name = "ArenaNavigation"
	arena.add_child(arena.nav_region)

	var geo_root := Node3D.new()
	geo_root.name = "StaticGeometry"
	arena.nav_region.add_child(geo_root)
	geo_root.add_child(imported_scene)

	# Generate Jolt static colliders for every mesh not explicitly tagged *_nocol
	# and harvest optional GLTF entity empties (spawn_, pickup_mh_, pickup_ra_)
	_process_imported_nodes(imported_scene, arena, is_headless)

	# Load declared entities from map.json
	for sp in (cfg.get("spawn_points", []) as Array):
		if sp is Dictionary:
			var p_arr: Array = sp.get("pos", [0.0, 0.5, 0.0])
			var yaw_deg: float = float(sp.get("yaw_deg", 0.0))
			if p_arr.size() >= 3:
				arena.spawn_points.append(Transform3D(
					Basis(Vector3.UP, deg_to_rad(yaw_deg)),
					Vector3(float(p_arr[0]), float(p_arr[1]), float(p_arr[2]))
				))

	var jp_idx: int = 0
	for jp in (cfg.get("jump_pads", []) as Array):
		if jp is Dictionary:
			var pa: Array = jp.get("pos", [])
			var ta: Array = jp.get("target", [])
			if pa.size() >= 3 and ta.size() >= 3:
				var pad := JumpPad.new()
				pad.name = "JumpPad_%d" % jp_idx
				arena.add_child(pad)
				pad.setup(
					Vector3(float(pa[0]), float(pa[1]), float(pa[2])),
					Vector3(float(ta[0]), float(ta[1]), float(ta[2])),
					float(jp.get("clearance", 2.6))
				)
				arena.jump_pads.append(pad)
				jp_idx += 1

	var pk_idx: int = arena.pickups.size()
	for pk in (cfg.get("pickups", []) as Array):
		if pk is Dictionary:
			var pa: Array = pk.get("pos", [])
			if pa.size() >= 3:
				var kind_str: String = str(pk.get("kind", "mega_health"))
				var kind_val: int = PickupItem.PickupKind.ARMOR if kind_str == "armor" else PickupItem.PickupKind.MEGA_HEALTH
				var item := PickupItem.new()
				item.name = "Pickup_%d" % pk_idx
				arena.add_child(item)
				item.setup(pk_idx, Vector3(float(pa[0]), float(pa[1]), float(pa[2])), kind_val)
				arena.pickups.append(item)
				pk_idx += 1

	# Auto-create off-mesh jump links for jump pads + explicit off_mesh_links
	for i in range(arena.jump_pads.size()):
		var pad: JumpPad = arena.jump_pads[i]
		var link := NavigationLink3D.new()
		link.name = "JumpPadLink_%d" % i
		link.start_position = pad.position + Vector3(0.0, 0.15, 0.0)
		link.end_position = pad.target_point
		link.bidirectional = false
		arena.add_child(link)
		arena.off_mesh_links.append(link)

	for om in (cfg.get("off_mesh_links", []) as Array):
		if om is Dictionary:
			var sa: Array = om.get("start", [])
			var ea: Array = om.get("end", [])
			if sa.size() >= 3 and ea.size() >= 3:
				var link := NavigationLink3D.new()
				link.start_position = Vector3(float(sa[0]), float(sa[1]), float(sa[2]))
				link.end_position = Vector3(float(ea[0]), float(ea[1]), float(ea[2]))
				link.bidirectional = bool(om.get("bidirectional", false))
				arena.add_child(link)
				arena.off_mesh_links.append(link)

	if arena.spawn_points.is_empty():
		arena.spawn_points.append(Transform3D(Basis.IDENTITY, Vector3(0.0, 1.0, 0.0)))

	arena._bake_navigation()
	return true

static func _process_imported_nodes(node: Node, arena: ArenaBuilder, is_headless: bool) -> void:
	var nname: String = node.name.to_lower()
	if node is Node3D:
		var n3 := node as Node3D
		if nname.begins_with("spawn_"):
			arena.spawn_points.append(n3.global_transform)
		elif nname.begins_with("pickup_mh_"):
			var item := PickupItem.new()
			arena.add_child(item)
			item.setup(arena.pickups.size(), n3.global_position, PickupItem.PickupKind.MEGA_HEALTH)
			arena.pickups.append(item)
		elif nname.begins_with("pickup_ra_"):
			var item := PickupItem.new()
			arena.add_child(item)
			item.setup(arena.pickups.size(), n3.global_position, PickupItem.PickupKind.ARMOR)
			arena.pickups.append(item)

	if node is MeshInstance3D:
		var mi := node as MeshInstance3D
		if not nname.ends_with("_nocol") and mi.mesh != null:
			var sb := StaticBody3D.new()
			sb.collision_layer = GameConstants.LAYER_WORLD
			sb.collision_mask = 0
			var col := CollisionShape3D.new()
			col.shape = mi.mesh.create_trimesh_shape()
			sb.add_child(col)
			mi.add_child(sb)
		if is_headless:
			mi.visible = false

	for child in node.get_children():
		_process_imported_nodes(child, arena, is_headless)
