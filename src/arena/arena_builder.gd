class_name ArenaBuilder
extends Node3D

# Procedural Forward+ Vulkan PBR multi-tier Quake-style arena.
# Features wide strafe-jump runways, angled ramp-slide inclines, ballistic jump pads,
# upper railgun overlooks, NavigationRegion3D (baked from static colliders), and NavigationLink3D off-mesh links.

var spawn_points: Array[Transform3D] = []
var jump_pads: Array[JumpPad] = []
var pickups: Array[PickupItem] = []
var nav_region: NavigationRegion3D
var off_mesh_links: Array[NavigationLink3D] = []

var _mat_floor: StandardMaterial3D
var _mat_wall: StandardMaterial3D
var _mat_trim_orange: StandardMaterial3D
var _mat_trim_cyan: StandardMaterial3D
var _mat_metal: StandardMaterial3D
var _mat_ramp: StandardMaterial3D
var _is_headless: bool = false

func build_arena() -> void:
	_is_headless = (DisplayServer.get_name() == "headless")
	if not _is_headless:
		_setup_environment()
		_setup_materials()

	nav_region = NavigationRegion3D.new()
	nav_region.name = "ArenaNavigation"
	add_child(nav_region)

	var geo_root := Node3D.new()
	geo_root.name = "StaticGeometry"
	nav_region.add_child(geo_root)

	_build_shell_and_platforms(geo_root)
	_build_ramps(geo_root)
	_build_pillars_and_cover(geo_root)
	_build_jump_pads()
	_build_pickups()
	_build_spawn_points()
	_build_nav_links()
	_bake_navigation()

func _setup_environment() -> void:
	var env := Environment.new()
	var sky := Sky.new()
	var sky_mat := ProceduralSkyMaterial.new()
	sky_mat.sky_top_color = Color(0.05, 0.08, 0.14)
	sky_mat.sky_horizon_color = Color(0.17, 0.20, 0.25)
	sky_mat.ground_bottom_color = Color(0.04, 0.05, 0.07)
	sky_mat.ground_horizon_color = Color(0.11, 0.13, 0.17)
	sky_mat.sun_angle_max = 18.0
	sky.sky_material = sky_mat

	env.background_mode = Environment.BG_SKY
	env.sky = sky
	env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	env.ambient_light_energy = 0.65
	env.tonemap_mode = Environment.TONE_MAPPER_ACES
	env.ssao_enabled = true
	env.ssao_radius = 1.4
	env.ssao_intensity = 1.2
	env.glow_enabled = true
	env.glow_intensity = 0.45
	env.glow_bloom = 0.12
	env.glow_hdr_threshold = 1.15
	env.fog_enabled = true
	env.fog_light_color = Color(0.09, 0.11, 0.15)
	env.fog_density = 0.004

	var world_env := WorldEnvironment.new()
	world_env.name = "WorldEnvironment"
	world_env.environment = env
	add_child(world_env)

	var sun := DirectionalLight3D.new()
	sun.name = "ArenaSun"
	sun.light_color = Color(0.95, 0.90, 0.82)
	sun.light_energy = 1.65
	sun.shadow_enabled = true
	sun.directional_shadow_max_distance = 90.0
	sun.rotation_degrees = Vector3(-48.0, 32.0, 0.0)
	add_child(sun)

	# Warm industrial ceiling floodlights + cool accent fill in the center pit
	var light_positions: Array[Dictionary] = [
		{"pos": Vector3(0.0, 11.5, 0.0), "color": Color(0.55, 0.82, 1.0), "energy": 3.5, "range": 28.0},
		{"pos": Vector3(-16.0, 9.5, 0.0), "color": Color(1.0, 0.72, 0.45), "energy": 3.2, "range": 24.0},
		{"pos": Vector3(16.0, 9.5, 0.0), "color": Color(1.0, 0.72, 0.45), "energy": 3.2, "range": 24.0},
		{"pos": Vector3(0.0, 9.5, -14.0), "color": Color(0.45, 0.85, 1.0), "energy": 2.8, "range": 22.0},
		{"pos": Vector3(0.0, 9.5, 14.0), "color": Color(1.0, 0.56, 0.28), "energy": 2.8, "range": 22.0},
	]
	for spec in light_positions:
		var omni := OmniLight3D.new()
		omni.position = spec["pos"]
		omni.light_color = spec["color"]
		omni.light_energy = float(spec["energy"])
		omni.omni_range = float(spec["range"])
		omni.shadow_enabled = false
		add_child(omni)

func _setup_materials() -> void:
	var noise := FastNoiseLite.new()
	noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	noise.frequency = 0.06
	noise.fractal_octaves = 3

	var noise_tex := NoiseTexture2D.new()
	noise_tex.width = 256
	noise_tex.height = 256
	noise_tex.seamless = true
	noise_tex.noise = noise

	_mat_floor = StandardMaterial3D.new()
	_mat_floor.albedo_color = Color(0.20, 0.22, 0.25)
	_mat_floor.roughness = 0.62
	_mat_floor.metallic = 0.15
	_mat_floor.roughness_texture = noise_tex
	_mat_floor.uv1_triplanar = true
	_mat_floor.uv1_scale = Vector3(0.25, 0.25, 0.25)

	_mat_wall = StandardMaterial3D.new()
	_mat_wall.albedo_color = Color(0.14, 0.16, 0.19)
	_mat_wall.roughness = 0.74
	_mat_wall.metallic = 0.22
	_mat_wall.roughness_texture = noise_tex
	_mat_wall.uv1_triplanar = true
	_mat_wall.uv1_scale = Vector3(0.22, 0.22, 0.22)

	_mat_metal = StandardMaterial3D.new()
	_mat_metal.albedo_color = Color(0.26, 0.29, 0.34)
	_mat_metal.roughness = 0.34
	_mat_metal.metallic = 0.78

	_mat_ramp = StandardMaterial3D.new()
	_mat_ramp.albedo_color = Color(0.24, 0.26, 0.28)
	_mat_ramp.roughness = 0.42
	_mat_ramp.metallic = 0.55

	_mat_trim_orange = StandardMaterial3D.new()
	_mat_trim_orange.albedo_color = Color(1.0, 0.44, 0.14)
	_mat_trim_orange.emission_enabled = true
	_mat_trim_orange.emission = Color(1.0, 0.44, 0.14)
	_mat_trim_orange.emission_energy_multiplier = 2.0

	_mat_trim_cyan = StandardMaterial3D.new()
	_mat_trim_cyan.albedo_color = Color(0.16, 0.88, 1.0)
	_mat_trim_cyan.emission_enabled = true
	_mat_trim_cyan.emission = Color(0.16, 0.88, 1.0)
	_mat_trim_cyan.emission_energy_multiplier = 2.0

func _add_box(
	parent: Node3D,
	box_name: String,
	center: Vector3,
	size: Vector3,
	mat: Material,
	rot_deg: Vector3 = Vector3.ZERO
) -> StaticBody3D:
	var sb := StaticBody3D.new()
	sb.name = box_name
	sb.position = center
	sb.rotation_degrees = rot_deg
	sb.collision_layer = GameConstants.LAYER_WORLD
	sb.collision_mask = 0

	var col := CollisionShape3D.new()
	var shape := BoxShape3D.new()
	shape.size = size
	col.shape = shape
	sb.add_child(col)

	if not _is_headless:
		var mi := MeshInstance3D.new()
		var mesh := BoxMesh.new()
		mesh.size = size
		mi.mesh = mesh
		mi.material_override = mat
		sb.add_child(mi)

	parent.add_child(sb)
	return sb

func _add_visual_strip(parent: Node3D, center: Vector3, size: Vector3, mat: Material) -> void:
	if _is_headless:
		return
	var mi := MeshInstance3D.new()
	var mesh := BoxMesh.new()
	mesh.size = size
	mi.mesh = mesh
	mi.position = center
	mi.material_override = mat
	parent.add_child(mi)

func _build_shell_and_platforms(parent: Node3D) -> void:
	# Main arena ground slab (48m x 40m, top surface at Y = 0.0)
	_add_box(parent, "GroundFloor", Vector3(0.0, -0.5, 0.0), Vector3(48.0, 1.0, 40.0), _mat_floor)

	# Perimeter walls (16m high) + industrial ceiling skylight ribs
	_add_box(parent, "WallNorth", Vector3(0.0, 8.0, -20.5), Vector3(50.0, 16.0, 1.0), _mat_wall)
	_add_box(parent, "WallSouth", Vector3(0.0, 8.0, 20.5), Vector3(50.0, 16.0, 1.0), _mat_wall)
	_add_box(parent, "WallWest", Vector3(-24.5, 8.0, 0.0), Vector3(1.0, 16.0, 40.0), _mat_wall)
	_add_box(parent, "WallEast", Vector3(24.5, 8.0, 0.0), Vector3(1.0, 16.0, 40.0), _mat_wall)

	# Overhead structural steel beams framing the open sky
	for zb in [-12.0, 0.0, 12.0]:
		_add_visual_strip(parent, Vector3(0.0, 15.2, zb), Vector3(48.0, 0.7, 0.9), _mat_metal)

	# Glowing architectural trim lines along perimeter walls (Cyan North vs Orange South orientation)
	_add_visual_strip(parent, Vector3(0.0, 4.6, -19.95), Vector3(46.0, 0.18, 0.1), _mat_trim_cyan)
	_add_visual_strip(parent, Vector3(0.0, 4.6, 19.95), Vector3(46.0, 0.18, 0.1), _mat_trim_orange)
	_add_visual_strip(parent, Vector3(-23.95, 4.6, 0.0), Vector3(0.1, 0.16, 38.0), _mat_trim_cyan)
	_add_visual_strip(parent, Vector3(23.95, 4.6, 0.0), Vector3(0.1, 0.16, 38.0), _mat_trim_orange)

	# Central raised combat dais (step-up friendly 0.44m curb, compact 7m x 7m for wide jump-pad approaches)
	_add_box(parent, "CenterDaisBase", Vector3(0.0, 0.22, 0.0), Vector3(7.0, 0.44, 7.0), _mat_metal)
	_add_visual_strip(parent, Vector3(0.0, 0.45, -3.45), Vector3(6.6, 0.05, 0.12), _mat_trim_cyan)
	_add_visual_strip(parent, Vector3(0.0, 0.45, 3.45), Vector3(6.6, 0.05, 0.12), _mat_trim_orange)

	# Floor runway guide strips pointing directly toward North/South jump pads
	_add_visual_strip(parent, Vector3(0.0, 0.02, -5.2), Vector3(0.35, 0.03, 2.2), _mat_trim_cyan)
	_add_visual_strip(parent, Vector3(0.0, 0.02, 5.2), Vector3(0.35, 0.03, 2.2), _mat_trim_orange)

	# West & East elevated catwalks (top surface at Y = 4.4m, edge at X = +-14.5m)
	_add_box(parent, "DeckWest", Vector3(-19.25, 4.15, 0.0), Vector3(9.5, 0.5, 24.0), _mat_metal)
	_add_box(parent, "DeckEast", Vector3(19.25, 4.15, 0.0), Vector3(9.5, 0.5, 24.0), _mat_metal)

	# North & South Railgun overlook balconies (top surface at Y = 4.4m, front lip at Z = +-12.5m)
	_add_box(parent, "OverlookNorth", Vector3(0.0, 4.15, -16.25), Vector3(29.0, 0.5, 7.5), _mat_metal)
	_add_box(parent, "OverlookSouth", Vector3(0.0, 4.15, 16.25), Vector3(29.0, 0.5, 7.5), _mat_metal)
	_add_visual_strip(parent, Vector3(0.0, 4.42, -12.52), Vector3(28.0, 0.08, 0.10), _mat_trim_cyan)
	_add_visual_strip(parent, Vector3(0.0, 4.42, 12.52), Vector3(28.0, 0.08, 0.10), _mat_trim_orange)

	# Elevated central skybridge spanning West <-> East (Y = 4.4m, clean 3.2m width)
	_add_box(parent, "CenterSkybridge", Vector3(0.0, 4.15, 0.0), Vector3(29.0, 0.5, 3.2), _mat_metal)
	_add_visual_strip(parent, Vector3(0.0, 4.42, -1.55), Vector3(27.0, 0.08, 0.08), _mat_trim_cyan)
	_add_visual_strip(parent, Vector3(0.0, 4.42, 1.55), Vector3(27.0, 0.08, 0.08), _mat_trim_orange)

func _build_ramps(parent: Node3D) -> void:
	# 4 long, smooth ~24-degree ramps linking the ground runways directly to West/East decks.
	# Tuned specifically for ramp-sliding, circle-jump launches, and seamless NavMesh climbing.
	# Ramp length ~10.6m rising 4.4m (angle ~24.5 deg).
	var ramp_len: float = 10.6
	var ramp_width: float = 4.2
	var ramp_thick: float = 0.5
	var ramp_angle: float = 24.5

	# West-North ramp (climbs toward -X onto DeckWest)
	_add_box(parent, "RampWN", Vector3(-9.3, 2.0, -7.5), Vector3(ramp_len, ramp_thick, ramp_width), _mat_ramp, Vector3(0.0, 0.0, -ramp_angle))
	# East-South ramp (climbs toward +X onto DeckEast)
	_add_box(parent, "RampES", Vector3(9.3, 2.0, 7.5), Vector3(ramp_len, ramp_thick, ramp_width), _mat_ramp, Vector3(0.0, 0.0, ramp_angle))

	# Dedicated low ramp-slide kicker wedges in open mid-lanes (completely clear of all jump pads)
	_add_box(parent, "KickerNorth", Vector3(8.5, 0.65, -3.8), Vector3(4.2, 0.40, 2.8), _mat_ramp, Vector3(0.0, 0.0, 22.0))
	_add_box(parent, "KickerSouth", Vector3(-8.5, 0.65, 3.8), Vector3(4.2, 0.40, 2.8), _mat_ramp, Vector3(0.0, 0.0, -22.0))

func _build_pillars_and_cover(parent: Node3D) -> void:
	# Structural arena columns supporting upper decks + breaking sightlines
	var pillars: Array[Vector3] = [
		Vector3(-13.8, 4.5, -11.5),
		Vector3(13.8, 4.5, -11.5),
		Vector3(-13.8, 4.5, 11.5),
		Vector3(13.8, 4.5, 11.5),
		Vector3(-6.8, 2.1, -1.7),
		Vector3(6.8, 2.1, 1.7),
	]
	for i in range(pillars.size()):
		var p: Vector3 = pillars[i]
		var h: float = 9.0 if i < 4 else 4.2
		_add_box(parent, "Pillar_%d" % i, p, Vector3(1.5, h, 1.5), _mat_wall)

	# Low cover blocks on upper overlooks for railgun peeking
	_add_box(parent, "CoverNorthL", Vector3(-6.0, 5.2, -13.2), Vector3(2.8, 1.6, 0.6), _mat_wall)
	_add_box(parent, "CoverNorthR", Vector3(6.0, 5.2, -13.2), Vector3(2.8, 1.6, 0.6), _mat_wall)
	_add_box(parent, "CoverSouthL", Vector3(-6.0, 5.2, 13.2), Vector3(2.8, 1.6, 0.6), _mat_wall)
	_add_box(parent, "CoverSouthR", Vector3(6.0, 5.2, 13.2), Vector3(2.8, 1.6, 0.6), _mat_wall)

func _build_jump_pads() -> void:
	# All 4 Jump Pads are positioned well out in open courtyard airspace (5m+ clear of balcony lips)
	# and use high-apex ballistic arcs (2.5m clearance above target) so players NEVER hit the lower ceiling.
	var pad_configs: Array[Dictionary] = [
		{
			"pos": Vector3(-9.5, 0.0, 8.8),
			"target": Vector3(-18.4, 4.6, 4.5),
			"clearance": 2.6,
		},
		{
			"pos": Vector3(9.5, 0.0, -8.8),
			"target": Vector3(18.4, 4.6, -4.5),
			"clearance": 2.6,
		},
		{
			"pos": Vector3(0.0, 0.0, -7.4),
			"target": Vector3(0.0, 4.6, -15.6),
			"clearance": 2.6,
		},
		{
			"pos": Vector3(0.0, 0.0, 7.4),
			"target": Vector3(0.0, 4.6, 15.6),
			"clearance": 2.6,
		},
	]
	for i in range(pad_configs.size()):
		var cfg: Dictionary = pad_configs[i]
		var pad := JumpPad.new()
		pad.name = "JumpPad_%d" % i
		add_child(pad)
		pad.setup(cfg["pos"] as Vector3, cfg["target"] as Vector3, float(cfg["clearance"]))
		jump_pads.append(pad)

func _build_pickups() -> void:
	var specs: Array[Dictionary] = [
		{"pos": Vector3(0.0, 4.42, 0.0), "kind": PickupItem.PickupKind.MEGA_HEALTH},
		{"pos": Vector3(-19.0, 4.42, 0.0), "kind": PickupItem.PickupKind.ARMOR},
		{"pos": Vector3(19.0, 4.42, 0.0), "kind": PickupItem.PickupKind.ARMOR},
		{"pos": Vector3(0.0, 0.45, 0.0), "kind": PickupItem.PickupKind.MEGA_HEALTH},
	]
	for i in range(specs.size()):
		var item := PickupItem.new()
		item.name = "Pickup_%d" % i
		add_child(item)
		item.setup(i, specs[i]["pos"] as Vector3, int(specs[i]["kind"]))
		pickups.append(item)

func _build_spawn_points() -> void:
	var raw_spawns: Array[Dictionary] = [
		{"pos": Vector3(-19.0, 0.1, -15.0), "yaw_deg": -135.0},
		{"pos": Vector3(19.0, 0.1, 15.0), "yaw_deg": 45.0},
		{"pos": Vector3(19.0, 0.1, -15.0), "yaw_deg": 135.0},
		{"pos": Vector3(-19.0, 0.1, 15.0), "yaw_deg": -45.0},
		{"pos": Vector3(-19.5, 4.5, -8.5), "yaw_deg": -90.0},
		{"pos": Vector3(19.5, 4.5, 8.5), "yaw_deg": 90.0},
		{"pos": Vector3(0.0, 4.5, -17.0), "yaw_deg": 180.0},
		{"pos": Vector3(0.0, 4.5, 17.0), "yaw_deg": 0.0},
	]
	for sp in raw_spawns:
		var b := Basis(Vector3.UP, deg_to_rad(float(sp["yaw_deg"])))
		spawn_points.append(Transform3D(b, sp["pos"] as Vector3))

func _build_nav_links() -> void:
	# Off-mesh NavigationLink3D connections for every JumpPad so bots actively route via jump pads
	for i in range(jump_pads.size()):
		var pad: JumpPad = jump_pads[i]
		var link := NavigationLink3D.new()
		link.name = "JumpPadLink_%d" % i
		link.start_position = pad.position + Vector3(0.0, 0.15, 0.0)
		link.end_position = pad.target_point
		link.bidirectional = false
		link.enter_cost = 0.5
		link.travel_cost = 1.0
		link.navigation_layers = 1
		add_child(link)
		off_mesh_links.append(link)

	# Drop-off off-mesh links from upper ledges down to ground floor
	var drops: Array[Array] = [
		[Vector3(0.0, 4.45, -12.4), Vector3(0.0, 0.1, -7.5)],
		[Vector3(0.0, 4.45, 12.4), Vector3(0.0, 0.1, 7.5)],
		[Vector3(-14.2, 4.45, 4.5), Vector3(-10.5, 0.1, 4.5)],
		[Vector3(14.2, 4.45, -4.5), Vector3(10.5, 0.1, -4.5)],
	]
	for j in range(drops.size()):
		var drop_link := NavigationLink3D.new()
		drop_link.name = "DropLink_%d" % j
		drop_link.start_position = drops[j][0] as Vector3
		drop_link.end_position = drops[j][1] as Vector3
		drop_link.bidirectional = false
		drop_link.enter_cost = 0.3
		drop_link.travel_cost = 1.0
		drop_link.navigation_layers = 1
		add_child(drop_link)
		off_mesh_links.append(drop_link)

func _bake_navigation() -> void:
	var nav_mesh := NavigationMesh.new()
	nav_mesh.geometry_parsed_geometry_type = NavigationMesh.PARSED_GEOMETRY_STATIC_COLLIDERS
	nav_mesh.geometry_collision_mask = GameConstants.LAYER_WORLD
	nav_mesh.geometry_source_geometry_mode = NavigationMesh.SOURCE_GEOMETRY_ROOT_NODE_CHILDREN
	nav_mesh.agent_radius = 0.5
	nav_mesh.agent_height = 2.0
	nav_mesh.agent_max_climb = 0.5
	nav_mesh.agent_max_slope = 46.0
	nav_mesh.cell_size = 0.25
	nav_mesh.cell_height = 0.25
	nav_region.navigation_mesh = nav_mesh
	nav_region.bake_navigation_mesh(false)
