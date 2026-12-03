class_name RocketLauncherMesh
extends Node3D

# High-detail procedural PBR Rocket Launcher mesh matching the multi-view reference:
# - Slotted wide-bore muzzle brake + octagonal chamfered outer heat shroud (-Z forward)
# - Underslung 8-round rotary rocket drum with brass/copper warheads (rotates 45 deg per shot)
# - Beveled receiver with 4 vertical amber shoulder vents & stepped glowing amber side channel
# - Bridged trapezoidal top carry handle, open triangular angled foregrip & swept pistol grip
# - Brushed metallic rear tube flaring into a heat-blued vertex-tinted backblast bell cone

var _drum_pivot: Node3D
var _target_drum_angle: float = 0.0
var _current_drum_angle: float = 0.0

var _amber_strip_mat: StandardMaterial3D
var _amber_vent_mats: Array[StandardMaterial3D] = []
var _accent_light: OmniLight3D
var _flash_timer: float = 0.0
var _last_charge: float = 1.0

var _mat_gunmetal: StandardMaterial3D
var _mat_dark_alloy: StandardMaterial3D
var _mat_steel: StandardMaterial3D
var _mat_polymer: StandardMaterial3D
var _mat_brass: StandardMaterial3D
var _mat_heat_blued: StandardMaterial3D

func build(include_light: bool = true) -> void:
	_create_materials()
	_build_muzzle_and_shroud()
	_build_rotary_rocket_drum()
	_build_receiver_and_amber_strips(include_light)
	_build_carry_handle_and_grips()
	_build_backblast_nozzle()
	set_charge(1.0)

func _process(delta: float) -> void:
	if _drum_pivot != null and absf(_target_drum_angle - _current_drum_angle) > 0.0005:
		_current_drum_angle = lerpf(_current_drum_angle, _target_drum_angle, minf(delta * 14.0, 1.0))
		_drum_pivot.rotation.z = _current_drum_angle

	if _flash_timer > 0.0:
		_flash_timer = maxf(_flash_timer - delta, 0.0)
		_apply_emission_state(_last_charge)

func trigger_fire_cycle() -> void:
	_target_drum_angle += TAU / 8.0 # Rotate 8-round rotary drum by 45 degrees per shot
	_flash_timer = 0.14
	_apply_emission_state(0.0)

func set_charge(charge_01: float) -> void:
	_last_charge = clampf(charge_01, 0.0, 1.0)
	_apply_emission_state(_last_charge)

func _apply_emission_state(charge: float) -> void:
	var flash_boost: float = (_flash_timer / 0.14) * 4.2
	var base_amber := Color(1.0, 0.46, 0.08)
	var hot_amber := Color(1.0, 0.85, 0.42)
	var mix_t: float = clampf(flash_boost * 0.25, 0.0, 1.0)

	if _amber_strip_mat != null:
		_amber_strip_mat.emission = base_amber.lerp(hot_amber, mix_t)
		_amber_strip_mat.emission_energy_multiplier = lerpf(0.45, 2.8, charge) + flash_boost

	var n: int = _amber_vent_mats.size()
	for i in range(n):
		var seg_start: float = float(i) / float(n)
		var seg_end: float = float(i + 1) / float(n)
		var lit: float = clampf((charge - seg_start) / maxf(seg_end - seg_start, 0.001), 0.0, 1.0)
		var vm: StandardMaterial3D = _amber_vent_mats[i]
		vm.emission = base_amber.lerp(hot_amber, mix_t)
		vm.emission_energy_multiplier = lerpf(0.25, 3.0, lit) + flash_boost

	if _accent_light != null:
		_accent_light.light_energy = lerpf(0.18, 0.95, charge) + flash_boost * 0.6

func _create_materials() -> void:
	var noise := FastNoiseLite.new()
	noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	noise.frequency = 0.08
	noise.fractal_octaves = 3

	var wear_tex := NoiseTexture2D.new()
	wear_tex.width = 128
	wear_tex.height = 128
	wear_tex.seamless = true
	wear_tex.noise = noise

	_mat_gunmetal = StandardMaterial3D.new()
	_mat_gunmetal.albedo_color = Color(0.165, 0.175, 0.19)
	_mat_gunmetal.metallic = 0.76
	_mat_gunmetal.roughness = 0.40
	_mat_gunmetal.roughness_texture = wear_tex
	_mat_gunmetal.uv1_triplanar = true

	_mat_dark_alloy = StandardMaterial3D.new()
	_mat_dark_alloy.albedo_color = Color(0.10, 0.11, 0.12)
	_mat_dark_alloy.metallic = 0.70
	_mat_dark_alloy.roughness = 0.45

	_mat_steel = StandardMaterial3D.new()
	_mat_steel.albedo_color = Color(0.44, 0.46, 0.49)
	_mat_steel.metallic = 0.90
	_mat_steel.roughness = 0.26
	_mat_steel.roughness_texture = wear_tex
	_mat_steel.uv1_triplanar = true

	_mat_polymer = StandardMaterial3D.new()
	_mat_polymer.albedo_color = Color(0.075, 0.08, 0.09)
	_mat_polymer.metallic = 0.08
	_mat_polymer.roughness = 0.85

	_mat_brass = StandardMaterial3D.new()
	_mat_brass.albedo_color = Color(0.66, 0.44, 0.22)
	_mat_brass.metallic = 0.92
	_mat_brass.roughness = 0.24

	_mat_heat_blued = StandardMaterial3D.new()
	_mat_heat_blued.vertex_color_use_as_albedo = true
	_mat_heat_blued.metallic = 0.92
	_mat_heat_blued.roughness = 0.25

	_amber_strip_mat = StandardMaterial3D.new()
	_amber_strip_mat.albedo_color = Color(1.0, 0.56, 0.14)
	_amber_strip_mat.emission_enabled = true
	_amber_strip_mat.emission = Color(1.0, 0.46, 0.08)
	_amber_strip_mat.emission_energy_multiplier = 2.6
	_amber_strip_mat.roughness = 0.22

# ==============================================================================
# 1. MUZZLE BRAKE & OCTAGONAL CHAMFERED HEAT SHROUD (-Z forward)
# ==============================================================================
func _build_muzzle_and_shroud() -> void:
	var front_root := Node3D.new()
	front_root.name = "MuzzleAndShroud"
	add_child(front_root)

	# Wide-bore inner launch tube + recessed muzzle brake (z = -0.56 .. -0.42)
	var brake := MeshInstance3D.new()
	var bcyl := CylinderMesh.new()
	bcyl.top_radius = 0.044
	bcyl.bottom_radius = 0.046
	bcyl.height = 0.125
	bcyl.radial_segments = 24
	brake.mesh = bcyl
	brake.rotation.x = PI * 0.5
	brake.position = Vector3(0.0, 0.012, -0.495)
	brake.material_override = _mat_dark_alloy
	front_root.add_child(brake)

	# Machined muzzle front lip ring & deep dark bore cavity
	var lip := MeshInstance3D.new()
	var lc := CylinderMesh.new()
	lc.top_radius = 0.0465
	lc.bottom_radius = 0.0465
	lc.height = 0.016
	lc.radial_segments = 24
	lip.mesh = lc
	lip.rotation.x = PI * 0.5
	lip.position = Vector3(0.0, 0.012, -0.552)
	lip.material_override = _mat_steel
	front_root.add_child(lip)

	var bore := MeshInstance3D.new()
	var boc := CylinderMesh.new()
	boc.top_radius = 0.032
	boc.bottom_radius = 0.032
	boc.height = 0.015
	boc.radial_segments = 18
	bore.mesh = boc
	bore.rotation.x = PI * 0.5
	bore.position = Vector3(0.0, 0.012, -0.556)
	bore.material_override = _mat_polymer
	front_root.add_child(bore)

	# Recessed rectangular muzzle brake vent ports on left/right/top
	var vent_mesh := BoxMesh.new()
	vent_mesh.size = Vector3(0.010, 0.036, 0.022)
	for sx in [-1.0, 1.0]:
		for zv in [-0.518, -0.482]:
			var v := MeshInstance3D.new()
			v.mesh = vent_mesh
			v.position = Vector3(sx * 0.041, 0.012, zv)
			v.material_override = _mat_polymer
			front_root.add_child(v)

	# Stepped front octagonal collar ring (z = -0.44 .. -0.355)
	var front_collar := MeshInstance3D.new()
	front_collar.mesh = _make_octagonal_box_mesh(Vector3(0.132, 0.138, 0.088), 0.032)
	front_collar.position = Vector3(0.0, 0.012, -0.398)
	front_collar.material_override = _mat_gunmetal
	front_root.add_child(front_collar)

	# Dark recessed octagonal face around the muzzle brake exit
	var front_recess := MeshInstance3D.new()
	front_recess.mesh = _make_octagonal_box_mesh(Vector3(0.098, 0.104, 0.014), 0.024)
	front_recess.position = Vector3(0.0, 0.012, -0.440)
	front_recess.material_override = _mat_polymer
	front_root.add_child(front_recess)

	# Main Octagonal Chamfered Outer Heat Shroud (z = -0.355 .. -0.02)
	var shroud := MeshInstance3D.new()
	shroud.mesh = _make_octagonal_box_mesh(Vector3(0.130, 0.136, 0.340), 0.030)
	shroud.position = Vector3(0.0, 0.012, -0.185)
	shroud.material_override = _mat_gunmetal
	front_root.add_child(shroud)

	# Top cooling slot vents (two parallel rows of 5 dark recessed slots on upper bevels)
	var slot_mesh := BoxMesh.new()
	slot_mesh.size = Vector3(0.012, 0.008, 0.036)
	for sx in [-1.0, 1.0]:
		for i in range(5):
			var zs: float = lerpf(-0.325, -0.075, float(i) / 4.0)
			var slot := MeshInstance3D.new()
			slot.mesh = slot_mesh
			slot.position = Vector3(sx * 0.044, 0.068, zs)
			slot.rotation.z = -sx * 0.65
			slot.material_override = _mat_polymer
			front_root.add_child(slot)

	# Side armor step plates & front horizontal amber emitter bar on both flanks
	for sx in [-1.0, 1.0]:
		var plate := MeshInstance3D.new()
		plate.mesh = _make_octagonal_box_mesh(Vector3(0.012, 0.068, 0.115), 0.004)
		plate.position = Vector3(sx * 0.065, -0.004, -0.088)
		plate.material_override = _mat_dark_alloy
		front_root.add_child(plate)

		var amber_bar := MeshInstance3D.new()
		var abm := BoxMesh.new()
		abm.size = Vector3(0.008, 0.014, 0.072)
		amber_bar.mesh = abm
		amber_bar.position = Vector3(sx * 0.069, -0.018, -0.088)
		amber_bar.material_override = _amber_strip_mat
		front_root.add_child(amber_bar)

# ==============================================================================
# 2. UNDERSLUNG 8-ROUND ROTARY ROCKET DRUM (ROTATES 45 DEG PER SHOT)
# ==============================================================================
func _build_rotary_rocket_drum() -> void:
	var drum_frame := Node3D.new()
	drum_frame.name = "RotaryRocketDrum"
	drum_frame.position = Vector3(0.0, -0.092, 0.068)
	add_child(drum_frame)

	# Fixed outer armored end-flanges framing the rotating rocket cylinder
	for sz in [-0.078, 0.078]:
		var flange := MeshInstance3D.new()
		var fc := CylinderMesh.new()
		fc.top_radius = 0.088
		fc.bottom_radius = 0.088
		fc.height = 0.022
		fc.radial_segments = 24
		flange.mesh = fc
		flange.rotation.x = PI * 0.5
		flange.position = Vector3(0.0, 0.0, sz)
		flange.material_override = _mat_gunmetal
		drum_frame.add_child(flange)

		var rim := MeshInstance3D.new()
		var rc := TorusMesh.new()
		rc.inner_radius = 0.078
		rc.outer_radius = 0.092
		rc.rings = 24
		rc.ring_segments = 10
		rim.mesh = rc
		rim.rotation.x = PI * 0.5
		rim.position = Vector3(0.0, 0.0, sz)
		rim.material_override = _mat_dark_alloy
		drum_frame.add_child(rim)

	# Central drum spindle hub protruding forward
	var hub := MeshInstance3D.new()
	var hc := CylinderMesh.new()
	hc.top_radius = 0.028
	hc.bottom_radius = 0.032
	hc.height = 0.195
	hc.radial_segments = 18
	hub.mesh = hc
	hub.rotation.x = PI * 0.5
	hub.position = Vector3(0.0, 0.0, -0.008)
	hub.material_override = _mat_dark_alloy
	drum_frame.add_child(hub)

	# Rotating pivot holding the 8 radially arrayed rockets
	_drum_pivot = Node3D.new()
	_drum_pivot.name = "DrumPivot"
	drum_frame.add_child(_drum_pivot)

	var body_mesh := CylinderMesh.new()
	body_mesh.top_radius = 0.0175
	body_mesh.bottom_radius = 0.0175
	body_mesh.height = 0.125
	body_mesh.radial_segments = 14

	var band_mesh := CylinderMesh.new()
	band_mesh.top_radius = 0.0188
	band_mesh.bottom_radius = 0.0188
	band_mesh.height = 0.014
	band_mesh.radial_segments = 14

	var warhead_mesh := CylinderMesh.new()
	warhead_mesh.top_radius = 0.004
	warhead_mesh.bottom_radius = 0.0172
	warhead_mesh.height = 0.042
	warhead_mesh.radial_segments = 14

	var count: int = 8
	var ring_radius: float = 0.056
	for i in range(count):
		var ang: float = TAU * float(i) / float(count)
		var rx: float = cos(ang) * ring_radius
		var ry: float = sin(ang) * ring_radius

		var r_holder := Node3D.new()
		r_holder.position = Vector3(rx, ry, 0.0)
		_drum_pivot.add_child(r_holder)

		var r_body := MeshInstance3D.new()
		r_body.mesh = body_mesh
		r_body.rotation.x = PI * 0.5
		r_body.position = Vector3(0.0, 0.0, 0.005)
		r_body.material_override = _mat_steel
		r_holder.add_child(r_body)

		var r_band := MeshInstance3D.new()
		r_band.mesh = band_mesh
		r_band.rotation.x = PI * 0.5
		r_band.position = Vector3(0.0, 0.0, -0.042)
		r_band.material_override = _mat_dark_alloy
		r_holder.add_child(r_band)

		# Tapered brass/copper warhead cone pointing -Z
		var head := MeshInstance3D.new()
		head.mesh = warhead_mesh
		head.rotation.x = -PI * 0.5
		head.position = Vector3(0.0, 0.0, -0.075)
		head.material_override = _mat_brass
		r_holder.add_child(head)

# ==============================================================================
# 3. RECEIVER CHASSIS & EMISSIVE AMBER STRIPS + 4 SHOULDER VENTS
# ==============================================================================
func _build_receiver_and_amber_strips(include_light: bool) -> void:
	var rec_root := Node3D.new()
	rec_root.name = "Receiver"
	add_child(rec_root)

	# Heavy reinforced structural collar between heat shroud and receiver (z = -0.018)
	var collar := MeshInstance3D.new()
	collar.mesh = _make_octagonal_box_mesh(Vector3(0.140, 0.148, 0.042), 0.022)
	collar.position = Vector3(0.0, 0.012, -0.018)
	collar.material_override = _mat_dark_alloy
	rec_root.add_child(collar)

	# Main beveled receiver body (z = +0.002 .. +0.25)
	var body := MeshInstance3D.new()
	body.mesh = _make_octagonal_box_mesh(Vector3(0.126, 0.138, 0.250), 0.022)
	body.position = Vector3(0.0, 0.014, 0.125)
	body.material_override = _mat_gunmetal
	rec_root.add_child(body)

	# 4 vertical emissive amber vent slots on BOTH upper receiver shoulders
	var vent_box := BoxMesh.new()
	vent_box.size = Vector3(0.008, 0.024, 0.009)
	for i in range(4):
		var vmat := StandardMaterial3D.new()
		vmat.albedo_color = Color(1.0, 0.58, 0.14)
		vmat.emission_enabled = true
		vmat.emission = Color(1.0, 0.46, 0.08)
		vmat.emission_energy_multiplier = 2.8
		vmat.roughness = 0.2
		_amber_vent_mats.append(vmat)

		var zv: float = lerpf(0.032, 0.112, float(i) / 3.0)
		for sx in [-1.0, 1.0]:
			var vent := MeshInstance3D.new()
			vent.mesh = vent_box
			vent.position = Vector3(sx * 0.056, 0.058, zv)
			vent.rotation.z = -sx * 0.58
			vent.material_override = vmat
			rec_root.add_child(vent)

	# Stepped glowing amber channel running along BOTH flanks of the receiver
	for sx in [-1.0, 1.0]:
		var x_chan: float = sx * 0.064
		# Segment 1: Horizontal front run
		var seg1 := MeshInstance3D.new()
		var s1m := BoxMesh.new()
		s1m.size = Vector3(0.007, 0.011, 0.112)
		seg1.mesh = s1m
		seg1.position = Vector3(x_chan, 0.020, 0.064)
		seg1.material_override = _amber_strip_mat
		rec_root.add_child(seg1)

		# Segment 2: Angled step-down jog
		var seg2 := MeshInstance3D.new()
		var s2m := BoxMesh.new()
		s2m.size = Vector3(0.007, 0.011, 0.044)
		seg2.mesh = s2m
		seg2.position = Vector3(x_chan, 0.005, 0.134)
		seg2.rotation.x = 0.72
		seg2.material_override = _amber_strip_mat
		rec_root.add_child(seg2)

		# Segment 3: Horizontal rear run
		var seg3 := MeshInstance3D.new()
		var s3m := BoxMesh.new()
		s3m.size = Vector3(0.007, 0.011, 0.046)
		seg3.mesh = s3m
		seg3.position = Vector3(x_chan, -0.010, 0.172)
		seg3.material_override = _amber_strip_mat
		rec_root.add_child(seg3)

		# Dark armored shroud frame flanking the stepped amber channel
		var rail_trim := MeshInstance3D.new()
		var rtm := BoxMesh.new()
		rtm.size = Vector3(0.005, 0.008, 0.190)
		rail_trim.mesh = rtm
		rail_trim.position = Vector3(sx * 0.064, 0.032, 0.105)
		rail_trim.material_override = _mat_dark_alloy
		rec_root.add_child(rail_trim)

	if include_light:
		_accent_light = OmniLight3D.new()
		_accent_light.light_color = Color(1.0, 0.50, 0.12)
		_accent_light.light_energy = 0.85
		_accent_light.omni_range = 1.1
		_accent_light.shadow_enabled = false
		_accent_light.position = Vector3(0.0, 0.04, 0.06)
		rec_root.add_child(_accent_light)

# ==============================================================================
# 4. TOP CARRY HANDLE, OPEN TRIANGULAR FOREGRIP & SWEPT PISTOL GRIP
# ==============================================================================
func _build_carry_handle_and_grips() -> void:
	var grip_root := Node3D.new()
	grip_root.name = "HandleAndGrips"
	add_child(grip_root)

	# Bridged Trapezoidal Carry Handle over receiver (z = -0.025 .. +0.185, top y = +0.125)
	var handle_top := MeshInstance3D.new()
	handle_top.mesh = _make_octagonal_box_mesh(Vector3(0.034, 0.022, 0.178), 0.005)
	handle_top.position = Vector3(0.0, 0.124, 0.080)
	handle_top.material_override = _mat_gunmetal
	grip_root.add_child(handle_top)

	var handle_front_pts := PackedVector2Array([
		Vector2(-0.030, 0.072),
		Vector2(0.002, 0.072),
		Vector2(0.022, 0.126),
		Vector2(-0.008, 0.132),
	])
	var handle_front := MeshInstance3D.new()
	handle_front.mesh = _make_side_extruded_mesh(handle_front_pts, 0.034)
	handle_front.material_override = _mat_gunmetal
	grip_root.add_child(handle_front)

	var handle_rear_pts := PackedVector2Array([
		Vector2(0.145, 0.126),
		Vector2(0.175, 0.130),
		Vector2(0.194, 0.072),
		Vector2(0.162, 0.072),
	])
	var handle_rear := MeshInstance3D.new()
	handle_rear.mesh = _make_side_extruded_mesh(handle_rear_pts, 0.034)
	handle_rear.material_override = _mat_gunmetal
	grip_root.add_child(handle_rear)

	# Open Triangular Angled Foregrip under the front heat shroud (z = -0.34 .. -0.10)
	# Upper rail mount bar
	var fg_mount := MeshInstance3D.new()
	fg_mount.mesh = _make_octagonal_box_mesh(Vector3(0.044, 0.020, 0.250), 0.004)
	fg_mount.position = Vector3(0.0, -0.062, -0.220)
	fg_mount.material_override = _mat_dark_alloy
	grip_root.add_child(fg_mount)

	# Front vertical hand-stop tab
	var fg_stop := MeshInstance3D.new()
	fg_stop.mesh = _make_octagonal_box_mesh(Vector3(0.042, 0.044, 0.024), 0.004)
	fg_stop.position = Vector3(0.0, -0.082, -0.332)
	fg_stop.material_override = _mat_gunmetal
	grip_root.add_child(fg_stop)

	# Front angled grip strut descending backward to apex
	var fg_front_pts := PackedVector2Array([
		Vector2(-0.295, -0.068),
		Vector2(-0.258, -0.068),
		Vector2(-0.150, -0.155),
		Vector2(-0.178, -0.172),
	])
	var fg_front := MeshInstance3D.new()
	fg_front.mesh = _make_side_extruded_mesh(fg_front_pts, 0.038)
	fg_front.material_override = _mat_gunmetal
	grip_root.add_child(fg_front)

	# Textured rubber front grip pad along underside of angled strut
	var fg_pad_pts := PackedVector2Array([
		Vector2(-0.290, -0.080),
		Vector2(-0.272, -0.074),
		Vector2(-0.172, -0.156),
		Vector2(-0.188, -0.168),
	])
	var fg_pad := MeshInstance3D.new()
	fg_pad.mesh = _make_side_extruded_mesh(fg_pad_pts, 0.044)
	fg_pad.material_override = _mat_polymer
	grip_root.add_child(fg_pad)

	# Rear return strut closing the open triangular cutout
	var fg_rear_pts := PackedVector2Array([
		Vector2(-0.156, -0.164),
		Vector2(-0.128, -0.152),
		Vector2(-0.098, -0.066),
		Vector2(-0.128, -0.066),
	])
	var fg_rear := MeshInstance3D.new()
	fg_rear.mesh = _make_side_extruded_mesh(fg_rear_pts, 0.036)
	fg_rear.material_override = _mat_gunmetal
	grip_root.add_child(fg_rear)

	# Trigger Guard & Trigger Blade
	var tg_bot := MeshInstance3D.new()
	var tgb := BoxMesh.new()
	tgb.size = Vector3(0.026, 0.010, 0.072)
	tg_bot.mesh = tgb
	tg_bot.position = Vector3(0.0, -0.094, 0.176)
	tg_bot.material_override = _mat_gunmetal
	grip_root.add_child(tg_bot)

	var trigger := MeshInstance3D.new()
	var trm := BoxMesh.new()
	trm.size = Vector3(0.008, 0.026, 0.008)
	trigger.mesh = trm
	trigger.position = Vector3(0.0, -0.070, 0.178)
	trigger.rotation.x = -0.35
	trigger.material_override = _mat_steel
	grip_root.add_child(trigger)

	# Swept Rear Pistol Grip (z = +0.195 .. +0.285, y = -0.052 .. -0.215)
	var pg_pts := PackedVector2Array([
		Vector2(0.198, -0.050),
		Vector2(0.256, -0.050),
		Vector2(0.296, -0.198),
		Vector2(0.242, -0.218),
	])
	var pg_frame := MeshInstance3D.new()
	pg_frame.mesh = _make_side_extruded_mesh(pg_pts, 0.044)
	pg_frame.material_override = _mat_gunmetal
	grip_root.add_child(pg_frame)

	var pg_wrap_pts := PackedVector2Array([
		Vector2(0.208, -0.074),
		Vector2(0.248, -0.074),
		Vector2(0.282, -0.186),
		Vector2(0.244, -0.202),
	])
	var pg_wrap := MeshInstance3D.new()
	pg_wrap.mesh = _make_side_extruded_mesh(pg_wrap_pts, 0.050)
	pg_wrap.material_override = _mat_polymer
	grip_root.add_child(pg_wrap)

# ==============================================================================
# 5. BACKBLAST EXHAUST NOZZLE (BRUSHED CYLINDER + HEAT-BLUED FLARED BELL CONE)
# ==============================================================================
func _build_backblast_nozzle() -> void:
	var nozzle_root := Node3D.new()
	nozzle_root.name = "BackblastNozzle"
	add_child(nozzle_root)

	# Brushed metallic rear exhaust cylinder (z = +0.245 .. +0.360)
	var rear_tube := MeshInstance3D.new()
	var rtc := CylinderMesh.new()
	rtc.top_radius = 0.050
	rtc.bottom_radius = 0.052
	rtc.height = 0.118
	rtc.radial_segments = 24
	rear_tube.mesh = rtc
	rear_tube.rotation.x = PI * 0.5
	rear_tube.position = Vector3(0.0, 0.014, 0.302)
	rear_tube.material_override = _mat_steel
	nozzle_root.add_child(rear_tube)

	# Raised machined collar ring between brushed cylinder and flared cone
	var ring := MeshInstance3D.new()
	var rc := CylinderMesh.new()
	rc.top_radius = 0.055
	rc.bottom_radius = 0.055
	rc.height = 0.015
	rc.radial_segments = 24
	ring.mesh = rc
	ring.rotation.x = PI * 0.5
	ring.position = Vector3(0.0, 0.014, 0.358)
	ring.material_override = _mat_steel
	nozzle_root.add_child(ring)

	# Heat-blued flared bell cone with smooth Venturi curve + vertex color tempering gradient
	var bell := MeshInstance3D.new()
	bell.mesh = _make_heat_blued_bell_mesh(0.362, 0.470, 28)
	bell.position = Vector3(0.0, 0.014, 0.0)
	bell.material_override = _mat_heat_blued
	nozzle_root.add_child(bell)

	# Dark inner exhaust throat plug
	var throat := MeshInstance3D.new()
	var thc := CylinderMesh.new()
	thc.top_radius = 0.054
	thc.bottom_radius = 0.044
	thc.height = 0.025
	thc.radial_segments = 20
	throat.mesh = thc
	throat.rotation.x = PI * 0.5
	throat.position = Vector3(0.0, 0.014, 0.452)
	throat.material_override = _mat_polymer
	nozzle_root.add_child(throat)

# ==============================================================================
# PROCEDURAL MESH PRIMITIVE BUILDERS (GODOT CW OUTWARD WINDING)
# ==============================================================================
static func _make_octagonal_box_mesh(size: Vector3, bevel: float) -> ArrayMesh:
	var hx: float = size.x * 0.5
	var hy: float = size.y * 0.5
	var hz: float = size.z * 0.5
	var b: float = clampf(bevel, 0.001, minf(minf(hx, hy), hz) * 0.48)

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

	var count: int = ring.size()
	for i in range(count):
		var a: Vector2 = ring[i]
		var c: Vector2 = ring[(i + 1) % count]
		var p0 := Vector3(a.x, a.y, -hz)
		var p1 := Vector3(c.x, c.y, -hz)
		var p2 := Vector3(c.x, c.y, hz)
		var p3 := Vector3(a.x, a.y, hz)
		_add_quad(st, p0, p3, p2, p1)

	var center_front := Vector3(0.0, 0.0, -hz)
	var center_back := Vector3(0.0, 0.0, hz)
	for i in range(count):
		var a: Vector2 = ring[i]
		var c: Vector2 = ring[(i + 1) % count]
		st.add_vertex(center_front)
		st.add_vertex(Vector3(a.x, a.y, -hz))
		st.add_vertex(Vector3(c.x, c.y, -hz))

		st.add_vertex(center_back)
		st.add_vertex(Vector3(c.x, c.y, hz))
		st.add_vertex(Vector3(a.x, a.y, hz))

	st.generate_normals()
	return st.commit()

static func _make_side_extruded_mesh(zy_pts: PackedVector2Array, width_x: float) -> ArrayMesh:
	var hx: float = width_x * 0.5
	var n: int = zy_pts.size()
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)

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

	for i in range(n):
		var a: Vector2 = pts[i]
		var b: Vector2 = pts[(i + 1) % n]
		var l0 := Vector3(-hx, a.y, a.x)
		var l1 := Vector3(-hx, b.y, b.x)
		var r1 := Vector3(hx, b.y, b.x)
		var r0 := Vector3(hx, a.y, a.x)
		_add_quad(st, l0, l1, r1, r0)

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

# Builds a flared backblast bell cone along +Z with heat-tempered steel->bronze->violet->char vertex colors.
static func _make_heat_blued_bell_mesh(z_start: float, z_end: float, radial_sides: int = 28) -> ArrayMesh:
	var profile: Array[Dictionary] = [
		{"t": 0.00, "r": 0.049, "col": Color(0.56, 0.58, 0.62)}, # Brushed steel
		{"t": 0.22, "r": 0.046, "col": Color(0.68, 0.48, 0.24)}, # Straw/bronze heat temper
		{"t": 0.48, "r": 0.053, "col": Color(0.52, 0.34, 0.48)}, # Violet transition
		{"t": 0.74, "r": 0.065, "col": Color(0.24, 0.30, 0.56)}, # Heat-blued indigo
		{"t": 0.92, "r": 0.074, "col": Color(0.20, 0.22, 0.26)}, # Flared outer lip
		{"t": 1.00, "r": 0.071, "col": Color(0.15, 0.16, 0.19)}, # Rolled rear edge
	]

	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)

	var rings: Array[Array] = []
	var colors: Array[Color] = []
	for step in profile:
		var z: float = lerpf(z_start, z_end, float(step["t"]))
		var rad: float = float(step["r"])
		colors.append(step["col"] as Color)
		var ring_pts: Array[Vector3] = []
		for r in range(radial_sides):
			var ang: float = TAU * float(r) / float(radial_sides)
			ring_pts.append(Vector3(cos(ang) * rad, sin(ang) * rad, z))
		rings.append(ring_pts)

	# Verify outward CW winding for rings progressing along +Z:
	# At ang=0 (+X), p0=(R,0,z0), p1=(R,d,z0), p2=(R,d,z1), p3=(R,0,z1).
	# (p2 - p0) x (p3 - p0) = (0, d, dz) x (0, 0, dz) = (+d*dz, 0, 0) = +X OUTWARD!
	for s in range(rings.size() - 1):
		var r0: Array = rings[s]
		var r1: Array = rings[s + 1]
		var c0: Color = colors[s]
		var c1: Color = colors[s + 1]
		for r in range(radial_sides):
			var rn: int = (r + 1) % radial_sides
			var p0: Vector3 = r0[r]
			var p1: Vector3 = r0[rn]
			var p2: Vector3 = r1[rn]
			var p3: Vector3 = r1[r]

			st.set_color(c0)
			st.add_vertex(p0)
			st.set_color(c1)
			st.add_vertex(p3)
			st.set_color(c1)
			st.add_vertex(p2)

			st.set_color(c0)
			st.add_vertex(p0)
			st.set_color(c1)
			st.add_vertex(p2)
			st.set_color(c0)
			st.add_vertex(p1)

	st.generate_normals()
	return st.commit()

static func _add_quad(st: SurfaceTool, v0: Vector3, v1: Vector3, v2: Vector3, v3: Vector3) -> void:
	st.add_vertex(v0)
	st.add_vertex(v1)
	st.add_vertex(v2)
	st.add_vertex(v0)
	st.add_vertex(v2)
	st.add_vertex(v3)
