extends Node3D

var checks: int = 0
var failures: int = 0

func check(condition: bool, message: String) -> void:
	checks += 1
	if not condition:
		failures += 1
		printerr("FAIL: " + message)

func _ready() -> void:
	ModConfigLoader.set_process(false)
	call_deferred("_run")

func _run() -> void:
	var base: Dictionary = ModConfigLoader.weapons["railgun"].duplicate(true)
	for invalid in [{"beam_width": 0}, {"beam_turns_per_meter": 3}, {"explosion_size": 99}, {"explosion_lifetime": 0}, {"spark_count": 33}, {"spark_count": 1.5}, {"smoke": "yes"}, {"smkoe": true}]:
		base["effects"] = invalid
		var errors := WeaponDefinitions.validate(base, "test.json")
		check(not errors.is_empty() and str(errors[0]["field"]).begins_with("effects."), "reject invalid effect field: %s" % invalid)
	base["effects"] = {"spark_count": 0, "smoke": false}
	check(WeaponDefinitions.validate(base, "test.json").is_empty(), "zero sparks and no smoke are valid")
	var original: Dictionary = ModConfigLoader.export_synced_payload()
	var changed: Dictionary = original.duplicate(true)
	changed["weapons"]["railgun"]["effects"] = {"spark_count": 9000}
	ModConfigLoader.apply_synced_payload(changed)
	check(ModConfigLoader.export_synced_payload() == original, "invalid server effect profile preserves the current configuration")
	var pool := CombatEffectPool.new()
	add_child(pool)
	pool.set_process(false)
	var effects := WeaponEffects.new()
	effects.set_graphics_preset(false)
	add_child(effects)
	check(not effects.combat_pool.detailed, "graphics preset set before entering the tree survives initialization")
	effects.set_graphics_preset(true)
	check(effects.combat_pool.detailed, "graphics preset can still change after initialization")
	effects.free()
	if DisplayServer.get_name() == "headless":
		check(pool.get_child_count() == 0, "headless server allocates no combat render objects")
		var report := pool.stats()
		check(report["rail_limit"] == 0 and report["blast_limit"] == 0 and report["light_limit"] == 0, "headless limits reflect zero allocated slots")
		check(not pool.spawn_rail(Vector3.ZERO, Vector3.FORWARD, Color.WHITE, Color.CYAN, 0.5, 0.1), "headless rail is a no-op")
		check(not pool.spawn_blast(Vector3.ZERO, 4.0, Color.ORANGE, Vector3.UP), "headless blast is a no-op")
	else:
		_test_graphics(pool)
		_test_match_integration()
	pool.free()
	await get_tree().process_frame
	print("Combat effects: %d checks, %d failures" % [checks, failures])
	get_tree().quit(0 if failures == 0 else 1)

func _test_graphics(pool: CombatEffectPool) -> void:
	var camera := Camera3D.new()
	add_child(camera)
	camera.position = Vector3(0, 2, 8)
	camera.current = true
	var before_nodes := _node_ids(pool)
	var before_resources := _resource_ids(pool)
	check(pool.rails.size() == 16 and pool.blasts.size() == 12 and pool.lights.size() == 6, "full pools prewarm to fixed capacities")
	check(not pool.spawn_rail(Vector3.ZERO, Vector3.ZERO, Color.WHITE, Color.CYAN, 0.5, 0.1), "zero-length rail is rejected")
	for i in range(1000):
		pool.spawn_rail(Vector3.ZERO, Vector3(0, 0, -20), Color.WHITE, Color.CYAN, 0.5, 0.1)
		pool.spawn_blast(Vector3.ZERO, 4.2, Color.ORANGE, Vector3.UP)
	var report := pool.stats()
	check(report["active_rails"] == 16 and report["active_blasts"] == 12 and report["active_lights"] == 6, "2000 events respect all active limits")
	check(report["rail_limit"] == report["active_rails"] and report["blast_limit"] == report["active_blasts"] and report["light_limit"] == report["active_lights"], "full-mode reported limits match saturated runtime counts")
	check(report["recycled"] == 1972, "overflow recycles existing slots")
	var keeps_latest: bool = true
	for rail in pool.rails:
		keeps_latest = keeps_latest and rail.sequence > 1968
	for blast in pool.blasts:
		keeps_latest = keeps_latest and blast.sequence > 1976
	check(keeps_latest, "same-frame overflow keeps the newest events instead of repeatedly replacing one slot")
	check(_node_ids(pool) == before_nodes and _resource_ids(pool) == before_resources, "firing creates no additional nodes, meshes or materials")
	pool.advance(2.0)
	check(pool.stats()["active_rails"] == 0 and pool.stats()["active_blasts"] == 0 and pool.stats()["active_lights"] == 0, "all effects expire and return to the pool")
	pool.spawn_rail(Vector3.ZERO, Vector3.UP * 12.0, Color.RED, Color.BLUE, 0.25, 0.2, {"beam_width": 0.05})
	check(pool.rails[0].core.scale.is_equal_approx(Vector3(0.05, 12, 0.05)), "reused rail resets its length and width, including vertical shots")
	check(pool.rails[0]._core_material.get_shader_parameter("tint") == Color.RED, "reused rail resets color")
	pool.spawn_rail(Vector3.ZERO, Vector3.RIGHT * 4.0, Color.GREEN, Color.YELLOW, 0.8, 0.1)
	check(pool.rails[0]._core_material.get_shader_parameter("tint") == Color.RED, "concurrent rail materials do not bleed across slots")
	pool.spawn_blast(Vector3.ZERO, 1.0, Color.BLUE, Vector3.RIGHT, {"spark_count": 0, "smoke": false})
	check(pool.blasts[0].sparks.multimesh.visible_instance_count == 0 and not pool.blasts[0].smoke.visible, "reused blast resets optional features")
	pool.set_quality(false)
	check(pool.stats()["active_rails"] == 0 and pool.stats()["active_lights"] == 0, "quality switch clears transient effects")
	for i in range(100):
		pool.spawn_rail(Vector3.ZERO, Vector3.FORWARD * 5, Color.WHITE, Color.CYAN, 999, 100)
		pool.spawn_blast(Vector3.ZERO, 999, Color.ORANGE, Vector3.UP, {"spark_count": 999, "explosion_lifetime": 999, "explosion_size": 999, "smoke": true})
	report = pool.stats()
	check(report["active_rails"] == 8 and report["active_blasts"] == 6 and report["active_lights"] == 2 and report["active_sparks"] == 60, "competitive mode enforces lower local budgets")
	check(report["rail_limit"] == report["active_rails"] and report["blast_limit"] == report["active_blasts"] and report["light_limit"] == report["active_lights"], "competitive reported limits match saturated runtime counts")
	check(report["rail_capacity"] == 16 and report["blast_capacity"] == 12 and report["light_capacity"] == 6, "competitive mode reports allocated capacity separately from active limits")
	check(not pool.rails[0].spiral.visible and not pool.rails[0].halo.visible and not pool.blasts[0].smoke.visible, "competitive mode removes spiral, halo and smoke")
	check(pool.rails[0].duration == 1.5 and pool.blasts[0].duration == 1.5 and pool.blasts[0]._size == 8.0, "runtime clamps prevent bypassing visual bounds")
	check(not pool.spawn_blast(Vector3(0, 0, -200), 4, Color.ORANGE, Vector3.UP), "distant explosion is culled")
	check(not pool.spawn_rail(Vector3(500, 0, 0), Vector3(500, 0, -50), Color.WHITE, Color.CYAN, 0.5, 0.1), "distant rail is culled")
	check(pool.spawn_rail(Vector3(-500, 0, 0), Vector3(500, 0, 0), Color.WHITE, Color.CYAN, 0.5, 0.1), "rail crossing the camera remains visible even when both endpoints are distant")
	pool.set_quality(true)
	pool.spawn_blast(Vector3.ZERO, 4.2, Color.ORANGE, Vector3.UP)
	check(pool.blasts[0].smoke.visible and pool.blasts[0].sparks.multimesh.visible_instance_count == 24, "full quality restores defaults after reuse")
	pool.advance(2.0)
	check(_node_ids(pool) == before_nodes and _resource_ids(pool) == before_resources, "quality changes and expiry preserve preallocated resources")
	print(JSON.stringify({"stress_events": 2200, "pooled_nodes": before_nodes.size(), "render_resource_references": before_resources.size(), "stats": pool.stats()}))
	camera.free()

func _test_match_integration() -> void:
	var manager := MatchManager.new()
	add_child(manager)
	manager.weapon_effects = WeaponEffects.new()
	manager.add_child(manager.weapon_effects)
	var pool: CombatEffectPool = manager.weapon_effects.combat_pool
	pool.set_process(false)
	manager.set_graphics_preset(false)
	check(not pool.detailed, "existing graphics toggle reaches combat effects")
	manager.set_graphics_preset(true)
	var original: Dictionary = ModConfigLoader.export_synced_payload()
	var changed: Dictionary = original.duplicate(true)
	changed["weapons"]["railgun"]["effects"] = {"beam_width": 0.06}
	changed["weapons"]["rocket_launcher"]["effects"] = {"explosion_size": 1.2, "spark_count": 3, "smoke": false}
	ModConfigLoader.apply_synced_payload(changed)
	manager.rpc_rail_beam(0, Vector3.ZERO, Vector3(0, 0, -10), "railgun")
	check(is_equal_approx(pool.rails[0].core.scale.x, 0.06), "rail RPC uses the newly synced cosmetic profile")
	manager.rpc_detonate_rocket(-1, Vector3.ZERO, Vector3.UP, 4.2, "rocket", "rocket_launcher")
	check(is_equal_approx(pool.blasts[0]._size, 1.2) and pool.blasts[0].sparks.multimesh.visible_instance_count == 3, "explosion RPC uses visual size and spark settings")
	check(ModConfigLoader.weapons["rocket_launcher"]["splash_radius"] == original["weapons"]["rocket_launcher"]["splash_radius"], "cosmetic size leaves damage radius unchanged")
	ModConfigLoader.apply_synced_payload(original)
	manager.free()

func _node_ids(node: Node) -> Array[int]:
	var ids: Array[int] = [node.get_instance_id()]
	for child in node.get_children():
		ids.append_array(_node_ids(child))
	return ids

func _resource_ids(pool: CombatEffectPool) -> Array[int]:
	var ids: Array[int] = []
	for rail in pool.rails:
		for instance in [rail.core, rail.spiral, rail.halo]:
			ids.append(instance.mesh.get_instance_id())
			ids.append(instance.material_override.get_instance_id())
	for blast in pool.blasts:
		for instance in [blast.fire, blast.smoke, blast.wave]:
			ids.append(instance.mesh.get_instance_id())
			ids.append(instance.material_override.get_instance_id())
		ids.append(blast.sparks.multimesh.get_instance_id())
		ids.append(blast.sparks.multimesh.mesh.get_instance_id())
		ids.append(blast.sparks.material_override.get_instance_id())
	return ids
