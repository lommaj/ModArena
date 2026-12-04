class_name AssetShowcase
extends Node3D

# Interactive 3D Asset Sheet & Live Gore Inspection Showroom (--showcase).
# Displays:
#   1. Character Turntables (Armored & Commando, Red & Blue) with live animation modes
#   2. Live Gore & Explosion Test Pad (Sever Head/Arm/Leg, Ragdoll, Rocket Gib Explosion, 0.25x Slow-Mo)
#   3. Dismemberment Parts & Sliced Gibs Rack (all 11 segments + Stump Caps + Overkill Chunks)
#      with live [GLB SLICED] vs [PROCEDURAL] source badges
#   4. Weapons & Arena Props (Railgun, Rocket Launcher, CTF Flags, Pickups, Jump Pad)
#   5. Orbit/Pan/Zoom Studio Camera + 1-click presets + PNG Snapshot export to docs/snapshots/

var weapon_effects: WeaponEffects
var ragdoll_system: RagdollSystem

var _cam: Camera3D
var _cam_target := Vector3(0.0, 1.4, -0.5)
var _cam_yaw: float = 0.0
var _cam_pitch: float = -0.34
var _cam_dist: float = 16.5
var _desired_target := Vector3(0.0, 1.4, -0.5)
var _desired_yaw: float = 0.0
var _desired_pitch: float = -0.34
var _desired_dist: float = 16.5
var _dragging: bool = false

var _spin_enabled: bool = true
var _slow_mo: bool = false
var _anim_mode: String = "idle" # idle, run, jump, crouch
var _hitboxes_on: bool = false
var _active_variant: String = "commando"
var _active_team: int = GameConstants.TeamId.RED

var _char_rigs: Array[HumanoidRig] = []
var _spin_nodes: Array[Node3D] = []
var _gib_rack_root: Node3D
var _dummy_root: Node3D
var _dummy_rig: HumanoidRig
var _dummy_severed_mask: int = 0
var _dummy_alive: bool = true
var _time: float = 0.0

var _ui_layer: CanvasLayer
var _lbl_status: Label
var _btn_variant: Button
var _btn_team: Button
var _btn_slowmo: Button
var _btn_anim: Button
var _btn_hitbox: Button

const DUMMY_POS := Vector3(2.2, 0.0, -3.5)

func _ready() -> void:
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	Engine.time_scale = 1.0
	_build_studio_environment()
	_build_studio_floor()

	weapon_effects = WeaponEffects.new()
	weapon_effects.name = "ShowcaseWeaponEffects"
	add_child(weapon_effects)

	ragdoll_system = RagdollSystem.new()
	ragdoll_system.name = "ShowcaseRagdollSystem"
	ragdoll_system.weapon_effects = weapon_effects
	add_child(ragdoll_system)

	_build_character_turntables()
	_build_gore_lab_pad()
	_build_weapons_and_props()

	_gib_rack_root = Node3D.new()
	_gib_rack_root.name = "GibRackRoot"
	add_child(_gib_rack_root)
	_rebuild_gib_rack()

	_cam = Camera3D.new()
	_cam.name = "ShowcaseCamera"
	_cam.fov = 52.0
	_cam.near = 0.05
	_cam.far = 250.0
	_cam.current = true
	add_child(_cam)
	_apply_camera_immediate()

	_build_ui()
	_reset_dummy()
	_set_camera_preset("overview")

func _exit_tree() -> void:
	Engine.time_scale = 1.0

func _build_studio_environment() -> void:
	var env := Environment.new()
	var sky := Sky.new()
	var sky_mat := ProceduralSkyMaterial.new()
	sky_mat.sky_top_color = Color(0.18, 0.24, 0.34)
	sky_mat.sky_horizon_color = Color(0.46, 0.52, 0.60)
	sky_mat.ground_bottom_color = Color(0.14, 0.16, 0.20)
	sky_mat.ground_horizon_color = Color(0.32, 0.36, 0.42)
	sky.sky_material = sky_mat

	env.background_mode = Environment.BG_SKY
	env.sky = sky
	env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	env.ambient_light_energy = 0.72
	env.tonemap_mode = Environment.TONE_MAPPER_ACES
	env.tonemap_exposure = 1.08
	env.ssao_enabled = true
	env.ssao_intensity = 1.1
	env.glow_enabled = true
	env.glow_intensity = 0.32
	env.glow_bloom = 0.10
	env.sdfgi_enabled = false
	env.ssil_enabled = false
	env.ssr_enabled = false
	env.volumetric_fog_enabled = false

	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)

	# 3-Point Studio Lighting (Key + Cool Fill + Warm Rim)
	var key := DirectionalLight3D.new()
	key.light_color = Color(1.0, 0.96, 0.90)
	key.light_energy = 2.1
	key.shadow_enabled = true
	key.directional_shadow_mode = DirectionalLight3D.SHADOW_PARALLEL_2_SPLITS
	key.directional_shadow_max_distance = 55.0
	key.rotation_degrees = Vector3(-42.0, -35.0, 0.0)
	add_child(key)

	var fill := DirectionalLight3D.new()
	fill.light_color = Color(0.72, 0.84, 1.0)
	fill.light_energy = 0.75
	fill.shadow_enabled = false
	fill.rotation_degrees = Vector3(-28.0, 145.0, 0.0)
	add_child(fill)

func _build_studio_floor() -> void:
	# Clean neutral studio floor with solid physics collision so ragdolls, limbs & blood splatters land cleanly!
	var floor_mat := StandardMaterial3D.new()
	floor_mat.albedo_color = Color(0.28, 0.31, 0.36)
	floor_mat.roughness = 0.72
	floor_mat.metallic = 0.08

	var sb := StaticBody3D.new()
	sb.name = "StudioFloor"
	sb.position = Vector3(0.0, -0.5, 0.0)
	sb.collision_layer = GameConstants.LAYER_WORLD
	sb.collision_mask = 0
	var col := CollisionShape3D.new()
	var sh := BoxShape3D.new()
	sh.size = Vector3(48.0, 1.0, 36.0)
	col.shape = sh
	sb.add_child(col)
	var mi := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = Vector3(48.0, 1.0, 36.0)
	mi.mesh = bm
	mi.material_override = floor_mat
	sb.add_child(mi)
	add_child(sb)

	# Bright white-tiled Gore Lab test pad so flying gibs & blood smears are ultra-visible
	var pad_mat := StandardMaterial3D.new()
	pad_mat.albedo_color = Color(0.78, 0.80, 0.82)
	pad_mat.roughness = 0.45
	var pad_mi := MeshInstance3D.new()
	var pad_bm := BoxMesh.new()
	pad_bm.size = Vector3(5.6, 0.04, 5.6)
	pad_mi.mesh = pad_bm
	pad_mi.position = Vector3(DUMMY_POS.x, 0.02, DUMMY_POS.z)
	pad_mi.material_override = pad_mat
	add_child(pad_mi)

	# Subtle back studio wall behind Gore Lab so blood smears & limbs catch in view
	var wall_sb := StaticBody3D.new()
	wall_sb.position = Vector3(0.0, 3.0, -8.5)
	wall_sb.collision_layer = GameConstants.LAYER_WORLD
	wall_sb.collision_mask = 0
	var wcol := CollisionShape3D.new()
	var wsh := BoxShape3D.new()
	wsh.size = Vector3(38.0, 6.0, 0.6)
	wcol.shape = wsh
	wall_sb.add_child(wcol)
	var wmi := MeshInstance3D.new()
	var wbm := BoxMesh.new()
	wbm.size = Vector3(38.0, 6.0, 0.6)
	wmi.mesh = wbm
	var wmat := StandardMaterial3D.new()
	wmat.albedo_color = Color(0.22, 0.25, 0.30)
	wmat.roughness = 0.82
	wmi.material_override = wmat
	wall_sb.add_child(wmi)
	add_child(wall_sb)

func _add_pedestal(pos: Vector3, radius: float, title: String, subtitle: String = "", accent: Color = Color(0.24, 0.88, 1.0)) -> Node3D:
	var root := Node3D.new()
	root.position = pos
	add_child(root)

	var disc := MeshInstance3D.new()
	var cyl := CylinderMesh.new()
	cyl.top_radius = radius
	cyl.bottom_radius = radius * 1.08
	cyl.height = 0.14
	cyl.radial_segments = 24
	disc.mesh = cyl
	disc.position = Vector3(0.0, 0.07, 0.0)
	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(0.14, 0.16, 0.20)
	mat.roughness = 0.42
	mat.metallic = 0.35
	disc.material_override = mat
	root.add_child(disc)

	var lbl := Label3D.new()
	lbl.position = Vector3(0.0, 0.22, radius + 0.32)
	lbl.rotation_degrees = Vector3(-50.0, 0.0, 0.0)
	lbl.text = title if subtitle.is_empty() else "%s\n%s" % [title, subtitle]
	lbl.font_size = 30
	lbl.pixel_size = 0.0042
	lbl.outline_size = 8
	lbl.modulate = accent
	lbl.shaded = false
	root.add_child(lbl)

	return root

func _add_section_header(pos: Vector3, title: String, color: Color) -> void:
	var lbl := Label3D.new()
	lbl.position = pos
	lbl.text = title
	lbl.font_size = 54
	lbl.pixel_size = 0.0075
	lbl.outline_size = 14
	lbl.modulate = color
	lbl.shaded = false
	lbl.billboard = BaseMaterial3D.BILLBOARD_FIXED_Y
	add_child(lbl)

func _build_character_turntables() -> void:
	_add_section_header(Vector3(-7.0, 3.6, -6.2), "CHARACTER MODELS (1.28x SCALE)", Color(0.45, 0.90, 1.0))

	var specs: Array[Dictionary] = [
		{"pos": Vector3(-11.2, 0.0, -3.5), "var": "armored", "team": GameConstants.TeamId.RED, "label": "ARMORED [RED]"},
		{"pos": Vector3(-8.4, 0.0, -3.5), "var": "armored", "team": GameConstants.TeamId.BLUE, "label": "ARMORED [BLUE]"},
		{"pos": Vector3(-5.6, 0.0, -3.5), "var": "commando", "team": GameConstants.TeamId.RED, "label": "COMMANDO [RED]"},
		{"pos": Vector3(-2.8, 0.0, -3.5), "var": "commando", "team": GameConstants.TeamId.BLUE, "label": "COMMANDO [BLUE]"},
	]
	for sp in specs:
		var col: Color = GameConstants.get_team_color(int(sp["team"]))
		var v_name: String = str(sp["var"])
		var src_tag: String = "[GLB SKINNED]" if ExternalModelLoader.has_character_glb(v_name) else "[PROCEDURAL]"
		var ped: Node3D = _add_pedestal(sp["pos"] as Vector3, 0.95, str(sp["label"]), src_tag, col.lerp(Color.WHITE, 0.2))
		var spin := Node3D.new()
		spin.position = Vector3(0.0, 0.14, 0.0)
		ped.add_child(spin)
		_spin_nodes.append(spin)

		var rig := HumanoidRig.new()
		spin.add_child(rig)
		rig.setup(col, true, 0, GameConstants.DEFAULT_RIG_ID, str(sp["var"]))
		rig.rotation_degrees.y = 180.0
		_char_rigs.append(rig)

func _build_gore_lab_pad() -> void:
	_add_section_header(Vector3(DUMMY_POS.x, 3.6, -6.2), "LIVE GORE & EXPLOSION LAB", Color(1.0, 0.40, 0.34))
	_dummy_root = Node3D.new()
	_dummy_root.name = "GoreLabDummyRoot"
	_dummy_root.position = DUMMY_POS + Vector3(0.0, 0.04, 0.0)
	add_child(_dummy_root)

func _build_weapons_and_props() -> void:
	_add_section_header(Vector3(9.6, 3.6, -6.2), "WEAPONS & ARENA PROPS", Color(1.0, 0.84, 0.35))

	# Railgun stand
	var p_rail: Node3D = _add_pedestal(Vector3(6.8, 0.0, -3.5), 0.72, "RAILGUN", "Hitscan Piercing", Color(0.28, 0.92, 1.0))
	var sp_rail := Node3D.new()
	sp_rail.position = Vector3(0.0, 1.25, 0.0)
	p_rail.add_child(sp_rail)
	_spin_nodes.append(sp_rail)
	var rail := RailgunMesh.new()
	rail.scale = Vector3.ONE * 1.45
	sp_rail.add_child(rail)
	rail.build(false)

	# Rocket Launcher stand
	var p_rckt: Node3D = _add_pedestal(Vector3(9.2, 0.0, -3.5), 0.72, "ROCKET LAUNCHER", "Splash + Gib", Color(1.0, 0.56, 0.22))
	var sp_rckt := Node3D.new()
	sp_rckt.position = Vector3(0.0, 1.25, 0.0)
	p_rckt.add_child(sp_rckt)
	_spin_nodes.append(sp_rckt)
	var rckt := RocketLauncherMesh.new()
	rckt.scale = Vector3.ONE * 1.45
	sp_rckt.add_child(rckt)
	rckt.build(false)

	# Red & Blue CTF Flags
	var p_rf: Node3D = _add_pedestal(Vector3(11.4, 0.0, -3.5), 0.65, "RED FLAG", "CTF Objective", GameConstants.get_team_color(GameConstants.TeamId.RED))
	var rf := CtfFlag.new()
	p_rf.add_child(rf)
	rf.setup(GameConstants.TeamId.RED, Vector3(11.4, 0.14, -3.5))

	var p_bf: Node3D = _add_pedestal(Vector3(13.2, 0.0, -3.5), 0.65, "BLUE FLAG", "CTF Objective", GameConstants.get_team_color(GameConstants.TeamId.BLUE))
	var bf := CtfFlag.new()
	p_bf.add_child(bf)
	bf.setup(GameConstants.TeamId.BLUE, Vector3(13.2, 0.14, -3.5))

	# Pickups & Jump Pad in front of weapons
	var mh := PickupItem.new()
	add_child(mh)
	mh.setup(900, Vector3(7.4, 0.5, -1.2), PickupItem.PickupKind.MEGA_HEALTH)

	var ap := PickupItem.new()
	add_child(ap)
	ap.setup(901, Vector3(9.4, 0.5, -1.2), PickupItem.PickupKind.ARMOR)

	var jp := JumpPad.new()
	add_child(jp)
	jp.setup(Vector3(11.8, 0.02, -1.2), Vector3(11.8, 4.0, -1.2), 1.0)

func _rebuild_gib_rack() -> void:
	for ch in _gib_rack_root.get_children():
		ch.queue_free()

	var col: Color = GameConstants.get_team_color(_active_team)
	var mats := ArmorMeshBuilder.ArmorMaterials.create(col)
	var rig_cfg: Dictionary = ModConfigLoader.get_rig()
	var bone_defs: Array[Dictionary] = HitboxProfile.get_bone_defs(rig_cfg)

	var hdr := Label3D.new()
	hdr.position = Vector3(0.0, 3.0, 2.2)
	hdr.text = "DISMEMBERMENT LIMBS & GIBS  —  VARIANT: %s" % _active_variant.to_upper()
	hdr.font_size = 46
	hdr.pixel_size = 0.0068
	hdr.outline_size = 12
	hdr.modulate = Color(1.0, 0.72, 0.32)
	hdr.shaded = false
	hdr.billboard = BaseMaterial3D.BILLBOARD_FIXED_Y
	_gib_rack_root.add_child(hdr)

	# Row A: All 11 anatomical segments (skipping Spine/Abdomen merged into Chest/Pelvis)
	var show_bones: Array[int] = [
		GameConstants.BoneId.HEAD,
		GameConstants.BoneId.CHEST,
		GameConstants.BoneId.HIPS,
		GameConstants.BoneId.UPPER_ARM_L,
		GameConstants.BoneId.LOWER_ARM_L,
		GameConstants.BoneId.UPPER_ARM_R,
		GameConstants.BoneId.LOWER_ARM_R,
		GameConstants.BoneId.UPPER_LEG_L,
		GameConstants.BoneId.LOWER_LEG_L,
		GameConstants.BoneId.UPPER_LEG_R,
		GameConstants.BoneId.LOWER_LEG_R,
	]

	var spacing: float = 2.05
	var start_x: float = -float(show_bones.size() - 1) * spacing * 0.5
	for idx in range(show_bones.size()):
		var bid: int = show_bones[idx]
		var def: Dictionary = bone_defs[bid]
		var bname: String = str(def["name"])
		var x: float = start_x + float(idx) * spacing
		var z: float = 3.8

		var has_glb: bool = ExternalModelLoader.has_gib_limb(_active_variant, bname)
		var badge: String = "[GLB SLICED]" if has_glb else "[PROCEDURAL]"
		var badge_col: Color = Color(0.32, 1.0, 0.55) if has_glb else Color(1.0, 0.80, 0.36)

		var ped := _make_rack_pedestal(_gib_rack_root, Vector3(x, 0.0, z), bname, badge, badge_col)
		var spin := Node3D.new()
		spin.position = Vector3(0.0, 1.25, 0.0)
		ped.add_child(spin)
		_spin_nodes.append(spin)

		var holder := Node3D.new()
		holder.scale = GameConstants.CHARACTER_VISUAL_SCALE * 1.15
		spin.add_child(holder)

		if has_glb:
			var gib_inst: Node3D = ExternalModelLoader.spawn_gib_limb(holder, _active_variant, bname)
			if gib_inst != null:
				_center_node_visual_aabb(gib_inst)
		else:
			ArmorMeshBuilder.populate_bone_visual(holder, bid, mats, _active_variant)
			if bool(def["severable"]):
				holder.add_child(ArmorMeshBuilder.build_stump_cap(bid, mats, _active_variant))

	# Row B: Stump Caps & Generic Overkill Gib Pack (Z = +6.8)
	var ok_paths: PackedStringArray = ExternalModelLoader.get_overkill_gib_paths()
	var ok_count: int = ok_paths.size()
	var ok_hdr := Label3D.new()
	ok_hdr.position = Vector3(0.0, 2.35, 6.2)
	ok_hdr.text = "OVERKILL CHUNKS (%d CUSTOM .GLB FOUND) & STUMP CAPS" % ok_count
	ok_hdr.font_size = 38
	ok_hdr.pixel_size = 0.0056
	ok_hdr.outline_size = 10
	ok_hdr.modulate = Color(1.0, 0.42, 0.38)
	ok_hdr.shaded = false
	ok_hdr.billboard = BaseMaterial3D.BILLBOARD_FIXED_Y
	_gib_rack_root.add_child(ok_hdr)

	if ok_count > 0:
		var ok_start: float = -float(mini(ok_count, 8) - 1) * 1.8 * 0.5
		for k in range(mini(ok_count, 8)):
			var fname: String = ok_paths[k].get_file()
			var ped_ok := _make_rack_pedestal(_gib_rack_root, Vector3(ok_start + float(k) * 1.8, 0.0, 7.6), fname, "[OVERKILL GLB]", Color(0.32, 1.0, 0.55))
			var spin_ok := Node3D.new()
			spin_ok.position = Vector3(0.0, 1.0, 0.0)
			ped_ok.add_child(spin_ok)
			_spin_nodes.append(spin_ok)
			ExternalModelLoader.spawn_overkill_gib_by_path(spin_ok, ok_paths[k])
	else:
		# Show procedural flesh chunk + 3 representative stump caps so you can inspect them directly
		var cap_specs: Array[Dictionary] = [
			{"label": "Overkill Chunk", "sub": "[PROCEDURAL]", "bid": -1},
			{"label": "Neck Stump Cap", "sub": "[PROCEDURAL]", "bid": GameConstants.BoneId.HEAD},
			{"label": "Shoulder Stump", "sub": "[PROCEDURAL]", "bid": GameConstants.BoneId.UPPER_ARM_L},
			{"label": "Hip Stump Cap", "sub": "[PROCEDURAL]", "bid": GameConstants.BoneId.UPPER_LEG_L},
		]
		for k in range(cap_specs.size()):
			var cs: Dictionary = cap_specs[k]
			var px: float = -3.0 + float(k) * 2.0
			var ped_c := _make_rack_pedestal(_gib_rack_root, Vector3(px, 0.0, 7.6), str(cs["label"]), str(cs["sub"]), Color(1.0, 0.72, 0.36))
			var sp_c := Node3D.new()
			sp_c.position = Vector3(0.0, 1.0, 0.0)
			ped_c.add_child(sp_c)
			_spin_nodes.append(sp_c)
			var cbid: int = int(cs["bid"])
			if cbid < 0:
				var mi := MeshInstance3D.new()
				mi.mesh = ragdoll_system._get_organic_chunk_mesh()
				mi.scale = Vector3.ONE * 2.2
				mi.material_override = mats.stump_flesh
				sp_c.add_child(mi)
			else:
				var cap: Node3D = ArmorMeshBuilder.build_stump_cap(cbid, mats, _active_variant)
				cap.scale = Vector3.ONE * 2.2
				sp_c.add_child(cap)

func _make_rack_pedestal(parent: Node3D, pos: Vector3, title: String, subtitle: String, accent: Color) -> Node3D:
	var root := Node3D.new()
	root.position = pos
	parent.add_child(root)

	var disc := MeshInstance3D.new()
	var cyl := CylinderMesh.new()
	cyl.top_radius = 0.56
	cyl.bottom_radius = 0.62
	cyl.height = 0.12
	cyl.radial_segments = 18
	disc.mesh = cyl
	disc.position = Vector3(0.0, 0.06, 0.0)
	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(0.15, 0.17, 0.21)
	mat.roughness = 0.45
	disc.material_override = mat
	root.add_child(disc)

	var lbl := Label3D.new()
	lbl.position = Vector3(0.0, 0.18, 0.85)
	lbl.rotation_degrees = Vector3(-52.0, 0.0, 0.0)
	lbl.text = "%s\n%s" % [title, subtitle]
	lbl.font_size = 26
	lbl.pixel_size = 0.0038
	lbl.outline_size = 7
	lbl.modulate = accent
	lbl.shaded = false
	root.add_child(lbl)
	return root

func _center_node_visual_aabb(node: Node3D) -> void:
	var stack: Array[Node] = [node]
	var combined := AABB()
	var has_any: bool = false
	while not stack.is_empty():
		var cur: Node = stack.pop_back()
		if cur is MeshInstance3D and (cur as MeshInstance3D).mesh != null:
			var ab: AABB = (cur as MeshInstance3D).get_aabb()
			combined = ab if not has_any else combined.merge(ab)
			has_any = true
		for ch in cur.get_children():
			stack.append(ch)
	if has_any:
		node.position -= combined.get_center()

# ==============================================================================
# LIVE GORE LAB DUMMY CONTROLS
# ==============================================================================
func _reset_dummy() -> void:
	if ragdoll_system != null:
		ragdoll_system.clear_all()
	if _dummy_rig != null and is_instance_valid(_dummy_rig):
		_dummy_rig.queue_free()
	_dummy_rig = HumanoidRig.new()
	_dummy_root.add_child(_dummy_rig)
	var col: Color = GameConstants.get_team_color(_active_team)
	_dummy_rig.setup(col, true, 999, GameConstants.DEFAULT_RIG_ID, _active_variant)
	_dummy_rig.rotation_degrees.y = 180.0
	_dummy_rig.set_debug_hitboxes_visible(_hitboxes_on)
	_dummy_severed_mask = 0
	_dummy_alive = true
	_set_status("Gore Lab ready: %s [%s]. Press 1-5 to test dismemberment & explosions!" % [_active_variant.capitalize(), GameConstants.get_team_name(_active_team)])

func _trigger_sever(bone_id: int, label_text: String) -> void:
	if not _dummy_alive or _dummy_rig == null:
		_reset_dummy()
	var rig_cfg: Dictionary = ModConfigLoader.get_rig()
	var desc_mask: int = HitboxProfile.get_descendant_mask(bone_id, rig_cfg)
	if (_dummy_severed_mask & (1 << bone_id)) != 0:
		_reset_dummy()
	var col: Color = GameConstants.get_team_color(_active_team)
	var b_xf: Transform3D = _dummy_rig.get_bone_world_transform(bone_id)
	var hit_dir := Vector3(0.18, 0.25, 1.0).normalized()

	_dummy_severed_mask |= desc_mask
	_dummy_rig.apply_severed_mask(_dummy_severed_mask)
	weapon_effects.spawn_blood_burst(b_xf.origin, hit_dir, true)
	var sock: Vector3 = _dummy_rig.get_vfx_socket_world_pos(bone_id)
	weapon_effects.spawn_arterial_fountain(_dummy_rig, _dummy_rig.to_local(sock), 2.4)
	ragdoll_system.spawn_severed_limb(bone_id, b_xf, Vector3.ZERO, hit_dir, 14.0, col, _active_variant)

	if bool(HitboxProfile.get_bone_def(bone_id, rig_cfg).get("lethal_on_sever", false)):
		_trigger_ragdoll_from_dummy(bone_id, b_xf.origin, hit_dir, 16.0, 0.0)
	_set_status("Triggered: %s (%s)" % [label_text, _active_variant.capitalize()])

func _trigger_ragdoll_from_dummy(hit_bone: int, hit_pos: Vector3, hit_dir: Vector3, impulse: float, break_radius: float) -> void:
	if not _dummy_alive or _dummy_rig == null:
		_reset_dummy()
	var col: Color = GameConstants.get_team_color(_active_team)
	var poses: Array[Transform3D] = _dummy_rig.capture_bone_poses()
	var xf: Transform3D = _dummy_rig.global_transform
	_dummy_alive = false
	_dummy_rig.visible = false
	ragdoll_system.spawn_death_ragdoll(xf, poses, _dummy_severed_mask, col, Vector3.ZERO, hit_bone, hit_pos, hit_dir, impulse, break_radius, _active_variant)

func _trigger_gib_explosion() -> void:
	if not _dummy_alive or _dummy_rig == null:
		_reset_dummy()
	_dummy_rig.skeleton.force_update_all_bone_transforms()
	var col: Color = GameConstants.get_team_color(_active_team)
	var bone_xforms: Array[Transform3D] = _dummy_rig.get_bone_hitbox_world_transforms()
	var blast_origin: Vector3 = _dummy_root.global_position + Vector3(0.0, 1.15, 0.25)
	_dummy_alive = false
	_dummy_rig.visible = false
	weapon_effects.spawn_explosion(blast_origin, 3.6, Color(1.0, 0.45, 0.12), Vector3.UP)
	weapon_effects.spawn_blood_burst(blast_origin, Vector3.UP, true)
	weapon_effects.spawn_blood_splatter_decals(blast_origin, Vector3.DOWN, 14, 6.0, 1.2, true)
	AudioSynth.play_2d("explosion", -5.0)
	AudioSynth.play_2d("gib", -4.0)
	ragdoll_system.spawn_gib_explosion(bone_xforms, _dummy_severed_mask, blast_origin, 26.0, col, Vector3.ZERO, _active_variant)
	_set_status("BOOM! Full-body Rocket Gib Explosion (%s) — press R to respawn dummy!" % _active_variant.capitalize())

# ==============================================================================
# CAMERA & SNAPSHOTS
# ==============================================================================
func _set_camera_preset(preset: String) -> void:
	match preset:
		"overview":
			_desired_target = Vector3(0.5, 1.4, 0.2)
			_desired_yaw = 0.0
			_desired_pitch = -0.44
			_desired_dist = 20.5
		"characters":
			_desired_target = Vector3(-7.0, 1.35, -3.5)
			_desired_yaw = 0.0
			_desired_pitch = -0.16
			_desired_dist = 8.4
		"gore":
			_desired_target = DUMMY_POS + Vector3(0.0, 1.25, 0.0)
			_desired_yaw = 0.22
			_desired_pitch = -0.22
			_desired_dist = 5.6
		"gibs":
			_desired_target = Vector3(0.0, 1.1, 4.8)
			_desired_yaw = 0.0
			_desired_pitch = -0.42
			_desired_dist = 13.5
		"weapons":
			_desired_target = Vector3(9.8, 1.2, -2.6)
			_desired_yaw = 0.0
			_desired_pitch = -0.22
			_desired_dist = 7.4

func _save_snapshot() -> void:
	await RenderingServer.frame_post_draw
	var img: Image = get_viewport().get_texture().get_image()
	if img == null:
		_set_status("Snapshot failed: viewport image unavailable.")
		return
	var dir_path: String = ProjectSettings.globalize_path("res://docs/snapshots")
	DirAccess.make_dir_recursive_absolute(dir_path)
	var fname: String = "asset_sheet_%d.png" % Time.get_unix_time_from_system()
	var full_p: String = "%s/%s" % [dir_path, fname]
	var err: Error = img.save_png(full_p)
	if err == OK:
		print("[AssetShowcase] Saved snapshot: %s" % full_p)
		_set_status("Saved PNG snapshot -> docs/snapshots/%s" % fname)
	else:
		_set_status("Snapshot save error (%d)" % err)

func _apply_camera_immediate() -> void:
	var offset := Basis(Vector3.UP, _cam_yaw) * Basis(Vector3.RIGHT, _cam_pitch) * Vector3(0.0, 0.0, _cam_dist)
	_cam.position = _cam_target + offset
	_cam.look_at(_cam_target, Vector3.UP)

func _process(delta: float) -> void:
	var real_dt: float = delta / maxf(Engine.time_scale, 0.05)
	_time += delta

	# Smooth orbit camera interpolation (unaffected by slow-mo!)
	var k: float = minf(real_dt * 12.0, 1.0)
	_cam_target = _cam_target.lerp(_desired_target, k)
	_cam_yaw = lerp_angle(_cam_yaw, _desired_yaw, k)
	_cam_pitch = lerpf(_cam_pitch, _desired_pitch, k)
	_cam_dist = lerpf(_cam_dist, _desired_dist, k)

	# WASD + Q/E camera target panning
	var pan_speed: float = 8.5 * real_dt
	var fwd := Vector3(-sin(_cam_yaw), 0.0, -cos(_cam_yaw))
	var right := Vector3(cos(_cam_yaw), 0.0, -sin(_cam_yaw))
	if Input.is_key_pressed(KEY_W):
		_desired_target += fwd * pan_speed
	if Input.is_key_pressed(KEY_S):
		_desired_target -= fwd * pan_speed
	if Input.is_key_pressed(KEY_D):
		_desired_target += right * pan_speed
	if Input.is_key_pressed(KEY_A):
		_desired_target -= right * pan_speed
	if Input.is_key_pressed(KEY_E):
		_desired_target.y += pan_speed * 0.7
	if Input.is_key_pressed(KEY_Q):
		_desired_target.y = maxf(_desired_target.y - pan_speed * 0.7, 0.3)

	_apply_camera_immediate()

	# Turntable spin + character animation preview
	if _spin_enabled:
		for n in _spin_nodes:
			if is_instance_valid(n):
				n.rotation.y += delta * 0.55

	var sim_vel := Vector3.ZERO
	var on_floor: bool = true
	var crouch_a: float = 0.0
	match _anim_mode:
		"run":
			sim_vel = Vector3(0.0, 0.0, 8.5)
		"jump":
			sim_vel = Vector3(0.0, 4.5 * sin(_time * 3.0), 5.0)
			on_floor = false
		"crouch":
			crouch_a = 1.0

	for r in _char_rigs:
		if is_instance_valid(r):
			r.update_pose(sim_vel, on_floor, 0.0, crouch_a, delta)
	if _dummy_rig != null and is_instance_valid(_dummy_rig) and _dummy_alive:
		_dummy_rig.update_pose(Vector3.ZERO, true, 0.0, 0.0, delta)

func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventMouseButton:
		var mb := event as InputEventMouseButton
		if mb.button_index == MOUSE_BUTTON_LEFT or mb.button_index == MOUSE_BUTTON_RIGHT:
			_dragging = mb.pressed
		elif mb.button_index == MOUSE_BUTTON_WHEEL_UP and mb.pressed:
			_desired_dist = clampf(_desired_dist * 0.88, 1.8, 36.0)
		elif mb.button_index == MOUSE_BUTTON_WHEEL_DOWN and mb.pressed:
			_desired_dist = clampf(_desired_dist * 1.12, 1.8, 36.0)
	elif event is InputEventMouseMotion and _dragging:
		var mm := event as InputEventMouseMotion
		_desired_yaw -= mm.relative.x * 0.007
		_desired_pitch = clampf(_desired_pitch - mm.relative.y * 0.007, -1.42, 0.15)
	elif event is InputEventKey and event.pressed and not event.echo:
		match (event as InputEventKey).keycode:
			KEY_1:
				_trigger_sever(GameConstants.BoneId.HEAD, "Sever Head")
			KEY_2:
				_trigger_sever(GameConstants.BoneId.UPPER_ARM_L, "Sever Left Arm")
			KEY_3:
				_trigger_sever(GameConstants.BoneId.UPPER_LEG_L, "Sever Left Leg")
			KEY_4:
				_trigger_ragdoll_from_dummy(GameConstants.BoneId.CHEST, DUMMY_POS + Vector3(0.0, 1.2, 0.0), Vector3(0.22, 0.34, 1.0), 28.0, 0.0)
				_set_status("Triggered: Ragdoll Kill — press R to reset dummy!")
			KEY_5:
				_trigger_gib_explosion()
			KEY_R:
				_reset_dummy()
			KEY_T:
				_toggle_slowmo()
			KEY_P:
				_save_snapshot()
			KEY_F1:
				_set_camera_preset("overview")
			KEY_F2:
				_set_camera_preset("characters")
			KEY_F3:
				_set_camera_preset("gore")
			KEY_F4:
				_set_camera_preset("gibs")
			KEY_F5:
				_set_camera_preset("weapons")
			KEY_ESCAPE:
				get_tree().quit(0)

# ==============================================================================
# STUDIO OVERLAY TOOLBAR UI
# ==============================================================================
func _build_ui() -> void:
	_ui_layer = CanvasLayer.new()
	_ui_layer.layer = 10
	add_child(_ui_layer)

	var root := Control.new()
	root.set_anchors_preset(Control.PRESET_FULL_RECT)
	root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_ui_layer.add_child(root)

	# Top Bar: Camera Presets + Variant/Team/Animation Controls + Snapshot
	var top_panel := _make_bar_panel()
	top_panel.set_anchors_preset(Control.PRESET_TOP_WIDE)
	top_panel.offset_left = 14
	top_panel.offset_right = -14
	top_panel.offset_top = 12
	top_panel.offset_bottom = 64
	root.add_child(top_panel)

	var top_row := HBoxContainer.new()
	top_row.add_theme_constant_override("separation", 8)
	top_panel.add_child(top_row)

	var title := Label.new()
	title.text = "QUANKFREE ASSET SHEET"
	title.add_theme_font_size_override("font_size", 16)
	title.add_theme_color_override("font_color", Color(0.28, 0.92, 1.0))
	top_row.add_child(title)

	top_row.add_child(_make_btn("[F1] Overview", func(): _set_camera_preset("overview")))
	top_row.add_child(_make_btn("[F2] Characters", func(): _set_camera_preset("characters")))
	top_row.add_child(_make_btn("[F3] Gore Lab", func(): _set_camera_preset("gore")))
	top_row.add_child(_make_btn("[F4] Sliced Gibs", func(): _set_camera_preset("gibs")))
	top_row.add_child(_make_btn("[F5] Weapons", func(): _set_camera_preset("weapons")))

	var sp := Control.new()
	sp.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	top_row.add_child(sp)

	_btn_variant = _make_btn("Variant: Commando", _toggle_variant)
	top_row.add_child(_btn_variant)
	_btn_team = _make_btn("Team: RED", _toggle_team)
	top_row.add_child(_btn_team)
	_btn_anim = _make_btn("Anim: Idle", _cycle_anim)
	top_row.add_child(_btn_anim)
	_btn_hitbox = _make_btn("Hitboxes: OFF", _toggle_hitboxes)
	top_row.add_child(_btn_hitbox)
	top_row.add_child(_make_btn("[P] Snapshot PNG", _save_snapshot, Color(0.18, 0.48, 0.34)))

	# Bottom Bar: Live Gore & Explosion Actions + Status Line
	var bot_panel := _make_bar_panel()
	bot_panel.set_anchors_preset(Control.PRESET_BOTTOM_WIDE)
	bot_panel.offset_left = 14
	bot_panel.offset_right = -14
	bot_panel.offset_top = -94
	bot_panel.offset_bottom = -12
	root.add_child(bot_panel)

	var bot_col := VBoxContainer.new()
	bot_col.add_theme_constant_override("separation", 6)
	bot_panel.add_child(bot_col)

	var act_row := HBoxContainer.new()
	act_row.add_theme_constant_override("separation", 8)
	bot_col.add_child(act_row)

	act_row.add_child(_make_btn("[1] Sever Head", func(): _trigger_sever(GameConstants.BoneId.HEAD, "Sever Head"), Color(0.55, 0.16, 0.16)))
	act_row.add_child(_make_btn("[2] Sever Arm", func(): _trigger_sever(GameConstants.BoneId.UPPER_ARM_L, "Sever Left Arm"), Color(0.55, 0.16, 0.16)))
	act_row.add_child(_make_btn("[3] Sever Leg", func(): _trigger_sever(GameConstants.BoneId.UPPER_LEG_L, "Sever Left Leg"), Color(0.55, 0.16, 0.16)))
	act_row.add_child(_make_btn("[4] Ragdoll Kill", func():
		_trigger_ragdoll_from_dummy(GameConstants.BoneId.CHEST, DUMMY_POS + Vector3(0.0, 1.2, 0.0), Vector3(0.22, 0.34, 1.0), 28.0, 0.0)
		_set_status("Triggered: Ragdoll Kill — press R to reset dummy!")
	, Color(0.46, 0.24, 0.14)))
	act_row.add_child(_make_btn("[5] ROCKET GIB EXPLOSION!", _trigger_gib_explosion, Color(0.76, 0.14, 0.12)))
	act_row.add_child(_make_btn("[R] Reset Dummy", _reset_dummy, Color(0.18, 0.38, 0.56)))
	_btn_slowmo = _make_btn("[T] Slow-Mo: OFF", _toggle_slowmo)
	act_row.add_child(_btn_slowmo)
	act_row.add_child(_make_btn("Spin: ON", _toggle_spin))

	_lbl_status = Label.new()
	_lbl_status.text = "Drag mouse to orbit | Scroll to zoom | WASD+Q/E to pan | ESC to quit"
	_lbl_status.add_theme_font_size_override("font_size", 13)
	_lbl_status.add_theme_color_override("font_color", Color(0.84, 0.90, 0.96))
	bot_col.add_child(_lbl_status)

func _make_bar_panel() -> PanelContainer:
	var pc := PanelContainer.new()
	var sb := StyleBoxFlat.new()
	sb.bg_color = Color(0.05, 0.07, 0.11, 0.86)
	sb.border_color = Color(0.24, 0.74, 0.95, 0.45)
	sb.set_border_width_all(1)
	sb.set_corner_radius_all(8)
	sb.set_content_margin_all(8)
	pc.add_theme_stylebox_override("panel", sb)
	return pc

func _make_btn(label: String, cb: Callable, bg: Color = Color(0.14, 0.18, 0.26)) -> Button:
	var b := Button.new()
	b.text = label
	b.focus_mode = Control.FOCUS_NONE
	var sb := StyleBoxFlat.new()
	sb.bg_color = bg
	sb.set_corner_radius_all(6)
	sb.set_content_margin_all(6)
	b.add_theme_stylebox_override("normal", sb)
	var sbh := sb.duplicate() as StyleBoxFlat
	sbh.bg_color = bg.lightened(0.16)
	b.add_theme_stylebox_override("hover", sbh)
	b.add_theme_font_size_override("font_size", 13)
	b.pressed.connect(cb)
	return b

func _toggle_variant() -> void:
	_active_variant = "armored" if _active_variant == "commando" else "commando"
	_btn_variant.text = "Variant: %s" % _active_variant.capitalize()
	_rebuild_gib_rack()
	_reset_dummy()

func _toggle_team() -> void:
	_active_team = GameConstants.TeamId.BLUE if _active_team == GameConstants.TeamId.RED else GameConstants.TeamId.RED
	_btn_team.text = "Team: %s" % GameConstants.get_team_name(_active_team)
	_rebuild_gib_rack()
	_reset_dummy()

func _cycle_anim() -> void:
	var modes := ["idle", "run", "jump", "crouch"]
	var i: int = (modes.find(_anim_mode) + 1) % modes.size()
	_anim_mode = modes[i]
	_btn_anim.text = "Anim: %s" % _anim_mode.capitalize()

func _toggle_hitboxes() -> void:
	_hitboxes_on = not _hitboxes_on
	_btn_hitbox.text = "Hitboxes: %s" % ("ON" if _hitboxes_on else "OFF")
	for r in _char_rigs:
		if is_instance_valid(r):
			r.set_debug_hitboxes_visible(_hitboxes_on)
	if _dummy_rig != null and is_instance_valid(_dummy_rig):
		_dummy_rig.set_debug_hitboxes_visible(_hitboxes_on)

func _toggle_slowmo() -> void:
	_slow_mo = not _slow_mo
	Engine.time_scale = 0.25 if _slow_mo else 1.0
	_btn_slowmo.text = "[T] Slow-Mo: %s" % ("0.25x" if _slow_mo else "OFF")

func _toggle_spin() -> void:
	_spin_enabled = not _spin_enabled

func _set_status(msg: String) -> void:
	if _lbl_status != null:
		_lbl_status.text = "%s   |   Drag=Orbit  Scroll=Zoom  WASD+Q/E=Pan  ESC=Quit" % msg
