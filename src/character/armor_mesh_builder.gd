class_name ArmorMeshBuilder
extends RefCounted

# Procedural 14-segment rigid sci-fi arena gladiator armor builder.
# Matches the standardized 12-bone Skeleton3D hierarchy with zero weight-painting:
# every rigid plate is bound 100% to its bone, with recessed dark-steel joint collars
# at cut planes and a single shared emissive `team_accent_mat` for visor, chest core,
# and rear power-pack status lights.

class ArmorMaterials extends RefCounted:
	var armor: StandardMaterial3D
	var armor_dark: StandardMaterial3D
	var undersuit: StandardMaterial3D
	var joint_steel: StandardMaterial3D
	var team_accent: StandardMaterial3D
	var stump_flesh: StandardMaterial3D

	static func create(accent_color: Color) -> ArmorMaterials:
		var m := ArmorMaterials.new()

		var noise := FastNoiseLite.new()
		noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
		noise.frequency = 0.085
		noise.fractal_octaves = 3

		var wear_tex := NoiseTexture2D.new()
		wear_tex.width = 128
		wear_tex.height = 128
		wear_tex.seamless = true
		wear_tex.noise = noise

		m.armor = StandardMaterial3D.new()
		m.armor.albedo_color = Color(0.24, 0.255, 0.275)
		m.armor.metallic = 0.72
		m.armor.roughness = 0.42
		m.armor.roughness_texture = wear_tex
		m.armor.uv1_triplanar = true

		m.armor_dark = StandardMaterial3D.new()
		m.armor_dark.albedo_color = Color(0.135, 0.145, 0.16)
		m.armor_dark.metallic = 0.62
		m.armor_dark.roughness = 0.50
		m.armor_dark.roughness_texture = wear_tex
		m.armor_dark.uv1_triplanar = true

		m.undersuit = StandardMaterial3D.new()
		m.undersuit.albedo_color = Color(0.08, 0.085, 0.095)
		m.undersuit.metallic = 0.18
		m.undersuit.roughness = 0.78

		m.joint_steel = StandardMaterial3D.new()
		m.joint_steel.albedo_color = Color(0.30, 0.32, 0.35)
		m.joint_steel.metallic = 0.86
		m.joint_steel.roughness = 0.30

		# Single shared team accent material powering visor, chest core, and rear pack lights
		m.team_accent = StandardMaterial3D.new()
		m.team_accent.albedo_color = accent_color
		m.team_accent.emission_enabled = true
		m.team_accent.emission = accent_color
		m.team_accent.emission_energy_multiplier = 2.4
		m.team_accent.roughness = 0.20

		m.stump_flesh = StandardMaterial3D.new()
		m.stump_flesh.albedo_color = Color(0.56, 0.035, 0.045)
		m.stump_flesh.roughness = 0.30
		m.stump_flesh.emission_enabled = true
		m.stump_flesh.emission = Color(0.38, 0.02, 0.02)
		m.stump_flesh.emission_energy_multiplier = 0.55

		return m

# Populates `parent` with the sculpted rigid armor sub-meshes for a given BoneId.
# Used identically by HumanoidRig (live character) and RagdollSystem (severed limbs & gibs).
static func populate_bone_visual(parent: Node3D, bone_id: int, mats: ArmorMaterials) -> void:
	match bone_id:
		GameConstants.BoneId.HEAD:
			_build_head(parent, mats)
		GameConstants.BoneId.CHEST:
			_build_chest_and_rear_pack(parent, mats)
		GameConstants.BoneId.SPINE:
			_build_abdomen(parent, mats)
		GameConstants.BoneId.HIPS:
			_build_pelvis(parent, mats)
		GameConstants.BoneId.UPPER_ARM_L:
			_build_upper_arm(parent, -1.0, mats)
		GameConstants.BoneId.UPPER_ARM_R:
			_build_upper_arm(parent, 1.0, mats)
		GameConstants.BoneId.LOWER_ARM_L:
			_build_forearm_and_gauntlet(parent, -1.0, mats)
		GameConstants.BoneId.LOWER_ARM_R:
			_build_forearm_and_gauntlet(parent, 1.0, mats)
		GameConstants.BoneId.UPPER_LEG_L:
			_build_thigh(parent, -1.0, mats)
		GameConstants.BoneId.UPPER_LEG_R:
			_build_thigh(parent, 1.0, mats)
		GameConstants.BoneId.LOWER_LEG_L:
			_build_shin_and_boot(parent, -1.0, mats)
		GameConstants.BoneId.LOWER_LEG_R:
			_build_shin_and_boot(parent, 1.0, mats)

# Builds a mechanical socket + bloody core stump cap at a severed joint cut plane.
static func build_stump_cap(bone_id: int, mats: ArmorMaterials) -> Node3D:
	var def: Dictionary = HitboxProfile.get_bone_def(bone_id)
	var radius: float = clampf((def["half_extents"] as Vector3).x * 0.78, 0.052, 0.095)

	var root := Node3D.new()
	root.name = "Stump_" + str(def["name"])

	# Outer recessed dark-steel socket ring (clean mechanical cut plane)
	var ring := MeshInstance3D.new()
	var rc := CylinderMesh.new()
	rc.top_radius = radius * 1.08
	rc.bottom_radius = radius * 1.12
	rc.height = 0.032
	rc.radial_segments = 16
	ring.mesh = rc
	ring.material_override = mats.joint_steel
	root.add_child(ring)

	# Inner crimson/cauterized core cap
	var core := MeshInstance3D.new()
	var cc := CylinderMesh.new()
	cc.top_radius = radius * 0.82
	cc.bottom_radius = radius * 0.82
	cc.height = 0.042
	cc.radial_segments = 14
	core.mesh = cc
	core.material_override = mats.stump_flesh
	root.add_child(core)

	# Orient shoulder stumps horizontally along X, neck/limb stumps vertically along Y
	if bone_id == GameConstants.BoneId.UPPER_ARM_L or bone_id == GameConstants.BoneId.UPPER_ARM_R:
		root.rotation.z = PI * 0.5

	return root

# ==============================================================================
# 1. HEAD: SCULPTED SCI-FI HELMET + T-VISOR + NECK COLLAR
# ==============================================================================
static func _build_head(parent: Node3D, mats: ArmorMaterials) -> void:
	# Recessed dark-steel neck joint cylinder right at the bone pivot (clean cut plane)
	var neck := _add_cyl(parent, Vector3(0.0, 0.015, 0.0), 0.064, 0.068, 0.065, mats.joint_steel)
	neck.name = "NeckCollar"

	# Main sculpted faceted helmet cranium
	var dome := _add_beveled(parent, Vector3(0.0, 0.148, 0.005), Vector3(0.215, 0.210, 0.245), 0.046, mats.armor)
	dome.name = "HelmetCranium"

	# Central raised tactical forehead crest ridge
	_add_beveled(parent, Vector3(0.0, 0.242, 0.005), Vector3(0.068, 0.036, 0.205), 0.012, mats.armor_dark)

	# Angled brow overhang above visor (-Z front)
	var brow := _add_beveled(parent, Vector3(0.0, 0.186, -0.098), Vector3(0.185, 0.042, 0.068), 0.012, mats.armor)
	brow.rotation.x = 0.18

	# Sculpted faceplate & tapered chin guard below visor
	var face := _add_beveled(parent, Vector3(0.0, 0.088, -0.088), Vector3(0.148, 0.096, 0.095), 0.022, mats.armor_dark)
	face.rotation.x = -0.14

	# Side cheek armor plates + ear comms pods
	for sx in [-1.0, 1.0]:
		var cheek := _add_beveled(parent, Vector3(sx * 0.092, 0.105, -0.038), Vector3(0.048, 0.095, 0.115), 0.012, mats.armor)
		cheek.rotation.y = sx * 0.22
		var ear := _add_cyl(parent, Vector3(sx * 0.112, 0.135, 0.012), 0.036, 0.036, 0.028, mats.joint_steel)
		ear.rotation.z = PI * 0.5

	# Glowing T-shaped Visor (shared team_accent material)
	var visor_bar := _add_box(parent, Vector3(0.0, 0.148, -0.122), Vector3(0.148, 0.026, 0.024), mats.team_accent)
	visor_bar.name = "VisorMain"
	var visor_dip := _add_box(parent, Vector3(0.0, 0.130, -0.125), Vector3(0.046, 0.024, 0.022), mats.team_accent)
	visor_dip.name = "VisorNose"

# ==============================================================================
# 2. CHEST + INTEGRATED REAR POWER PACK + GLOWING CHEST CORE & PACK LIGHTS
# ==============================================================================
static func _build_chest_and_rear_pack(parent: Node3D, mats: ArmorMaterials) -> void:
	# Ballistic inner torso undersuit core
	_add_beveled(parent, Vector3(0.0, 0.115, 0.0), Vector3(0.34, 0.27, 0.21), 0.04, mats.undersuit)

	# Heavy chamfered V-tapered pectoral chestplate (front -Z)
	var pec_main := _add_beveled(parent, Vector3(0.0, 0.145, -0.055), Vector3(0.405, 0.225, 0.165), 0.042, mats.armor)
	pec_main.name = "ChestPlate"

	# Raised armored collar ring flanking the neck
	for sx in [-1.0, 1.0]:
		var col_guard := _add_beveled(parent, Vector3(sx * 0.125, 0.258, -0.012), Vector3(0.115, 0.052, 0.165), 0.014, mats.armor_dark)
		col_guard.rotation.z = -sx * 0.22

	# Lower sternum bevel guard
	_add_beveled(parent, Vector3(0.0, 0.035, -0.072), Vector3(0.27, 0.085, 0.115), 0.020, mats.armor_dark)

	# Recessed dark housing + Glowing vertical octagonal Chest Core (shared team_accent)
	_add_beveled(parent, Vector3(0.0, 0.148, -0.134), Vector3(0.078, 0.095, 0.022), 0.012, mats.armor_dark)
	var core := _add_beveled(parent, Vector3(0.0, 0.148, -0.143), Vector3(0.040, 0.068, 0.014), 0.008, mats.team_accent)
	core.name = "ChestCoreLight"

	# Recessed dark-steel shoulder socket rings right at shoulder pivots
	for sx in [-1.0, 1.0]:
		var sh_ring := _add_cyl(parent, Vector3(sx * 0.225, 0.205, 0.0), 0.068, 0.068, 0.055, mats.joint_steel)
		sh_ring.rotation.z = PI * 0.5

	# Rear Power Pack (+Z back): twin vertical thruster housings + central bridge + pack lights
	var pack_root := Node3D.new()
	pack_root.name = "RearPowerPack"
	pack_root.position = Vector3(0.0, 0.135, 0.145)
	parent.add_child(pack_root)

	_add_beveled(pack_root, Vector3(0.0, 0.0, -0.015), Vector3(0.24, 0.26, 0.105), 0.024, mats.armor_dark)
	for sx in [-1.0, 1.0]:
		# Twin heavy thruster pods
		_add_beveled(pack_root, Vector3(sx * 0.098, 0.015, 0.025), Vector3(0.092, 0.295, 0.115), 0.022, mats.armor)
		# Lower thruster exhaust nozzle
		_add_cyl(pack_root, Vector3(sx * 0.098, -0.138, 0.028), 0.032, 0.026, 0.040, mats.joint_steel)
		# Twin rear pack status indicator lights (shared team_accent material)
		_add_box(pack_root, Vector3(sx * 0.098, 0.062, 0.084), Vector3(0.032, 0.014, 0.010), mats.team_accent)
		_add_box(pack_root, Vector3(sx * 0.098, -0.028, 0.084), Vector3(0.026, 0.012, 0.010), mats.team_accent)

	# Central rear power-core bar light
	_add_box(pack_root, Vector3(0.0, 0.082, 0.042), Vector3(0.062, 0.016, 0.012), mats.team_accent)

# ==============================================================================
# 3. ABDOMEN (SPINE): SEGMENTED RIBBED BALLISTIC PLATES
# ==============================================================================
static func _build_abdomen(parent: Node3D, mats: ArmorMaterials) -> void:
	_add_beveled(parent, Vector3(0.0, 0.10, 0.0), Vector3(0.29, 0.23, 0.20), 0.04, mats.undersuit)
	# Three stacked chamfered horizontal ab armor plates
	for i in range(3):
		var y: float = lerpf(0.028, 0.165, float(i) / 2.0)
		var w: float = lerpf(0.255, 0.295, float(i) / 2.0)
		_add_beveled(parent, Vector3(0.0, y, -0.038), Vector3(w, 0.056, 0.155), 0.014, mats.armor_dark)
	# Rear lumbar spine plates
	_add_beveled(parent, Vector3(0.0, 0.10, 0.052), Vector3(0.24, 0.20, 0.115), 0.024, mats.armor)

# ==============================================================================
# 4. PELVIS (HIPS): TACTICAL BELT, GROIN ARMOR & HIP SOCKET RINGS
# ==============================================================================
static func _build_pelvis(parent: Node3D, mats: ArmorMaterials) -> void:
	# Waist belt ring
	_add_beveled(parent, Vector3(0.0, 0.062, 0.0), Vector3(0.355, 0.072, 0.245), 0.018, mats.armor_dark)
	# Front & rear pelvic groin armor block
	_add_beveled(parent, Vector3(0.0, -0.035, -0.012), Vector3(0.175, 0.175, 0.235), 0.036, mats.armor)
	# Side hip tasset plates & recessed hip joint collars
	for sx in [-1.0, 1.0]:
		_add_beveled(parent, Vector3(sx * 0.162, 0.005, 0.0), Vector3(0.062, 0.115, 0.185), 0.016, mats.armor)
		_add_cyl(parent, Vector3(sx * 0.110, -0.062, 0.0), 0.068, 0.068, 0.045, mats.joint_steel)

# ==============================================================================
# 5. UPPER ARMS: SCULPTED PAULDRONS + BICEP ARMOR + ELBOW COLLAR
# ==============================================================================
static func _build_upper_arm(parent: Node3D, side_sign: float, mats: ArmorMaterials) -> void:
	# Shoulder joint sphere/collar right at bone origin
	_add_cyl(parent, Vector3(0.0, -0.01, 0.0), 0.058, 0.058, 0.055, mats.joint_steel)

	# Heavy multi-faceted curved shoulder pauldron
	var pauldron := _add_beveled(parent, Vector3(side_sign * 0.042, 0.015, 0.0), Vector3(0.145, 0.148, 0.178), 0.032, mats.armor)
	pauldron.rotation.z = -side_sign * 0.28
	var pauldron_trim := _add_beveled(parent, Vector3(side_sign * 0.055, 0.048, 0.0), Vector3(0.105, 0.042, 0.148), 0.012, mats.armor_dark)
	pauldron_trim.rotation.z = -side_sign * 0.28

	# Bicep undersuit & outer bicep armor shell
	_add_cyl(parent, Vector3(0.0, -0.155, 0.0), 0.056, 0.052, 0.275, mats.undersuit)
	_add_beveled(parent, Vector3(side_sign * 0.012, -0.165, 0.0), Vector3(0.125, 0.185, 0.132), 0.028, mats.armor)

	# Recessed dark-steel elbow joint collar at lower pivot
	var elbow := _add_cyl(parent, Vector3(0.0, -0.305, 0.0), 0.048, 0.048, 0.062, mats.joint_steel)
	elbow.rotation.z = PI * 0.5

# ==============================================================================
# 6. FOREARMS & ARMORED GAUNTLETS (VAMBRACE + WRIST CUFF + GLOVE)
# ==============================================================================
static func _build_forearm_and_gauntlet(parent: Node3D, side_sign: float, mats: ArmorMaterials) -> void:
	# Forearm core
	_add_cyl(parent, Vector3(0.0, -0.135, 0.0), 0.050, 0.042, 0.245, mats.undersuit)

	# Sculpted forearm vambrace armor with outer ridge plate
	_add_beveled(parent, Vector3(side_sign * 0.008, -0.125, 0.0), Vector3(0.112, 0.215, 0.118), 0.024, mats.armor)
	_add_beveled(parent, Vector3(side_sign * 0.042, -0.125, 0.008), Vector3(0.036, 0.185, 0.072), 0.010, mats.armor_dark)

	# Wrist collar
	_add_cyl(parent, Vector3(0.0, -0.252, 0.0), 0.044, 0.042, 0.036, mats.joint_steel)

	# Armored Tactical Gauntlet (Hand segment)
	var hand_root := Node3D.new()
	hand_root.name = "ArmoredGauntlet"
	hand_root.position = Vector3(0.0, -0.305, 0.0)
	parent.add_child(hand_root)
	_add_beveled(hand_root, Vector3(0.0, 0.0, 0.0), Vector3(0.068, 0.092, 0.088), 0.016, mats.armor_dark)
	_add_beveled(hand_root, Vector3(side_sign * 0.018, 0.008, 0.0), Vector3(0.045, 0.068, 0.072), 0.010, mats.armor)
	# Fingers block & angled thumb
	_add_beveled(hand_root, Vector3(0.0, -0.062, -0.008), Vector3(0.052, 0.052, 0.068), 0.012, mats.undersuit)
	var thumb := _add_beveled(hand_root, Vector3(-side_sign * 0.032, -0.024, -0.042), Vector3(0.028, 0.048, 0.028), 0.008, mats.armor_dark)
	thumb.rotation.x = 0.45

# ==============================================================================
# 7. THIGHS: FACETED CUISSE ARMOR + KNEE JOINT DRUM
# ==============================================================================
static func _build_thigh(parent: Node3D, side_sign: float, mats: ArmorMaterials) -> void:
	# Inner ballistic thigh column
	_add_cyl(parent, Vector3(0.0, -0.215, 0.0), 0.082, 0.068, 0.415, mats.undersuit)

	# Heavy sculpted thigh cuisse plate
	_add_beveled(parent, Vector3(side_sign * 0.010, -0.205, -0.008), Vector3(0.178, 0.365, 0.188), 0.040, mats.armor)
	# Outer thigh tactical plate & front central ridge
	_add_beveled(parent, Vector3(side_sign * 0.072, -0.195, 0.0), Vector3(0.052, 0.275, 0.125), 0.014, mats.armor_dark)
	_add_beveled(parent, Vector3(0.0, -0.205, -0.078), Vector3(0.082, 0.315, 0.052), 0.014, mats.armor)

	# Recessed dark-steel knee hinge drum right at knee pivot
	var knee := _add_cyl(parent, Vector3(0.0, -0.445, 0.0), 0.062, 0.062, 0.095, mats.joint_steel)
	knee.rotation.z = PI * 0.5

# ==============================================================================
# 8. SHINS & ARMORED BOOTS (KNEE COP + GREAVE + ANKLE COLLAR + BOOT)
# ==============================================================================
static func _build_shin_and_boot(parent: Node3D, side_sign: float, mats: ArmorMaterials) -> void:
	# Protruding faceted knee cop armor guard
	var knee_cap := _add_beveled(parent, Vector3(0.0, -0.012, -0.068), Vector3(0.118, 0.118, 0.068), 0.024, mats.armor)
	knee_cap.rotation.x = -0.12

	# Inner shin column
	_add_cyl(parent, Vector3(0.0, -0.215, 0.008), 0.064, 0.054, 0.365, mats.undersuit)

	# Sculpted shin greave + contoured rear calf armor
	_add_beveled(parent, Vector3(0.0, -0.195, -0.018), Vector3(0.148, 0.305, 0.145), 0.032, mats.armor)
	_add_beveled(parent, Vector3(0.0, -0.165, 0.056), Vector3(0.132, 0.235, 0.088), 0.024, mats.armor_dark)

	# Ankle joint cuff
	_add_cyl(parent, Vector3(0.0, -0.375, 0.0), 0.058, 0.062, 0.052, mats.joint_steel)

	# Heavy Armored Tactical Boot (Foot segment)
	var boot_root := Node3D.new()
	boot_root.name = "ArmoredBoot"
	boot_root.position = Vector3(0.0, -0.418, -0.042)
	parent.add_child(boot_root)

	# Upper boot armored vamp & side ankle plates
	_add_beveled(boot_root, Vector3(0.0, 0.015, 0.0), Vector3(0.128, 0.086, 0.245), 0.022, mats.armor)
	_add_beveled(boot_root, Vector3(side_sign * 0.052, 0.042, 0.048), Vector3(0.036, 0.062, 0.095), 0.010, mats.armor_dark)
	# Heavy rubberized tread sole
	_add_beveled(boot_root, Vector3(0.0, -0.024, -0.005), Vector3(0.136, 0.032, 0.258), 0.008, mats.undersuit)

# ==============================================================================
# PROCEDURAL GEOMETRY HELPERS (GODOT CW OUTWARD WINDING)
# ==============================================================================
static func _add_box(parent: Node3D, pos: Vector3, size: Vector3, mat: Material) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = size
	mi.mesh = bm
	mi.position = pos
	mi.material_override = mat
	parent.add_child(mi)
	return mi

static func _add_cyl(
	parent: Node3D,
	pos: Vector3,
	top_r: float,
	bot_r: float,
	height: float,
	mat: Material
) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var cm := CylinderMesh.new()
	cm.top_radius = top_r
	cm.bottom_radius = bot_r
	cm.height = height
	cm.radial_segments = 16
	mi.mesh = cm
	mi.position = pos
	mi.material_override = mat
	parent.add_child(mi)
	return mi

static func _add_beveled(
	parent: Node3D,
	pos: Vector3,
	size: Vector3,
	bevel: float,
	mat: Material
) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.mesh = _make_beveled_armor_mesh(size, bevel)
	mi.position = pos
	mi.material_override = mat
	parent.add_child(mi)
	return mi

static func _make_beveled_armor_mesh(size: Vector3, bevel: float) -> ArrayMesh:
	var hx: float = size.x * 0.5
	var hy: float = size.y * 0.5
	var hz: float = size.z * 0.5
	var b: float = clampf(bevel, 0.002, minf(minf(hx, hy), hz) * 0.46)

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
		st.add_vertex(p0)
		st.add_vertex(p3)
		st.add_vertex(p2)
		st.add_vertex(p0)
		st.add_vertex(p2)
		st.add_vertex(p1)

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
