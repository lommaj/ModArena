class_name TwoFortBuilder
extends RefCounted

# Clean-room MIT 2026 PBR recreation of the classic 2Fort CTF fortress layout ("2Fort Classic").
# Bright golden-hour outdoor canyon valley setting with historic dressed stone fortresses,
# cobblestone yards, weathered timber covered bridge, shimmering turquoise river moat,
# open skylights, warm interior lantern lighting, and 100% watertight multi-tier geometry.
#
# Full 180-degree rotational symmetry (Red West <-> Blue East):
# - Central covered timber Bridge over a sunken turquoise Water Moat
# - Watertight Underground Sewer Water-Tunnels & Water-Stairs flanking into each fort's 1st-floor lobby
# - Elevated Sniper Battlements with Capture Pads, Sniper Spawn, and sunlit open 2nd-floor Grate drop
# - Wide Main Ramp Room connecting 1st Floor -> 2nd Floor Main Respawn & Upper Hall
# - Two routes to the Underground Basement: 2-flight Spiral Ramp + Back Vertical Lift Shaft (JumpPad)
# - Dual-entry Basement Flag Room with warm & team lighting, resupply alcoves, and full NavMesh links.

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
	# ==========================================================================
	# Moat walkable cobblestone bed at Y = -3.6m (spans X: -8.0..+8.0, Z: -17.0..+17.0)
	arena._add_box(parent, "2F_MoatFloor", Vector3(0.0, -4.1, 0.0), Vector3(16.0, 1.0, 34.0), mat_cobble)
	if not is_headless:
		arena._add_visual_box(parent, Vector3(0.0, -2.55, 0.0), Vector3(13.8, 0.08, 32.4), mat_water)

	# Low historic stone courtyard perimeter walls (top at Y = +3.6m so the sky & canyon cliffs shine above!)
	arena._add_box(parent, "2F_YardWallN", Vector3(0.0, -0.25, -16.5), Vector3(33.0, 7.7, 1.0), mat_stone)
	arena._add_box(parent, "2F_YardWallS", Vector3(0.0, -0.25, 16.5), Vector3(33.0, 7.7, 1.0), mat_stone)

	# Sunlit stepped canyon mesa cliffs framing the open-sky courtyard (both scenic AND solid boundary!)
	_build_outdoor_canyon_scenery(arena, parent, mat_cliff, mat_stone, mat_dark, is_headless)

	# Iconic Covered Central Timber Bridge (X: -12.5..+12.5, Z: -3.0..+3.0, top at Y = 0.0m)
	arena._add_box(parent, "2F_BridgeDeck", Vector3(0.0, -0.25, 0.0), Vector3(25.0, 0.5, 6.0), mat_timber)
	# Bridge roof canopy (flat walkable top at Y = 4.35m for crisp conc-jumping / rocket-jumping!)
	arena._add_box(parent, "2F_BridgeRoof", Vector3(0.0, 4.12, 0.0), Vector3(15.2, 0.46, 5.4), mat_timber)
	for bx in [-6.4, 0.0, 6.4]:
		for bz in [-2.4, 2.4]:
			arena._add_box(parent, "2F_BridgePost_%d_%d" % [int(bx), int(bz)], Vector3(bx, 1.95, bz), Vector3(0.45, 3.9, 0.45), mat_timber)

	# Bridge visual stonework piers, pitched roof fascia, side railings & warm hanging lanterns
	if not is_headless:
		for bx in [-5.8, 5.8]:
			arena._add_visual_box(parent, Vector3(bx, -2.1, 0.0), Vector3(1.1, 3.4, 5.6), mat_stone)
		arena._add_visual_box(parent, Vector3(0.0, 4.55, 0.0), Vector3(15.6, 0.36, 1.2), mat_dark)
		arena._add_visual_box(parent, Vector3(0.0, 4.38, -1.65), Vector3(15.4, 0.18, 2.3), mat_timber, Vector3(12.0, 0.0, 0.0))
		arena._add_visual_box(parent, Vector3(0.0, 4.38, 1.65), Vector3(15.4, 0.18, 2.3), mat_timber, Vector3(-12.0, 0.0, 0.0))
		_add_lantern(arena, parent, Vector3(-4.2, 3.65, 0.0), Color(1.0, 0.88, 0.68), 3.4, 16.0, mat_lamp, mat_dark)
		_add_lantern(arena, parent, Vector3(4.2, 3.65, 0.0), Color(1.0, 0.88, 0.68), 3.4, 16.0, mat_lamp, mat_dark)

	var pickup_idx: int = 0
	var jp_idx: int = 0

	# ==========================================================================
	# 2. 180-DEGREE ROTATIONALLY SYMMETRIC RED (West, s=-1) & BLUE (East, s=+1) FORTS
	# ==========================================================================
	for team_id in [GameConstants.TeamId.RED, GameConstants.TeamId.BLUE]:
		var s: float = -1.0 if team_id == GameConstants.TeamId.RED else 1.0
		var tn: String = "Red" if team_id == GameConstants.TeamId.RED else "Blue"
		var trim_mat: StandardMaterial3D = mat_red if team_id == GameConstants.TeamId.RED else mat_blue
		var tcol: Color = GameConstants.get_team_color(team_id)

		# Local-to-world convention: (lx, y, lz) -> Vector3(s * lx, y, s * lz)
		# lx > 0 goes deeper into the fort; lz > 0 is Ramp/MainSpawn/Lift side; lz < 0 is Sniper/Sewer/Flag side.

		# --- A. FRONT YARD & WATERTIGHT UNDERGROUND SEWER WATER TUNNEL ---
		# Front Yard cobble deck (lx: 6.5..16.5, lz: -16..+16, top Y = 0.0m)
		arena._add_box(parent, "2F_%s_Yard" % tn, Vector3(s * 11.5, -0.3, 0.0), Vector3(10.0, 0.6, 32.0), mat_cobble)
		# Moat retaining wall beneath yard (clean stone tunnel opening at lz: -12.5..-7.5!)
		arena._add_box(parent, "2F_%s_MoatWallA" % tn, Vector3(s * 6.8, -1.95, s * 4.5), Vector3(0.6, 3.3, 23.0), mat_stone)
		arena._add_box(parent, "2F_%s_MoatWallB" % tn, Vector3(s * 6.8, -1.95, s * -14.25), Vector3(0.6, 3.3, 3.5), mat_stone)

		# Sewer Water Tunnel floor (lx: 6.5..26.0, lz: -13.0..-7.0, top Y = -3.6m)
		arena._add_box(parent, "2F_%s_SewerFloor" % tn, Vector3(s * 16.25, -4.1, s * -10.0), Vector3(19.5, 1.0, 6.0), mat_cobble)
		# Full-length Sewer side walls spanning all the way past the top of Water-Stairs (lx: 6.5..35.0)
		arena._add_box(parent, "2F_%s_SewerWallL" % tn, Vector3(s * 20.75, -2.05, s * -12.8), Vector3(28.5, 4.1, 0.6), mat_stone)
		arena._add_box(parent, "2F_%s_SewerWallR" % tn, Vector3(s * 20.75, -2.05, s * -7.2), Vector3(28.5, 4.1, 0.6), mat_stone)
		# Solid Sewer end-cap wall beneath the Water-Stairs top landing (seals underground cavity 100%)
		arena._add_box(parent, "2F_%s_SewerEndWall" % tn, Vector3(s * 34.8, -2.05, s * -10.0), Vector3(0.8, 4.1, 6.2), mat_stone)

		# Water-Stairs Ramp rising flush from SewerFloor (lx=23.5, Y=-3.6) to WaterStairsTop (lx=32.5, Y=0.0)
		var sewer_rot: float = 21.8 if s > 0.0 else -21.8
		arena._add_box(parent, "2F_%s_WaterStairs" % tn, Vector3(s * 28.0, -2.07, s * -10.0), Vector3(10.2, 0.5, 5.2), mat_ramp, Vector3(0.0, 0.0, sewer_rot))

		# --- B. HISTORIC FORT FACADE, SNIPER BATTLEMENT & SKYLIGHT ROOFLINE (TIER 2: Y = 4.4m) ---
		# Front stone fortress wall below battlement (lx = 16.5, wide central gate lz: -4.2..+4.2)
		arena._add_box(parent, "2F_%s_FrontWallN" % tn, Vector3(s * 16.5, 2.2, s * -10.1), Vector3(1.0, 4.4, 11.8), mat_stone)
		arena._add_box(parent, "2F_%s_FrontWallS" % tn, Vector3(s * 16.5, 2.2, s * 10.1), Vector3(1.0, 4.4, 11.8), mat_stone)
		# Upper Battlement Sniper Deck (lx: 15.5..21.5, lz: -16..+16, top Y = 4.4m)
		arena._add_box(parent, "2F_%s_Battlement" % tn, Vector3(s * 18.5, 4.15, 0.0), Vector3(6.0, 0.5, 32.0), mat_cobble)
		# Waist-high stone Sniper Parapets along front edge (leaves center open for Capture Pad & drop!)
		arena._add_box(parent, "2F_%s_ParapetN" % tn, Vector3(s * 15.7, 4.92, s * -9.2), Vector3(0.60, 1.05, 10.6), mat_stone)
		arena._add_box(parent, "2F_%s_ParapetS" % tn, Vector3(s * 15.7, 4.92, s * 9.2), Vector3(0.60, 1.05, 10.6), mat_stone)
		# Battlement side parapet walls tying cleanly into Spawn Rooms at lz = +-16.0
		arena._add_box(parent, "2F_%s_BatSideN" % tn, Vector3(s * 18.75, 7.3, s * -16.0), Vector3(6.5, 5.8, 0.8), mat_stone)
		arena._add_box(parent, "2F_%s_BatSideS" % tn, Vector3(s * 18.75, 7.3, s * 16.0), Vector3(6.5, 5.8, 0.8), mat_stone)

		# Upper Fortress Roof split to leave REAL sunlit outdoor skylights over the Grate & Ramp Room!
		# North wing roof (lx: 21.5..63.0, lz: -26.5..-4.5)
		arena._add_box(parent, "2F_%s_RoofN" % tn, Vector3(s * 42.25, 10.2, s * -15.5), Vector3(41.5, 0.8, 22.0), mat_stone)
		# South-West roof over Main Spawn & Front Lobby (lx: 21.5..35.0, lz: +4.5..+25.0)
		arena._add_box(parent, "2F_%s_RoofSW" % tn, Vector3(s * 28.25, 10.2, s * 14.75), Vector3(13.5, 0.8, 20.5), mat_stone)
		# South-East roof behind Ramp Room skylight (lx: 48.0..63.0, lz: +4.5..+25.0)
		arena._add_box(parent, "2F_%s_RoofSE" % tn, Vector3(s * 55.5, 10.2, s * 14.75), Vector3(15.0, 0.8, 20.5), mat_stone)
		# Center bridge roof strip between Grate skylight & Ramp skylight (lx: 28.5..63.0, lz: -4.5..+4.5)
		arena._add_box(parent, "2F_%s_RoofMid" % tn, Vector3(s * 45.75, 10.2, 0.0), Vector3(34.5, 0.8, 9.0), mat_stone)
		# Strip above South Spawn outer edge (lx: 35.0..48.0, lz: +15.5..+25.0)
		arena._add_box(parent, "2F_%s_RoofLiftTop" % tn, Vector3(s * 41.5, 10.2, s * 20.25), Vector3(13.0, 0.8, 9.5), mat_stone)

		# --- C. WATERTIGHT 1ST FLOOR LOBBY, WATER-STAIRS LANDING & RAMP ROOM (TIER 1: Y = 0.0m) ---
		# 1st Floor Slab fully sealing lx: 16.0..35.5, lz: -16.0..+16.0 around the Water-Stairs cutout (lx: 24.0..32.2, lz: -12.5..-7.5)
		arena._add_box(parent, "2F_%s_Floor1A" % tn, Vector3(s * 25.75, -0.3, s * 4.25), Vector3(19.5, 0.6, 23.5), mat_cobble)
		arena._add_box(parent, "2F_%s_Floor1B" % tn, Vector3(s * 20.1, -0.3, s * -11.75), Vector3(8.2, 0.6, 8.5), mat_cobble)
		arena._add_box(parent, "2F_%s_Floor1C" % tn, Vector3(s * 29.75, -0.3, s * -14.25), Vector3(11.5, 0.6, 3.5), mat_cobble)
		# Solid landing slab directly at the top of Water-Stairs (completely eliminates the old fall-through hole!)
		arena._add_box(parent, "2F_%s_WaterStairsTop" % tn, Vector3(s * 33.85, -0.3, s * -10.0), Vector3(3.3, 0.6, 5.6), mat_cobble)

		# 1st-Floor Lobby side & back enclosure walls (prevents walking under Spawn Rooms or into Spiral pit!)
		arena._add_box(parent, "2F_%s_LobbyWallN" % tn, Vector3(s * 26.0, 2.2, s * -16.0), Vector3(19.5, 4.4, 0.8), mat_stone)
		arena._add_box(parent, "2F_%s_LobbyWallS" % tn, Vector3(s * 26.0, 2.2, s * 16.0), Vector3(19.5, 4.4, 0.8), mat_stone)
		arena._add_box(parent, "2F_%s_SpiralDividerWall" % tn, Vector3(s * 35.4, 2.2, s * -8.25), Vector3(0.8, 4.4, 16.5), mat_stone)

		# Ramp Room Ground Floor (lx: 34.0..50.0, lz: 0.0..+24.5, top Y = 0.0m — seals flush to SideWallRamp!)
		arena._add_box(parent, "2F_%s_RampRoomFloor" % tn, Vector3(s * 42.0, -0.3, s * 12.25), Vector3(16.0, 0.6, 24.5), mat_cobble)
		# Dividing walls cleanly enclosing Ramp Room against the Spiral shaft (lz=0) and Back Lift shaft (lx=50)
		arena._add_box(parent, "2F_%s_RampSpiralWall" % tn, Vector3(s * 42.5, 2.2, 0.0), Vector3(15.0, 4.4, 0.8), mat_stone)
		arena._add_box(parent, "2F_%s_RampBackWall" % tn, Vector3(s * 50.0, 2.2, s * 12.25), Vector3(0.8, 4.4, 24.5), mat_stone)

		# Wide Main Fort Ramp (climbs flush from RampRoomFloor lx=36.0, Y=0.0 up to 2nd Floor lx=46.5, Y=4.4 at lz=+11.5)
		var main_ramp_rot: float = 23.0 if s > 0.0 else -23.0
		arena._add_box(parent, "2F_%s_MainRamp" % tn, Vector3(s * 41.2, 1.98, s * 11.5), Vector3(11.4, 0.5, 5.4), mat_ramp, Vector3(0.0, 0.0, main_ramp_rot))

		# --- D. 2ND FLOOR WALKWAYS, GRATE CUTOUT, MAIN SPAWN & SNIPER SPAWN (TIER 2: Y = 4.4m) ---
		# 2nd Floor Walkways framing the iconic sunlit Grate drop shaft (cutout at lx: 21.5..27.5, lz: -3.5..+3.5)
		arena._add_box(parent, "2F_%s_Floor2N" % tn, Vector3(s * 27.75, 4.15, s * -9.75), Vector3(12.5, 0.5, 12.5), mat_metal)
		arena._add_box(parent, "2F_%s_Floor2S" % tn, Vector3(s * 27.75, 4.15, s * 9.75), Vector3(12.5, 0.5, 12.5), mat_metal)
		arena._add_box(parent, "2F_%s_Floor2Back" % tn, Vector3(s * 30.75, 4.15, 0.0), Vector3(6.5, 0.5, 7.0), mat_metal)

		# Main Spawn & Resupply Room floor (lx: 22..34, lz: +16..+24.5, top Y = 4.4m) + enclosure walls
		arena._add_box(parent, "2F_%s_MainSpawnFloor" % tn, Vector3(s * 28.0, 4.15, s * 20.25), Vector3(12.0, 0.5, 8.5), mat_cobble)
		arena._add_box(parent, "2F_%s_MainSpawnFrontW" % tn, Vector3(s * 22.0, 7.3, s * 20.25), Vector3(0.8, 5.8, 8.5), mat_stone)

		# Sniper Spawn Room floor (lx: 22..34, lz: -26.0..-16.0, top Y = 4.4m) + enclosure walls
		arena._add_box(parent, "2F_%s_SniperSpawnFloor" % tn, Vector3(s * 28.0, 4.15, s * -21.0), Vector3(12.0, 0.5, 10.0), mat_cobble)
		arena._add_box(parent, "2F_%s_SniperSpawnFrontW" % tn, Vector3(s * 22.0, 7.3, s * -21.0), Vector3(0.8, 5.8, 10.0), mat_stone)
		arena._add_box(parent, "2F_%s_SniperSpawnBackW" % tn, Vector3(s * 34.0, 7.3, s * -21.0), Vector3(0.8, 5.8, 10.0), mat_stone)

		# 2nd-Floor Upper Landing at Top of Main Ramp (lx: 45.5..62.5, lz: +2.0..+14.5 — meets BackWall cleanly!)
		arena._add_box(parent, "2F_%s_TopRampLanding" % tn, Vector3(s * 54.0, 4.15, s * 8.25), Vector3(17.0, 0.5, 12.5), mat_metal)
		# Top Lift Hall walkway connecting 2nd Floor -> Top of Back Lift Shaft (lx: 34.0..50.0, lz: +14.5..+24.5)
		arena._add_box(parent, "2F_%s_TopLiftDeck" % tn, Vector3(s * 42.0, 4.15, s * 19.5), Vector3(16.0, 0.5, 10.0), mat_metal)
		# Rear ledge behind Back Lift shaft (lx: 56.5..62.5, lz: +14.5..+24.5 — leaves Back Lift lx:50..56.5 wide open!)
		arena._add_box(parent, "2F_%s_TopLiftBack" % tn, Vector3(s * 59.5, 4.15, s * 19.5), Vector3(6.0, 0.5, 10.0), mat_metal)
		# Toproom Spiral entry platform (lx: 34.0..41.0, lz: -12.0..+6.0, top Y = 4.4m)
		arena._add_box(parent, "2F_%s_TopSpiralRoom" % tn, Vector3(s * 37.5, 4.15, s * -3.0), Vector3(7.0, 0.5, 18.0), mat_metal)

		# --- E. TWO-FLIGHT SPIRAL RAMP DOWN TO BASEMENT (Y = +4.4m -> -0.4m -> -5.2m) ---
		# Flight 1: descends from Toproom Spiral (lx=39.5, Y=4.4) down to Mid-Landing (lx=50.5, Y=-0.4) at lz=-4.0
		var sp1_rot: float = -23.5 if s > 0.0 else 23.5
		arena._add_box(parent, "2F_%s_SpiralF1" % tn, Vector3(s * 45.0, 1.85, s * -4.0), Vector3(11.8, 0.5, 4.0), mat_ramp, Vector3(0.0, 0.0, sp1_rot))
		# Spiral Mid-Landing (lx: 50.0..62.5, lz: -12.0..-2.0, top Y = -0.4m — flush to BackWall!)
		arena._add_box(parent, "2F_%s_SpiralMid" % tn, Vector3(s * 56.25, -0.65, s * -7.0), Vector3(12.5, 0.5, 10.0), mat_metal)
		# Flight 2: turns 180 deg and descends from Mid-Landing (lx=50.5, Y=-0.4) to Basement (lx=39.5, Y=-5.2) at lz=-9.5
		var sp2_rot: float = 23.5 if s > 0.0 else -23.5
		arena._add_box(parent, "2F_%s_SpiralF2" % tn, Vector3(s * 45.0, -2.95, s * -9.5), Vector3(11.8, 0.5, 4.0), mat_ramp, Vector3(0.0, 0.0, sp2_rot))
		# North enclosure wall of Spiral shaft above FlagRoomRoof (prevents walking off Spiral into FlagRoomRoof space)
		arena._add_box(parent, "2F_%s_SpiralWallN" % tn, Vector3(s * 48.25, 4.9, s * -12.2), Vector3(28.5, 10.6, 0.8), mat_stone)

		# --- F. UNDERGROUND BASEMENT & DUAL-ENTRY FLAG ROOM (TIER 3: Y = -5.2m) ---
		# Main Basement Floor wall-to-wall spanning Spiral exit, Back Lift bottom, Resupply, and Flag Room!
		arena._add_box(parent, "2F_%s_BasementFloor" % tn, Vector3(s * 48.75, -5.7, s * -0.75), Vector3(28.5, 1.0, 51.5), mat_cobble)
		# Basement protective stone wall separating Basement Hall from Flag Room (lz = -14.5) with TWO classic entryways:
		# Left Way (lx: 39..45) and Right Way (lx: 53..59)!
		arena._add_box(parent, "2F_%s_FlagDividerMid" % tn, Vector3(s * 49.0, -2.8, s * -14.5), Vector3(8.0, 4.8, 1.0), mat_stone)
		arena._add_box(parent, "2F_%s_FlagDividerOut" % tn, Vector3(s * 37.0, -2.8, s * -14.5), Vector3(4.0, 4.8, 1.0), mat_stone)
		arena._add_box(parent, "2F_%s_FlagDividerFar" % tn, Vector3(s * 60.75, -2.8, s * -14.5), Vector3(3.5, 4.8, 1.0), mat_stone)
		arena._add_box(parent, "2F_%s_FlagRoomRoof" % tn, Vector3(s * 48.75, -0.4, s * -19.25), Vector3(27.5, 0.6, 13.5), mat_stone)

		# --- G. FORT PERIMETER CONTAINMENT WALLS ---
		arena._add_box(parent, "2F_%s_BackWall" % tn, Vector3(s * 62.5, 2.2, s * -0.75), Vector3(1.0, 17.5, 51.5), mat_stone)
		arena._add_box(parent, "2F_%s_SideWallRamp" % tn, Vector3(s * 42.25, 2.2, s * 24.5), Vector3(41.5, 17.5, 1.0), mat_stone)
		arena._add_box(parent, "2F_%s_SideWallFlag" % tn, Vector3(s * 42.25, 2.2, s * -26.0), Vector3(41.5, 17.5, 1.0), mat_stone)
		# Interior Basement West/East cap wall (lx = 35.0 below ground floor, sealing entire basement length)
		arena._add_box(parent, "2F_%s_BaseFrontWall" % tn, Vector3(s * 35.0, -2.8, s * -0.75), Vector3(1.0, 4.8, 51.5), mat_stone)

		# --- H. HISTORIC ARCHITECTURAL DETAIL & FULL BRIGHT INTERIOR LIGHTING (ZERO DARK SPOTS!) ---
		if not is_headless:
			# Team banner trims, capture pad inlay, and vault banner
			arena._add_visual_box(parent, Vector3(s * 15.35, 4.44, 0.0), Vector3(0.24, 0.24, 30.0), trim_mat)
			arena._add_visual_box(parent, Vector3(s * 17.5, 4.44, 0.0), Vector3(2.8, 0.10, 2.8), trim_mat)
			arena._add_visual_box(parent, Vector3(s * 61.8, -2.6, s * -21.0), Vector3(0.22, 0.42, 11.0), trim_mat)

			# Castle battlement merlons (crenelations) & stone archway pilasters on the fort front facade
			for mz in [-14.0, -10.5, -7.0, -3.5, 0.0, 3.5, 7.0, 10.5, 14.0]:
				arena._add_visual_box(parent, Vector3(s * 21.8, 11.0, mz), Vector3(1.1, 1.4, 1.7), mat_stone)
			# Stone frame pillars around central front gate and sewer tunnel mouth
			arena._add_visual_box(parent, Vector3(s * 16.0, 2.2, s * -4.4), Vector3(1.4, 4.4, 0.9), mat_stone)
			arena._add_visual_box(parent, Vector3(s * 16.0, 2.2, s * 4.4), Vector3(1.4, 4.4, 0.9), mat_stone)
			arena._add_visual_box(parent, Vector3(s * 16.0, 4.15, 0.0), Vector3(1.4, 0.6, 9.6), mat_timber)
			arena._add_visual_box(parent, Vector3(s * 6.55, -0.35, s * -10.0), Vector3(0.9, 0.65, 6.2), mat_stone)

			# Interior timber ceiling rafters for historic fortress depth
			for rx in [24.0, 30.0, 38.0, 46.0]:
				arena._add_visual_box(parent, Vector3(s * rx, 9.65, 0.0), Vector3(0.55, 0.55, 30.0), mat_timber)

			# --- COMPREHENSIVE INTERIOR LANTERN LIGHTING (EVERY ROOM BRIGHT & READABLE!) ---
			var warm_torch := Color(1.0, 0.87, 0.68)
			var warm_cream := Color(1.0, 0.94, 0.84)
			var daylight_fill := Color(0.96, 0.97, 1.0)

			# 1. Sewer Tunnel Mouth, Mid-Tunnel & Water-Stairs Top Landing (zero dark tunnel spots!)
			_add_lantern(arena, parent, Vector3(s * 11.5, -0.85, s * -10.0), warm_torch, 4.4, 18.0, mat_lamp, mat_dark)
			_add_lantern(arena, parent, Vector3(s * 21.5, -0.85, s * -10.0), warm_torch, 4.6, 18.0, mat_lamp, mat_dark)
			_add_lantern(arena, parent, Vector3(s * 31.5, 3.45, s * -10.0), warm_torch, 4.8, 20.0, mat_lamp, mat_dark)

			# 2. 1st-Floor Lobby (Under-Grate daylight shaft + South Lobby lantern)
			_add_lantern(arena, parent, Vector3(s * 24.5, 3.65, 0.0), daylight_fill, 5.2, 24.0, mat_lamp, mat_dark)
			_add_lantern(arena, parent, Vector3(s * 26.5, 3.55, s * 10.0), warm_torch, 4.5, 20.0, mat_lamp, mat_dark)

			# 3. Battlement Capture Zone (team accent light)
			_add_lantern(arena, parent, Vector3(s * 17.5, 7.6, 0.0), tcol.lerp(Color.WHITE, 0.35), 4.6, 20.0, trim_mat, mat_dark)

			# 4. Main Spawn & Sniper Spawn Rooms
			_add_lantern(arena, parent, Vector3(s * 28.0, 8.6, s * 20.0), warm_cream, 4.8, 22.0, mat_lamp, mat_dark)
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
			_add_lantern(arena, parent, Vector3(s * 54.5, -1.2, s * -21.0), tcol.lerp(Color.WHITE, 0.25), 5.6, 24.0, trim_mat, mat_dark)
			_add_lantern(arena, parent, Vector3(s * 43.0, -1.2, s * -20.5), warm_torch, 4.6, 20.0, mat_lamp, mat_dark)

		# --- I. CTF OBJECTIVES (BATTLEMENT CAPTURE PAD + BASEMENT FLAG) ---
		arena.capture_zones[team_id] = Vector3(s * 17.5, 4.45, 0.0)

		var flag := CtfFlag.new()
		flag.name = "2F_Flag_%s" % tn
		arena.add_child(flag)
		flag.setup(team_id, Vector3(s * 54.5, -5.15, s * -21.5))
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
			Vector3(s * 26.5, 4.55, s * 21.5),
			Vector3(s * 30.5, 4.55, s * 21.5),
			Vector3(s * 26.5, 4.55, s * -21.5),
			Vector3(s * 30.5, 4.55, s * -21.5),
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
	# Small wrought-iron lantern fixture + glowing glass core + dynamic OmniLight3D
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

	# Solid boundary behind the low stone courtyard walls (keeps players in-bounds naturally!)
	for sz in [-1.0, 1.0]:
		var side_tag: String = "N" if sz < 0.0 else "S"
		if has_3d_cliffs:
			# Invisible solid cliff barrier so real 3D Megascans photogrammetry cliffs render cleanly!
			arena._add_collider_box(parent, "2F_CliffBase_%s" % side_tag, Vector3(0.0, 5.0, sz * 21.0), Vector3(36.0, 18.0, 8.0))
		else:
			arena._add_box(parent, "2F_CliffBase_%s" % side_tag, Vector3(0.0, 5.0, sz * 21.0), Vector3(36.0, 18.0, 8.0), mat_cliff)

		if is_headless:
			continue

		# Stone wall crenelations crowning the North & South courtyard parapets
		for cx in [-12.0, -8.0, -4.0, 0.0, 4.0, 8.0, 12.0]:
			arena._add_visual_box(parent, Vector3(cx, 4.05, sz * 16.5), Vector3(1.8, 0.9, 1.15), mat_stone)
		arena._add_visual_box(parent, Vector3(0.0, 3.65, sz * 16.5), Vector3(33.2, 0.22, 1.22), mat_dark)

		if has_3d_cliffs:
			var yaw_face: float = 0.0 if sz < 0.0 else 180.0
			# Towering Quixel Megascans layered desert cliffs framing North & South open sky!
			ExternalModelLoader.spawn_model(parent, "cliff_xl_14", Vector3(-12.0, -4.5, sz * 28.0), Vector3(0.0, yaw_face + 8.0, 0.0), Vector3(1.55, 1.75, 1.55))
			ExternalModelLoader.spawn_model(parent, "cliff_xl_14", Vector3(13.0, -4.5, sz * 29.0), Vector3(0.0, yaw_face - 10.0, 0.0), Vector3(1.65, 1.95, 1.65))
			ExternalModelLoader.spawn_model(parent, "cliff_xl_14", Vector3(0.0, -3.5, sz * 40.0), Vector3(0.0, yaw_face + 175.0, 0.0), Vector3(2.4, 2.5, 2.2))
			# Lower layered canyon rock terraces & red sandstone outcrops behind parapets
			ExternalModelLoader.spawn_model(parent, "cliff_xl_06", Vector3(0.0, 1.8, sz * 21.5), Vector3(0.0, yaw_face, 0.0), Vector3(1.65, 2.4, 1.65))
			ExternalModelLoader.spawn_model(parent, "cliff_red", Vector3(-13.0, 2.8, sz * 20.5), Vector3(0.0, yaw_face + 22.0, 0.0), Vector3(1.7, 2.6, 1.7))
			ExternalModelLoader.spawn_model(parent, "cliff_red", Vector3(13.0, 2.8, sz * 20.5), Vector3(0.0, yaw_face - 18.0, 0.0), Vector3(1.7, 2.6, 1.7))
			# 3D photogrammetry castle wall ruins flanking the parapet shoulders
			ExternalModelLoader.spawn_model(parent, "castle_wall_b", Vector3(-11.0, 3.6, sz * 17.6), Vector3(0.0, yaw_face, 0.0), Vector3(1.55, 1.55, 1.55))
			ExternalModelLoader.spawn_model(parent, "castle_wall_b", Vector3(11.0, 3.6, sz * 17.6), Vector3(0.0, yaw_face, 0.0), Vector3(1.55, 1.55, 1.55))
		else:
			# Procedural fallback: sculpted sunlit canyon mesa tiers rising into the open sky
			arena._add_visual_box(parent, Vector3(-11.0, 12.0, sz * 28.5), Vector3(24.0, 22.0, 12.0), mat_cliff)
			arena._add_visual_box(parent, Vector3(11.0, 13.5, sz * 29.5), Vector3(22.0, 25.0, 13.0), mat_cliff)
			arena._add_visual_box(parent, Vector3(0.0, 16.5, sz * 36.0), Vector3(44.0, 28.0, 14.0), mat_cliff)
			arena._add_visual_box(parent, Vector3(-34.0, 14.0, sz * 44.0), Vector3(46.0, 34.0, 18.0), mat_cliff)
			arena._add_visual_box(parent, Vector3(34.0, 15.5, sz * 46.0), Vector3(46.0, 36.0, 18.0), mat_cliff)

	if not is_headless:
		if has_3d_cliffs:
			# Dramatic distant Monument-Valley style Quixel desert cliff skyline behind both forts!
			for sx in [-1.0, 1.0]:
				var h_yaw: float = -90.0 if sx > 0.0 else 90.0
				ExternalModelLoader.spawn_model(parent, "cliff_xl_14", Vector3(sx * 82.0, -5.0, -24.0), Vector3(0.0, h_yaw + 12.0, 0.0), Vector3(2.4, 2.8, 2.4))
				ExternalModelLoader.spawn_model(parent, "cliff_xl_14", Vector3(sx * 84.0, -5.0, 24.0), Vector3(0.0, h_yaw - 14.0, 0.0), Vector3(2.5, 3.0, 2.5))
				ExternalModelLoader.spawn_model(parent, "cliff_xl_14", Vector3(sx * 98.0, -4.0, 0.0), Vector3(0.0, h_yaw, 0.0), Vector3(3.2, 3.4, 2.8))
		else:
			for sx in [-1.0, 1.0]:
				arena._add_visual_box(parent, Vector3(sx * 80.0, 12.0, -18.0), Vector3(22.0, 34.0, 44.0), mat_cliff)
				arena._add_visual_box(parent, Vector3(sx * 82.0, 14.0, 22.0), Vector3(24.0, 38.0, 42.0), mat_cliff)
				arena._add_visual_box(parent, Vector3(sx * 96.0, 20.0, 0.0), Vector3(24.0, 46.0, 110.0), mat_cliff)

		# Broad sunlit canyon valley ground below horizon so no empty void is visible over any ridge
		arena._add_visual_box(parent, Vector3(0.0, -7.2, 0.0), Vector3(240.0, 1.0, 180.0), mat_cliff)
