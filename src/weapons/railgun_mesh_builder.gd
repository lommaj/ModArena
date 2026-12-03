class_name RailgunMesh
extends Node3D

# High-detail procedural PBR Railgun mesh matching the multi-view reference:
# - Twin split 4-bar beveled rail barrel assembly (-Z forward)
# - Electromagnetic core with 6 sequential charge-driven emissive cyan coils & copper windings
# - Chamfered receiver chassis with slotted top Picatinny rail & recessed twin side bays
# - Dual side power capacitors with clamping straps, glowing status rings, and curved tube conduits
# - Ribbed under-barrel foregrip & trigger guard
# - Brushed-steel neck bridge & open thumbhole stock with angled pistol grip

var _coil_mats: Array[StandardMaterial3D] = []
var _cap_glow_mat: StandardMaterial3D
var _core_light: OmniLight3D
var _flash_timer: float = 0.0
var _last_charge: float = 1.0

var _mat_gunmetal: StandardMaterial3D
var _mat_steel: StandardMaterial3D
var _mat_dark_alloy: StandardMaterial3D
var _mat_polymer: StandardMaterial3D
var _mat_copper: StandardMaterial3D
var _conduit_cyan: StandardMaterial3D

func build(include_channel_light: bool = true) -> void:
	_create_materials()
	_build_barrel_assembly()
	_build_electromagnetic_core(include_channel_light)
	_build_receiver_and_top_rail()
	_build_side_power_capacitors()
	_build_foregrip_and_trigger_guard()
	_build_thumbhole_stock_and_grip()
	set_charge(1.0)

func _process(delta: float) -> void:
	if _flash_timer > 0.0:
		_flash_timer = maxf(_flash_timer - delta, 0.0)
		_apply_emission_state(_last_charge)

func trigger_fire_flash() -> void:
	_flash_timer = 0.11
	_apply_emission_state(0.0)

func set_charge(charge_01: float) -> void:
	_last_charge = clampf(charge_01, 0.0, 1.0)
	_apply_emission_state(_last_charge)

func _apply_emission_state(charge: float) -> void:
	var n: int = _coil_mats.size()
	var flash_boost: float = (_flash_timer / 0.11) * 5.0
	for i in range(n):
		# Sequential rear-to-front capacitor charge wave across the 6 EM coils
		var seg_start: float = float(i) / float(n)
		var seg_end: float = float(i + 1) / float(n)
		var lit: float = clampf((charge - seg_start) / maxf(seg_end - seg_start, 0.001), 0.0, 1.0)
		var energy: float = lerpf(0.18, 3.4, lit) + flash_boost
		var m: StandardMaterial3D = _coil_mats[i]
		m.emission_energy_multiplier = energy
		m.emission = Color(0.16, 0.90, 1.0).lerp(Color(0.85, 0.98, 1.0), minf(flash_boost * 0.2, 1.0))

	if _cap_glow_mat != null:
		_cap_glow_mat.emission_energy_multiplier = lerpf(0.35, 2.8, charge) + flash_boost * 0.6
	if _conduit_cyan != null:
		_conduit_cyan.emission_energy_multiplier = lerpf(0.15, 1.35, charge) + flash_boost * 0.35
	if _core_light != null:
		_core_light.light_energy = lerpf(0.15, 1.15, charge) + flash_boost * 0.7

func _create_materials() -> void:
	var noise := FastNoiseLite.new()
	noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	noise.frequency = 0.09
	noise.fractal_octaves = 3

	var wear_tex := NoiseTexture2D.new()
	wear_tex.width = 128
	wear_tex.height = 128
	wear_tex.seamless = true
	wear_tex.noise = noise

	_mat_gunmetal = StandardMaterial3D.new()
	_mat_gunmetal.albedo_color = Color(0.16, 0.175, 0.195)
	_mat_gunmetal.metallic = 0.78
	_mat_gunmetal.roughness = 0.38
	_mat_gunmetal.roughness_texture = wear_tex
	_mat_gunmetal.uv1_triplanar = true

	_mat_dark_alloy = StandardMaterial3D.new()
	_mat_dark_alloy.albedo_color = Color(0.10, 0.11, 0.125)
	_mat_dark_alloy.metallic = 0.68
	_mat_dark_alloy.roughness = 0.46

	_mat_steel = StandardMaterial3D.new()
	_mat_steel.albedo_color = Color(0.40, 0.43, 0.47)
	_mat_steel.metallic = 0.88
	_mat_steel.roughness = 0.26
	_mat_steel.roughness_texture = wear_tex
	_mat_steel.uv1_triplanar = true

	_mat_polymer = StandardMaterial3D.new()
	_mat_polymer.albedo_color = Color(0.08, 0.085, 0.095)
	_mat_polymer.metallic = 0.08
	_mat_polymer.roughness = 0.84

	_mat_copper = StandardMaterial3D.new()
	_mat_copper.albedo_color = Color(0.56, 0.33, 0.17)
	_mat_copper.metallic = 0.90
	_mat_copper.roughness = 0.28

	_cap_glow_mat = StandardMaterial3D.new()
	_cap_glow_mat.albedo_color = Color(0.20, 0.92, 1.0)
	_cap_glow_mat.emission_enabled = true
	_cap_glow_mat.emission = Color(0.16, 0.90, 1.0)
	_cap_glow_mat.emission_energy_multiplier = 2.6
	_cap_glow_mat.roughness = 0.2

	_conduit_cyan = StandardMaterial3D.new()
	_conduit_cyan.albedo_color = Color(0.18, 0.48, 0.54)
	_conduit_cyan.metallic = 0.45
	_conduit_cyan.roughness = 0.32
	_conduit_cyan.emission_enabled = true
	_conduit_cyan.emission = Color(0.14, 0.82, 0.95)
	_conduit_cyan.emission_energy_multiplier = 1.2

# ==============================================================================
# 1. BARREL ASSEMBLY: FOUR TWIN SPLIT BEVELED RAILS (-Z forward, ~50% weapon len)
# ==============================================================================
func _build_barrel_assembly() -> void:
	var barrel_root := Node3D.new()
	barrel_root.name = "BarrelAssembly"
	add_child(barrel_root)

	# 4 long beveled rails: Upper-L, Upper-R, Lower-L, Lower-R
	# Rear anchor z = -0.09, muzzle tip z = -0.60 (length = 0.51)
	var rail_len: float = 0.51
	var rail_z_center: float = -0.345
	var rail_w: float = 0.023
	var rail_h: float = 0.036
	var x_offset: float = 0.0235
	var y_offset: float = 0.044

	var rail_mesh: ArrayMesh = _make_beveled_box_mesh(Vector3(rail_w, rail_h, rail_len), 0.0045)
	var accent_strip_mesh := BoxMesh.new()
	accent_strip_mesh.size = Vector3(rail_w * 0.55, 0.006, rail_len - 0.04)
	var inner_track_mesh := BoxMesh.new()
	inner_track_mesh.size = Vector3(0.006, 0.010, rail_len - 0.08)

	for sx in [-1.0, 1.0]:
		for sy in [-1.0, 1.0]:
			var rail := MeshInstance3D.new()
			rail.mesh = rail_mesh
			rail.position = Vector3(sx * x_offset, sy * y_offset, rail_z_center)
			rail.material_override = _mat_gunmetal
			barrel_root.add_child(rail)

			# Brushed metallic spine along outer top/bottom edge
			var strip := MeshInstance3D.new()
			strip.mesh = accent_strip_mesh
			strip.position = Vector3(sx * x_offset, sy * (y_offset + rail_h * 0.48), rail_z_center + 0.01)
			strip.material_override = _mat_steel
			barrel_root.add_child(strip)

			# Recessed magnetic guide rail facing the central acceleration channel
			var track := MeshInstance3D.new()
			track.mesh = inner_track_mesh
			track.position = Vector3(sx * (x_offset - rail_w * 0.45), sy * (y_offset - rail_h * 0.34), rail_z_center)
			track.material_override = _mat_steel
			barrel_root.add_child(track)

			# Mid-barrel structural collar notch (visible in side & 3/4 views)
			var notch := MeshInstance3D.new()
			var nm := BoxMesh.new()
			nm.size = Vector3(rail_w + 0.004, rail_h * 0.42, 0.014)
			notch.mesh = nm
			notch.position = Vector3(sx * x_offset, sy * y_offset, -0.355)
			notch.material_override = _mat_dark_alloy
			barrel_root.add_child(notch)

			# Stepped muzzle cap bevel block at front tip
			var tip := MeshInstance3D.new()
			tip.mesh = _make_beveled_box_mesh(Vector3(rail_w * 0.96, rail_h * 0.88, 0.032), 0.004)
			tip.position = Vector3(sx * x_offset, sy * y_offset, -0.605)
			tip.material_override = _mat_dark_alloy
			barrel_root.add_child(tip)

	# Structural cross-yoke joining left/right rail pairs right where they enter the receiver
	for sy in [-1.0, 1.0]:
		var yoke := MeshInstance3D.new()
		yoke.mesh = _make_beveled_box_mesh(Vector3(0.078, 0.022, 0.055), 0.004)
		yoke.position = Vector3(0.0, sy * (y_offset + 0.008), -0.105)
		yoke.material_override = _mat_dark_alloy
		barrel_root.add_child(yoke)

# ==============================================================================
# 2. ELECTROMAGNETIC CORE: CENTRAL CYLINDER + 6 SEQUENTIAL EMISSIVE CYAN COILS
# ==============================================================================
func _build_electromagnetic_core(include_light: bool) -> void:
	var core_root := Node3D.new()
	core_root.name = "ElectromagneticCore"
	add_child(core_root)

	# Central gunmetal core shaft seated in the rear half of the central gap (z = -0.07 .. -0.355)
	var shaft := MeshInstance3D.new()
	var scyl := CylinderMesh.new()
	scyl.top_radius = 0.019
	scyl.bottom_radius = 0.021
	scyl.height = 0.285
	scyl.radial_segments = 16
	shaft.mesh = scyl
	shaft.rotation.x = PI * 0.5
	shaft.position = Vector3(0.0, 0.0, -0.212)
	shaft.material_override = _mat_dark_alloy
	core_root.add_child(shaft)

	# Front machined emitter muzzle collar & recessed bore
	var collar := MeshInstance3D.new()
	var ccyl := CylinderMesh.new()
	ccyl.top_radius = 0.0235
	ccyl.bottom_radius = 0.0235
	ccyl.height = 0.028
	ccyl.radial_segments = 16
	collar.mesh = ccyl
	collar.rotation.x = PI * 0.5
	collar.position = Vector3(0.0, 0.0, -0.358)
	collar.material_override = _mat_steel
	core_root.add_child(collar)

	var bore := MeshInstance3D.new()
	var bcyl := CylinderMesh.new()
	bcyl.top_radius = 0.015
	bcyl.bottom_radius = 0.015
	bcyl.height = 0.012
	bcyl.radial_segments = 12
	bore.mesh = bcyl
	bore.rotation.x = PI * 0.5
	bore.position = Vector3(0.0, 0.0, -0.370)
	bore.material_override = _mat_polymer
	core_root.add_child(bore)

	# 6 evenly spaced glowing cyan coils (ordered rear -> front for charge cascade)
	# interleaved with copper winding collars
	var coil_count: int = 6
	var z_rear: float = -0.115
	var z_front: float = -0.315
	var coil_mesh := CylinderMesh.new()
	coil_mesh.top_radius = 0.0245
	coil_mesh.bottom_radius = 0.0245
	coil_mesh.height = 0.022
	coil_mesh.radial_segments = 18

	var copper_mesh := CylinderMesh.new()
	copper_mesh.top_radius = 0.0225
	copper_mesh.bottom_radius = 0.0225
	copper_mesh.height = 0.011
	copper_mesh.radial_segments = 16

	for i in range(coil_count):
		var t: float = float(i) / float(coil_count - 1)
		var z_pos: float = lerpf(z_rear, z_front, t)

		var cmat := StandardMaterial3D.new()
		cmat.albedo_color = Color(0.22, 0.94, 1.0)
		cmat.emission_enabled = true
		cmat.emission = Color(0.16, 0.90, 1.0)
		cmat.emission_energy_multiplier = 3.2
		cmat.roughness = 0.18
		_coil_mats.append(cmat)

		var coil := MeshInstance3D.new()
		coil.mesh = coil_mesh
		coil.rotation.x = PI * 0.5
		coil.position = Vector3(0.0, 0.0, z_pos)
		coil.material_override = cmat
		core_root.add_child(coil)

		# Copper winding band right in front of each coil
		var cop := MeshInstance3D.new()
		cop.mesh = copper_mesh
		cop.rotation.x = PI * 0.5
		cop.position = Vector3(0.0, 0.0, z_pos - 0.017)
		cop.material_override = _mat_copper
		core_root.add_child(cop)

	if include_light:
		_core_light = OmniLight3D.new()
		_core_light.light_color = Color(0.20, 0.92, 1.0)
		_core_light.light_energy = 1.1
		_core_light.omni_range = 1.2
		_core_light.shadow_enabled = false
		_core_light.position = Vector3(0.0, 0.0, -0.22)
		core_root.add_child(_core_light)

# ==============================================================================
# 3. RECEIVER & TOP SLOTTED RAIL + RECESSED SIDE BAYS
# ==============================================================================
func _build_receiver_and_top_rail() -> void:
	var rec_root := Node3D.new()
	rec_root.name = "Receiver"
	add_child(rec_root)

	# Upper chamfered receiver spine (z = -0.105 .. +0.255)
	var upper_hull := MeshInstance3D.new()
	upper_hull.mesh = _make_beveled_box_mesh(Vector3(0.106, 0.056, 0.36), 0.014)
	upper_hull.position = Vector3(0.0, 0.055, 0.075)
	upper_hull.material_override = _mat_gunmetal
	rec_root.add_child(upper_hull)

	# Front armored shroud wrapping the rear entry of the 4 split rails
	var front_shroud := MeshInstance3D.new()
	front_shroud.mesh = _make_beveled_box_mesh(Vector3(0.112, 0.146, 0.095), 0.014)
	front_shroud.position = Vector3(0.0, 0.008, -0.062)
	front_shroud.material_override = _mat_gunmetal
	rec_root.add_child(front_shroud)

	# Recessed inner receiver core behind the dual side capacitor bays (narrower in X so bays recess deeply!)
	var inner_core := MeshInstance3D.new()
	inner_core.mesh = _make_beveled_box_mesh(Vector3(0.068, 0.115, 0.25), 0.006)
	inner_core.position = Vector3(0.0, 0.002, 0.085)
	inner_core.material_override = _mat_polymer
	rec_root.add_child(inner_core)

	# Rear receiver block behind the side capacitor bays (z = +0.165 .. +0.26)
	var rear_block := MeshInstance3D.new()
	rear_block.mesh = _make_beveled_box_mesh(Vector3(0.104, 0.128, 0.098), 0.012)
	rear_block.position = Vector3(0.0, 0.012, 0.210)
	rear_block.material_override = _mat_gunmetal
	rec_root.add_child(rear_block)

	# Angled lower receiver chin beneath the capacitor bays (matches side profile octagon drop)
	var lower_chin_pts := PackedVector2Array([
		Vector2(-0.02, -0.048),
		Vector2(0.175, -0.048),
		Vector2(0.150, -0.095),
		Vector2(0.020, -0.095),
	])
	var lower_chin := MeshInstance3D.new()
	lower_chin.mesh = _make_side_extruded_mesh(lower_chin_pts, 0.096)
	lower_chin.material_override = _mat_gunmetal
	rec_root.add_child(lower_chin)

	# Angled protective lower rail framing each side bay
	for sx in [-1.0, 1.0]:
		var bay_lip := MeshInstance3D.new()
		bay_lip.mesh = _make_beveled_box_mesh(Vector3(0.016, 0.018, 0.195), 0.003)
		bay_lip.position = Vector3(sx * 0.052, -0.052, 0.068)
		bay_lip.material_override = _mat_dark_alloy
		rec_root.add_child(bay_lip)

	# Top Slotted Picatinny Mounting Rail (z = -0.015 .. +0.175, y = +0.089)
	var rail_base := MeshInstance3D.new()
	rail_base.mesh = _make_beveled_box_mesh(Vector3(0.044, 0.012, 0.195), 0.003)
	rail_base.position = Vector3(0.0, 0.088, 0.080)
	rail_base.material_override = _mat_dark_alloy
	rec_root.add_child(rail_base)

	var tooth_mesh := BoxMesh.new()
	tooth_mesh.size = Vector3(0.048, 0.008, 0.012)
	for k in range(8):
		var zt: float = lerpf(-0.005, 0.165, float(k) / 7.0)
		var tooth := MeshInstance3D.new()
		tooth.mesh = tooth_mesh
		tooth.position = Vector3(0.0, 0.096, zt)
		tooth.material_override = _mat_gunmetal
		rec_root.add_child(tooth)

# ==============================================================================
# 4. SIDE POWER CAPACITORS: HORIZONTAL CYLINDERS + GLOW RING + CURVED CONDUITS
# ==============================================================================
func _build_side_power_capacitors() -> void:
	var cap_root := Node3D.new()
	cap_root.name = "SidePowerCapacitors"
	add_child(cap_root)

	# Symmetric left & right power drums (confirmed in top-down view)
	for sx in [-1.0, 1.0]:
		var side := Node3D.new()
		side.position = Vector3(sx * 0.050, 0.005, 0.068)
		cap_root.add_child(side)

		# Main horizontal metallic capacitor body
		var drum := MeshInstance3D.new()
		var dcyl := CylinderMesh.new()
		dcyl.top_radius = 0.032
		dcyl.bottom_radius = 0.032
		dcyl.height = 0.128
		dcyl.radial_segments = 20
		drum.mesh = dcyl
		drum.rotation.x = PI * 0.5
		drum.material_override = _mat_steel
		side.add_child(drum)

		# Machined dark end caps on front (-Z) & rear (+Z)
		for sz in [-1.0, 1.0]:
			var cap := MeshInstance3D.new()
			var cc := CylinderMesh.new()
			cc.top_radius = 0.027 if sz < 0.0 else 0.030
			cc.bottom_radius = 0.030 if sz < 0.0 else 0.027
			cc.height = 0.018
			cc.radial_segments = 18
			cap.mesh = cc
			cap.rotation.x = PI * 0.5
			cap.position = Vector3(0.0, 0.0, sz * 0.069)
			cap.material_override = _mat_dark_alloy
			side.add_child(cap)

		# Two clamping retention straps with top lugs
		for z_strap in [-0.036, 0.036]:
			var strap := MeshInstance3D.new()
			var sc := CylinderMesh.new()
			sc.top_radius = 0.0355
			sc.bottom_radius = 0.0355
			sc.height = 0.013
			sc.radial_segments = 20
			strap.mesh = sc
			strap.rotation.x = PI * 0.5
			strap.position = Vector3(0.0, 0.0, z_strap)
			strap.material_override = _mat_gunmetal
			side.add_child(strap)

			var lug := MeshInstance3D.new()
			var lm := BoxMesh.new()
			lm.size = Vector3(0.014, 0.012, 0.015)
			lug.mesh = lm
			lug.position = Vector3(0.0, 0.036, z_strap)
			lug.material_override = _mat_steel
			side.add_child(lug)

		# Glowing cyan status ring near rear collar + central charge strip
		var glow_ring := MeshInstance3D.new()
		var gr := CylinderMesh.new()
		gr.top_radius = 0.0335
		gr.bottom_radius = 0.0335
		gr.height = 0.008
		gr.radial_segments = 20
		glow_ring.mesh = gr
		glow_ring.rotation.x = PI * 0.5
		glow_ring.position = Vector3(0.0, 0.0, 0.052)
		glow_ring.material_override = _cap_glow_mat
		side.add_child(glow_ring)

		var status_bar := MeshInstance3D.new()
		var sb := BoxMesh.new()
		sb.size = Vector3(0.006, 0.009, 0.022)
		status_bar.mesh = sb
		status_bar.position = Vector3(sx * 0.031, 0.0, 0.0)
		status_bar.material_override = _cap_glow_mat
		side.add_child(status_bar)

		# Curved tube conduits: 2 front metallic feed tubes + 3 rear glowing cyan conduits
		var front_offsets: Array[Vector3] = [
			Vector3(sx * 0.004, 0.008, -0.075),
			Vector3(sx * 0.008, -0.008, -0.075),
		]
		for fo in front_offsets:
			var p0: Vector3 = fo
			var p1: Vector3 = fo + Vector3(sx * 0.012, fo.y * 0.8, -0.022)
			var p2: Vector3 = Vector3(-sx * 0.016, fo.y * 0.6, -0.095)
			var tube := MeshInstance3D.new()
			tube.mesh = _make_bezier_tube_mesh(p0, p1, p2, 0.0042, 10, 8)
			tube.material_override = _mat_steel
			side.add_child(tube)

		var rear_ys: Array[float] = [0.011, 0.0, -0.011]
		for ry in rear_ys:
			var p0 := Vector3(sx * 0.002, ry, 0.074)
			var p1 := Vector3(sx * 0.012, ry * 1.15, 0.102)
			var p2 := Vector3(-sx * 0.014, ry * 0.7, 0.114)
			var ctube := MeshInstance3D.new()
			ctube.mesh = _make_bezier_tube_mesh(p0, p1, p2, 0.0044, 10, 8)
			ctube.material_override = _conduit_cyan
			side.add_child(ctube)

# ==============================================================================
# 5. UNDER-BARREL FOREGRIP & TRIGGER GUARD
# ==============================================================================
func _build_foregrip_and_trigger_guard() -> void:
	var fg_root := Node3D.new()
	fg_root.name = "ForegripAndTrigger"
	add_child(fg_root)

	# Angled foregrip block extending forward beneath front shroud & lower rails (z = -0.02 .. -0.22)
	var fg_pts := PackedVector2Array([
		Vector2(-0.225, -0.062),
		Vector2(-0.015, -0.062),
		Vector2(-0.015, -0.102),
		Vector2(-0.195, -0.102),
	])
	var fg_body := MeshInstance3D.new()
	fg_body.mesh = _make_side_extruded_mesh(fg_pts, 0.064)
	fg_body.material_override = _mat_gunmetal
	fg_root.add_child(fg_body)

	# Rubberized under-panel + 6 tactile grip ribs
	var pad := MeshInstance3D.new()
	var pm := BoxMesh.new()
	pm.size = Vector3(0.052, 0.010, 0.155)
	pad.mesh = pm
	pad.position = Vector3(0.0, -0.103, -0.108)
	pad.material_override = _mat_polymer
	fg_root.add_child(pad)

	var rib_mesh := BoxMesh.new()
	rib_mesh.size = Vector3(0.058, 0.008, 0.009)
	for i in range(6):
		var zr: float = lerpf(-0.172, -0.048, float(i) / 5.0)
		var rib := MeshInstance3D.new()
		rib.mesh = rib_mesh
		rib.position = Vector3(0.0, -0.108, zr)
		rib.material_override = _mat_dark_alloy
		fg_root.add_child(rib)

	# Trigger Guard loop (z = +0.145 .. +0.235, y = -0.055 .. -0.098)
	var tg_bottom := MeshInstance3D.new()
	var tgb := BoxMesh.new()
	tgb.size = Vector3(0.026, 0.010, 0.095)
	tg_bottom.mesh = tgb
	tg_bottom.position = Vector3(0.0, -0.094, 0.188)
	tg_bottom.material_override = _mat_gunmetal
	fg_root.add_child(tg_bottom)

	var tg_front := MeshInstance3D.new()
	var tgf := BoxMesh.new()
	tgf.size = Vector3(0.026, 0.044, 0.012)
	tg_front.mesh = tgf
	tg_front.position = Vector3(0.0, -0.074, 0.146)
	tg_front.rotation.x = 0.28
	tg_front.material_override = _mat_gunmetal
	fg_root.add_child(tg_front)

	# Curved metallic trigger blade
	var trigger := MeshInstance3D.new()
	var trm := BoxMesh.new()
	trm.size = Vector3(0.008, 0.028, 0.008)
	trigger.mesh = trm
	trigger.position = Vector3(0.0, -0.068, 0.186)
	trigger.rotation.x = -0.35
	trigger.material_override = _mat_steel
	fg_root.add_child(trigger)

# ==============================================================================
# 6. THUMBHOLE STOCK & PISTOL GRIP (WITH OPEN TRIANGULAR CUTOUT)
# ==============================================================================
func _build_thumbhole_stock_and_grip() -> void:
	var stock_root := Node3D.new()
	stock_root.name = "ThumbholeStock"
	add_child(stock_root)

	# Lighter brushed-steel neck bridge connecting receiver rear to buttstock (visible in side & top views)
	var neck := MeshInstance3D.new()
	neck.mesh = _make_beveled_box_mesh(Vector3(0.056, 0.052, 0.115), 0.007)
	neck.position = Vector3(0.0, 0.036, 0.305)
	neck.material_override = _mat_steel
	stock_root.add_child(neck)

	# Lower neck transition spine into top of pistol grip
	var grip_collar := MeshInstance3D.new()
	grip_collar.mesh = _make_beveled_box_mesh(Vector3(0.058, 0.036, 0.085), 0.006)
	grip_collar.position = Vector3(0.0, -0.038, 0.258)
	grip_collar.material_override = _mat_gunmetal
	stock_root.add_child(grip_collar)

	# Angled Pistol Grip (extruded side profile for clean ergonomic sweep)
	var grip_pts := PackedVector2Array([
		Vector2(0.218, -0.052),
		Vector2(0.278, -0.052),
		Vector2(0.326, -0.195),
		Vector2(0.268, -0.218),
	])
	var grip_frame := MeshInstance3D.new()
	grip_frame.mesh = _make_side_extruded_mesh(grip_pts, 0.044)
	grip_frame.material_override = _mat_gunmetal
	stock_root.add_child(grip_frame)

	# Textured dark rubber grip wrap panels
	var grip_wrap_pts := PackedVector2Array([
		Vector2(0.228, -0.072),
		Vector2(0.272, -0.072),
		Vector2(0.312, -0.184),
		Vector2(0.270, -0.200),
	])
	var grip_wrap := MeshInstance3D.new()
	grip_wrap.mesh = _make_side_extruded_mesh(grip_wrap_pts, 0.050)
	grip_wrap.material_override = _mat_polymer
	stock_root.add_child(grip_wrap)

	# Flared grip heel cap
	var heel := MeshInstance3D.new()
	heel.mesh = _make_beveled_box_mesh(Vector3(0.054, 0.018, 0.068), 0.004)
	heel.position = Vector3(0.0, -0.206, 0.296)
	heel.rotation.x = 0.34
	heel.material_override = _mat_steel
	stock_root.add_child(heel)

	# Main Rear Buttstock body (z = +0.35 .. +0.515, cheekpiece + rear vertical spine)
	var stock_upper := MeshInstance3D.new()
	stock_upper.mesh = _make_beveled_box_mesh(Vector3(0.064, 0.088, 0.168), 0.010)
	stock_upper.position = Vector3(0.0, 0.028, 0.432)
	stock_upper.material_override = _mat_gunmetal
	stock_root.add_child(stock_upper)

	# Rear vertical buttstock spine descending behind the thumbhole cutout
	var stock_rear := MeshInstance3D.new()
	stock_rear.mesh = _make_beveled_box_mesh(Vector3(0.060, 0.165, 0.064), 0.008)
	stock_rear.position = Vector3(0.0, -0.054, 0.482)
	stock_rear.material_override = _mat_gunmetal
	stock_root.add_child(stock_rear)

	# Recessed accent plates on stock flanks
	for sx in [-1.0, 1.0]:
		var plate := MeshInstance3D.new()
		var plm := BoxMesh.new()
		plm.size = Vector3(0.006, 0.044, 0.095)
		plate.mesh = plm
		plate.position = Vector3(sx * 0.032, 0.022, 0.430)
		plate.material_override = _mat_dark_alloy
		stock_root.add_child(plate)

	# Rubberized ribbed recoil buttpad (z = +0.520)
	var buttpad := MeshInstance3D.new()
	buttpad.mesh = _make_beveled_box_mesh(Vector3(0.058, 0.195, 0.020), 0.005)
	buttpad.position = Vector3(0.0, -0.032, 0.520)
	buttpad.material_override = _mat_polymer
	stock_root.add_child(buttpad)

	# Swept Lower Thumbhole Strut bridging grip heel to rear stock toe (leaves clean open triangular cutout!)
	var strut_pts := PackedVector2Array([
		Vector2(0.285, -0.208),
		Vector2(0.320, -0.186),
		Vector2(0.456, -0.105),
		Vector2(0.486, -0.130),
		Vector2(0.332, -0.214),
	])
	var strut := MeshInstance3D.new()
	strut.mesh = _make_side_extruded_mesh(strut_pts, 0.036)
	strut.material_override = _mat_steel
	stock_root.add_child(strut)

	# Upper diagonal buttstock web reinforcing the rear corner of the thumbhole
	var web_pts := PackedVector2Array([
		Vector2(0.365, -0.010),
		Vector2(0.455, -0.010),
		Vector2(0.455, -0.095),
		Vector2(0.415, -0.068),
	])
	var web := MeshInstance3D.new()
	web.mesh = _make_side_extruded_mesh(web_pts, 0.038)
	web.material_override = _mat_dark_alloy
	stock_root.add_child(web)

# ==============================================================================
# PROCEDURAL MESH PRIMITIVE BUILDERS (BEVELED BOXES, EXTRUSIONS, BEZIER TUBES)
# ==============================================================================

# Creates a box centered at origin with 45-degree beveled edges along the Z axis
# and chamfered front/back caps for authentic hard-surface metallic specular catches.
static func _make_beveled_box_mesh(size: Vector3, bevel: float) -> ArrayMesh:
	var hx: float = size.x * 0.5
	var hy: float = size.y * 0.5
	var hz: float = size.z * 0.5
	var b: float = clampf(bevel, 0.001, minf(minf(hx, hy), hz) * 0.45)

	# 8-vertex chamfered cross-section in XY plane (CCW)
	var ring: Array[Vector2] = [
		Vector2(-hx + b, -hy),
		Vector2(hx - b, -hy),
		Vector2(hx, -hy + b),
		Vector2(hx, hy - b),
		Vector2(hx - b, hy),
		Vector2(-hx + b, hy),
		Vector2(-hx, hy - b),
		Vector2(-hx, -hy + b),
	]

	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)

	# Side faces along Z from -hz to +hz (Godot CW outward winding)
	var count: int = ring.size()
	for i in range(count):
		var a: Vector2 = ring[i]
		var c: Vector2 = ring[(i + 1) % count]
		var p0 := Vector3(a.x, a.y, -hz)
		var p1 := Vector3(c.x, c.y, -hz)
		var p2 := Vector3(c.x, c.y, hz)
		var p3 := Vector3(a.x, a.y, hz)
		_add_quad(st, p0, p3, p2, p1)

	# Front cap (-hz, facing -Z) & Back cap (+hz, facing +Z)
	var center_front := Vector3(0.0, 0.0, -hz)
	var center_back := Vector3(0.0, 0.0, hz)
	for i in range(count):
		var a: Vector2 = ring[i]
		var c: Vector2 = ring[(i + 1) % count]
		# -Z cap (CW outward)
		st.add_vertex(center_front)
		st.add_vertex(Vector3(a.x, a.y, -hz))
		st.add_vertex(Vector3(c.x, c.y, -hz))
		# +Z cap (CW outward)
		st.add_vertex(center_back)
		st.add_vertex(Vector3(c.x, c.y, hz))
		st.add_vertex(Vector3(a.x, a.y, hz))

	st.generate_normals()
	return st.commit()

# Extrudes a convex 2D side-profile polygon (x = Z coordinate, y = Y coordinate) across X width.
static func _make_side_extruded_mesh(zy_pts: PackedVector2Array, width_x: float) -> ArrayMesh:
	var hx: float = width_x * 0.5
	var n: int = zy_pts.size()
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)

	# Ensure consistent winding by checking signed 2D area
	var area2: float = 0.0
	for i in range(n):
		var a: Vector2 = zy_pts[i]
		var b: Vector2 = zy_pts[(i + 1) % n]
		area2 += (a.x * b.y - b.x * a.y)

	var pts: Array[Vector2] = []
	for i in range(n):
		pts.append(zy_pts[i])
	if area2 < 0.0:
		pts.reverse()

	var centroid := Vector2.ZERO
	for p in pts:
		centroid += p
	centroid /= float(n)

	# Side perimeter faces between -hx and +hx
	for i in range(n):
		var a: Vector2 = pts[i]
		var b: Vector2 = pts[(i + 1) % n]
		var l0 := Vector3(-hx, a.y, a.x)
		var l1 := Vector3(-hx, b.y, b.x)
		var r1 := Vector3(hx, b.y, b.x)
		var r0 := Vector3(hx, a.y, a.x)
		_add_quad(st, l0, l1, r1, r0)

	# Left (-hx) and Right (+hx) flat end faces
	var c_left := Vector3(-hx, centroid.y, centroid.x)
	var c_right := Vector3(hx, centroid.y, centroid.x)
	for i in range(n):
		var a: Vector2 = pts[i]
		var b: Vector2 = pts[(i + 1) % n]
		st.add_vertex(c_left)
		st.add_vertex(Vector3(-hx, b.y, b.x))
		st.add_vertex(Vector3(-hx, a.y, a.x))

		st.add_vertex(c_right)
		st.add_vertex(Vector3(hx, a.y, a.x))
		st.add_vertex(Vector3(hx, b.y, b.x))

	st.generate_normals()
	return st.commit()

# Sweeps a cylindrical tube along a quadratic Bezier curve (p0 -> p1 -> p2).
static func _make_bezier_tube_mesh(
	p0: Vector3,
	p1: Vector3,
	p2: Vector3,
	radius: float,
	segments: int = 10,
	radial_sides: int = 8
) -> ArrayMesh:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)

	var rings: Array[Array] = []
	for s in range(segments + 1):
		var t: float = float(s) / float(segments)
		var omt: float = 1.0 - t
		var pos: Vector3 = omt * omt * p0 + 2.0 * omt * t * p1 + t * t * p2
		var tangent: Vector3 = (2.0 * omt * (p1 - p0) + 2.0 * t * (p2 - p1)).normalized()
		if tangent.length_squared() < 1e-6:
			tangent = Vector3.FORWARD
		var ref_up: Vector3 = Vector3.UP if absf(tangent.y) < 0.92 else Vector3.RIGHT
		var side_x: Vector3 = ref_up.cross(tangent).normalized()
		var side_y: Vector3 = tangent.cross(side_x).normalized()

		var ring_pts: Array[Vector3] = []
		for r in range(radial_sides):
			var ang: float = TAU * float(r) / float(radial_sides)
			var offset: Vector3 = (side_x * cos(ang) + side_y * sin(ang)) * radius
			ring_pts.append(pos + offset)
		rings.append(ring_pts)

	for s in range(segments):
		var r0: Array = rings[s]
		var r1: Array = rings[s + 1]
		for r in range(radial_sides):
			var rn: int = (r + 1) % radial_sides
			_add_quad(st, r0[r] as Vector3, r1[r] as Vector3, r1[rn] as Vector3, r0[rn] as Vector3)

	st.generate_normals()
	return st.commit()

static func _add_quad(st: SurfaceTool, v0: Vector3, v1: Vector3, v2: Vector3, v3: Vector3) -> void:
	st.add_vertex(v0)
	st.add_vertex(v1)
	st.add_vertex(v2)
	st.add_vertex(v0)
	st.add_vertex(v2)
	st.add_vertex(v3)
