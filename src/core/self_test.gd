class_name SelfTest
extends RefCounted

# Automated headless verification of all 5 vertical-slice milestones.
# Trigger with: godot --headless --path . -- --selftest

static func run(host_node: Node) -> int:
	print("[QuankFree SelfTest] Starting vertical slice verification...")
	var failures: int = 0

	# 1. Movement math: Q3 strafe-jump speed gain & air control
	var params: Q3Movement.MoveParams = Q3Movement.MoveParams.from_dict(ModConfigLoader.movement)
	var vel := Vector3(0.0, 0.0, -params.ground_max_speed)
	var wish: Vector3 = Vector3(0.7, 0.0, -0.7).normalized()
	var after: Vector3 = Q3Movement.accelerate(vel, wish, params.ground_max_speed, params.air_accel, GameConstants.TICK_DT)
	if Vector2(after.x, after.z).length() <= params.ground_max_speed:
		push_error("[SelfTest] Strafe-jump acceleration failed to gain speed.")
		failures += 1

	# 2. Data-driven JSON weapons, bots & humanoid rig schema + hot-reload
	var rail_cfg: Dictionary = ModConfigLoader.get_weapon(GameConstants.WEAPON_RAILGUN)
	var rocket_cfg: Dictionary = ModConfigLoader.get_weapon(GameConstants.WEAPON_ROCKET)
	var rig_cfg: Dictionary = ModConfigLoader.get_rig(GameConstants.DEFAULT_RIG_ID)
	if str(rail_cfg.get("fire_mode", "")) != "hitscan" or str(rocket_cfg.get("fire_mode", "")) != "projectile":
		push_error("[SelfTest] Weapon JSON configs missing expected fire modes.")
		failures += 1
	if ModConfigLoader.get_bot_ids().size() < 3:
		push_error("[SelfTest] Expected at least 3 bot JSON profiles.")
		failures += 1
	if str(rig_cfg.get("rig_id", "")) != "humanoid_combat_base" or (rig_cfg.get("bones", []) as Array).size() != 12:
		push_error("[SelfTest] Humanoid rig JSON schema missing expected 12 bones.")
		failures += 1
	if not bool(HitboxProfile.get_bone_def(GameConstants.BoneId.UPPER_LEG_L, rig_cfg).get("lethal_on_sever", false)):
		push_error("[SelfTest] Expected Thigh_L to have lethal_on_sever=true.")
		failures += 1
	ModConfigLoader.reload_all(false)

	# 3. Per-bone Area3D hitboxes, ArmorMeshBuilder, bone-scaling severing, and PhysicalBoneSimulator3D
	var test_world := Node3D.new()
	host_node.add_child(test_world)

	var rig := HumanoidRig.new()
	test_world.add_child(rig)
	rig.setup(Color.html("#00E5FF"), false, 42)
	rig.update_pose(Vector3(0.0, 0.0, -8.0), true, 0.2, 0.0, GameConstants.TICK_DT)
	var xforms: Array[Transform3D] = rig.get_bone_hitbox_world_transforms()
	if xforms.size() != 12:
		push_error("[SelfTest] Expected 12 bone transforms, got %d" % xforms.size())
		failures += 1

	# Verify Area3D hitbox metadata
	var head_area: Area3D = rig.skeleton.get_node("Attach_Head/Hitbox_Head") as Area3D
	if head_area == null or str(head_area.get_meta("bone_id", "")) != "Head" or int(head_area.get_meta("owner_player_id", 0)) != 42:
		push_error("[SelfTest] Area3D hitbox metadata missing on Head bone.")
		failures += 1

	var sev_mask: int = HitboxProfile.get_descendant_mask(GameConstants.BoneId.UPPER_ARM_L, rig_cfg)
	rig.apply_severed_mask(sev_mask)
	if rig.skeleton.get_bone_pose_scale(GameConstants.BoneId.UPPER_ARM_L).x >= 0.01:
		push_error("[SelfTest] Severed bone scale was not collapsed.")
		failures += 1
	if rig.skeleton.get_bone_pose_scale(GameConstants.BoneId.LOWER_ARM_L).x >= 0.01:
		push_error("[SelfTest] Cascade child Forearm_L scale was not collapsed.")
		failures += 1

	# Verify ArmorMeshBuilder constructs all 12 bone segment visuals for BOTH variants ("armored" & "commando")
	var mats := ArmorMeshBuilder.ArmorMaterials.create(Color.html("#00E5FF"))
	for variant_name in ["armored", "commando"]:
		for bi in range(12):
			var tmp := Node3D.new()
			test_world.add_child(tmp)
			ArmorMeshBuilder.populate_bone_visual(tmp, bi, mats, variant_name)
			if tmp.get_child_count() == 0:
				push_error("[SelfTest] ArmorMeshBuilder produced empty visual for %s bone %d" % [variant_name, bi])
				failures += 1
			tmp.queue_free()

	# Verify procedural blood splatter texture generation (256x256 non-square organic splatter)
	var wefx := WeaponEffects.new()
	test_world.add_child(wefx)
	var splat_tex: ImageTexture = wefx._build_blood_splatter_texture()
	if splat_tex == null or splat_tex.get_width() != 256:
		push_error("[SelfTest] Procedural blood splatter texture failed.")
		failures += 1

	rig.skeleton.force_update_all_bone_transforms()
	var sim := PhysicalBoneSimulator3D.new()
	rig.skeleton.add_child(sim)
	var active_bones: PackedStringArray = []
	for def in HitboxProfile.get_bone_defs(rig_cfg):
		var bid: int = int(def["id"])
		if (sev_mask & (1 << bid)) != 0:
			continue
		var pb := PhysicalBone3D.new()
		pb.bone_name = str(def["name"])
		pb.mass = float(def["mass"])
		pb.body_offset = Transform3D(Basis.IDENTITY, def["center_offset"] as Vector3)
		pb.joint_type = PhysicalBone3D.JOINT_TYPE_NONE if bid == GameConstants.BoneId.HIPS else PhysicalBone3D.JOINT_TYPE_CONE
		var col := CollisionShape3D.new()
		var box := BoxShape3D.new()
		box.size = (def["half_extents"] as Vector3) * 1.8
		col.shape = box
		pb.add_child(col)
		sim.add_child(pb)
		active_bones.append(str(def["name"]))
	sim.active = true
	sim.physical_bones_start_simulation(active_bones)
	if active_bones.size() != 10:
		push_error("[SelfTest] Expected 10 active ragdoll bones after severing left arm, got %d" % active_bones.size())
		failures += 1

	# 4. Server-side LagCompensation piercing multi-target rewind
	var lc := LagCompensation.new()
	var p1 := PlayerCharacter.new()
	test_world.add_child(p1)
	p1.setup(10, "Target1", false, false, true, Color.CYAN)
	p1.spawn_at(Transform3D(Basis.IDENTITY, Vector3(0.0, 0.0, -8.0)))
	p1.rig.update_pose(Vector3.ZERO, true, 0.0, 0.0, GameConstants.TICK_DT)

	var p2 := PlayerCharacter.new()
	test_world.add_child(p2)
	p2.setup(11, "Target2", false, false, true, Color.ORANGE)
	p2.spawn_at(Transform3D(Basis.IDENTITY, Vector3(0.0, 0.0, -16.0)))
	p2.rig.update_pose(Vector3.ZERO, true, 0.0, 0.0, GameConstants.TICK_DT)

	lc.record_tick(100, {10: p1, 11: p2})
	p1.global_position = Vector3(12.0, 0.0, -8.0)
	p2.global_position = Vector3(-12.0, 0.0, -16.0)
	lc.record_tick(110, {10: p1, 11: p2})

	var hits: Array[Dictionary] = lc.raycast_piercing(1, Vector3(0.0, 1.35, 0.0), Vector3(0.0, 0.0, -1.0), 100.0, 100.0, 110, 250.0, 6)
	if hits.size() != 2 or int(hits[0]["player_id"]) != 10 or int(hits[1]["player_id"]) != 11:
		push_error("[SelfTest] Piercing lag-comp rewind failed: got %d hits" % hits.size())
		failures += 1

	# 5. Arena MapLoader + NavMesh + Off-Mesh Jump Links + PBR Normal-Map Factory + UI check
	var pbr_floor: StandardMaterial3D = PbrTextureFactory.get_material("concrete_floor")
	if pbr_floor == null or not pbr_floor.normal_enabled or pbr_floor.albedo_texture == null:
		push_error("[SelfTest] PbrTextureFactory failed to generate normal-mapped PBR material.")
		failures += 1
	if ModConfigLoader.get_map("dm_foundry").is_empty() or ModConfigLoader.get_skin("commando").is_empty():
		push_error("[SelfTest] ModConfigLoader missing registered dm_foundry map or commando skin.")
		failures += 1

	var arena: ArenaBuilder = MapLoader.load_map(test_world, "dm_foundry")
	if arena.jump_pads.size() < 4 or arena.off_mesh_links.size() < 8:
		push_error("[SelfTest] Arena missing jump pads or off-mesh navigation links.")
		failures += 1

	var hud := HudController.new()
	test_world.add_child(hud)
	hud._build_ui()
	# Regression test: firing >5 killfeed entries in one frame must never infinite-loop
	for kf_i in range(10):
		hud._on_killfeed("TestPlayer [RAILGUN] Target_%d" % kf_i, Color.WHITE)
	var menu := MainMenu.new()
	test_world.add_child(menu)
	menu._build_ui()

	# 6. Verify procedural RailgunMesh & RocketLauncherMesh geometry & animation hooks
	var rg := RailgunMesh.new()
	test_world.add_child(rg)
	rg.build(true)
	rg.set_charge(0.5)
	rg.trigger_fire_flash()
	if rg.get_child_count() < 6:
		push_error("[SelfTest] RailgunMesh missing expected procedural sub-assemblies.")
		failures += 1

	var rl := RocketLauncherMesh.new()
	test_world.add_child(rl)
	rl.build(true)
	rl.set_charge(0.5)
	rl.trigger_fire_cycle()
	if rl.get_child_count() < 5:
		push_error("[SelfTest] RocketLauncherMesh missing expected procedural sub-assemblies.")
		failures += 1

	# 10. Loading-screen PBR material registry & audio sound list sanity
	var core_mats: PackedStringArray = PbrTextureFactory.get_all_core_material_ids()
	if core_mats.size() < 9:
		push_error("[SelfTest] Expected >= 9 core/historic PBR material IDs, got %d" % core_mats.size())
		failures += 1
	for mid in core_mats:
		var sample_mat: StandardMaterial3D = PbrTextureFactory.get_material(mid)
		if sample_mat == null or sample_mat.albedo_texture == null or sample_mat.normal_texture == null:
			push_error("[SelfTest] PbrTextureFactory failed to generate albedo + normal maps for '%s'" % mid)
			failures += 1
	if ExternalModelLoader.has_model("cliff_xl_14"):
		var cliff_specs: Array[Dictionary] = [
			{"id": "cliff_xl_06", "pos": Vector3(0.0, 0.5, -22.8), "rot": Vector3(0.0, 0.0, 0.0), "sc": Vector3(1.15, 2.2, 1.15)},
			{"id": "cliff_red", "pos": Vector3(-9.5, 1.6, -25.0), "rot": Vector3(0.0, 0.0, 0.0), "sc": Vector3(1.1, 2.0, 1.1)},
			{"id": "cliff_xl_14", "pos": Vector3(-18.0, -4.0, -40.0), "rot": Vector3(0.0, 0.0, 0.0), "sc": Vector3(1.6, 2.0, 1.2)},
			{"id": "castle_wall_b", "pos": Vector3(-10.5, 3.6, -18.2), "rot": Vector3(0.0, 0.0, 0.0), "sc": Vector3(1.25, 1.25, 1.25)},
		]
		for spec in cliff_specs:
			var inst: Node3D = ExternalModelLoader.spawn_model(test_world, str(spec["id"]), spec["pos"] as Vector3, spec["rot"] as Vector3, spec["sc"] as Vector3)
			if inst == null:
				push_error("[SelfTest] Failed to spawn installed Megascans model '%s'" % str(spec["id"]))
				failures += 1
				continue
			# Compute world-space AABB of all child MeshInstance3D nodes
			var has_b: bool = false
			var wb := AABB()
			var stack: Array[Node] = [inst]
			while not stack.is_empty():
				var cur: Node = stack.pop_back()
				if cur is MeshInstance3D:
					var mi := cur as MeshInstance3D
					var a: AABB = mi.global_transform * mi.get_aabb()
					wb = a if not has_b else wb.merge(a)
					has_b = true
				for ch in cur.get_children():
					stack.append(ch)
			print("[SelfTest] 3D %s world AABB: pos=%s end=%s" % [str(spec["id"]), str(wb.position.snapped(Vector3(0.1, 0.1, 0.1))), str(wb.end.snapped(Vector3(0.1, 0.1, 0.1)))])
			# Ensure North-side scenery never protrudes south of Z = -16.8 (playable courtyard!)
			if wb.end.z > -16.8:
				push_error("[SelfTest] 3D model '%s' protrudes into playable courtyard (max Z = %.2f > -16.8)" % [str(spec["id"]), wb.end.z])
				failures += 1
		print("[SelfTest] Verified external 3D Megascans + 2K surfaces (%dx%d)" % [
			PbrTextureFactory.get_material("historic_stone_wall").albedo_texture.get_width(),
			PbrTextureFactory.get_material("historic_stone_wall").albedo_texture.get_height(),
		])
	ExternalModelLoader.clear_cache()

	# 11. Mod Discovery & QuankFree Fortress Example Mod verification
	var mod_ids: PackedStringArray = ModConfigLoader.get_mod_ids()
	if not mod_ids.has("core") or not mod_ids.has("fortress"):
		push_error("[SelfTest] ModConfigLoader failed to discover 'core' and 'fortress' mods: %s" % str(mod_ids))
		failures += 1
	else:
		ModConfigLoader.set_active_mod("fortress", false)
		if not ModConfigLoader.is_team_mode() or not ModConfigLoader.uses_classes() or not ModConfigLoader.is_ctf_mode():
			push_error("[SelfTest] Fortress mod did not activate Team/Class/CTF mode flags.")
			failures += 1
		if ModConfigLoader.get_class_ids().size() < 4:
			push_error("[SelfTest] Fortress mod expected >= 4 classes, got %d" % ModConfigLoader.get_class_ids().size())
			failures += 1
		if ModConfigLoader.get_grenade("conc").is_empty() or ModConfigLoader.get_grenade("frag").is_empty():
			push_error("[SelfTest] Fortress mod missing frag or conc grenade definitions.")
			failures += 1
		var tf_arena: ArenaBuilder = MapLoader.load_map(test_world, "ctf_twinforts")
		if tf_arena.flags.size() != 2 or tf_arena.capture_zones.size() != 2 or tf_arena.nav_region == null or tf_arena.nav_region.navigation_mesh == null:
			push_error("[SelfTest] TwinForts CTF arena missing flags/capture zones/NavMesh.")
			failures += 1
		var twofort_arena: ArenaBuilder = MapLoader.load_map(test_world, "ctf_2fort")
		if twofort_arena.flags.size() != 2 or twofort_arena.capture_zones.size() != 2 or twofort_arena.spawn_points.size() < 8 or twofort_arena.nav_region == null or twofort_arena.nav_region.navigation_mesh == null:
			push_error("[SelfTest] 2Fort Classic CTF arena missing flags/capture zones/spawns/NavMesh.")
			failures += 1
		if not twofort_arena._is_outdoor:
			push_error("[SelfTest] 2Fort Classic did not enable outdoor daylight environment.")
			failures += 1
		var geo_2f: Node = twofort_arena.nav_region.get_node_or_null("StaticGeometry")
		if geo_2f == null or geo_2f.get_node_or_null("2F_Red_WaterStairsTop") == null or geo_2f.get_node_or_null("2F_Blue_WaterStairsTop") == null:
			push_error("[SelfTest] 2Fort Classic missing watertight Water-Stairs top landing slabs.")
			failures += 1
		else:
			# Automated Z-fighting & overlapping AABB audit across all axis-aligned StaticBody3D boxes
			var boxes: Array[Dictionary] = []
			for ch in geo_2f.get_children():
				if ch is StaticBody3D and ch.rotation_degrees.length() < 0.1:
					for c2 in ch.get_children():
						if c2 is CollisionShape3D and c2.shape is BoxShape3D:
							var sz: Vector3 = (c2.shape as BoxShape3D).size
							var mn: Vector3 = ch.position - sz * 0.5
							var mx: Vector3 = ch.position + sz * 0.5
							boxes.append({"name": ch.name, "min": mn, "max": mx})
			var overlap_count: int = 0
			for i in range(boxes.size()):
				var a_mn: Vector3 = boxes[i]["min"]
				var a_mx: Vector3 = boxes[i]["max"]
				for j in range(i + 1, boxes.size()):
					var b_mn: Vector3 = boxes[j]["min"]
					var b_mx: Vector3 = boxes[j]["max"]
					var ox: float = minf(a_mx.x, b_mx.x) - maxf(a_mn.x, b_mn.x)
					var oy: float = minf(a_mx.y, b_mx.y) - maxf(a_mn.y, b_mn.y)
					var oz: float = minf(a_mx.z, b_mx.z) - maxf(a_mn.z, b_mn.z)
					if ox > 0.02 and oy > 0.02 and oz > 0.02:
						push_error("[SelfTest] 2Fort box overlap (Z-fight risk): %s vs %s (%.2f x %.2f x %.2f)" % [boxes[i]["name"], boxes[j]["name"], ox, oy, oz])
						overlap_count += 1
			if overlap_count > 0:
				failures += 1
		ModConfigLoader.set_active_mod("core", false)

	# 12. Match Lifecycle phase constants & gamemode timing config check
	var ffa_gm: Dictionary = ModConfigLoader.get_gamemode("ffa")
	if float(ffa_gm.get("time_limit_sec", 0.0)) <= 0.0 or float(ffa_gm.get("countdown_sec", 0.0)) <= 0.0:
		push_error("[SelfTest] Core FFA gamemode missing time_limit_sec / countdown_sec.")
		failures += 1

	test_world.queue_free()

	if failures == 0:
		print("[QuankFree SelfTest] PASS: Movement, JSON Mods, Dismemberment/PhysicalBoneSimulator3D, LagComp Piercing Rewind, Arena NavMesh & UI verified!")
		return 0
	push_error("[QuankFree SelfTest] FAILED with %d error(s)." % failures)
	return 1
