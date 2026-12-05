extends SceneTree

# Rebuilds the MIT-licensed demonstration mesh from source; no downloaded assets.
func _initialize() -> void:
	var scene := Node3D.new()
	scene.name = "PulseCarbine"
	root.add_child(scene)
	var metal := StandardMaterial3D.new()
	metal.albedo_color = Color(0.10, 0.13, 0.16)
	metal.metallic = 0.75
	metal.roughness = 0.32
	var shell := StandardMaterial3D.new()
	shell.albedo_color = Color(0.95, 0.34, 0.055)
	shell.metallic = 0.3
	shell.roughness = 0.4
	var energy := StandardMaterial3D.new()
	energy.albedo_color = Color(0.05, 0.8, 0.65)
	energy.emission_enabled = true
	energy.emission = Color(0.05, 0.8, 0.65)
	energy.emission_energy_multiplier = 2.0
	_box(scene, "Receiver", Vector3(0.16, 0.15, 0.32), Vector3(0, 0, 0.05), metal)
	_box(scene, "Grip", Vector3(0.075, 0.20, 0.10), Vector3(0, -0.14, 0.12), metal)
	_box(scene, "Stock", Vector3(0.12, 0.13, 0.13), Vector3(0, -0.025, 0.27), shell)
	_box(scene, "EnergyCore", Vector3(0.07, 0.07, 0.36), Vector3(0, 0, -0.28), energy)
	_box(scene, "LeftShroud", Vector3(0.055, 0.14, 0.44), Vector3(-0.09, 0, -0.27), shell)
	_box(scene, "RightShroud", Vector3(0.055, 0.14, 0.44), Vector3(0.09, 0, -0.27), shell)
	_box(scene, "Sight", Vector3(0.045, 0.045, 0.15), Vector3(0, 0.10, 0.0), metal)
	_box(scene, "MuzzleRing", Vector3(0.24, 0.035, 0.05), Vector3(0, -0.085, -0.47), metal)
	var muzzle := Node3D.new()
	muzzle.name = "Muzzle"
	muzzle.position = Vector3(0, 0, -0.52)
	scene.add_child(muzzle)
	muzzle.owner = scene
	var player := AnimationPlayer.new()
	scene.add_child(player)
	player.owner = scene
	var library := AnimationLibrary.new()
	var fire := Animation.new()
	fire.length = 0.14
	for part in ["LeftShroud", "RightShroud"]:
		var track: int = fire.add_track(Animation.TYPE_POSITION_3D)
		fire.track_set_path(track, NodePath(part))
		var rest: Vector3 = scene.get_node(part).position
		fire.position_track_insert_key(track, 0.0, rest)
		fire.position_track_insert_key(track, 0.035, rest + Vector3(0, 0, 0.06))
		fire.position_track_insert_key(track, 0.14, rest)
	library.add_animation("fire", fire)
	player.add_animation_library("", library)
	var doc := GLTFDocument.new()
	var state := GLTFState.new()
	var result: Error = doc.append_from_scene(scene, state)
	if result == OK:
		DirAccess.make_dir_recursive_absolute("res://examples/weapon_lab/models")
		result = doc.write_to_filesystem(state, "res://examples/weapon_lab/models/pulse_carbine.glb")
	scene.free()
	print("Example weapon export: %s" % error_string(result))
	quit(0 if result == OK else 1)

func _box(scene: Node3D, label: String, size: Vector3, pos: Vector3, material: Material) -> void:
	var mesh := BoxMesh.new()
	mesh.size = size
	mesh.material = material
	var node := MeshInstance3D.new()
	node.name = label
	node.mesh = mesh
	node.position = pos
	scene.add_child(node)
	node.owner = scene
