class_name CtfFlag
extends Node3D

# Authoritative + visual Capture-The-Flag entity for team-based mods.
# Runs identically on dedicated headless servers (zero mesh overhead) and clients.

enum FlagState {
	HOME = 0,
	CARRIED = 1,
	DROPPED = 2,
}

var team_id: int = GameConstants.TeamId.RED
var home_position: Vector3 = Vector3.ZERO
var state: int = FlagState.HOME
var carrier_id: int = 0
var return_timer: float = 0.0
var pickup_radius: float = 1.65

var _visual_root: Node3D
var _banner_mesh: MeshInstance3D
var _bob_t: float = 0.0

func setup(owner_team_id: int, base_pos: Vector3) -> void:
	team_id = owner_team_id
	home_position = base_pos
	global_position = base_pos
	state = FlagState.HOME
	carrier_id = 0
	return_timer = 0.0

	if DisplayServer.get_name() != "headless":
		_build_visual()

func _build_visual() -> void:
	var col: Color = GameConstants.get_team_color(team_id)

	# Glowing base pedestal ring left at home_position (managed via a separate world anchor if moved,
	# here we build the flag pole & banner that moves with the flag)
	_visual_root = Node3D.new()
	add_child(_visual_root)

	var pole := MeshInstance3D.new()
	var pc := CylinderMesh.new()
	pc.top_radius = 0.04
	pc.bottom_radius = 0.05
	pc.height = 2.4
	pc.radial_segments = 10
	pole.mesh = pc
	pole.position = Vector3(0.0, 1.2, 0.0)
	var pmat := StandardMaterial3D.new()
	pmat.albedo_color = Color(0.75, 0.80, 0.86)
	pmat.metallic = 0.88
	pmat.roughness = 0.25
	pole.material_override = pmat
	_visual_root.add_child(pole)

	# Glowing flag pennant
	_banner_mesh = MeshInstance3D.new()
	var bmesh := BoxMesh.new()
	bmesh.size = Vector3(0.06, 0.82, 1.25)
	_banner_mesh.mesh = bmesh
	_banner_mesh.position = Vector3(0.0, 1.88, 0.62)
	var bmat := StandardMaterial3D.new()
	bmat.albedo_color = col
	bmat.emission_enabled = true
	bmat.emission = col
	bmat.emission_energy_multiplier = 2.4
	bmat.roughness = 0.35
	_banner_mesh.material_override = bmat
	_visual_root.add_child(_banner_mesh)

	# Top finial orb
	var orb := MeshInstance3D.new()
	var om := SphereMesh.new()
	om.radius = 0.13
	om.height = 0.26
	orb.mesh = om
	orb.position = Vector3(0.0, 2.46, 0.0)
	orb.material_override = bmat
	_visual_root.add_child(orb)

	# Beacon light so flag & flag carrier stand out dramatically across the arena
	var light := OmniLight3D.new()
	light.position = Vector3(0.0, 1.9, 0.0)
	light.light_color = col
	light.light_energy = 3.2
	light.omni_range = 8.5
	light.light_volumetric_fog_energy = 1.6
	_visual_root.add_child(light)

func _process(delta: float) -> void:
	if DisplayServer.get_name() == "headless" or _visual_root == null:
		return
	_bob_t += delta
	if state == FlagState.CARRIED:
		_visual_root.position.y = 0.0
		_visual_root.rotation.y = sin(_bob_t * 5.0) * 0.14
	else:
		_visual_root.position.y = sin(_bob_t * 3.0) * 0.12
		_visual_root.rotation.y += delta * 1.4

func is_point_inside(world_pos: Vector3) -> bool:
	var flat_d: float = Vector2(world_pos.x - global_position.x, world_pos.z - global_position.z).length()
	var dy: float = absf(world_pos.y - global_position.y)
	return flat_d <= pickup_radius and dy <= 2.4

func set_home() -> void:
	state = FlagState.HOME
	carrier_id = 0
	return_timer = 0.0
	global_position = home_position
	scale = Vector3.ONE

func set_carried(pid: int) -> void:
	state = FlagState.CARRIED
	carrier_id = pid
	return_timer = 0.0
	scale = Vector3.ONE * 0.65

func set_dropped(drop_pos: Vector3, return_delay: float = 25.0) -> void:
	state = FlagState.DROPPED
	carrier_id = 0
	return_timer = return_delay
	global_position = drop_pos
	scale = Vector3.ONE

func get_status_text() -> String:
	match state:
		FlagState.HOME:
			return "HOME"
		FlagState.CARRIED:
			return "TAKEN"
		FlagState.DROPPED:
			return "DROPPED (%ds)" % int(ceil(return_timer))
	return "HOME"
