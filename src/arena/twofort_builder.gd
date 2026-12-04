class_name TwoFortBuilder
extends RefCounted

# Clean-room MIT 2026 PBR recreation of the classic 2Fort CTF fortress layout ("2Fort Classic").
# Features 180-degree rotational symmetry (Red West <-> Blue East):
# - Central covered Bridge over a sunken Water Moat
# - Underground Sewer Water-Tunnels & Water-Stairs flanking into each fort's 1st-floor lobby
# - Elevated Sniper Battlements with Capture Pads, Sniper Spawn, and open 2nd-floor Grate drop
# - Wide Main Ramp Room connecting 1st Floor -> 2nd Floor Main Respawn & Upper Hall
# - Two routes to the Underground Basement: 2-flight Spiral Ramp + Back Vertical Lift Shaft (JumpPad)
# - Dual-entry Basement Flag Room with team lighting, resupply alcoves, and full NavMesh + off-mesh links.

static func build(arena: ArenaBuilder, parent: Node3D) -> void:
	var is_headless: bool = arena._is_headless
	var mat_floor: StandardMaterial3D = arena._mat_floor
	var mat_wall: StandardMaterial3D = arena._mat_wall
	var mat_metal: StandardMaterial3D = arena._mat_metal
	var mat_dark: StandardMaterial3D = arena._mat_dark_steel
	var mat_ramp: StandardMaterial3D = arena._mat_ramp

	var mat_red: StandardMaterial3D = arena._make_emissive_trim(GameConstants.get_team_color(GameConstants.TeamId.RED), 2.8) if not is_headless else null
	var mat_blue: StandardMaterial3D = arena._make_emissive_trim(GameConstants.get_team_color(GameConstants.TeamId.BLUE), 2.8) if not is_headless else null

	var mat_water: StandardMaterial3D = null
	if not is_headless:
		mat_water = StandardMaterial3D.new()
		mat_water.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		mat_water.albedo_color = Color(0.08, 0.30, 0.36, 0.58)
		mat_water.roughness = 0.10
		mat_water.metallic = 0.15

	# ==========================================================================
	# 1. CENTRAL COURTYARD, SUNKEN WATER MOAT & COVERED BRIDGE (X: -16..+16)
	# ==========================================================================
	# Moat walkable floor at Y = -3.6m (spans X: -7.5..+7.5, Z: -16.5..+16.5)
	arena._add_box(parent, "2F_MoatFloor", Vector3(0.0, -4.1, 0.0), Vector3(15.0, 1.0, 33.0), mat_floor)
	if not is_headless:
		arena._add_visual_box(parent, Vector3(0.0, -2.55, 0.0), Vector3(13.6, 0.08, 32.0), mat_water)

	# Courtyard perimeter North & South outer walls (enclosing yards & moat)
	arena._add_box(parent, "2F_YardWallN", Vector3(0.0, 6.0, -16.5), Vector3(33.0, 20.0, 1.0), mat_wall)
	arena._add_box(parent, "2F_YardWallS", Vector3(0.0, 6.0, 16.5), Vector3(33.0, 20.0, 1.0), mat_wall)

	# Iconic Covered Central Bridge (X: -12.5..+12.5, Z: -3.0..+3.0, top at Y = 0.0m)
	arena._add_box(parent, "2F_BridgeDeck", Vector3(0.0, -0.25, 0.0), Vector3(25.0, 0.5, 6.0), mat_metal)
	# Bridge roof canopy (top at Y = 4.35m — conc-jumpable / rocket-jumpable!)
	arena._add_box(parent, "2F_BridgeRoof", Vector3(0.0, 4.1, 0.0), Vector3(15.0, 0.45, 5.4), mat_dark)
	for bx in [-6.4, 0.0, 6.4]:
		for bz in [-2.4, 2.4]:
			arena._add_box(parent, "2F_BridgePost_%d_%d" % [int(bx), int(bz)], Vector3(bx, 1.95, bz), Vector3(0.45, 3.9, 0.45), mat_dark)

	# Moat-to-Yard escape stairs on North & South flanks so players can always climb out of the water
	# (plus Sewer Tunnel entries underneath each yard!)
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

		# Helper transform: maps fort-local (lx, y, lz) -> world (s * lx, y, s * lz)
		# Note: lx > 0 goes deeper into the fort; lz > 0 is Ramp/MainSpawn/Lift side; lz < 0 is Sniper/Sewer/Flag side.

		# --- A. FRONT YARD & UNDERGROUND SEWER WATER TUNNEL ---
		# Front Yard deck (lx: 6.5..16.5, lz: -16..+16, top Y = 0.0m)
		arena._add_box(parent, "2F_%s_Yard" % tn, Vector3(s * 11.5, -0.3, 0.0), Vector3(10.0, 0.6, 32.0), mat_floor)
		# Moat retaining wall beneath yard (leaves sewer opening at lz: -12.5..-7.5!)
		arena._add_box(parent, "2F_%s_MoatWallA" % tn, Vector3(s * 6.8, -1.95, s * 4.5), Vector3(0.6, 3.3, 23.0), mat_wall)
		arena._add_box(parent, "2F_%s_MoatWallB" % tn, Vector3(s * 6.8, -1.95, s * -14.25), Vector3(0.6, 3.3, 3.5), mat_wall)

		# Sewer Water Tunnel floor (lx: 6.5..25.0, lz: -12.5..-7.5, top Y = -3.6m)
		arena._add_box(parent, "2F_%s_SewerFloor" % tn, Vector3(s * 15.75, -4.1, s * -10.0), Vector3(18.5, 1.0, 5.4), mat_floor)
		arena._add_box(parent, "2F_%s_SewerWallL" % tn, Vector3(s * 18.0, -1.8, s * -12.8), Vector3(23.0, 3.6, 0.6), mat_wall)
		arena._add_box(parent, "2F_%s_SewerWallR" % tn, Vector3(s * 18.0, -1.8, s * -7.2), Vector3(23.0, 3.6, 0.6), mat_wall)
		# Water-Stairs Ramp rising from Sewer (lx=23.5, Y=-3.6) up to 1st-Floor Lobby (lx=32.5, Y=0.0)
		var sewer_rot: float = 22.0 if s > 0.0 else -22.0
		arena._add_box(parent, "2F_%s_WaterStairs" % tn, Vector3(s * 28.0, -1.95, s * -10.0), Vector3(9.8, 0.5, 4.8), mat_ramp, Vector3(0.0, 0.0, sewer_rot))

		# --- B. FORT FRONT FACADE & SNIPER BATTLEMENT (TIER 2: Y = 4.4m) ---
		# Front fort wall below battlement (lx = 16.5, height 4.4m, wide central doorway lz: -4.2..+4.2)
		arena._add_box(parent, "2F_%s_FrontWallN" % tn, Vector3(s * 16.5, 2.2, s * -10.1), Vector3(1.0, 4.4, 11.8), mat_wall)
		arena._add_box(parent, "2F_%s_FrontWallS" % tn, Vector3(s * 16.5, 2.2, s * 10.1), Vector3(1.0, 4.4, 11.8), mat_wall)
		# Upper Battlement Sniper Deck (lx: 15.5..21.5, lz: -16..+16, top Y = 4.4m)
		arena._add_box(parent, "2F_%s_Battlement" % tn, Vector3(s * 18.5, 4.15, 0.0), Vector3(6.0, 0.5, 32.0), mat_metal)
		# Waist-high Sniper Parapets along front edge (leaves center open for Capture Pad & jumping down!)
		arena._add_box(parent, "2F_%s_ParapetN" % tn, Vector3(s * 15.7, 4.92, s * -9.2), Vector3(0.55, 1.05, 10.6), mat_dark)
		arena._add_box(parent, "2F_%s_ParapetS" % tn, Vector3(s * 15.7, 4.92, s * 9.2), Vector3(0.55, 1.05, 10.6), mat_dark)
		# Battlement high roof canopy over rear half (open sky in front for jump pads & conc-jumps!)
		arena._add_box(parent, "2F_%s_UpperRoof" % tn, Vector3(s * 39.5, 10.2, 0.0), Vector3(44.0, 0.8, 48.0), mat_dark)

		# --- C. 1ST FLOOR LOBBY, UNDER-GRATE & RAMP ROOM (TIER 1: Y = 0.0m) ---
		# 1st Floor Slab split around the Sewer Water-Stairs exit cutout (lx: 24..33, lz: -12.5..-7.5)
		arena._add_box(parent, "2F_%s_Floor1A" % tn, Vector3(s * 25.0, -0.3, s * 4.5), Vector3(18.0, 0.6, 23.0), mat_floor)
		arena._add_box(parent, "2F_%s_Floor1B" % tn, Vector3(s * 20.25, -0.3, s * -11.5), Vector3(7.5, 0.6, 9.0), mat_floor)
		arena._add_box(parent, "2F_%s_Floor1C" % tn, Vector3(s * 28.5, -0.3, s * -14.25), Vector3(11.0, 0.6, 3.5), mat_floor)
		# Ramp Room Ground Floor (lx: 34.0..50.0, lz: 0.0..+18.0, top Y = 0.0m — leaves Spiral shaft lz < 0 completely clear!)
		arena._add_box(parent, "2F_%s_RampRoomFloor" % tn, Vector3(s * 42.0, -0.3, s * 9.0), Vector3(16.0, 0.6, 18.0), mat_floor)

		# Wide Main Fort Ramp (climbs from Ramp Room floor lx=36.0, Y=0.0 up to 2nd Floor lx=46.5, Y=4.4 at lz=+11.5)
		var main_ramp_rot: float = 23.5 if s > 0.0 else -23.5
		arena._add_box(parent, "2F_%s_MainRamp" % tn, Vector3(s * 41.2, 2.0, s * 11.5), Vector3(11.2, 0.5, 5.4), mat_ramp, Vector3(0.0, 0.0, main_ramp_rot))

		# --- D. 2ND FLOOR WALKWAYS, GRATE CUTOUT, MAIN SPAWN & SNIPER SPAWN (TIER 2: Y = 4.4m) ---
		# 2nd Floor Walkways framing the iconic open Grate drop shaft (cutout at lx: 22.5..27.5, lz: -3.5..+3.5)
		arena._add_box(parent, "2F_%s_Floor2N" % tn, Vector3(s * 27.75, 4.15, s * -9.75), Vector3(12.5, 0.5, 12.5), mat_metal)
		arena._add_box(parent, "2F_%s_Floor2S" % tn, Vector3(s * 27.75, 4.15, s * 9.75), Vector3(12.5, 0.5, 12.5), mat_metal)
		arena._add_box(parent, "2F_%s_Floor2Back" % tn, Vector3(s * 30.75, 4.15, 0.0), Vector3(6.5, 0.5, 7.0), mat_metal)
		# Main Spawn & Resupply Room floor (lx: 22..34, lz: +16..+24, top Y = 4.4m)
		arena._add_box(parent, "2F_%s_MainSpawnFloor" % tn, Vector3(s * 28.0, 4.15, s * 20.0), Vector3(12.0, 0.5, 8.0), mat_floor)
		# Sniper Spawn Room floor (lx: 22..34, lz: -24..-16, top Y = 4.4m)
		arena._add_box(parent, "2F_%s_SniperSpawnFloor" % tn, Vector3(s * 28.0, 4.15, s * -20.0), Vector3(12.0, 0.5, 8.0), mat_floor)

		# 2nd-Floor Upper Landing at Top of Main Ramp (lx: 45.5..56.0, lz: +2.0..+14.5 — leaves Back Lift shaft lx:50..56, lz:14.5..22 wide open!)
		arena._add_box(parent, "2F_%s_TopRampLanding" % tn, Vector3(s * 50.75, 4.15, s * 8.25), Vector3(10.5, 0.5, 12.5), mat_metal)
		# Top Lift Hall walkway connecting 2nd Floor -> Top of Back Lift Shaft (lx: 34.0..50.0, lz: +14.5..+22.0)
		arena._add_box(parent, "2F_%s_TopLiftDeck" % tn, Vector3(s * 42.0, 4.15, s * 18.25), Vector3(16.0, 0.5, 7.5), mat_metal)
		# Toproom Spiral entry platform (lx: 34.0..41.0, lz: -12.0..+6.0, top Y = 4.4m)
		arena._add_box(parent, "2F_%s_TopSpiralRoom" % tn, Vector3(s * 37.5, 4.15, s * -3.0), Vector3(7.0, 0.5, 18.0), mat_metal)

		# --- E. TWO-FLIGHT SPIRAL RAMP DOWN TO BASEMENT (Y = +4.4m -> -0.4m -> -5.2m) ---
		# Flight 1: descends from Toproom Spiral (lx=39.5, Y=4.4) down to Mid-Landing (lx=50.5, Y=-0.4) at lz=-4.0
		var sp1_rot: float = -23.5 if s > 0.0 else 23.5
		arena._add_box(parent, "2F_%s_SpiralF1" % tn, Vector3(s * 45.0, 1.85, s * -4.0), Vector3(11.8, 0.5, 4.0), mat_ramp, Vector3(0.0, 0.0, sp1_rot))
		# Spiral Mid-Landing (lx: 50.0..56.0, lz: -12.0..-2.0, top Y = -0.4m)
		arena._add_box(parent, "2F_%s_SpiralMid" % tn, Vector3(s * 53.0, -0.65, s * -7.0), Vector3(6.0, 0.5, 10.0), mat_metal)
		# Flight 2: turns 180 deg and descends from Mid-Landing (lx=50.5, Y=-0.4) to Basement (lx=39.5, Y=-5.2) at lz=-9.5
		var sp2_rot: float = 23.5 if s > 0.0 else -23.5
		arena._add_box(parent, "2F_%s_SpiralF2" % tn, Vector3(s * 45.0, -2.95, s * -9.5), Vector3(11.8, 0.5, 4.0), mat_ramp, Vector3(0.0, 0.0, sp2_rot))

		# --- F. UNDERGROUND BASEMENT & DUAL-ENTRY FLAG ROOM (TIER 3: Y = -5.2m) ---
		# Main Basement Floor spanning Spiral exit, Back Lift bottom, Resupply, and Flag Room!
		arena._add_box(parent, "2F_%s_BasementFloor" % tn, Vector3(s * 49.0, -5.7, s * -1.0), Vector3(28.0, 1.0, 50.0), mat_floor)
		# Basement protective wall separating Basement Hall from Flag Room (lz = -14.5) with TWO classic entryways:
		# Left Way (lx: 39..45) and Right Way (lx: 53..59)!
		arena._add_box(parent, "2F_%s_FlagDividerMid" % tn, Vector3(s * 49.0, -2.8, s * -14.5), Vector3(8.0, 4.8, 1.0), mat_wall)
		arena._add_box(parent, "2F_%s_FlagDividerOut" % tn, Vector3(s * 37.0, -2.8, s * -14.5), Vector3(4.0, 4.8, 1.0), mat_wall)
		arena._add_box(parent, "2F_%s_FlagRoomRoof" % tn, Vector3(s * 49.0, -0.4, s * -20.0), Vector3(26.0, 0.6, 12.0), mat_dark)

		# --- G. FORT PERIMETER CONTAINMENT WALLS ---
		arena._add_box(parent, "2F_%s_BackWall" % tn, Vector3(s * 62.5, 2.0, s * -1.0), Vector3(1.0, 18.0, 50.0), mat_wall)
		arena._add_box(parent, "2F_%s_SideWallRamp" % tn, Vector3(s * 39.5, 2.0, s * 24.5), Vector3(47.0, 18.0, 1.0), mat_wall)
		arena._add_box(parent, "2F_%s_SideWallFlag" % tn, Vector3(s * 39.5, 2.0, s * -26.0), Vector3(47.0, 18.0, 1.0), mat_wall)
		# Interior Basement West/East cap wall (lx = 35.0 below ground floor)
		arena._add_box(parent, "2F_%s_BaseFrontWall" % tn, Vector3(s * 35.0, -2.8, s * 2.0), Vector3(1.0, 4.8, 46.0), mat_wall)

		# --- H. TEAM LIGHTING, TRIM & CAPTURE PAD VISUALS ---
		if not is_headless:
			arena._add_visual_box(parent, Vector3(s * 15.4, 4.44, 0.0), Vector3(0.22, 0.24, 30.0), trim_mat)
			arena._add_visual_box(parent, Vector3(s * 17.5, 4.44, 0.0), Vector3(2.8, 0.10, 2.8), trim_mat)
			arena._add_visual_box(parent, Vector3(s * 61.8, -2.8, s * -21.0), Vector3(0.2, 0.35, 10.0), trim_mat)

			# Battlement Capture Light
			var bat_l := OmniLight3D.new()
			bat_l.position = Vector3(s * 17.5, 7.2, 0.0)
			bat_l.light_color = tcol
			bat_l.light_energy = 4.6
			bat_l.omni_range = 18.0
			bat_l.light_volumetric_fog_energy = 2.0
			arena.add_child(bat_l)

			# Ramp Room Warm Light
			var ramp_l := OmniLight3D.new()
			ramp_l.position = Vector3(s * 41.0, 7.4, s * 10.0)
			ramp_l.light_color = Color(1.0, 0.88, 0.72)
			ramp_l.light_energy = 4.0
			ramp_l.omni_range = 20.0
			arena.add_child(ramp_l)

			# Basement Flag Vault Team Spotlight
			var flag_l := OmniLight3D.new()
			flag_l.position = Vector3(s * 54.0, -1.5, s * -21.0)
			flag_l.light_color = tcol
			flag_l.light_energy = 5.2
			flag_l.omni_range = 20.0
			arena.add_child(flag_l)

			# Basement Hall & Lift Light
			var base_l := OmniLight3D.new()
			base_l.position = Vector3(s * 50.0, -1.5, s * 8.0)
			base_l.light_color = Color(0.84, 0.90, 1.0)
			base_l.light_energy = 3.8
			base_l.omni_range = 22.0
			arena.add_child(base_l)

		# --- I. CTF OBJECTIVES (BATTLEMENT CAPTURE PAD + BASEMENT FLAG) ---
		arena.capture_zones[team_id] = Vector3(s * 17.5, 4.45, 0.0)

		var flag := CtfFlag.new()
		flag.name = "2F_Flag_%s" % tn
		arena.add_child(flag)
		flag.setup(team_id, Vector3(s * 54.5, -5.15, s * -21.5))
		arena.flags.append(flag)

		# --- J. JUMP PADS (COURTYARD -> BATTLEMENT & BASEMENT BACK LIFT -> TOP LIFT!) ---
		# 1. Basement Back Lift JumpPad (shoots straight up from Y=-5.2 to 2nd Floor Top Lift Hall Y=+4.6!)
		var lift_pad := JumpPad.new()
		lift_pad.name = "2F_%s_BackLift" % tn
		arena.add_child(lift_pad)
		lift_pad.setup(Vector3(s * 53.0, -5.2, s * 17.5), Vector3(s * 47.0, 4.6, s * 17.5), 1.6)
		arena.jump_pads.append(lift_pad)
		jp_idx += 1

		# 2. Front Courtyard open-sky Jump Pads -> Battlement flanks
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
			{"pos": Vector3(s * 28.0, 4.85, s * -19.0), "kind": PickupItem.PickupKind.ARMOR},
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

	# Scenic Intermission / Lobby Overview Camera overlooking Bridge, Moat, and both Battlements!
	var cam_eye := Vector3(-11.5, 11.8, 14.5)
	arena.intermission_camera_xform = Transform3D(
		Basis.looking_at((Vector3(0.0, 2.2, 0.0) - cam_eye).normalized(), Vector3.UP),
		cam_eye
	)
