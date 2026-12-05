extends Node3D

func _ready() -> void:
	ModConfigLoader.set_process(false)
	var roots: PackedStringArray = []
	var weapon_id: String = ""
	var output: String = ""
	var first_person: bool = true
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--weapon="):
			weapon_id = arg.trim_prefix("--weapon=")
		elif arg.begins_with("--output="):
			output = arg.trim_prefix("--output=")
		elif arg == "--world-model":
			first_person = false
		elif arg.begins_with("--"):
			_fail("Unknown option: " + arg)
			return
		else:
			roots.append(arg)
	if roots.is_empty() or weapon_id.is_empty() or output.is_empty():
		_fail("Usage: tools/qf preview-weapon <mod-directory> --weapon=<id> --output=<absolute.png> [--world-model]")
		return
	if DisplayServer.get_name() == "headless":
		_fail("Screenshot previews require a rendering display; validation works headlessly.")
		return
	var report: Dictionary = WeaponDefinitions.load_layers(roots, true)
	if not report["errors"].is_empty() or not report["weapons"].has(weapon_id):
		_fail("Weapon validation failed or id is missing: " + JSON.stringify(report["errors"]))
		return
	var weapon := WeaponModel.new()
	add_child(weapon)
	var mod_root: String = str(report["sources"][weapon_id]).get_base_dir().get_base_dir()
	weapon.configure(weapon_id, report["weapons"][weapon_id], first_person, 0, mod_root)
	var bounds := AABB()
	var has_bounds: bool = false
	var nodes: Array[Node] = [weapon]
	while not nodes.is_empty():
		var node: Node = nodes.pop_back()
		if node is MeshInstance3D and node.mesh != null:
			var box: AABB = node.global_transform * node.get_aabb()
			bounds = bounds.merge(box) if has_bounds else box
			has_bounds = true
		for child in node.get_children():
			nodes.append(child)
	if not has_bounds:
		_fail("Weapon has no visible geometry.")
		return
	var environment := WorldEnvironment.new()
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.045, 0.055, 0.07)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.8, 0.87, 1.0)
	env.ambient_light_energy = 0.7
	var sky_material := ProceduralSkyMaterial.new()
	sky_material.sky_top_color = Color(0.45, 0.53, 0.65)
	sky_material.sky_horizon_color = Color(0.75, 0.78, 0.82)
	sky_material.ground_bottom_color = Color(0.18, 0.19, 0.22)
	sky_material.ground_horizon_color = Color(0.55, 0.58, 0.63)
	var sky := Sky.new()
	sky.sky_material = sky_material
	env.sky = sky
	env.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	env.tonemap_mode = Environment.TONE_MAPPER_ACES
	environment.environment = env
	add_child(environment)
	var light := DirectionalLight3D.new()
	light.rotation_degrees = Vector3(-40, -30, 0)
	light.light_energy = 1.2
	add_child(light)
	var fill := DirectionalLight3D.new()
	fill.rotation_degrees = Vector3(25, 140, 0)
	fill.light_energy = 0.6
	add_child(fill)
	get_viewport().scaling_3d_scale = 1.0
	var camera := Camera3D.new()
	camera.fov = 40
	var radius: float = maxf(bounds.size.length() * 0.5, 0.1)
	camera.near = maxf(radius / 100.0, 0.001)
	camera.far = radius * 30.0
	add_child(camera)
	camera.position = bounds.get_center() + Vector3(1.0, 0.55, -0.85).normalized() * radius * 3.5
	camera.look_at(bounds.get_center())
	camera.current = true
	for i in range(8):
		await get_tree().process_frame
	await RenderingServer.frame_post_draw
	var result: Error = get_viewport().get_texture().get_image().save_png(output)
	if result != OK:
		_fail("Cannot save screenshot: %s (%s)" % [output, error_string(result)])
		return
	print(JSON.stringify({"ok": true, "weapon": weapon_id, "output": output, "assets": report["assets"]}))
	WeaponModel.clear_cache()
	get_tree().quit()

func _fail(message: String) -> void:
	printerr(message)
	get_tree().quit(1)
