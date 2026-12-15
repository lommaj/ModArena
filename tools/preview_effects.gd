extends Node3D

func _ready() -> void:
	ModConfigLoader.set_process(false)
	var roots: PackedStringArray = []
	var weapon_id: String = ""
	var output: String = ""
	var effect_type: String = ""
	var quality: String = "full"
	var age: float = 0.12
	var events: int = 1
	for arg in OS.get_cmdline_user_args():
		var value: String = arg.get_slice("=", 1)
		if arg.begins_with("--weapon="):
			weapon_id = value
		elif arg.begins_with("--output="):
			output = arg.trim_prefix("--output=")
		elif arg.begins_with("--effect="):
			effect_type = value
		elif arg.begins_with("--quality="):
			quality = value
		elif arg.begins_with("--time=") and value.is_valid_float():
			age = float(value)
		elif arg.begins_with("--events=") and value.is_valid_int():
			events = int(value)
		elif arg.begins_with("--"):
			_fail("Unknown or malformed option: " + arg, 2)
			return
		else:
			roots.append(arg)
	if roots.is_empty() or weapon_id.is_empty() or not output.is_absolute_path() or output.get_extension().to_lower() != "png":
		_fail("Usage: tools/qf preview-effects <mod-directory> --weapon=<id> --output=<absolute.png> [--time=0.12] [--quality=full|competitive] [--events=1] [--effect=rail|explosion]", 2)
		return
	if not is_finite(age) or age < 0.0 or age > 2.0 or events < 1 or events > 2000 or quality not in ["full", "competitive"] or effect_type not in ["", "rail", "explosion"]:
		_fail("Expected time 0–2 seconds, events 1–2000, quality full|competitive, and effect rail|explosion.", 2)
		return
	var report: Dictionary = WeaponDefinitions.load_layers(roots)
	if not report["errors"].is_empty() or not report["weapons"].has(weapon_id):
		_fail("Weapon validation failed or id is missing: " + JSON.stringify(report["errors"]))
		return
	var config: Dictionary = report["weapons"][weapon_id]
	if effect_type.is_empty():
		if config["fire_mode"] == "hitscan":
			effect_type = "rail"
		elif config["fire_mode"] in ["projectile", "grenade_bounce"] and config.get("projectile_kind", "rocket") != "nail":
			effect_type = "explosion"
		else:
			_fail("This weapon uses a separate effect system. Supply --effect=rail or --effect=explosion to preview a combat effect explicitly.", 2)
			return
	if DisplayServer.get_name() == "headless":
		_fail("Effect screenshots require a rendering display; validate-weapons works headlessly.")
		return
	_build_stage(effect_type)
	var pool := CombatEffectPool.new()
	add_child(pool)
	pool.set_quality(quality == "full")
	pool.set_process(false)
	# Draw once before capturing so shader compilation is outside the timed request loop.
	_spawn(pool, effect_type, config, 0, 1)
	for i in range(8):
		await get_tree().process_frame
	await RenderingServer.frame_post_draw
	pool.set_quality(quality == "full")
	pool.requests = 0
	pool.recycled = 0
	pool.culled = 0
	var begin: int = Time.get_ticks_usec()
	for i in range(events):
		_spawn(pool, effect_type, config, i, events)
	var dispatch_usec: int = Time.get_ticks_usec() - begin
	pool.advance(age)
	for i in range(3):
		await get_tree().process_frame
	await RenderingServer.frame_post_draw
	var error: Error = get_viewport().get_texture().get_image().save_png(output)
	if error != OK:
		_fail("Cannot save screenshot: %s (%s)" % [output, error_string(error)])
		return
	print(JSON.stringify({"ok": true, "weapon": weapon_id, "effect": effect_type, "time": age, "events": events, "output": output, "source": report["sources"][weapon_id], "stats": pool.stats(), "dispatch_cpu_usec": dispatch_usec, "draw_calls": int(Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME)), "renderer": RenderingServer.get_current_rendering_method()}))
	get_tree().quit()

func _spawn(pool: CombatEffectPool, kind: String, config: Dictionary, index: int, count: int) -> void:
	var offset := Vector3.ZERO if count == 1 else Vector3(float(index % 4) * 2.0 - 3.0, 0.0, -float((index / 4) % 3) * 2.0)
	var options: Dictionary = config.get("effects", {})
	if kind == "rail":
		pool.spawn_rail(Vector3(-5, 1.5, 3) + offset, Vector3(4, 1.5, -7) + offset, _color(config.get("beam_core_color", [0.92, 0.98, 1.0])), _color(config.get("beam_color", [0.22, 0.88, 1.0])), float(config.get("beam_lifetime", 0.65)), float(config.get("beam_spiral_radius", 0.11)), options)
	else:
		pool.spawn_blast(Vector3(0, 0.2, -2) + offset, float(config.get("splash_radius", 4.2)), _color(config.get("explosion_color", [1.0, 0.45, 0.12])), Vector3.UP, options)

func _color(value: Array) -> Color:
	return Color(float(value[0]), float(value[1]), float(value[2]))

func _build_stage(effect_type: String) -> void:
	get_viewport().scaling_3d_scale = 1.0
	var environment := WorldEnvironment.new()
	var settings := Environment.new()
	settings.background_mode = Environment.BG_COLOR
	settings.background_color = Color(0.015, 0.021, 0.03)
	settings.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	settings.ambient_light_color = Color(0.45, 0.53, 0.65)
	settings.ambient_light_energy = 0.6
	settings.tonemap_mode = Environment.TONE_MAPPER_ACES
	settings.glow_enabled = true
	settings.glow_intensity = 0.6
	environment.environment = settings
	add_child(environment)
	var material := StandardMaterial3D.new()
	material.albedo_color = Color(0.12, 0.15, 0.2)
	material.roughness = 0.75
	var floor_mesh := BoxMesh.new()
	floor_mesh.size = Vector3(32, 0.2, 32)
	var floor_instance := MeshInstance3D.new()
	floor_instance.mesh = floor_mesh
	floor_instance.material_override = material
	floor_instance.position.y = -0.1
	add_child(floor_instance)
	var wall_mesh := BoxMesh.new()
	wall_mesh.size = Vector3(32, 6, 0.3)
	var wall := MeshInstance3D.new()
	wall.mesh = wall_mesh
	wall.material_override = material
	wall.position = Vector3(0, 3, -10)
	add_child(wall)
	var light := DirectionalLight3D.new()
	light.rotation_degrees = Vector3(-45, -30, 0)
	light.light_energy = 0.7
	add_child(light)
	var camera := Camera3D.new()
	camera.fov = 50
	add_child(camera)
	camera.position = Vector3(7, 4.5, 8) if effect_type == "explosion" else Vector3(10, 6.5, 12)
	camera.look_at(Vector3(0, 1.4, -2))
	camera.current = true

func _fail(message: String, code: int = 1) -> void:
	printerr(message)
	get_tree().quit(code)
