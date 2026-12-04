class_name ArenaBuilder
extends Node3D

# 2026 Forward+ Vulkan/Metal PBR multi-tier Quake-style arena ("The Foundry").
# Features multi-channel Sobel-normal PBR surfaces, SDFGI + SSIL + SSR + Volumetric Fog,
# box-projected ReflectionProbes, layered industrial architecture (buttresses, trusses, lamp fixtures,
# railings), open-sky high-apex JumpPads, NavigationRegion3D, and NavigationLink3D off-mesh links.

var spawn_points: Array[Transform3D] = []
var team_spawn_points: Dictionary = {
	GameConstants.TeamId.RED: [],
	GameConstants.TeamId.BLUE: [],
}
var jump_pads: Array[JumpPad] = []
var pickups: Array[PickupItem] = []
var flags: Array[CtfFlag] = []
var capture_zones: Dictionary = {} # team_id: int -> Vector3
var nav_region: NavigationRegion3D
var off_mesh_links: Array[NavigationLink3D] = []
var world_environment: WorldEnvironment
var intermission_camera_xform: Transform3D = Transform3D.IDENTITY

var _mat_floor: StandardMaterial3D
var _mat_wall: StandardMaterial3D
var _mat_trim_orange: StandardMaterial3D
var _mat_trim_cyan: StandardMaterial3D
var _mat_lamp_warm: StandardMaterial3D
var _mat_metal: StandardMaterial3D
var _mat_dark_steel: StandardMaterial3D
var _mat_ramp: StandardMaterial3D
var _sun_light: DirectionalLight3D
var _is_outdoor: bool = false
var _is_headless: bool = false

func get_flag(team_id: int) -> CtfFlag:
	for f in flags:
		if f.team_id == team_id:
			return f
	return null

func build_arena(layout: String = "foundry") -> void:
	_is_headless = (DisplayServer.get_name() == "headless")
	if not _is_headless:
		_setup_environment()
		_setup_materials()
		_setup_reflection_probes()

	nav_region = NavigationRegion3D.new()
	nav_region.name = "ArenaNavigation"
	add_child(nav_region)

	var geo_root := Node3D.new()
	geo_root.name = "StaticGeometry"
	nav_region.add_child(geo_root)

	if layout == "2fort":
		TwoFortBuilder.build(self, geo_root)
		_bake_navigation()
		return

	if layout == "twinforts":
		_build_twinforts_layout(geo_root)
		var tf_eye := Vector3(0.0, 12.2, -16.0)
		intermission_camera_xform = Transform3D(Basis.looking_at((Vector3(0.0, 2.5, 0.0) - tf_eye).normalized(), Vector3.UP), tf_eye)
		_bake_navigation()
		return

	_build_shell_and_platforms(geo_root)
	_build_ramps(geo_root)
	_build_pillars_and_cover(geo_root)
	if not _is_headless:
		_build_architectural_detail(geo_root)
	_build_jump_pads()
	_build_pickups()
	_build_spawn_points()
	_build_nav_links()
	var fn_eye := Vector3(-16.5, 9.8, -14.5)
	intermission_camera_xform = Transform3D(Basis.looking_at((Vector3(0.0, 2.8, 0.0) - fn_eye).normalized(), Vector3.UP), fn_eye)
	_bake_navigation()

func set_graphics_preset(ultra_2026: bool) -> void:
	if _is_headless or world_environment == null or world_environment.environment == null:
		return
	var env: Environment = world_environment.environment
	env.sdfgi_enabled = ultra_2026
	# SSIL & SSR are disabled even on Ultra to keep high 120+ FPS on Retina/Forward+ Metal
	env.ssil_enabled = false
	env.ssr_enabled = false
	env.volumetric_fog_enabled = ultra_2026
	env.ssao_enabled = ultra_2026
	if _is_outdoor:
		env.ambient_light_energy = 0.64 if ultra_2026 else 0.88
	else:
		env.ambient_light_energy = 0.34 if ultra_2026 else 0.62

func apply_outdoor_daylight_environment() -> void:
	_is_outdoor = true
	if _is_headless or world_environment == null or world_environment.environment == null:
		return
	var env: Environment = world_environment.environment
	if env.sky != null and env.sky.sky_material is ProceduralSkyMaterial:
		var sky_mat := env.sky.sky_material as ProceduralSkyMaterial
		sky_mat.sky_top_color = Color(0.14, 0.42, 0.84)
		sky_mat.sky_horizon_color = Color(0.76, 0.85, 0.94)
		sky_mat.sky_curve = 0.16
		sky_mat.ground_bottom_color = Color(0.28, 0.22, 0.16)
		sky_mat.ground_horizon_color = Color(0.64, 0.54, 0.42)
		sky_mat.sun_angle_max = 18.0
		sky_mat.sun_curve = 0.08

	env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	env.ambient_light_sky_contribution = 1.0
	env.ambient_light_energy = 0.62
	env.tonemap_exposure = 1.14
	env.tonemap_white = 6.5
	env.adjustment_contrast = 1.06
	env.adjustment_saturation = 1.14

	env.sdfgi_bounce_feedback = 0.72
	env.sdfgi_energy = 1.20
	env.sdfgi_cascades = 2
	env.sdfgi_min_cell_size = 0.65
	env.sdfgi_use_occlusion = false
	env.ssao_intensity = 1.05
	env.ssao_power = 1.15
	env.ssil_enabled = false
	env.ssr_enabled = false

	env.volumetric_fog_density = 0.0022
	env.volumetric_fog_albedo = Color(0.98, 0.94, 0.86)
	env.volumetric_fog_emission = Color(0.03, 0.035, 0.04)
	env.volumetric_fog_length = 48.0
	env.volumetric_fog_detail_spread = 2.0
	env.volumetric_fog_sky_affect = 0.15

	env.glow_intensity = 0.36
	env.glow_bloom = 0.12

	if _sun_light != null and is_instance_valid(_sun_light):
		_sun_light.light_color = Color(1.0, 0.94, 0.84)
		_sun_light.light_energy = 2.75
		_sun_light.light_volumetric_fog_energy = 1.6
		_sun_light.directional_shadow_mode = DirectionalLight3D.SHADOW_PARALLEL_2_SPLITS
		_sun_light.directional_shadow_max_distance = 85.0
		_sun_light.rotation_degrees = Vector3(-42.0, -32.0, 0.0)

	# Subtle cool sky-hemisphere fill from opposite angle so shaded walls stay crisp & readable
	var sky_fill := DirectionalLight3D.new()
	sky_fill.name = "OutdoorSkyFill"
	sky_fill.light_color = Color(0.68, 0.82, 1.0)
	sky_fill.light_energy = 0.48
	sky_fill.shadow_enabled = false
	sky_fill.rotation_degrees = Vector3(-52.0, 148.0, 0.0)
	add_child(sky_fill)

func _setup_environment() -> void:
	var env := Environment.new()
	var sky := Sky.new()
	var sky_mat := ProceduralSkyMaterial.new()
	sky_mat.sky_top_color = Color(0.03, 0.06, 0.12)
	sky_mat.sky_horizon_color = Color(0.22, 0.20, 0.22)
	sky_mat.sky_curve = 0.14
	sky_mat.ground_bottom_color = Color(0.03, 0.04, 0.06)
	sky_mat.ground_horizon_color = Color(0.10, 0.12, 0.15)
	sky_mat.sun_angle_max = 14.0
	sky_mat.sun_curve = 0.12
	sky.sky_material = sky_mat

	env.background_mode = Environment.BG_SKY
	env.sky = sky
	env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	env.ambient_light_energy = 0.32
	env.reflected_light_source = Environment.REFLECTION_SOURCE_SKY

	# ACES Filmic tonemapping + subtle contrast/saturation punch
	env.tonemap_mode = Environment.TONE_MAPPER_ACES
	env.tonemap_exposure = 1.08
	env.tonemap_white = 6.0
	env.adjustment_enabled = true
	env.adjustment_contrast = 1.08
	env.adjustment_saturation = 1.12

	# 2026 Forward+ Global Illumination, Contact Shadows & Reflections (tuned for high FPS on Metal/Vulkan)
	env.sdfgi_enabled = true
	env.sdfgi_use_occlusion = false
	env.sdfgi_bounce_feedback = 0.65
	env.sdfgi_cascades = 2
	env.sdfgi_min_cell_size = 0.60
	env.sdfgi_energy = 1.1

	env.ssao_enabled = true
	env.ssao_radius = 1.5
	env.ssao_intensity = 1.35
	env.ssao_power = 1.3

	env.ssil_enabled = false
	env.ssr_enabled = false

	# Subtle volumetric god-rays slicing down from the skylight trusses
	env.volumetric_fog_enabled = true
	env.volumetric_fog_density = 0.007
	env.volumetric_fog_albedo = Color(0.76, 0.82, 0.90)
	env.volumetric_fog_emission = Color(0.02, 0.03, 0.045)
	env.volumetric_fog_anisotropy = 0.58
	env.volumetric_fog_length = 48.0
	env.volumetric_fog_detail_spread = 2.0
	env.volumetric_fog_sky_affect = 0.35

	# Crisp HDR bloom on emissives (rail coils, jump pads, lamp fixtures)
	env.glow_enabled = true
	env.glow_normalized = true
	env.glow_intensity = 0.42
	env.glow_strength = 0.92
	env.glow_bloom = 0.14
	env.glow_hdr_threshold = 1.08
	env.glow_blend_mode = Environment.GLOW_BLEND_MODE_SOFTLIGHT

	world_environment = WorldEnvironment.new()
	world_environment.name = "WorldEnvironment"
	world_environment.environment = env
	add_child(world_environment)

	# Strong angled sunset-industrial sunlight casting dramatic truss shadows & volumetric shafts
	var sun := DirectionalLight3D.new()
	sun.name = "ArenaSun"
	sun.light_color = Color(1.0, 0.88, 0.74)
	sun.light_energy = 2.35
	sun.light_volumetric_fog_energy = 2.6
	sun.shadow_enabled = true
	sun.shadow_blur = 1.4
	sun.directional_shadow_mode = DirectionalLight3D.SHADOW_PARALLEL_4_SPLITS
	sun.directional_shadow_max_distance = 95.0
	sun.rotation_degrees = Vector3(-44.0, 28.0, 0.0)
	add_child(sun)
	_sun_light = sun

func _setup_reflection_probes() -> void:
	var probes: Array[Dictionary] = [
		{"name": "ProbeCenter", "pos": Vector3(0.0, 6.0, 0.0), "size": Vector3(52.0, 18.0, 44.0)},
		{"name": "ProbeNorth", "pos": Vector3(0.0, 6.5, -15.5), "size": Vector3(32.0, 12.0, 12.0)},
		{"name": "ProbeSouth", "pos": Vector3(0.0, 6.5, 15.5), "size": Vector3(32.0, 12.0, 12.0)},
	]
	for spec in probes:
		var rp := ReflectionProbe.new()
		rp.name = str(spec["name"])
		rp.position = spec["pos"] as Vector3
		rp.size = spec["size"] as Vector3
		rp.box_projection = true
		rp.interior = false
		rp.intensity = 0.85
		rp.update_mode = ReflectionProbe.UPDATE_ONCE
		add_child(rp)

func _setup_materials() -> void:
	_mat_floor = PbrTextureFactory.get_material("concrete_floor")
	_mat_wall = PbrTextureFactory.get_material("bulkhead_wall")
	_mat_metal = PbrTextureFactory.get_material("diamond_catwalk")
	_mat_dark_steel = PbrTextureFactory.get_material("dark_steel_trim")
	_mat_ramp = PbrTextureFactory.get_material("ramp_tread")

	_mat_trim_orange = StandardMaterial3D.new()
	_mat_trim_orange.albedo_color = Color(1.0, 0.44, 0.12)
	_mat_trim_orange.emission_enabled = true
	_mat_trim_orange.emission = Color(1.0, 0.44, 0.12)
	_mat_trim_orange.emission_energy_multiplier = 2.6

	_mat_trim_cyan = StandardMaterial3D.new()
	_mat_trim_cyan.albedo_color = Color(0.14, 0.90, 1.0)
	_mat_trim_cyan.emission_enabled = true
	_mat_trim_cyan.emission = Color(0.14, 0.90, 1.0)
	_mat_trim_cyan.emission_energy_multiplier = 2.6

	_mat_lamp_warm = StandardMaterial3D.new()
	_mat_lamp_warm.albedo_color = Color(1.0, 0.84, 0.62)
	_mat_lamp_warm.emission_enabled = true
	_mat_lamp_warm.emission = Color(1.0, 0.78, 0.48)
	_mat_lamp_warm.emission_energy_multiplier = 4.2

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

func _add_visual_box(
	parent: Node3D,
	center: Vector3,
	size: Vector3,
	mat: Material,
	rot_deg: Vector3 = Vector3.ZERO
) -> void:
	if _is_headless:
		return
	var mi := MeshInstance3D.new()
	var mesh := BoxMesh.new()
	mesh.size = size
	mi.mesh = mesh
	mi.position = center
	mi.rotation_degrees = rot_deg
	mi.material_override = mat
	parent.add_child(mi)

func _add_collider_box(
	parent: Node3D,
	box_name: String,
	center: Vector3,
	size: Vector3,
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
	parent.add_child(sb)
	return sb

func _build_shell_and_platforms(parent: Node3D) -> void:
	# Main arena ground slab (48m x 40m, top surface at Y = 0.0)
	_add_box(parent, "GroundFloor", Vector3(0.0, -0.5, 0.0), Vector3(48.0, 1.0, 40.0), _mat_floor)

	# Perimeter walls (16m high)
	_add_box(parent, "WallNorth", Vector3(0.0, 8.0, -20.5), Vector3(50.0, 16.0, 1.0), _mat_wall)
	_add_box(parent, "WallSouth", Vector3(0.0, 8.0, 20.5), Vector3(50.0, 16.0, 1.0), _mat_wall)
	_add_box(parent, "WallWest", Vector3(-24.5, 8.0, 0.0), Vector3(1.0, 16.0, 40.0), _mat_wall)
	_add_box(parent, "WallEast", Vector3(24.5, 8.0, 0.0), Vector3(1.0, 16.0, 40.0), _mat_wall)

	# Central raised combat dais (step-up friendly 0.44m curb, compact 7m x 7m for wide jump-pad approaches)
	_add_box(parent, "CenterDaisBase", Vector3(0.0, 0.22, 0.0), Vector3(7.0, 0.44, 7.0), _mat_metal)

	# West & East elevated catwalks (top surface at Y = 4.4m, edge at X = +-14.5m)
	_add_box(parent, "DeckWest", Vector3(-19.25, 4.15, 0.0), Vector3(9.5, 0.5, 24.0), _mat_metal)
	_add_box(parent, "DeckEast", Vector3(19.25, 4.15, 0.0), Vector3(9.5, 0.5, 24.0), _mat_metal)

	# North & South Railgun overlook balconies (top surface at Y = 4.4m, front lip at Z = +-12.5m)
	_add_box(parent, "OverlookNorth", Vector3(0.0, 4.15, -16.25), Vector3(29.0, 0.5, 7.5), _mat_metal)
	_add_box(parent, "OverlookSouth", Vector3(0.0, 4.15, 16.25), Vector3(29.0, 0.5, 7.5), _mat_metal)

	# Elevated central skybridge spanning West <-> East (Y = 4.4m, clean 3.2m width)
	_add_box(parent, "CenterSkybridge", Vector3(0.0, 4.15, 0.0), Vector3(29.0, 0.5, 3.2), _mat_metal)

func _build_ramps(parent: Node3D) -> void:
	var ramp_len: float = 10.6
	var ramp_width: float = 4.2
	var ramp_thick: float = 0.5
	var ramp_angle: float = 24.5

	_add_box(parent, "RampWN", Vector3(-9.3, 2.0, -7.5), Vector3(ramp_len, ramp_thick, ramp_width), _mat_ramp, Vector3(0.0, 0.0, -ramp_angle))
	_add_box(parent, "RampES", Vector3(9.3, 2.0, 7.5), Vector3(ramp_len, ramp_thick, ramp_width), _mat_ramp, Vector3(0.0, 0.0, ramp_angle))

	# Dedicated low ramp-slide kicker wedges in open mid-lanes (completely clear of all jump pads)
	_add_box(parent, "KickerNorth", Vector3(8.5, 0.65, -3.8), Vector3(4.2, 0.40, 2.8), _mat_ramp, Vector3(0.0, 0.0, 22.0))
	_add_box(parent, "KickerSouth", Vector3(-8.5, 0.65, 3.8), Vector3(4.2, 0.40, 2.8), _mat_ramp, Vector3(0.0, 0.0, -22.0))

func _build_pillars_and_cover(parent: Node3D) -> void:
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
		# Layered dark steel column capital & plinth collar (visual detail)
		_add_visual_box(parent, Vector3(p.x, 0.35, p.z), Vector3(1.88, 0.70, 1.88), _mat_dark_steel)
		_add_visual_box(parent, Vector3(p.x, 4.15, p.z), Vector3(1.86, 0.56, 1.86), _mat_dark_steel)

	# Low cover blocks on upper overlooks for railgun peeking
	_add_box(parent, "CoverNorthL", Vector3(-6.0, 5.2, -13.2), Vector3(2.8, 1.6, 0.6), _mat_dark_steel)
	_add_box(parent, "CoverNorthR", Vector3(6.0, 5.2, -13.2), Vector3(2.8, 1.6, 0.6), _mat_dark_steel)
	_add_box(parent, "CoverSouthL", Vector3(-6.0, 5.2, 13.2), Vector3(2.8, 1.6, 0.6), _mat_dark_steel)
	_add_box(parent, "CoverSouthR", Vector3(6.0, 5.2, 13.2), Vector3(2.8, 1.6, 0.6), _mat_dark_steel)

# Purely visual layered industrial architecture (zero physics or NavMesh overhead)
func _build_architectural_detail(parent: Node3D) -> void:
	var det := Node3D.new()
	det.name = "ArchitecturalDetail"
	parent.add_child(det)

	# 1. Overhead structural skylight steel trusses (cast dramatic god-ray shadows)
	for zb in [-14.0, -7.0, 0.0, 7.0, 14.0]:
		_add_visual_box(det, Vector3(0.0, 15.2, zb), Vector3(48.0, 0.85, 1.05), _mat_dark_steel)
		_add_visual_box(det, Vector3(0.0, 14.55, zb), Vector3(48.0, 0.25, 1.40), _mat_dark_steel)
	for xb in [-14.0, 0.0, 14.0]:
		_add_visual_box(det, Vector3(xb, 15.5, 0.0), Vector3(0.9, 0.7, 40.0), _mat_dark_steel)

	# 2. Deep concrete/steel perimeter wall buttresses & diagonal knee-braces
	for xb in [-18.0, -10.0, 0.0, 10.0, 18.0]:
		for sz in [-1.0, 1.0]:
			var wz: float = sz * 19.65
			_add_visual_box(det, Vector3(xb, 8.0, wz), Vector3(1.4, 16.0, 0.9), _mat_dark_steel)
			_add_visual_box(det, Vector3(xb, 13.8, sz * 18.5), Vector3(0.85, 3.2, 0.85), _mat_dark_steel, Vector3(sz * 38.0, 0.0, 0.0))

	for zb in [-14.0, -6.0, 6.0, 14.0]:
		for sx in [-1.0, 1.0]:
			var wx: float = sx * 23.65
			_add_visual_box(det, Vector3(wx, 8.0, zb), Vector3(0.9, 16.0, 1.4), _mat_dark_steel)
			_add_visual_box(det, Vector3(sx * 22.5, 13.8, zb), Vector3(0.85, 3.2, 0.85), _mat_dark_steel, Vector3(0.0, 0.0, -sx * 38.0))

	# 3. Under-deck steel support trusses beneath balconies & central skybridge
	for sx in [-1.0, 1.0]:
		for zb in [-8.0, 0.0, 8.0]:
			_add_visual_box(det, Vector3(sx * 15.4, 3.55, zb), Vector3(2.2, 0.45, 0.45), _mat_dark_steel, Vector3(0.0, 0.0, sx * 32.0))
	for xb in [-10.0, -4.0, 4.0, 10.0]:
		_add_visual_box(det, Vector3(xb, 3.72, 0.0), Vector3(0.42, 0.45, 3.4), _mat_dark_steel)

	# 4. Glowing faction-orientation architectural trims & dais/jump-pad runway inlays
	_add_visual_box(det, Vector3(0.0, 4.65, -19.92), Vector3(46.0, 0.16, 0.10), _mat_trim_cyan)
	_add_visual_box(det, Vector3(0.0, 4.65, 19.92), Vector3(46.0, 0.16, 0.10), _mat_trim_orange)
	_add_visual_box(det, Vector3(0.0, 4.42, -12.50), Vector3(28.5, 0.08, 0.12), _mat_trim_cyan)
	_add_visual_box(det, Vector3(0.0, 4.42, 12.50), Vector3(28.5, 0.08, 0.12), _mat_trim_orange)
	_add_visual_box(det, Vector3(0.0, 4.42, -1.56), Vector3(27.5, 0.07, 0.08), _mat_trim_cyan)
	_add_visual_box(det, Vector3(0.0, 4.42, 1.56), Vector3(27.5, 0.07, 0.08), _mat_trim_orange)

	# Central dais steel curb & under-glow trim
	_add_visual_box(det, Vector3(0.0, 0.45, -3.45), Vector3(6.8, 0.06, 0.14), _mat_trim_cyan)
	_add_visual_box(det, Vector3(0.0, 0.45, 3.45), Vector3(6.8, 0.06, 0.14), _mat_trim_orange)
	_add_visual_box(det, Vector3(0.0, 0.02, -5.2), Vector3(0.32, 0.03, 2.2), _mat_trim_cyan)
	_add_visual_box(det, Vector3(0.0, 0.02, 5.2), Vector3(0.32, 0.03, 2.2), _mat_trim_orange)

	# 5. Industrial Ceiling Lamp Fixtures with real physical housings & dynamic lights
	var fixtures: Array[Dictionary] = [
		{"pos": Vector3(0.0, 14.1, 0.0), "color": Color(0.48, 0.85, 1.0), "energy": 5.2, "range": 32.0, "mat": _mat_trim_cyan},
		{"pos": Vector3(-18.5, 11.2, 0.0), "color": Color(1.0, 0.72, 0.42), "energy": 4.8, "range": 26.0, "mat": _mat_lamp_warm},
		{"pos": Vector3(18.5, 11.2, 0.0), "color": Color(1.0, 0.72, 0.42), "energy": 4.8, "range": 26.0, "mat": _mat_lamp_warm},
		{"pos": Vector3(0.0, 11.2, -15.5), "color": Color(0.38, 0.88, 1.0), "energy": 4.4, "range": 24.0, "mat": _mat_trim_cyan},
		{"pos": Vector3(0.0, 11.2, 15.5), "color": Color(1.0, 0.56, 0.24), "energy": 4.4, "range": 24.0, "mat": _mat_trim_orange},
	]
	for f in fixtures:
		var fp: Vector3 = f["pos"] as Vector3
		# Industrial steel lamp hood + glowing diffuser bar
		_add_visual_box(det, fp + Vector3(0.0, 0.32, 0.0), Vector3(2.4, 0.35, 1.1), _mat_dark_steel)
		_add_visual_box(det, fp + Vector3(0.0, 0.12, 0.0), Vector3(2.0, 0.10, 0.65), f["mat"] as Material)

		var omni := OmniLight3D.new()
		omni.position = fp + Vector3(0.0, -0.35, 0.0)
		omni.light_color = f["color"] as Color
		omni.light_energy = float(f["energy"])
		omni.light_volumetric_fog_energy = 1.6
		omni.omni_range = float(f["range"])
		omni.omni_attenuation = 1.4
		omni.shadow_enabled = false
		add_child(omni)

func _build_jump_pads() -> void:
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

func _make_emissive_trim(col: Color, energy: float = 2.6) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = col
	m.emission_enabled = true
	m.emission = col
	m.emission_energy_multiplier = energy
	m.roughness = 0.25
	return m

func _build_twinforts_layout(parent: Node3D) -> void:
	var mat_red_trim: StandardMaterial3D = _make_emissive_trim(GameConstants.get_team_color(GameConstants.TeamId.RED), 2.8) if not _is_headless else null
	var mat_blue_trim: StandardMaterial3D = _make_emissive_trim(GameConstants.get_team_color(GameConstants.TeamId.BLUE), 2.8) if not _is_headless else null

	# 1. Main arena ground slab (68m x 36m, top at Y = 0.0) & perimeter fortress walls
	_add_box(parent, "TF_Ground", Vector3(0.0, -0.5, 0.0), Vector3(68.0, 1.0, 36.0), _mat_floor)
	_add_box(parent, "TF_WallNorth", Vector3(0.0, 8.0, -18.5), Vector3(70.0, 16.0, 1.0), _mat_wall)
	_add_box(parent, "TF_WallSouth", Vector3(0.0, 8.0, 18.5), Vector3(70.0, 16.0, 1.0), _mat_wall)
	_add_box(parent, "TF_WallWest", Vector3(-34.5, 8.0, 0.0), Vector3(1.0, 16.0, 36.0), _mat_wall)
	_add_box(parent, "TF_WallEast", Vector3(34.5, 8.0, 0.0), Vector3(1.0, 16.0, 36.0), _mat_wall)

	# 2. Central Courtyard: Covered Center Bridge + Flank Cover Blocks
	_add_box(parent, "TF_BridgeDeck", Vector3(0.0, 0.18, 0.0), Vector3(22.0, 0.36, 6.4), _mat_metal)
	# Bridge roof canopy (gives upper bridge-top jump route & shaded combat beneath)
	_add_box(parent, "TF_BridgeRoof", Vector3(0.0, 4.35, 0.0), Vector3(18.0, 0.45, 5.2), _mat_dark_steel)
	for bx in [-7.5, 0.0, 7.5]:
		for bz in [-2.6, 2.6]:
			_add_box(parent, "TF_BridgePillar_%d_%d" % [int(bx), int(bz)], Vector3(bx, 2.25, bz), Vector3(0.55, 4.1, 0.55), _mat_dark_steel)

	# Mid-courtyard flank cover walls (north & south)
	for cz in [-11.0, 11.0]:
		_add_box(parent, "TF_MidCover_%d" % int(cz), Vector3(0.0, 1.2, cz), Vector3(2.2, 2.4, 4.2), _mat_wall)

	# 3. Symmetric Red (West, sign=-1) and Blue (East, sign=+1) Forts
	var pickup_idx: int = 0
	var jp_idx: int = 0
	for team_id in [GameConstants.TeamId.RED, GameConstants.TeamId.BLUE]:
		var s: float = -1.0 if team_id == GameConstants.TeamId.RED else 1.0
		var tname: String = "Red" if team_id == GameConstants.TeamId.RED else "Blue"
		var trim_mat: StandardMaterial3D = mat_red_trim if team_id == GameConstants.TeamId.RED else mat_blue_trim
		var tcol: Color = GameConstants.get_team_color(team_id)

		# Front fort bunker walls with wide central gate (Z: -4.4..4.4) and twin side gates (Z: +-10.5..+-15.0)
		_add_box(parent, "TF_%s_FrontPierN" % tname, Vector3(s * 12.5, 2.1, -7.4), Vector3(1.2, 4.2, 5.8), _mat_wall)
		_add_box(parent, "TF_%s_FrontPierS" % tname, Vector3(s * 12.5, 2.1, 7.4), Vector3(1.2, 4.2, 5.8), _mat_wall)
		_add_box(parent, "TF_%s_FrontCornerN" % tname, Vector3(s * 12.5, 2.1, -16.5), Vector3(1.2, 4.2, 3.0), _mat_wall)
		_add_box(parent, "TF_%s_FrontCornerS" % tname, Vector3(s * 12.5, 2.1, 16.5), Vector3(1.2, 4.2, 3.0), _mat_wall)

		# Upper Sniper Battlement Deck (top at Y = 4.2m, spans X = 12.2..18.8, Z = -14.5..14.5)
		_add_box(parent, "TF_%s_Battlement" % tname, Vector3(s * 15.5, 3.95, 0.0), Vector3(6.6, 0.5, 29.0), _mat_metal)

		# Waist-high Sniper Parapets along battlement front lip (leaves center capture gap open)
		_add_box(parent, "TF_%s_ParapetN" % tname, Vector3(s * 12.4, 4.72, -8.0), Vector3(0.55, 1.05, 9.0), _mat_dark_steel)
		_add_box(parent, "TF_%s_ParapetS" % tname, Vector3(s * 12.4, 4.72, 8.0), Vector3(0.55, 1.05, 9.0), _mat_dark_steel)

		# Twin Interior Ramps climbing from fort courtyard (X = s*25.2, Y = 0) up to Battlement (X = s*18.6, Y = 4.2)
		var ramp_rot: float = 27.5 if s < 0.0 else -27.5
		_add_box(parent, "TF_%s_RampN" % tname, Vector3(s * 22.8, 1.95, -11.5), Vector3(9.6, 0.5, 3.8), _mat_ramp, Vector3(0.0, 0.0, ramp_rot))
		_add_box(parent, "TF_%s_RampS" % tname, Vector3(s * 22.8, 1.95, 11.5), Vector3(9.6, 0.5, 3.8), _mat_ramp, Vector3(0.0, 0.0, ramp_rot))

		# Rear Flag Vault framing walls & protective baffle
		_add_box(parent, "TF_%s_VaultPillarN" % tname, Vector3(s * 26.5, 4.0, -4.6), Vector3(1.4, 8.0, 1.4), _mat_wall)
		_add_box(parent, "TF_%s_VaultPillarS" % tname, Vector3(s * 26.5, 4.0, 4.6), Vector3(1.4, 8.0, 1.4), _mat_wall)
		_add_box(parent, "TF_%s_VaultRoof" % tname, Vector3(s * 30.2, 6.2, 0.0), Vector3(8.0, 0.6, 12.0), _mat_dark_steel)

		# Glowing Team Accent Trim & Lighting
		if not _is_headless:
			_add_visual_box(parent, Vector3(s * 12.05, 4.22, 0.0), Vector3(0.2, 0.22, 28.0), trim_mat)
			_add_visual_box(parent, Vector3(s * 33.85, 3.5, 0.0), Vector3(0.18, 0.32, 16.0), trim_mat)
			# Capture Pad visual disc on upper battlement
			_add_visual_box(parent, Vector3(s * 15.2, 4.24, 0.0), Vector3(2.8, 0.1, 2.8), trim_mat)
			var cap_light := OmniLight3D.new()
			cap_light.position = Vector3(s * 15.2, 6.4, 0.0)
			cap_light.light_color = tcol
			cap_light.light_energy = 4.2
			cap_light.omni_range = 16.0
			cap_light.light_volumetric_fog_energy = 2.0
			add_child(cap_light)

			var vault_light := OmniLight3D.new()
			vault_light.position = Vector3(s * 29.5, 4.8, 0.0)
			vault_light.light_color = tcol
			vault_light.light_energy = 4.5
			vault_light.omni_range = 16.0
			add_child(vault_light)

		# Capture Zone coordinate on the team's upper battlement
		capture_zones[team_id] = Vector3(s * 15.2, 4.25, 0.0)

		# Team CTF Flag in rear Flag Vault
		var flag := CtfFlag.new()
		flag.name = "CtfFlag_%s" % tname
		add_child(flag)
		flag.setup(team_id, Vector3(s * 29.8, 0.05, 0.0))
		flags.append(flag)

		# Open-sky Courtyard Jump Pads launching up onto Battlements
		for jz in [-11.5, 11.5]:
			var pad := JumpPad.new()
			pad.name = "TF_JumpPad_%d" % jp_idx
			add_child(pad)
			pad.setup(Vector3(s * 8.4, 0.0, jz), Vector3(s * 15.2, 4.4, jz * 0.72), 2.6)
			jump_pads.append(pad)
			jp_idx += 1

		# Fort Resupply Pickups (Health + Armor inside each base)
		for pk_spec in [
			{"pos": Vector3(s * 21.5, 0.45, -5.0), "kind": PickupItem.PickupKind.MEGA_HEALTH},
			{"pos": Vector3(s * 21.5, 0.45, 5.0), "kind": PickupItem.PickupKind.ARMOR},
		]:
			var item := PickupItem.new()
			item.name = "TF_Pickup_%d" % pickup_idx
			add_child(item)
			item.setup(pickup_idx, pk_spec["pos"] as Vector3, int(pk_spec["kind"]))
			pickups.append(item)
			pickup_idx += 1

		# Team Spawn Points (4 per team facing toward enemy fort)
		var face_yaw: float = -PI * 0.5 if s < 0.0 else PI * 0.5
		var t_spawns: Array = team_spawn_points[team_id]
		for sp_pos in [
			Vector3(s * 20.5, 0.15, -2.5),
			Vector3(s * 20.5, 0.15, 2.5),
			Vector3(s * 16.0, 4.35, -6.5),
			Vector3(s * 16.0, 4.35, 6.5),
		]:
			var xf := Transform3D(Basis(Vector3.UP, face_yaw), sp_pos)
			t_spawns.append(xf)
			spawn_points.append(xf)

		# Off-mesh drop links from battlement into courtyard
		for dz in [-3.5, 3.5]:
			var drop := NavigationLink3D.new()
			drop.start_position = Vector3(s * 12.6, 4.25, dz)
			drop.end_position = Vector3(s * 8.8, 0.1, dz)
			drop.bidirectional = false
			drop.enter_cost = 0.35
			add_child(drop)
			off_mesh_links.append(drop)

	# Center bridge Mega Health pickup
	var mid_mh := PickupItem.new()
	mid_mh.name = "TF_Pickup_Mid"
	add_child(mid_mh)
	mid_mh.setup(pickup_idx, Vector3(0.0, 0.80, 0.0), PickupItem.PickupKind.MEGA_HEALTH)
	pickups.append(mid_mh)

	# Off-mesh links for all 4 TwinForts jump pads
	for i in range(jump_pads.size()):
		var pad: JumpPad = jump_pads[i]
		var link := NavigationLink3D.new()
		link.name = "TF_JumpPadLink_%d" % i
		link.start_position = pad.position + Vector3(0.0, 0.15, 0.0)
		link.end_position = pad.target_point
		link.bidirectional = false
		link.enter_cost = 0.5
		add_child(link)
		off_mesh_links.append(link)
