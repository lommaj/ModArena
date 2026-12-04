class_name TwoFortBuilder
extends RefCounted

# Clean-room MIT 2026 PBR recreation of the classic 2Fort CTF fortress layout ("2Fort Classic").
# Bright golden-hour outdoor canyon valley setting with historic dressed stone fortresses,
# flagstone yards, weathered timber covered bridge, shimmering turquoise river moat,
# open skylights, warm interior lantern lighting, 100% watertight non-overlapping geometry,
# and optional 3D Quixel Megascans canyon cliff scenery positioned strictly outside playable bounds.

static func build(arena: ArenaBuilder, parent: Node3D) -> void:
	var is_headless: bool = arena._is_headless

	# Switch world atmosphere to crisp golden-hour outdoor daylight
	arena.apply_outdoor_daylight_environment()

	# Historic outdoor PBR materials (auto-supports drop-in Quixel Megascans / Fab overrides!)
	var mat_stone: StandardMaterial3D = PbrTextureFactory.get_material("historic_stone_wall") if not is_headless else null
	var mat_cobble: StandardMaterial3D = PbrTextureFactory.get_material("cobble_courtyard") if not is_headless else null
	var mat_timber: StandardMaterial3D = PbrTextureFactory.get_material("weathered_timber") if not is_headless else null
	var mat_cliff: StandardMaterial3D = PbrTextureFactory.get_material("canyon_rock") if not is_headless else null
	var mat_metal: StandardMaterial3D = arena._mat_metal
	var mat_dark: StandardMaterial3D = arena._mat_dark_steel
	var mat_ramp: StandardMaterial3D = arena._mat_ramp
	var mat_lamp: StandardMaterial3D = arena._mat_lamp_warm

	var mat_red: StandardMaterial3D = arena._make_emissive_trim(GameConstants.get_team_color(GameConstants.TeamId.RED), 2.6) if not is_headless else null
	var mat_blue: StandardMaterial3D = arena._make_emissive_trim(GameConstants.get_team_color(GameConstants.TeamId.BLUE), 2.6) if not is_headless else null

	var mat_water: StandardMaterial3D = null
	if not is_headless:
		mat_water = StandardMaterial3D.new()
		mat_water.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		mat_water.albedo_color = Color(0.10, 0.48, 0.58, 0.58)
		mat_water.roughness = 0.08
		mat_water.metallic = 0.12

	# ==========================================================================
	# 1. CENTRAL COURTYARD, TURQUOISE WATER MOAT & COVERED TIMBER BRIDGE
	#    (All slabs edge-to-edge disjoint — zero coplanar Z-fighting!)
	# ==========================================================================
	# Moat walkable bed at Y = -3.6m (strictly X: -6.5..+6.5, Z: -16.0..+16.0)
	arena._add_box(parent, "2F_MoatFloor", Vector3(0.0, -4.1, 0.0), Vector3(13.0, 1.0, 32.0), mat_cobble)
	if not is_headless:
		arena._add_visual_box(parent, Vector3(0.0, -2.55, 0.0), Vector3(12.96, 0.06, 31.96), mat_water)

	# Low historic stone courtyard perimeter walls (X: -16.5..+16.5, Z: +-16.0..+-17.0, Y: -4.6..+3.6)
	arena._add_box(parent, "2F_YardWallN", Vector3(0.0, -0.5, -16.5), Vector3(33.0, 8.2, 1.0), mat_stone)
	arena._add_box(parent, "2F_YardWallS", Vector3(0.0, -0.5, 16.5), Vector3(33.0, 8.2, 1.0), mat_stone)

	# Sunlit canyon cliffs strictly outside Z = +-17.0 and X = +-63.0 (never pokes into playable space!)
	_build_outdoor_canyon_scenery(arena, parent, mat_cliff, mat_stone, mat_dark, is_headless)

	# Covered Central Timber Bridge (strictly X: -6.5..+6.5, Z: -3.0..+3.0, Y: -0.6..0.0 — zero overlap with Yards!)
	arena._add_box(parent, "2F_BridgeDeck", Vector3(0.0, -0.3, 0.0), Vector3(13.0, 0.6, 6.0), mat_timber)
	# Solid stone bridge piers supporting deck inside the moat (real colliders — cannot walk through!)
	arena._add_box(parent, "2F_BridgePierW", Vector3(-5.6, -2.1, 0.0), Vector3(1.0, 3.0, 5.4), mat_stone)
	arena._add_box(parent, "2F_BridgePierE", Vector3(5.6, -2.1, 0.0), Vector3(1.0, 3.0, 5.4), mat_stone)
	# Bridge roof canopy (flat walkable top at Y = 4.36m, underside at Y = 3.9m)
	arena._add_box(parent, "2F_BridgeRoof", Vector3(0.0, 4.13, 0.0), Vector3(14.4, 0.46, 5.4), mat_timber)
	# Bridge posts seated cleanly between deck top (Y = 0.0) and roof underside (Y = 3.9)
	for bx in [-5.8, 0.0, 5.8]:
		for bz in [-2.4, 2.4]:
			arena._add_box(parent, "2F_BridgePost_%d_%d" % [int(bx), int(bz)], Vector3(bx, 1.95, bz), Vector3(0.45, 3.9, 0.45), mat_timber)

	# Clean raised ridge cap strictly ABOVE roof top (Y = 4.36) + warm hanging bridge lanterns
	if not is_headless:
		arena._add_visual_box(parent, Vector3(0.0, 4.50, 0.0), Vector3(14.6, 0.28, 0.9), mat_dark)
		_add_lantern(arena, parent, Vector3(-3.8, 3.56, 0.0), Color(1.0, 0.88, 0.68), 3.4, 16.0, mat_lamp, mat_dark)
		_add_lantern(arena, parent, Vector3(3.8, 3.56, 0.0), Color(1.0, 0.88, 0.68), 3.4, 16.0, mat_lamp, mat_dark)

	var pickup_idx: int = 0
	var jp_idx: int = 0

	# ==========================================================================
	# 2. 180-DEGREE ROTATIONALLY SYMMETRIC RED (West, s=-1) & BLUE (East, s=+1) FORTS
	#    Local-to-world: (lx, y, lz) -> Vector3(s * lx, y, s * lz)
	#    Every floor slab, wall, and roof is strictly disjoint (zero Z-fighting!).
	# ==========================================================================
	for team_id in [GameConstants.TeamId.RED, GameConstants.TeamId.BLUE]:
		var s: float = -1.0 if team_id == GameConstants.TeamId.RED else 1.0
		var tn: String = "Red" if team_id == GameConstants.TeamId.RED else "Blue"
		var trim_mat: StandardMaterial3D = mat_red if team_id == GameConstants.TeamId.RED else mat_blue
		var tcol: Color = GameConstants.get_team_color(team_id)

		# --- A. FRONT YARD & WATERTIGHT UNDERGROUND SEWER WATER TUNNEL ---
		# Front Yard deck (strictly lx: 6.5..16.5, lz: -16.0..+16.0, Y: -0.6..0.0)
		arena._add_box(parent, "2F_%s_Yard" % tn, Vector3(s * 11.5, -0.3, 0.0), Vector3(10.0, 0.6, 32.0), mat_cobble)
		# Moat retaining wall beneath yard (strictly Y: -3.6..-0.6, lx: 6.5..7.1, leaves sewer opening lz: -12.5..-7.5)
		arena._add_box(parent, "2F_%s_MoatWallA" % tn, Vector3(s * 6.8, -2.1, s * 4.25), Vector3(0.6, 3.0, 23.5), mat_stone)
		arena._add_box(parent, "2F_%s_MoatWallB" % tn, Vector3(s * 6.8, -2.1, s * -14.25), Vector3(0.6, 3.0, 3.5), mat_stone)

		# Sewer Water Tunnel floor (strictly lx: 6.5..26.0, lz: -12.5..-7.5, Y: -4.6..-3.6 — disjoint from MoatFloor!)
		arena._add_box(parent, "2F_%s_SewerFloor" % tn, Vector3(s * 16.25, -4.1, s * -10.0), Vector3(19.5, 1.0, 5.0), mat_cobble)
		# Full-length Sewer walls seated cleanly below 1st-floor underside (strictly Y: -3.6..-0.6, lx: 7.1..34.5 — capped cleanly by BaseFrontWall!)
		arena._add_box(parent, "2F_%s_SewerWallL" % tn, Vector3(s * 20.8, -2.1, s * -12.8), Vector3(27.4, 3.0, 0.6), mat_stone)
		arena._add_box(parent, "2F_%s_SewerWallR" % tn, Vector3(s * 20.8, -2.1, s * -7.2), Vector3(27.4, 3.0, 0.6), mat_stone)

		# Water-Stairs Ramp rising flush from SewerFloor (lx=23.6, Y=-3.6) to WaterStairsTop (lx=32.5, Y=0.0)
		var sewer_rot: float = 22.0 if s > 0.0 else -22.0
		arena._add_box(parent, "2F_%s_WaterStairs" % tn, Vector3(s * 28.05, -2.07, s * -10.0), Vector3(9.8, 0.48, 4.92), mat_ramp, Vector3(0.0, 0.0, sewer_rot))

		# --- B. HISTORIC FORT FACADE, SNIPER BATTLEMENT & SKYLIGHT ROOFLINE ---
		# Front fort stone walls below battlement (strictly Y: 0.0..3.9, lx: 16.0..17.0, central gate lz: -4.2..+4.2)
		arena._add_box(parent, "2F_%s_FrontWallN" % tn, Vector3(s * 16.5, 1.95, s * -9.9), Vector3(1.0, 3.9, 11.4), mat_stone)
		arena._add_box(parent, "2F_%s_FrontWallS" % tn, Vector3(s * 16.5, 1.95, s * 9.9), Vector3(1.0, 3.9, 11.4), mat_stone)

		# Upper Battlement Sniper Deck (strictly lx: 15.5..21.5, lz: -15.6..+15.6, Y: 3.9..4.4)
		arena._add_box(parent, "2F_%s_Battlement" % tn, Vector3(s * 18.5, 4.15, 0.0), Vector3(6.0, 0.5, 31.2), mat_cobble)
		# Waist-high stone Sniper Parapets sitting cleanly on top of Battlement (Y: 4.4..5.45)
		arena._add_box(parent, "2F_%s_ParapetN" % tn, Vector3(s * 15.8, 4.925, s * -9.2), Vector3(0.6, 1.05, 10.6), mat_stone)
		arena._add_box(parent, "2F_%s_ParapetS" % tn, Vector3(s * 15.8, 4.925, s * 9.2), Vector3(0.6, 1.05, 10.6), mat_stone)
		# Battlement side parapet walls (lx: 15.5..21.5, lz: +-15.6..+-16.4, Y: 3.9..9.8)
		arena._add_box(parent, "2F_%s_BatSideN" % tn, Vector3(s * 18.5, 6.85, s * -16.0), Vector3(6.0, 5.9, 0.8), mat_stone)
		arena._add_box(parent, "2F_%s_BatSideS" % tn, Vector3(s * 18.5, 6.85, s * 16.0), Vector3(6.0, 5.9, 0.8), mat_stone)

		# Upper Fortress Roof slabs (strictly Y: 9.8..10.6 — disjoint & cleanly above all walls, leaving real sunlit skylights!)
		arena._add_box(parent, "2F_%s_RoofN" % tn, Vector3(s * 42.25, 10.2, s * -15.5), Vector3(41.5, 0.8, 22.0), mat_stone)
		arena._add_box(parent, "2F_%s_RoofMid" % tn, Vector3(s * 45.75, 10.2, 0.0), Vector3(34.5, 0.8, 9.0), mat_stone)
		arena._add_box(parent, "2F_%s_RoofSW" % tn, Vector3(s * 28.25, 10.2, s * 14.75), Vector3(13.5, 0.8, 20.5), mat_stone)
		arena._add_box(parent, "2F_%s_RoofSE" % tn, Vector3(s * 55.5, 10.2, s * 14.75), Vector3(15.0, 0.8, 20.5), mat_stone)
		arena._add_box(parent, "2F_%s_RoofLiftTop" % tn, Vector3(s * 41.5, 10.2, s * 20.25), Vector3(13.0, 0.8, 9.5), mat_stone)

		# --- C. WATERTIGHT 1ST FLOOR LOBBY & RAMP ROOM (Y: -0.6..0.0, 100% DISJOINT SLABS!) ---
		# 1st Floor partitioned edge-to-edge around Water-Stairs cutout (lx: 24.0..32.5, lz: -12.5..-7.5)
		arena._add_box(parent, "2F_%s_Floor1A" % tn, Vector3(s * 25.75, -0.3, s * 4.05), Vector3(18.5, 0.6, 23.1), mat_cobble)
		arena._add_box(parent, "2F_%s_Floor1B" % tn, Vector3(s * 20.25, -0.3, s * -11.55), Vector3(7.5, 0.6, 8.1), mat_cobble)
		arena._add_box(parent, "2F_%s_Floor1C" % tn, Vector3(s * 29.50, -0.3, s * -14.05), Vector3(11.0, 0.6, 3.1), mat_cobble)
		arena._add_box(parent, "2F_%s_WaterStairsTop" % tn, Vector3(s * 33.75, -0.3, s * -10.0), Vector3(2.5, 0.6, 5.0), mat_cobble)

		# 1st-Floor Lobby enclosure walls (strictly Y: 0.0..3.9, seated between floors!)
		arena._add_box(parent, "2F_%s_LobbyWallN" % tn, Vector3(s * 26.0, 1.95, s * -16.0), Vector3(18.0, 3.9, 0.8), mat_stone)
		arena._add_box(parent, "2F_%s_LobbyWallS" % tn, Vector3(s * 26.0, 1.95, s * 16.0), Vector3(18.0, 3.9, 0.8), mat_stone)
		arena._add_box(parent, "2F_%s_SpiralDividerWall" % tn, Vector3(s * 35.4, 1.95, s * -8.0), Vector3(0.8, 3.9, 15.2), mat_stone)

		# Ramp Room Ground Floor (strictly lx: 35.0..49.6, lz: +0.4..+24.0, Y: -0.6..0.0 — disjoint from Floor1A!)
		arena._add_box(parent, "2F_%s_RampRoomFloor" % tn, Vector3(s * 42.3, -0.3, s * 12.2), Vector3(14.6, 0.6, 23.6), mat_cobble)
		# Ramp Room walls enclosing Spiral shaft (lz = 0.0) and Back Lift shaft (lx = 50.0), strictly Y: 0.0..3.9
		arena._add_box(parent, "2F_%s_RampSpiralWall" % tn, Vector3(s * 42.7, 1.95, 0.0), Vector3(13.8, 3.9, 0.8), mat_stone)
		arena._add_box(parent, "2F_%s_RampBackWall" % tn, Vector3(s * 50.0, 1.95, s * 12.2), Vector3(0.8, 3.9, 23.6), mat_stone)

		# Wide Main Fort Ramp (climbs flush from RampRoomFloor lx=36.0, Y=0.0 up to 2nd Floor lx=45.6, Y=4.4 at lz=+11.0)
		var main_ramp_rot: float = 24.4 if s > 0.0 else -24.4
		arena._add_box(parent, "2F_%s_MainRamp" % tn, Vector3(s * 40.8, 1.95, s * 11.0), Vector3(10.8, 0.48, 5.4), mat_ramp, Vector3(0.0, 0.0, main_ramp_rot))

		# --- D. 2ND FLOOR WALKWAYS, GRATE CUTOUT, MAIN SPAWN & SNIPER SPAWN (Y: 3.9..4.4, 100% DISJOINT!) ---
		arena._add_box(parent, "2F_%s_Floor2N" % tn, Vector3(s * 27.75, 4.15, s * -9.55), Vector3(12.5, 0.5, 12.1), mat_metal)
		arena._add_box(parent, "2F_%s_Floor2S" % tn, Vector3(s * 27.75, 4.15, s * 9.55), Vector3(12.5, 0.5, 12.1), mat_metal)
		arena._add_box(parent, "2F_%s_Floor2Back" % tn, Vector3(s * 30.75, 4.15, 0.0), Vector3(6.5, 0.5, 7.0), mat_metal)

		# Main Spawn & Resupply Room floor (lx: 22.4..34.0, lz: +15.6..+24.0, Y: 3.9..4.4) + front wall (Y: 4.4..9.8)
		arena._add_box(parent, "2F_%s_MainSpawnFloor" % tn, Vector3(s * 28.2, 4.15, s * 19.8), Vector3(11.6, 0.5, 8.4), mat_cobble)
		arena._add_box(parent, "2F_%s_MainSpawnFrontW" % tn, Vector3(s * 22.0, 7.1, s * 19.8), Vector3(0.8, 5.4, 8.4), mat_stone)

		# Sniper Spawn Room floor (lx: 22.4..33.6, lz: -25.5..-15.6, Y: 3.9..4.4) + enclosure walls (Y: 4.4..9.8)
		arena._add_box(parent, "2F_%s_SniperSpawnFloor" % tn, Vector3(s * 28.0, 4.15, s * -20.55), Vector3(11.2, 0.5, 9.9), mat_cobble)
		arena._add_box(parent, "2F_%s_SniperSpawnFrontW" % tn, Vector3(s * 22.0, 7.1, s * -20.55), Vector3(0.8, 5.4, 9.9), mat_stone)
		arena._add_box(parent, "2F_%s_SniperSpawnBackW" % tn, Vector3(s * 34.0, 7.1, s * -20.55), Vector3(0.8, 5.4, 9.9), mat_stone)

		# Upper 2nd-floor landings (100% disjoint from each other and perimeter walls!)
		arena._add_box(parent, "2F_%s_TopRampLanding" % tn, Vector3(s * 53.75, 4.15, s * 8.25), Vector3(16.5, 0.5, 12.5), mat_metal)
		arena._add_box(parent, "2F_%s_TopLiftDeck" % tn, Vector3(s * 42.0, 4.15, s * 19.25), Vector3(16.0, 0.5, 9.5), mat_metal)
		arena._add_box(parent, "2F_%s_TopLiftBack" % tn, Vector3(s * 59.25, 4.15, s * 19.25), Vector3(5.5, 0.5, 9.5), mat_metal)
		arena._add_box(parent, "2F_%s_TopSpiralRoom" % tn, Vector3(s * 37.5, 4.15, s * -2.9), Vector3(7.0, 0.5, 17.8), mat_metal)

		# --- E. TWO-FLIGHT SPIRAL RAMP DOWN TO BASEMENT (Y = +4.4m -> -0.4m -> -5.2m) ---
		var sp1_rot: float = -23.5 if s > 0.0 else 23.5
		arena._add_box(parent, "2F_%s_SpiralF1" % tn, Vector3(s * 45.0, 1.85, s * -4.0), Vector3(11.6, 0.48, 4.0), mat_ramp, Vector3(0.0, 0.0, sp1_rot))
		arena._add_box(parent, "2F_%s_SpiralMid" % tn, Vector3(s * 56.0, -0.65, s * -6.9), Vector3(12.0, 0.5, 9.8), mat_metal)
		var sp2_rot: float = 23.5 if s > 0.0 else -23.5
		arena._add_box(parent, "2F_%s_SpiralF2" % tn, Vector3(s * 45.0, -2.95, s * -9.5), Vector3(11.6, 0.48, 4.0), mat_ramp, Vector3(0.0, 0.0, sp2_rot))
		# North wall of Spiral shaft cleanly seated between SpiralDividerWall (35.8) and BackWall (62.0)
		arena._add_box(parent, "2F_%s_SpiralWallN" % tn, Vector3(s * 48.9, 4.85, s * -12.2), Vector3(26.2, 9.9, 0.8), mat_stone)

		# --- F. UNDERGROUND BASEMENT & DUAL-ENTRY FLAG ROOM (TIER 3: Y = -5.2m) ---
		# Basement Floor strictly between BaseFrontWall (35.5), BackWall (62.0), SideWallFlag (-25.5), SideWallRamp (+24.0)
		arena._add_box(parent, "2F_%s_BasementFloor" % tn, Vector3(s * 48.75, -5.7, s * -0.75), Vector3(26.5, 1.0, 49.5), mat_cobble)
		# Flag divider walls (strictly Y: -5.2..-0.7, cleanly below FlagRoomRoof underside -0.7!)
		arena._add_box(parent, "2F_%s_FlagDividerMid" % tn, Vector3(s * 49.0, -2.95, s * -14.5), Vector3(8.0, 4.5, 1.0), mat_stone)
		arena._add_box(parent, "2F_%s_FlagDividerOut" % tn, Vector3(s * 37.5, -2.95, s * -14.5), Vector3(4.0, 4.5, 1.0), mat_stone)
		arena._add_box(parent, "2F_%s_FlagDividerFar" % tn, Vector3(s * 60.25, -2.95, s * -14.5), Vector3(3.5, 4.5, 1.0), mat_stone)
		arena._add_box(parent, "2F_%s_FlagRoomRoof" % tn, Vector3(s * 48.75, -0.4, s * -19.05), Vector3(26.5, 0.6, 12.9), mat_stone)

		# --- G. FORT PERIMETER CONTAINMENT WALLS (Strictly Y: -6.2..+9.8, disjoint from roofs & each other!) ---
		arena._add_box(parent, "2F_%s_BackWall" % tn, Vector3(s * 62.5, 1.8, s * -0.75), Vector3(1.0, 16.0, 49.5), mat_stone)
		arena._add_box(parent, "2F_%s_SideWallRamp" % tn, Vector3(s * 42.25, 1.8, s * 24.5), Vector3(41.5, 16.0, 1.0), mat_stone)
		arena._add_box(parent, "2F_%s_SideWallFlag" % tn, Vector3(s * 42.25, 1.8, s * -26.0), Vector3(41.5, 16.0, 1.0), mat_stone)
		arena._add_box(parent, "2F_%s_BaseFrontWall" % tn, Vector3(s * 35.0, -2.9, s * -0.75), Vector3(1.0, 4.6, 49.5), mat_stone)

		# --- H. HISTORIC ARCHITECTURAL DETAIL & FULL BRIGHT INTERIOR LIGHTING (ZERO DARK SPOTS!) ---
		if not is_headless:
			# Team banner trims offset 0.04m off surfaces so they never Z-fight
			arena._add_visual_box(parent, Vector3(s * 15.32, 4.46, 0.0), Vector3(0.22, 0.22, 29.6), trim_mat)
			arena._add_visual_box(parent, Vector3(s * 17.5, 4.45, 0.0), Vector3(2.8, 0.08, 2.8), trim_mat)
			arena._add_visual_box(parent, Vector3(s * 61.82, -2.6, s * -20.5), Vector3(0.20, 0.42, 9.6), trim_mat)

			# Castle battlement merlons seated cleanly ON TOP OF roof (Y = 10.6..12.0)
			for mz in [-14.0, -10.5, -7.0, -3.5, 0.0, 3.5, 7.0, 10.5, 14.0]:
				arena._add_visual_box(parent, Vector3(s * 22.0, 11.3, mz), Vector3(1.0, 1.4, 1.7), mat_stone)

			# Overhead timber lintel beam spanning the front gate (above head height, Y = 3.55..3.9)
			arena._add_visual_box(parent, Vector3(s * 16.5, 3.72, 0.0), Vector3(1.12, 0.34, 8.4), mat_timber)

			# Interior timber ceiling rafters cleanly below roof underside (Y = 9.25..9.78)
			for rx in [25.0, 31.0, 39.0, 46.0]:
				arena._add_visual_box(parent, Vector3(s * rx, 9.52, 0.0), Vector3(0.50, 0.52, 29.0), mat_timber)

			# --- COMPREHENSIVE INTERIOR LANTERN LIGHTING (EVERY ROOM BRIGHT & READABLE!) ---
			var warm_torch := Color(1.0, 0.87, 0.68)
			var warm_cream := Color(1.0, 0.94, 0.84)
			var daylight_fill := Color(0.96, 0.97, 1.0)

			# 1. Sewer Tunnel Mouth, Mid-Tunnel & Water-Stairs Top Landing
			_add_lantern(arena, parent, Vector3(s * 11.5, -0.95, s * -10.0), warm_torch, 4.4, 18.0, mat_lamp, mat_dark)
			_add_lantern(arena, parent, Vector3(s * 21.5, -0.95, s * -10.0), warm_torch, 4.6, 18.0, mat_lamp, mat_dark)
			_add_lantern(arena, parent, Vector3(s * 31.5, 3.45, s * -10.0), warm_torch, 4.8, 20.0, mat_lamp, mat_dark)

			# 2. 1st-Floor Lobby (Under-Grate daylight shaft + South Lobby lantern)
			_add_lantern(arena, parent, Vector3(s * 24.5, 3.55, 0.0), daylight_fill, 5.2, 24.0, mat_lamp, mat_dark)
			_add_lantern(arena, parent, Vector3(s * 26.5, 3.55, s * 10.0), warm_torch, 4.5, 20.0, mat_lamp, mat_dark)

			# 3. Battlement Capture Zone (team accent light)
			_add_lantern(arena, parent, Vector3(s * 17.5, 7.6, 0.0), tcol.lerp(Color.WHITE, 0.35), 4.6, 20.0, trim_mat, mat_dark)

			# 4. Main Spawn & Sniper Spawn Rooms
			_add_lantern(arena, parent, Vector3(s * 28.0, 8.6, s * 19.8), warm_cream, 4.8, 22.0, mat_lamp, mat_dark)
			_add_lantern(arena, parent, Vector3(s * 28.0, 8.6, s * -20.5), warm_cream, 4.8, 22.0, mat_lamp, mat_dark)

			# 5. Main Ramp Room & Top Lift Hall
			_add_lantern(arena, parent, Vector3(s * 41.0, 8.4, s * 10.5), warm_cream, 5.4, 26.0, mat_lamp, mat_dark)
			_add_lantern(arena, parent, Vector3(s * 43.0, 8.4, s * 19.0), warm_torch, 4.6, 22.0, mat_lamp, mat_dark)
			_add_lantern(arena, parent, Vector3(s * 54.0, 8.4, s * 8.5), warm_torch, 4.4, 20.0, mat_lamp, mat_dark)

			# 6. Spiral Ramp (Top Entry, Mid-Landing & Basement Foot)
			_add_lantern(arena, parent, Vector3(s * 38.5, 8.4, s * -4.0), warm_torch, 4.6, 20.0, mat_lamp, mat_dark)
			_add_lantern(arena, parent, Vector3(s * 53.5, 3.2, s * -7.0), warm_torch, 5.0, 22.0, mat_lamp, mat_dark)
			_add_lantern(arena, parent, Vector3(s * 43.0, -1.6, s * -9.0), warm_torch, 5.0, 22.0, mat_lamp, mat_dark)

			# 7. Basement Hall, Back Lift Shaft & Dual-Entry Flag Vault
			_add_lantern(arena, parent, Vector3(s * 52.0, -1.2, s * 10.0), warm_cream, 5.2, 26.0, mat_lamp, mat_dark)
			_add_lantern(arena, parent, Vector3(s * 53.0, -1.2, s * -3.0), warm_torch, 4.6, 22.0, mat_lamp, mat_dark)
			_add_lantern(arena, parent, Vector3(s * 54.5, -1.2, s * -20.5), tcol.lerp(Color.WHITE, 0.25), 5.6, 24.0, trim_mat, mat_dark)
			_add_lantern(arena, parent, Vector3(s * 43.0, -1.2, s * -20.5), warm_torch, 4.6, 20.0, mat_lamp, mat_dark)

		# --- I. CTF OBJECTIVES (BATTLEMENT CAPTURE PAD + BASEMENT FLAG) ---
		arena.capture_zones[team_id] = Vector3(s * 17.5, 4.45, 0.0)

		var flag := CtfFlag.new()
		flag.name = "2F_Flag_%s" % tn
		arena.add_child(flag)
		flag.setup(team_id, Vector3(s * 54.5, -5.15, s * -21.0))
		arena.flags.append(flag)

		# --- J. JUMP PADS (COURTYARD -> BATTLEMENT & BASEMENT BACK LIFT -> TOP LIFT!) ---
		var lift_pad := JumpPad.new()
		lift_pad.name = "2F_%s_BackLift" % tn
		arena.add_child(lift_pad)
		lift_pad.setup(Vector3(s * 53.0, -5.2, s * 17.5), Vector3(s * 47.0, 4.6, s * 17.5), 1.6)
		arena.jump_pads.append(lift_pad)
		jp_idx += 1

		for jz in [-10.0, 10.0]:
			var pad := JumpPad.new()
			pad.name = "2F_%s_YardPad_%d" % [tn, jp_idx]
			arena.add_child(pad)
			pad.setup(Vector3(s * 10.4, 0.0, s * jz), Vector3(s * 17.5, 4.6, s * jz * 0.72), 2.6)
			arena.jump_pads.append(pad)
			jp_idx += 1

		# --- K. RESUPPLY PICKUPS (MAIN SPAWN, SNIPER SPAWN, BASEMENT RESUPPLY) ---
		for pk in [
			{"pos": Vector3(s * 28.0, 4.85, s * 19.0), "kind": PickupItem.PickupKind.MEGA_HEALTH},
			{"pos": Vector3(s * 25.0, 4.85, s * 19.0), "kind": PickupItem.PickupKind.ARMOR},
			{"pos": Vector3(s * 28.0, 4.85, s * -19.5), "kind": PickupItem.PickupKind.ARMOR},
			{"pos": Vector3(s * 56.0, -4.75, s * 6.0), "kind": PickupItem.PickupKind.MEGA_HEALTH},
			{"pos": Vector3(s * 56.0, -4.75, s * 10.0), "kind": PickupItem.PickupKind.ARMOR},
		]:
			var item := PickupItem.new()
			item.name = "2F_Pickup_%d" % pickup_idx
			arena.add_child(item)
			item.setup(pickup_idx, pk["pos"] as Vector3, int(pk["kind"]))
			arena.pickups.append(item)
			pickup_idx += 1

		# --- L. TEAM SPAWNS (MAIN RESPAWN + SNIPER RESPAWN, FACING TOWARD ACTION) ---
		var face_yard: float = -PI * 0.5 if s < 0.0 else PI * 0.5
		var t_spawns: Array = arena.team_spawn_points[team_id]
		for sp_pos in [
			Vector3(s * 26.5, 4.55, s * 21.0),
			Vector3(s * 30.5, 4.55, s * 21.0),
			Vector3(s * 26.5, 4.55, s * -21.0),
			Vector3(s * 30.5, 4.55, s * -21.0),
			Vector3(s * 24.0, 0.15, s * 5.5),
		]:
			var xf := Transform3D(Basis(Vector3.UP, face_yard), sp_pos)
			t_spawns.append(xf)
			arena.spawn_points.append(xf)

		# --- M. OFF-MESH NAVIGATION LINKS (DROPS FROM BATTLEMENT, GRATE & TOP LIFT) ---
		for link_pair in [
			[Vector3(s * 16.0, 4.45, 0.0), Vector3(s * 11.5, 0.1, 0.0)],
			[Vector3(s * 22.0, 4.45, 0.0), Vector3(s * 25.0, 0.1, 0.0)],
			[Vector3(s * 48.0, 4.45, s * 17.5), Vector3(s * 53.0, -5.1, s * 14.0)],
		]:
			var dl := NavigationLink3D.new()
			dl.start_position = link_pair[0] as Vector3
			dl.end_position = link_pair[1] as Vector3
			dl.bidirectional = false
			dl.enter_cost = 0.35
			arena.add_child(dl)
			arena.off_mesh_links.append(dl)

	# Off-mesh NavLinks for all Jump Pads (including both Back Lifts & Courtyard Pads!)
	for i in range(arena.jump_pads.size()):
		var pad: JumpPad = arena.jump_pads[i]
		var link := NavigationLink3D.new()
		link.name = "2F_JumpPadLink_%d" % i
		link.start_position = pad.position + Vector3(0.0, 0.15, 0.0)
		link.end_position = pad.target_point
		link.bidirectional = false
		link.enter_cost = 0.4
		arena.add_child(link)
		arena.off_mesh_links.append(link)

	# Scenic Intermission / Lobby Overview Camera overlooking sunlit Bridge, Turquoise Moat & Canyon Cliffs!
	var cam_eye := Vector3(-11.5, 11.8, 14.5)
	arena.intermission_camera_xform = Transform3D(
		Basis.looking_at((Vector3(0.0, 2.2, 0.0) - cam_eye).normalized(), Vector3.UP),
		cam_eye
	)

static func _add_lantern(
	arena: ArenaBuilder,
	parent: Node3D,
	pos: Vector3,
	color: Color,
	energy: float,
	light_range: float,
	mat_glow: Material,
	mat_frame: Material
) -> void:
	arena._add_visual_box(parent, pos + Vector3(0.0, 0.24, 0.0), Vector3(0.46, 0.14, 0.46), mat_frame)
	arena._add_visual_box(parent, pos, Vector3(0.32, 0.36, 0.32), mat_glow)
	arena._add_visual_box(parent, pos + Vector3(0.0, -0.22, 0.0), Vector3(0.42, 0.08, 0.42), mat_frame)

	var omni := OmniLight3D.new()
	omni.position = pos + Vector3(0.0, -0.28, 0.0)
	omni.light_color = color
	omni.light_energy = energy
	omni.light_volumetric_fog_energy = 0.9
	omni.omni_range = light_range
	omni.omni_attenuation = 1.25
	omni.shadow_enabled = false
	arena.add_child(omni)

static func _build_outdoor_canyon_scenery(
	arena: ArenaBuilder,
	parent: Node3D,
	mat_cliff: Material,
	mat_stone: Material,
	mat_dark: Material,
	is_headless: bool
) -> void:
	var has_3d_cliffs: bool = (not is_headless) and ExternalModelLoader.has_model("cliff_xl_14")

	# Solid boundary strictly BEHIND 2F_YardWallN/S (Z: +-17.0..+-21.0, disjoint from yard wall!)
	for sz in [-1.0, 1.0]:
		var side_tag: String = "N" if sz < 0.0 else "S"
		if has_3d_cliffs:
			arena._add_collider_box(parent, "2F_CliffBase_%s" % side_tag, Vector3(0.0, 5.0, sz * 19.0), Vector3(33.0, 18.0, 4.0))
		else:
			arena._add_box(parent, "2F_CliffBase_%s" % side_tag, Vector3(0.0, 5.0, sz * 21.0), Vector3(33.0, 18.0, 8.0), mat_cliff)

		if is_headless:
			continue

		# Stone wall coping cap & merlons seated cleanly ON TOP of 2F_YardWall (Y = 3.6..4.7)
		arena._add_visual_box(parent, Vector3(0.0, 3.71, sz * 16.5), Vector3(32.8, 0.22, 1.18), mat_dark)
		for cx in [-12.0, -8.0, -4.0, 0.0, 4.0, 8.0, 12.0]:
			arena._add_visual_box(parent, Vector3(cx, 4.27, sz * 16.5), Vector3(1.8, 0.9, 1.05), mat_stone)

		if has_3d_cliffs:
			var yaw_face: float = 0.0 if sz < 0.0 else 180.0
			# Every 3D cliff placed strictly OUTSIDE Z = +-17.5 (courtyard) AND Z = +-27.0 (forts)
			# so ZERO rocks can ever protrude into playable rooms or courtyard!
			ExternalModelLoader.spawn_model(parent, "cliff_xl_06", Vector3(0.0, 0.5, sz * 22.8), Vector3(0.0, yaw_face, 0.0), Vector3(1.15, 2.2, 1.15))
			ExternalModelLoader.spawn_model(parent, "cliff_red", Vector3(-9.5, 1.6, sz * 25.0), Vector3(0.0, yaw_face, 0.0), Vector3(1.1, 2.0, 1.1))
			ExternalModelLoader.spawn_model(parent, "cliff_red", Vector3(9.5, 1.6, sz * 25.0), Vector3(0.0, yaw_face, 0.0), Vector3(1.1, 2.0, 1.1))
			# Towering distant desert canyon cliffs framing the sky cleanly beyond Z = +-30m
			ExternalModelLoader.spawn_model(parent, "cliff_xl_14", Vector3(-18.0, -4.0, sz * 40.0), Vector3(0.0, yaw_face, 0.0), Vector3(1.6, 2.0, 1.2))
			ExternalModelLoader.spawn_model(parent, "cliff_xl_14", Vector3(18.0, -4.0, sz * 40.0), Vector3(0.0, yaw_face, 0.0), Vector3(1.6, 2.1, 1.2))
			ExternalModelLoader.spawn_model(parent, "cliff_xl_14", Vector3(0.0, -3.5, sz * 52.0), Vector3(0.0, yaw_face + 180.0, 0.0), Vector3(2.4, 2.6, 1.6))
			# 3D photogrammetry stone ruins strictly behind the outer face of the courtyard wall (Z = +-18.0)
			ExternalModelLoader.spawn_model(parent, "castle_wall_b", Vector3(-10.5, 3.6, sz * 18.2), Vector3(0.0, yaw_face, 0.0), Vector3(1.25, 1.25, 1.25))
			ExternalModelLoader.spawn_model(parent, "castle_wall_b", Vector3(10.5, 3.6, sz * 18.2), Vector3(0.0, yaw_face, 0.0), Vector3(1.25, 1.25, 1.25))
		else:
			# Procedural fallback: sculpted sunlit canyon mesa tiers cleanly outside Z = +-26m
			arena._add_visual_box(parent, Vector3(-11.0, 12.0, sz * 33.5), Vector3(22.0, 22.0, 10.0), mat_cliff)
			arena._add_visual_box(parent, Vector3(11.0, 13.5, sz * 34.5), Vector3(22.0, 25.0, 10.0), mat_cliff)
			arena._add_visual_box(parent, Vector3(0.0, 16.5, sz * 44.0), Vector3(44.0, 28.0, 12.0), mat_cliff)

	if not is_headless:
		if has_3d_cliffs:
			# Dramatic Monument-Valley style Quixel desert cliff skyline well behind both forts (X = +-94m!)
			for sx in [-1.0, 1.0]:
				var h_yaw: float = -90.0 if sx > 0.0 else 90.0
				ExternalModelLoader.spawn_model(parent, "cliff_xl_14", Vector3(sx * 94.0, -5.0, -28.0), Vector3(0.0, h_yaw, 0.0), Vector3(2.2, 2.8, 1.6))
				ExternalModelLoader.spawn_model(parent, "cliff_xl_14", Vector3(sx * 94.0, -5.0, 28.0), Vector3(0.0, h_yaw, 0.0), Vector3(2.2, 2.9, 1.6))
				ExternalModelLoader.spawn_model(parent, "cliff_xl_14", Vector3(sx * 112.0, -4.0, 0.0), Vector3(0.0, h_yaw, 0.0), Vector3(3.0, 3.4, 2.0))
		else:
			for sx in [-1.0, 1.0]:
				arena._add_visual_box(parent, Vector3(sx * 86.0, 12.0, -20.0), Vector3(20.0, 34.0, 38.0), mat_cliff)
				arena._add_visual_box(parent, Vector3(sx * 86.0, 14.0, 22.0), Vector3(20.0, 38.0, 38.0), mat_cliff)
				arena._add_visual_box(parent, Vector3(sx * 104.0, 20.0, 0.0), Vector3(20.0, 46.0, 110.0), mat_cliff)

		# Broad sunlit canyon valley ground below the entire map (Y = -8.2m, clear of Basement bottom -6.2m!)
		arena._add_visual_box(parent, Vector3(0.0, -8.7, 0.0), Vector3(260.0, 1.0, 180.0), mat_cliff)
