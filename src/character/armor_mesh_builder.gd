class_name ArmorMeshBuilder
extends RefCounted

# Procedural 14-segment rigid sci-fi arena gladiator armor builder.
# Matches the standardized 12-bone Skeleton3D hierarchy with zero weight-painting:
# every rigid plate is bound 100% to its bone, with recessed dark-steel joint collars
# at cut planes and a single shared emissive `team_accent_mat` for visor, chest core,
# and rear power-pack status lights.

static var _shared_wear_tex: NoiseTexture2D
static var _shared_base_mats: Dictionary = {}
static var _beveled_mesh_cache: Dictionary = {}
static var _cyl_mesh_cache: Dictionary = {}
static var _box_mesh_cache: Dictionary = {}

class ArmorMaterials extends RefCounted:
	var armor: StandardMaterial3D
	var armor_dark: StandardMaterial3D
	var undersuit: StandardMaterial3D
	var joint_steel: StandardMaterial3D
	var team_accent: StandardMaterial3D
	var stump_flesh: StandardMaterial3D
	var stump_bone: StandardMaterial3D
	var skin: StandardMaterial3D
	var hair: StandardMaterial3D
	var cargo_cloth: StandardMaterial3D
	var leather_glove: StandardMaterial3D

	static func create(accent_color: Color) -> ArmorMaterials:
		var base: Dictionary = ArmorMeshBuilder._get_shared_base_materials()
		var m := ArmorMaterials.new()
		m.undersuit = base["undersuit"]
		m.joint_steel = base["joint_steel"]
		m.stump_flesh = base["stump_flesh"]
		m.stump_bone = base["stump_bone"]
		m.skin = base["skin"]
		m.hair = base["hair"]
		m.leather_glove = base["leather_glove"]

		# Full-body high-visibility painted team armor (arena FPS brightskin readability in daylight & shadow!)
		m.armor = StandardMaterial3D.new()
		m.armor.metallic = 0.26
		m.armor.roughness = 0.36
		m.armor.roughness_texture = ArmorMeshBuilder._shared_wear_tex
		m.armor.uv1_triplanar = true
		m.armor.emission_enabled = true
		m.armor.emission_energy_multiplier = 0.30

		# Secondary team-tinted trim plates
		m.armor_dark = StandardMaterial3D.new()
		m.armor_dark.metallic = 0.42
		m.armor_dark.roughness = 0.46
		m.armor_dark.roughness_texture = ArmorMeshBuilder._shared_wear_tex
		m.armor_dark.uv1_triplanar = true
		m.armor_dark.emission_enabled = true
		m.armor_dark.emission_energy_multiplier = 0.14

		# Commando fatigues in rich bold team colors so unhelmeted classes read instantly too
		m.cargo_cloth = StandardMaterial3D.new()
		m.cargo_cloth.metallic = 0.08
		m.cargo_cloth.roughness = 0.76
		m.cargo_cloth.roughness_texture = ArmorMeshBuilder._shared_wear_tex
		m.cargo_cloth.uv1_triplanar = true
		m.cargo_cloth.emission_enabled = true
		m.cargo_cloth.emission_energy_multiplier = 0.22

		# High-intensity emissive team accent (visor, chest core, shoulder chevrons, back spine & pack lights)
		m.team_accent = StandardMaterial3D.new()
		m.team_accent.emission_enabled = true
		m.team_accent.emission_energy_multiplier = 3.2
		m.team_accent.roughness = 0.18

		m.apply_accent_color(accent_color)
		return m

	func apply_accent_color(accent_color: Color) -> void:
		if armor != null:
			armor.albedo_color = accent_color.lerp(Color(0.95, 0.96, 1.0), 0.10)
			armor.emission = accent_color
		if armor_dark != null:
			armor_dark.albedo_color = accent_color.lerp(Color(0.08, 0.09, 0.11), 0.62)
			armor_dark.emission = accent_color
		if cargo_cloth != null:
			cargo_cloth.albedo_color = accent_color.lerp(Color(0.10, 0.11, 0.12), 0.26)
			cargo_cloth.emission = accent_color
		if team_accent != null:
			team_accent.albedo_color = accent_color.lerp(Color.WHITE, 0.25)
			team_accent.emission = accent_color

static func _get_shared_base_materials() -> Dictionary:
	if not _shared_base_mats.is_empty():
		return _shared_base_mats

	var noise := FastNoiseLite.new()
	noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	noise.frequency = 0.085
	noise.fractal_octaves = 3

	_shared_wear_tex = NoiseTexture2D.new()
	_shared_wear_tex.width = 128
	_shared_wear_tex.height = 128
	_shared_wear_tex.seamless = true
	_shared_wear_tex.noise = noise

	var armor := StandardMaterial3D.new()
	armor.albedo_color = Color(0.24, 0.255, 0.275)
	armor.metallic = 0.72
	armor.roughness = 0.42
	armor.roughness_texture = _shared_wear_tex
	armor.uv1_triplanar = true

	var armor_dark := StandardMaterial3D.new()
	armor_dark.albedo_color = Color(0.135, 0.145, 0.16)
	armor_dark.metallic = 0.62
	armor_dark.roughness = 0.50
	armor_dark.roughness_texture = _shared_wear_tex
	armor_dark.uv1_triplanar = true

	var undersuit := StandardMaterial3D.new()
	undersuit.albedo_color = Color(0.08, 0.085, 0.095)
	undersuit.metallic = 0.18
	undersuit.roughness = 0.78

	var joint_steel := StandardMaterial3D.new()
	joint_steel.albedo_color = Color(0.30, 0.32, 0.35)
	joint_steel.metallic = 0.86
	joint_steel.roughness = 0.30

	var stump_flesh := StandardMaterial3D.new()
	stump_flesh.albedo_color = Color(0.52, 0.025, 0.032)
	stump_flesh.roughness = 0.22
	stump_flesh.metallic = 0.08
	stump_flesh.emission_enabled = true
	stump_flesh.emission = Color(0.28, 0.015, 0.015)
	stump_flesh.emission_energy_multiplier = 0.45

	var stump_bone := StandardMaterial3D.new()
	stump_bone.albedo_color = Color(0.86, 0.82, 0.74)
	stump_bone.roughness = 0.48
	stump_bone.metallic = 0.04

	var skin := StandardMaterial3D.new()
	skin.albedo_color = Color(0.68, 0.49, 0.38)
	skin.metallic = 0.02
	skin.roughness = 0.56
	skin.roughness_texture = _shared_wear_tex
	skin.uv1_triplanar = true

	var hair := StandardMaterial3D.new()
	hair.albedo_color = Color(0.16, 0.12, 0.09)
	hair.metallic = 0.04
	hair.roughness = 0.86

	var cargo_cloth := StandardMaterial3D.new()
	cargo_cloth.albedo_color = Color(0.18, 0.20, 0.17)
	cargo_cloth.metallic = 0.06
	cargo_cloth.roughness = 0.84
	cargo_cloth.roughness_texture = _shared_wear_tex
	cargo_cloth.uv1_triplanar = true

	var leather_glove := StandardMaterial3D.new()
	leather_glove.albedo_color = Color(0.11, 0.115, 0.12)
	leather_glove.metallic = 0.14
	leather_glove.roughness = 0.64

	_shared_base_mats = {
		"armor": armor,
		"armor_dark": armor_dark,
		"undersuit": undersuit,
		"joint_steel": joint_steel,
		"stump_flesh": stump_flesh,
		"stump_bone": stump_bone,
		"skin": skin,
		"hair": hair,
		"cargo_cloth": cargo_cloth,
		"leather_glove": leather_glove,
	}
	return _shared_base_mats

# Populates `parent` with the sculpted sub-meshes for a given BoneId and character variant ("armored" or "commando").
static func populate_bone_visual(
	parent: Node3D,
	bone_id: int,
	mats: ArmorMaterials,
	variant: String = "armored"
) -> void:
	if variant == "commando":
		_populate_commando_bone(parent, bone_id, mats)
		return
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

# Builds a cut-plane stump cap (mechanical socket + crimson core for armored; torn flesh + bone marrow for commando).
static func build_stump_cap(bone_id: int, mats: ArmorMaterials, variant: String = "armored") -> Node3D:
	var def: Dictionary = HitboxProfile.get_bone_def(bone_id)
	var radius: float = clampf((def["half_extents"] as Vector3).x * 0.78, 0.052, 0.095)

	var root := Node3D.new()
	root.name = "Stump_" + str(def["name"])

	var organic_cut: bool = (variant == "commando") and (
		bone_id == GameConstants.BoneId.HEAD
		or bone_id == GameConstants.BoneId.UPPER_ARM_L
		or bone_id == GameConstants.BoneId.LOWER_ARM_L
		or bone_id == GameConstants.BoneId.UPPER_ARM_R
		or bone_id == GameConstants.BoneId.LOWER_ARM_R
	)

	var ring := MeshInstance3D.new()
	var rc := CylinderMesh.new()
	rc.top_radius = radius * 1.04
	rc.bottom_radius = radius * 1.08
	rc.height = 0.032
	rc.radial_segments = 16
	ring.mesh = rc
	ring.material_override = mats.stump_flesh if organic_cut else mats.joint_steel
	root.add_child(ring)

	var core := MeshInstance3D.new()
	var cc := CylinderMesh.new()
	cc.top_radius = radius * (0.42 if organic_cut else 0.82)
	cc.bottom_radius = radius * (0.42 if organic_cut else 0.82)
	cc.height = 0.048
	cc.radial_segments = 14
	core.mesh = cc
	core.material_override = mats.stump_bone if organic_cut else mats.stump_flesh
	root.add_child(core)

	if not organic_cut:
		# Exposed white bone stub inside armored limb cut plane too
		var bone_stub := MeshInstance3D.new()
		var bc := CylinderMesh.new()
		bc.top_radius = radius * 0.30
		bc.bottom_radius = radius * 0.30
		bc.height = 0.054
		bc.radial_segments = 10
		bone_stub.mesh = bc
		bone_stub.material_override = mats.stump_bone
		root.add_child(bone_stub)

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

	# Heavy multi-faceted curved shoulder pauldron + glowing team chevron bar
	var pauldron := _add_beveled(parent, Vector3(side_sign * 0.042, 0.015, 0.0), Vector3(0.158, 0.158, 0.190), 0.032, mats.armor)
	pauldron.rotation.z = -side_sign * 0.28
	var pauldron_trim := _add_beveled(parent, Vector3(side_sign * 0.062, 0.052, 0.0), Vector3(0.112, 0.044, 0.156), 0.012, mats.team_accent)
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
# COMMANDO VARIANT (SARGE-STYLE UNHELMETED COMMANDO, IDENTICAL BONES & HITBOXES)
# ==============================================================================
static func _populate_commando_bone(parent: Node3D, bone_id: int, mats: ArmorMaterials) -> void:
	match bone_id:
		GameConstants.BoneId.HEAD:
			_build_commando_head(parent, mats)
		GameConstants.BoneId.CHEST:
			_build_commando_chest_and_pack(parent, mats)
		GameConstants.BoneId.SPINE:
			_build_commando_abdomen(parent, mats)
		GameConstants.BoneId.HIPS:
			_build_commando_pelvis(parent, mats)
		GameConstants.BoneId.UPPER_ARM_L:
			_build_commando_upper_arm(parent, -1.0, mats)
		GameConstants.BoneId.UPPER_ARM_R:
			_build_commando_upper_arm(parent, 1.0, mats)
		GameConstants.BoneId.LOWER_ARM_L:
			_build_commando_forearm(parent, -1.0, mats)
		GameConstants.BoneId.LOWER_ARM_R:
			_build_commando_forearm(parent, 1.0, mats)
		GameConstants.BoneId.UPPER_LEG_L:
			_build_commando_thigh(parent, -1.0, mats)
		GameConstants.BoneId.UPPER_LEG_R:
			_build_commando_thigh(parent, 1.0, mats)
		GameConstants.BoneId.LOWER_LEG_L:
			_build_commando_shin_and_boot(parent, -1.0, mats)
		GameConstants.BoneId.LOWER_LEG_R:
			_build_commando_shin_and_boot(parent, 1.0, mats)

static func _build_commando_head(parent: Node3D, mats: ArmorMaterials) -> void:
	# Muscular neck cylinder
	_add_cyl(parent, Vector3(0.0, 0.022, 0.0), 0.062, 0.068, 0.078, mats.skin)

	# Sculpted jaw & cranium
	_add_beveled(parent, Vector3(0.0, 0.145, -0.004), Vector3(0.172, 0.195, 0.205), 0.044, mats.skin)
	# Square jawline & chin
	_add_beveled(parent, Vector3(0.0, 0.088, -0.028), Vector3(0.148, 0.082, 0.148), 0.028, mats.skin)

	# Short military buzz-cut hair cap + bold glowing team tactical headband (instant team ID on commandos!)
	_add_beveled(parent, Vector3(0.0, 0.212, 0.014), Vector3(0.176, 0.072, 0.204), 0.030, mats.hair)
	_add_beveled(parent, Vector3(0.0, 0.168, 0.075), Vector3(0.162, 0.105, 0.068), 0.024, mats.hair)
	_add_beveled(parent, Vector3(0.0, 0.194, -0.002), Vector3(0.186, 0.036, 0.216), 0.010, mats.team_accent)

	# Stern brow ridge, nose bridge, recessed eyes & ears (-Z front)
	_add_beveled(parent, Vector3(0.0, 0.172, -0.098), Vector3(0.132, 0.022, 0.026), 0.006, mats.skin)
	_add_beveled(parent, Vector3(0.0, 0.138, -0.108), Vector3(0.028, 0.042, 0.028), 0.008, mats.skin)
	for sx in [-1.0, 1.0]:
		_add_box(parent, Vector3(sx * 0.034, 0.156, -0.102), Vector3(0.026, 0.011, 0.010), mats.hair)
		_add_beveled(parent, Vector3(sx * 0.090, 0.138, 0.008), Vector3(0.022, 0.052, 0.036), 0.008, mats.skin)

static func _build_commando_chest_and_pack(parent: Node3D, mats: ArmorMaterials) -> void:
	# Bare muscular upper torso & traps
	_add_beveled(parent, Vector3(0.0, 0.135, 0.0), Vector3(0.365, 0.265, 0.215), 0.055, mats.skin)
	_add_beveled(parent, Vector3(0.0, 0.252, 0.008), Vector3(0.245, 0.065, 0.145), 0.024, mats.skin)

	# Compact tactical armored chest harness/bib (-Z front) + glowing chest core (team_accent)
	_add_beveled(parent, Vector3(0.0, 0.142, -0.062), Vector3(0.335, 0.195, 0.135), 0.036, mats.armor)
	_add_beveled(parent, Vector3(0.0, 0.148, -0.126), Vector3(0.072, 0.092, 0.020), 0.012, mats.armor_dark)
	var core := _add_beveled(parent, Vector3(0.0, 0.148, -0.135), Vector3(0.038, 0.066, 0.012), 0.008, mats.team_accent)
	core.name = "ChestCoreLight"

	# Heavy shoulder harness straps & lower rib belt clamping chest bib to rear power pack
	for sx in [-1.0, 1.0]:
		_add_beveled(parent, Vector3(sx * 0.132, 0.246, 0.002), Vector3(0.062, 0.048, 0.235), 0.012, mats.armor_dark)
		_add_beveled(parent, Vector3(sx * 0.178, 0.062, 0.006), Vector3(0.044, 0.048, 0.235), 0.010, mats.armor_dark)

	# Same twin-thruster Rear Power Pack on +Z back sharing team_accent lights
	var pack_root := Node3D.new()
	pack_root.name = "RearPowerPack"
	pack_root.position = Vector3(0.0, 0.135, 0.145)
	parent.add_child(pack_root)

	_add_beveled(pack_root, Vector3(0.0, 0.0, -0.015), Vector3(0.23, 0.25, 0.105), 0.024, mats.armor_dark)
	for sx in [-1.0, 1.0]:
		_add_beveled(pack_root, Vector3(sx * 0.094, 0.015, 0.025), Vector3(0.088, 0.285, 0.112), 0.022, mats.armor)
		_add_cyl(pack_root, Vector3(sx * 0.094, -0.132, 0.028), 0.030, 0.024, 0.038, mats.joint_steel)
		_add_box(pack_root, Vector3(sx * 0.094, 0.060, 0.082), Vector3(0.030, 0.014, 0.010), mats.team_accent)
		_add_box(pack_root, Vector3(sx * 0.094, -0.028, 0.082), Vector3(0.024, 0.012, 0.010), mats.team_accent)
	_add_box(pack_root, Vector3(0.0, 0.080, 0.042), Vector3(0.058, 0.015, 0.012), mats.team_accent)

static func _build_commando_abdomen(parent: Node3D, mats: ArmorMaterials) -> void:
	# Bare muscular torso core + sculpted 6-pack abdominal contours
	_add_beveled(parent, Vector3(0.0, 0.105, 0.0), Vector3(0.295, 0.235, 0.205), 0.046, mats.skin)
	for row in range(3):
		var y: float = lerpf(0.032, 0.158, float(row) / 2.0)
		for sx in [-1.0, 1.0]:
			_add_beveled(parent, Vector3(sx * 0.054, y, -0.084), Vector3(0.088, 0.048, 0.048), 0.018, mats.skin)

static func _build_commando_pelvis(parent: Node3D, mats: ArmorMaterials) -> void:
	# Heavy webbed military belt + steel buckle
	_add_beveled(parent, Vector3(0.0, 0.064, 0.0), Vector3(0.345, 0.068, 0.238), 0.016, mats.armor_dark)
	_add_beveled(parent, Vector3(0.0, 0.064, -0.120), Vector3(0.072, 0.056, 0.022), 0.008, mats.joint_steel)
	# Cargo trousers hip block
	_add_beveled(parent, Vector3(0.0, -0.032, 0.0), Vector3(0.335, 0.168, 0.232), 0.040, mats.cargo_cloth)

static func _build_commando_upper_arm(parent: Node3D, side_sign: float, mats: ArmorMaterials) -> void:
	# Bare muscular deltoid shoulder cap & heavy bicep/tricep column
	var delt := MeshInstance3D.new()
	var sp := SphereMesh.new()
	sp.radius = 0.084
	sp.height = 0.168
	sp.radial_segments = 16
	sp.rings = 10
	delt.mesh = sp
	delt.position = Vector3(side_sign * 0.012, -0.018, 0.0)
	delt.material_override = mats.skin
	parent.add_child(delt)

	_add_cyl(parent, Vector3(0.0, -0.155, 0.0), 0.072, 0.058, 0.285, mats.skin)

static func _build_commando_forearm(parent: Node3D, side_sign: float, mats: ArmorMaterials) -> void:
	# Bare muscular forearm tapering to wrist
	_add_cyl(parent, Vector3(0.0, -0.125, 0.0), 0.058, 0.044, 0.245, mats.skin)

	# Fingerless tactical combat glove + wrist strap
	var hand_root := Node3D.new()
	hand_root.name = "TacticalGlove"
	hand_root.position = Vector3(0.0, -0.295, 0.0)
	parent.add_child(hand_root)
	_add_cyl(hand_root, Vector3(0.0, 0.055, 0.0), 0.046, 0.045, 0.036, mats.leather_glove)
	_add_beveled(hand_root, Vector3(0.0, 0.005, 0.0), Vector3(0.066, 0.082, 0.084), 0.016, mats.leather_glove)
	_add_beveled(hand_root, Vector3(side_sign * 0.018, 0.012, 0.0), Vector3(0.038, 0.048, 0.068), 0.008, mats.armor_dark)
	# Bare exposed fingers & thumb tip
	_add_beveled(hand_root, Vector3(0.0, -0.058, -0.006), Vector3(0.050, 0.048, 0.064), 0.012, mats.skin)
	var thumb := _add_beveled(hand_root, Vector3(-side_sign * 0.030, -0.022, -0.040), Vector3(0.026, 0.044, 0.026), 0.008, mats.skin)
	thumb.rotation.x = 0.45

static func _build_commando_thigh(parent: Node3D, side_sign: float, mats: ArmorMaterials) -> void:
	# Baggy tactical cargo trouser leg
	_add_cyl(parent, Vector3(0.0, -0.215, 0.0), 0.096, 0.078, 0.425, mats.cargo_cloth)
	# Side cargo utility pocket + twin leg harness straps
	_add_beveled(parent, Vector3(side_sign * 0.084, -0.185, 0.0), Vector3(0.048, 0.165, 0.125), 0.012, mats.cargo_cloth)
	for ys in [-0.125, -0.255]:
		_add_cyl(parent, Vector3(0.0, ys, 0.0), 0.095, 0.095, 0.024, mats.armor_dark)

static func _build_commando_shin_and_boot(parent: Node3D, side_sign: float, mats: ArmorMaterials) -> void:
	# Strapped dark tactical knee pad
	var kpad := _add_beveled(parent, Vector3(0.0, -0.012, -0.068), Vector3(0.112, 0.115, 0.062), 0.024, mats.armor_dark)
	kpad.rotation.x = -0.10
	# Lower cargo trouser cuff
	_add_cyl(parent, Vector3(0.0, -0.175, 0.005), 0.078, 0.064, 0.285, mats.cargo_cloth)
	# Heavy laced tactical combat boot
	_add_cyl(parent, Vector3(0.0, -0.345, 0.0), 0.064, 0.066, 0.115, mats.armor_dark)
	var boot_root := Node3D.new()
	boot_root.name = "CombatBoot"
	boot_root.position = Vector3(0.0, -0.418, -0.042)
	parent.add_child(boot_root)
	_add_beveled(boot_root, Vector3(0.0, 0.016, 0.0), Vector3(0.128, 0.086, 0.245), 0.022, mats.armor_dark)
	_add_beveled(boot_root, Vector3(side_sign * 0.048, 0.040, 0.045), Vector3(0.034, 0.056, 0.088), 0.010, mats.armor)
	_add_beveled(boot_root, Vector3(0.0, -0.024, -0.005), Vector3(0.136, 0.034, 0.258), 0.008, mats.undersuit)

# ==============================================================================
# PROCEDURAL GEOMETRY HELPERS (GODOT CW OUTWARD WINDING)
# ==============================================================================
static func _add_box(parent: Node3D, pos: Vector3, size: Vector3, mat: Material) -> MeshInstance3D:
	var key: String = "%.3f_%.3f_%.3f" % [size.x, size.y, size.z]
	var bm: BoxMesh = _box_mesh_cache.get(key, null)
	if bm == null:
		bm = BoxMesh.new()
		bm.size = size
		_box_mesh_cache[key] = bm
	var mi := MeshInstance3D.new()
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
	var key: String = "%.3f_%.3f_%.3f" % [top_r, bot_r, height]
	var cm: CylinderMesh = _cyl_mesh_cache.get(key, null)
	if cm == null:
		cm = CylinderMesh.new()
		cm.top_radius = top_r
		cm.bottom_radius = bot_r
		cm.height = height
		cm.radial_segments = 14
		_cyl_mesh_cache[key] = cm
	var mi := MeshInstance3D.new()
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
	var key: String = "%.3f_%.3f_%.3f_%.3f" % [size.x, size.y, size.z, bevel]
	var cached: ArrayMesh = _beveled_mesh_cache.get(key, null)
	if cached != null:
		return cached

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
	var mesh: ArrayMesh = st.commit()
	_beveled_mesh_cache[key] = mesh
	return mesh
