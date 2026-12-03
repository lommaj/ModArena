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

	# 2. Data-driven JSON weapons & bots + hot-reload
	var rail_cfg: Dictionary = ModConfigLoader.get_weapon(GameConstants.WEAPON_RAILGUN)
	var rocket_cfg: Dictionary = ModConfigLoader.get_weapon(GameConstants.WEAPON_ROCKET)
	if str(rail_cfg.get("fire_mode", "")) != "hitscan" or str(rocket_cfg.get("fire_mode", "")) != "projectile":
		push_error("[SelfTest] Weapon JSON configs missing expected fire modes.")
		failures += 1
	if ModConfigLoader.get_bot_ids().size() < 3:
		push_error("[SelfTest] Expected at least 3 bot JSON profiles.")
		failures += 1
	ModConfigLoader.reload_all(false)

	# 3. Per-bone hitboxes, bone-scaling severing, and PhysicalBoneSimulator3D ragdoll
	var test_world := Node3D.new()
	host_node.add_child(test_world)

	var rig := HumanoidRig.new()
	test_world.add_child(rig)
	rig.setup(Color(0.2, 0.85, 1.0), false)
	rig.update_pose(Vector3(0.0, 0.0, -8.0), true, 0.2, 0.0, GameConstants.TICK_DT)
	var xforms: Array[Transform3D] = rig.get_bone_hitbox_world_transforms()
	if xforms.size() != 12:
		push_error("[SelfTest] Expected 12 bone transforms, got %d" % xforms.size())
		failures += 1

	var sev_mask: int = HitboxProfile.get_descendant_mask(GameConstants.BoneId.UPPER_ARM_L)
	rig.apply_severed_mask(sev_mask)
	if rig.skeleton.get_bone_pose_scale(GameConstants.BoneId.UPPER_ARM_L).x >= 0.01:
		push_error("[SelfTest] Severed bone scale was not collapsed.")
		failures += 1

	rig.skeleton.force_update_all_bone_transforms()
	var sim := PhysicalBoneSimulator3D.new()
	rig.skeleton.add_child(sim)
	var active_bones: PackedStringArray = []
	for def in HitboxProfile.get_bone_defs():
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

	# 5. Arena NavMesh + Off-Mesh Jump Links + UI construction sanity check
	var arena := ArenaBuilder.new()
	test_world.add_child(arena)
	arena.build_arena()
	if arena.jump_pads.size() < 4 or arena.off_mesh_links.size() < 8:
		push_error("[SelfTest] Arena missing jump pads or off-mesh navigation links.")
		failures += 1

	var hud := HudController.new()
	test_world.add_child(hud)
	hud._build_ui()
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

	test_world.queue_free()

	if failures == 0:
		print("[QuankFree SelfTest] PASS: Movement, JSON Mods, Dismemberment/PhysicalBoneSimulator3D, LagComp Piercing Rewind, Arena NavMesh & UI verified!")
		return 0
	push_error("[QuankFree SelfTest] FAILED with %d error(s)." % failures)
	return 1
