class_name WeaponEffects
extends Node3D

# Client-side procedural VFX for railgun spiral beams, rocket explosions, and gore bursts.
# Automatically no-ops when running on a headless dedicated server.

const MAX_BLOOD_DECALS: int = 64
const MAX_SCORCH_DECALS: int = 48
const BLOOD_DECAL_LIFETIME_SEC: float = 24.0
const SCORCH_DECAL_LIFETIME_SEC: float = 20.0

var _rng := RandomNumberGenerator.new()
var _blood_decal_tex: ImageTexture
var _blood_orm_tex: ImageTexture
var _blast_scorch_tex: ImageTexture
var _rail_scorch_tex: ImageTexture
var _blood_drop_mesh: SphereMesh
var _blood_drop_mat: StandardMaterial3D
var _smoke_puff_mesh: SphereMesh
var _ember_mesh: SphereMesh
var _blood_decals: Array[Decal] = []
var _scorch_decals: Array[Decal] = []
var _last_bounce_decal_msec: int = 0

func _ready() -> void:
	_rng.randomize()
	if DisplayServer.get_name() != "headless":
		_blood_decal_tex = _build_blood_splatter_texture()
		_blood_orm_tex = _build_wet_orm_texture()
		_blast_scorch_tex = _build_scorch_texture(false)
		_rail_scorch_tex = _build_scorch_texture(true)

		# Smooth elongated liquid blood droplet (never boxy/square)
		_blood_drop_mesh = SphereMesh.new()
		_blood_drop_mesh.radius = 0.036
		_blood_drop_mesh.height = 0.135
		_blood_drop_mesh.radial_segments = 10
		_blood_drop_mesh.rings = 6
		_blood_drop_mat = StandardMaterial3D.new()
		_blood_drop_mat.albedo_color = Color(0.54, 0.012, 0.018)
		_blood_drop_mat.roughness = 0.12
		_blood_drop_mat.metallic = 0.10
		_blood_drop_mat.emission_enabled = true
		_blood_drop_mat.emission = Color(0.24, 0.006, 0.008)
		_blood_drop_mat.emission_energy_multiplier = 0.30
		_blood_drop_mesh.material = _blood_drop_mat

		_smoke_puff_mesh = SphereMesh.new()
		_smoke_puff_mesh.radius = 0.24
		_smoke_puff_mesh.height = 0.48
		_smoke_puff_mesh.radial_segments = 8
		_smoke_puff_mesh.rings = 5
		var smat := StandardMaterial3D.new()
		smat.albedo_color = Color(0.12, 0.12, 0.13, 0.65)
		smat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		smat.roughness = 0.95
		_smoke_puff_mesh.material = smat

		_ember_mesh = SphereMesh.new()
		_ember_mesh.radius = 0.025
		_ember_mesh.height = 0.11
		_ember_mesh.radial_segments = 6
		_ember_mesh.rings = 4
		var emat := StandardMaterial3D.new()
		emat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		emat.albedo_color = Color(1.0, 0.72, 0.22)
		_ember_mesh.material = emat

func spawn_rail_beam(
	start_pos: Vector3,
	end_pos: Vector3,
	core_color: Color,
	spiral_color: Color,
	lifetime: float = 0.65,
	spiral_radius: float = 0.11
) -> void:
	if DisplayServer.get_name() == "headless":
		return
	var delta: Vector3 = end_pos - start_pos
	var dist: float = delta.length()
	if dist < 0.05:
		return

	var container := Node3D.new()
	add_child(container)
	container.global_position = start_pos

	var dir: Vector3 = delta / dist
	var up_ref: Vector3 = Vector3.UP if absf(dir.y) < 0.95 else Vector3.RIGHT
	var basis := Basis.looking_at(dir, up_ref)
	container.global_basis = basis

	# Inner glowing beam cylinder along -Z
	var core := MeshInstance3D.new()
	var cyl := CylinderMesh.new()
	cyl.top_radius = 0.022
	cyl.bottom_radius = 0.022
	cyl.height = dist
	cyl.radial_segments = 8
	core.mesh = cyl
	core.rotation.x = PI * 0.5
	core.position = Vector3(0.0, 0.0, -dist * 0.5)
	core.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF

	var core_mat := StandardMaterial3D.new()
	core_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	core_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	core_mat.albedo_color = core_color
	core_mat.emission_enabled = true
	core_mat.emission = core_color
	core_mat.emission_energy_multiplier = 3.2
	core.material_override = core_mat
	container.add_child(core)

	# Helical spiral rail trail via ImmediateMesh
	var spiral := MeshInstance3D.new()
	var im := ImmediateMesh.new()
	var spiral_mat := StandardMaterial3D.new()
	spiral_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	spiral_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	spiral_mat.albedo_color = spiral_color
	spiral_mat.emission_enabled = true
	spiral_mat.emission = spiral_color
	spiral_mat.emission_energy_multiplier = 2.6

	im.surface_begin(Mesh.PRIMITIVE_LINE_STRIP, spiral_mat)
	var steps: int = clampi(int(dist * 3.5), 16, 180)
	var turns: float = dist * 0.65
	for i in range(steps + 1):
		var t: float = float(i) / float(steps)
		var angle: float = t * turns * TAU
		var r: float = spiral_radius * sin(minf(t * 8.0, PI * 0.5))
		var pt := Vector3(cos(angle) * r, sin(angle) * r, -t * dist)
		im.surface_add_vertex(pt)
	im.surface_end()

	spiral.mesh = im
	spiral.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	container.add_child(spiral)

	# Shockwave plasma rings spaced along the rail beam
	var ring_count: int = clampi(int(dist / 6.0), 2, 7)
	var ring_mesh := TorusMesh.new()
	ring_mesh.inner_radius = 0.08
	ring_mesh.outer_radius = 0.115
	ring_mesh.rings = 14
	ring_mesh.ring_segments = 6

	var flash := OmniLight3D.new()
	flash.light_color = spiral_color
	flash.light_energy = 6.5
	flash.omni_range = 7.5
	flash.position = Vector3(0.0, 0.0, -dist + 0.15)
	container.add_child(flash)

	var tw: Tween = container.create_tween()
	tw.set_parallel(true)
	tw.tween_property(core_mat, "albedo_color:a", 0.0, lifetime)
	tw.tween_property(spiral_mat, "albedo_color:a", 0.0, lifetime)
	tw.tween_property(flash, "light_energy", 0.0, minf(lifetime * 0.45, 0.25))
	tw.tween_property(spiral, "rotation:z", TAU * 0.75, lifetime)

	for ri in range(ring_count):
		var frac: float = float(ri + 1) / float(ring_count + 1)
		var r_inst := MeshInstance3D.new()
		r_inst.mesh = ring_mesh
		r_inst.rotation.x = PI * 0.5
		r_inst.position = Vector3(0.0, 0.0, -dist * frac)
		r_inst.material_override = spiral_mat
		r_inst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		container.add_child(r_inst)
		tw.tween_property(r_inst, "scale", Vector3.ONE * 2.4, lifetime * 0.65).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_OUT)

	tw.chain().tween_callback(container.queue_free)

	# Molten rail scorch decal & spark burst at wall endpoint
	if is_inside_tree():
		var space: PhysicsDirectSpaceState3D = get_world_3d().direct_space_state
		var q := PhysicsRayQueryParameters3D.create(end_pos - dir * 0.35, end_pos + dir * 0.45, GameConstants.LAYER_WORLD)
		var hit: Dictionary = space.intersect_ray(q)
		if not hit.is_empty():
			place_scorch_decal(hit["position"] as Vector3, hit["normal"] as Vector3, 0.72, true)
			spawn_sever_sparks(hit["position"] as Vector3, hit["normal"] as Vector3, spiral_color)

func spawn_explosion(
	pos: Vector3,
	radius: float,
	color: Color = Color(1.0, 0.45, 0.12),
	hit_normal: Vector3 = Vector3.UP
) -> void:
	if DisplayServer.get_name() == "headless":
		return

	var root := Node3D.new()
	add_child(root)
	root.global_position = pos

	# Expanding fireball sphere
	var fireball := MeshInstance3D.new()
	var sp := SphereMesh.new()
	sp.radius = 0.35
	sp.height = 0.70
	sp.radial_segments = 16
	sp.rings = 8
	fireball.mesh = sp
	fireball.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF

	var fb_mat := StandardMaterial3D.new()
	fb_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	fb_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	fb_mat.albedo_color = Color(color.r, color.g, color.b, 0.94)
	fb_mat.emission_enabled = true
	fb_mat.emission = color
	fb_mat.emission_energy_multiplier = 4.6
	fireball.material_override = fb_mat
	root.add_child(fireball)

	# Outer shockwave ring
	var ring := MeshInstance3D.new()
	var torus := TorusMesh.new()
	torus.inner_radius = 0.25
	torus.outer_radius = 0.42
	ring.mesh = torus
	ring.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var ring_mat := StandardMaterial3D.new()
	ring_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	ring_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	ring_mat.albedo_color = Color(1.0, 0.85, 0.55, 0.78)
	ring.material_override = ring_mat
	root.add_child(ring)

	var light := OmniLight3D.new()
	light.light_color = color
	light.light_energy = 12.0
	light.light_volumetric_fog_energy = 2.8
	light.omni_range = radius * 2.8
	root.add_child(light)

	var target_scale: float = maxf(radius * 0.78, 1.9)
	var tw: Tween = root.create_tween()
	tw.set_parallel(true)
	tw.tween_property(fireball, "scale", Vector3.ONE * target_scale, 0.28).set_trans(Tween.TRANS_EXPO).set_ease(Tween.EASE_OUT)
	tw.tween_property(fb_mat, "albedo_color:a", 0.0, 0.36)
	tw.tween_property(ring, "scale", Vector3.ONE * (target_scale * 1.55), 0.34).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_OUT)
	tw.tween_property(ring_mat, "albedo_color:a", 0.0, 0.34)
	tw.tween_property(light, "light_energy", 0.0, 0.28)
	tw.chain().tween_callback(root.queue_free)

	# Rising dark curling smoke plume + flying hot embers (CPUParticles3D)
	if _smoke_puff_mesh != null:
		var smoke := CPUParticles3D.new()
		smoke.mesh = _smoke_puff_mesh
		smoke.one_shot = true
		smoke.explosiveness = 0.82
		smoke.amount = 18
		smoke.lifetime = 1.15
		smoke.direction = hit_normal.normalized() if hit_normal.length_squared() > 0.01 else Vector3.UP
		smoke.spread = 75.0
		smoke.initial_velocity_min = 1.6
		smoke.initial_velocity_max = 4.5
		smoke.gravity = Vector3(0.0, 2.2, 0.0)
		smoke.scale_amount_min = 0.65
		smoke.scale_amount_max = 2.2
		smoke.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		add_child(smoke)
		smoke.global_position = pos
		smoke.emitting = true
		var sref: WeakRef = weakref(smoke)
		get_tree().create_timer(1.4).timeout.connect(func() -> void:
			var o: Variant = sref.get_ref()
			if o != null and is_instance_valid(o):
				(o as Node).queue_free()
		)

	if _ember_mesh != null:
		var embers := CPUParticles3D.new()
		embers.mesh = _ember_mesh
		embers.one_shot = true
		embers.explosiveness = 0.95
		embers.amount = 26
		embers.lifetime = 0.72
		embers.direction = hit_normal.normalized() if hit_normal.length_squared() > 0.01 else Vector3.UP
		embers.spread = 85.0
		embers.initial_velocity_min = 5.5
		embers.initial_velocity_max = 14.0
		embers.gravity = Vector3(0.0, -16.0, 0.0)
		embers.particle_flag_align_y = true
		embers.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		add_child(embers)
		embers.global_position = pos
		embers.emitting = true
		var eref: WeakRef = weakref(embers)
		get_tree().create_timer(0.95).timeout.connect(func() -> void:
			var o: Variant = eref.get_ref()
			if o != null and is_instance_valid(o):
				(o as Node).queue_free()
		)

	# Charred blast crater decal on impacted surface
	place_scorch_decal(pos, hit_normal, clampf(radius * 0.62, 1.4, 2.8), false)

# intensity: 0 = hit, 1 = limb sever (heavy spray + decals), 2 = full-body gib explosion (massive gore + decals)
# Uses lightweight CPUParticles3D (1 node per burst instead of 50+ Tweened MeshInstances).
func spawn_blood_burst(pos: Vector3, normal_dir: Vector3, heavy: bool = false, intensity: int = -1) -> void:
	if DisplayServer.get_name() == "headless" or _blood_drop_mesh == null:
		return

	var level: int = intensity if intensity >= 0 else (2 if heavy else 1)
	var drop_count: int = 16 if level == 0 else (38 if level == 1 else 64)
	var decal_count: int = 2 if level == 0 else (6 if level == 1 else 10)
	var base_dir: Vector3 = normal_dir.normalized() if normal_dir.length_squared() > 0.01 else Vector3.UP

	var p := CPUParticles3D.new()
	p.mesh = _blood_drop_mesh
	p.one_shot = true
	p.explosiveness = 0.92
	p.amount = drop_count
	p.lifetime = 0.65 if level == 0 else (0.85 if level == 1 else 1.05)
	p.direction = base_dir
	p.spread = 48.0 if level == 1 else (180.0 if level >= 2 else 38.0)
	p.initial_velocity_min = 2.8 if level == 0 else (4.2 if level == 1 else 5.5)
	p.initial_velocity_max = 5.2 if level == 0 else (9.5 if level == 1 else 13.5)
	p.gravity = Vector3(0.0, -18.0, 0.0)
	p.scale_amount_min = 0.65
	p.scale_amount_max = 1.65 if level >= 2 else 1.35
	p.particle_flag_align_y = true
	p.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(p)
	p.global_position = pos
	p.emitting = true

	var p_ref: WeakRef = weakref(p)
	get_tree().create_timer(p.lifetime + 0.25).timeout.connect(func() -> void:
		var obj: Variant = p_ref.get_ref()
		if obj != null and is_instance_valid(obj):
			(obj as Node).queue_free()
	)

	# Expanding translucent crimson aerosol blood mist cloud
	if level >= 1:
		var mist := MeshInstance3D.new()
		var sp := SphereMesh.new()
		sp.radius = 0.24 if level == 1 else 0.42
		sp.height = sp.radius * 2.0
		sp.radial_segments = 10
		sp.rings = 5
		mist.mesh = sp
		mist.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		var mmat := StandardMaterial3D.new()
		mmat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		mmat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		mmat.albedo_color = Color(0.48, 0.015, 0.02, 0.56 if level == 1 else 0.72)
		mist.material_override = mmat
		add_child(mist)
		mist.global_position = pos
		var target_mist: float = 2.6 if level == 1 else 4.6
		var tw: Tween = mist.create_tween()
		tw.set_parallel(true)
		tw.tween_property(mist, "scale", Vector3.ONE * target_mist, 0.44).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_OUT)
		tw.tween_property(mmat, "albedo_color:a", 0.0, 0.48)
		tw.chain().tween_callback(mist.queue_free)

	# Project glossy blood splatter decals onto nearby walls, floors, and ramps
	spawn_blood_splatter_decals(
		pos,
		base_dir,
		decal_count,
		4.8 if level == 1 else (6.5 if level >= 2 else 3.2),
		1.15 if level == 1 else (1.55 if level >= 2 else 0.85),
		level >= 2
	)

func spawn_bounce_blood_smear(origin: Vector3) -> void:
	var now: int = Time.get_ticks_msec()
	if now - _last_bounce_decal_msec < 75:
		return
	_last_bounce_decal_msec = now
	spawn_blood_splatter_decals(origin, Vector3.DOWN, 1, 1.3, 0.72, false)

func spawn_blood_splatter_decals(
	origin: Vector3,
	impact_dir: Vector3,
	ray_count: int = 6,
	max_dist: float = 5.0,
	scale_mult: float = 1.0,
	radial_mode: bool = false
) -> void:
	if DisplayServer.get_name() == "headless" or _blood_decal_tex == null or not is_inside_tree():
		return

	var space: PhysicsDirectSpaceState3D = get_world_3d().direct_space_state
	var base_dir: Vector3 = impact_dir.normalized() if impact_dir.length_squared() > 0.01 else Vector3.DOWN

	for i in range(ray_count):
		var ray_dir: Vector3
		if i == 0:
			# Always guarantee a floor blood pool directly beneath the sever/impact
			ray_dir = Vector3(_rng.randf_range(-0.22, 0.22), -1.0, _rng.randf_range(-0.22, 0.22)).normalized()
		elif radial_mode:
			ray_dir = Vector3(
				_rng.randf_range(-1.0, 1.0),
				_rng.randf_range(-1.0, 0.55),
				_rng.randf_range(-1.0, 1.0)
			).normalized()
		else:
			# Exit-wound splatter cone behind impact + downward floor arc
			var spread := Vector3(
				_rng.randf_range(-0.65, 0.65),
				_rng.randf_range(-0.85, 0.45),
				_rng.randf_range(-0.65, 0.65)
			)
			ray_dir = (base_dir * 1.1 + spread).normalized()

		var q := PhysicsRayQueryParameters3D.create(origin, origin + ray_dir * max_dist, GameConstants.LAYER_WORLD)
		var hit: Dictionary = space.intersect_ray(q)
		if hit.is_empty():
			continue
		var hit_pos: Vector3 = hit["position"]
		var hit_normal: Vector3 = hit["normal"]
		var dist_frac: float = clampf(origin.distance_to(hit_pos) / max_dist, 0.0, 1.0)
		var sz: float = _rng.randf_range(0.65, 1.45) * scale_mult * lerpf(1.15, 0.72, dist_frac)
		place_blood_decal(hit_pos, hit_normal, sz)

func place_blood_decal(surface_pos: Vector3, surface_normal: Vector3, size_meters: float = 1.0) -> void:
	if DisplayServer.get_name() == "headless" or _blood_decal_tex == null:
		return

	while _blood_decals.size() >= MAX_BLOOD_DECALS:
		var old_d: Decal = _blood_decals.pop_front()
		if is_instance_valid(old_d):
			old_d.queue_free()

	var decal := Decal.new()
	decal.texture_albedo = _blood_decal_tex
	if _blood_orm_tex != null:
		decal.texture_orm = _blood_orm_tex # Wet glossy specular sheen on blood splatters!
	decal.modulate = Color(
		_rng.randf_range(0.75, 1.0),
		_rng.randf_range(0.06, 0.14),
		_rng.randf_range(0.06, 0.14),
		_rng.randf_range(0.84, 0.96)
	)
	decal.size = Vector3(size_meters, 0.35, size_meters)
	decal.cull_mask = 1 # World static geometry only (never stains HUD/weapons/players)
	decal.upper_fade = 0.2
	decal.lower_fade = 0.25
	add_child(decal)

	# Align Decal's local +Y with surface_normal so its -Y projection hits the surface squarely
	var n: Vector3 = surface_normal.normalized()
	if n.length_squared() < 0.01:
		n = Vector3.UP
	var ref_z: Vector3 = Vector3.FORWARD if absf(n.dot(Vector3.FORWARD)) < 0.92 else Vector3.RIGHT
	var x_axis: Vector3 = n.cross(ref_z).normalized()
	var z_axis: Vector3 = x_axis.cross(n).normalized()
	var aligned := Basis(x_axis, n, z_axis).rotated(n, _rng.randf_range(0.0, TAU))
	decal.global_transform = Transform3D(aligned, surface_pos)

	_blood_decals.append(decal)
	var t: SceneTreeTimer = get_tree().create_timer(BLOOD_DECAL_LIFETIME_SEC)
	t.timeout.connect(_fade_and_remove_decal.bind(weakref(decal)))

# Attaches a single lightweight CPUParticles3D arterial blood fountain directly onto a severed limb or stump.
func spawn_arterial_fountain(target: Node3D, local_offset: Vector3, duration: float = 2.0) -> void:
	if DisplayServer.get_name() == "headless" or _blood_drop_mesh == null or not is_instance_valid(target):
		return
	var jet := CPUParticles3D.new()
	jet.mesh = _blood_drop_mesh
	jet.position = local_offset
	jet.amount = 24
	jet.lifetime = 0.55
	jet.one_shot = false
	jet.direction = Vector3(0.0, 1.0, 0.0)
	jet.spread = 36.0
	jet.initial_velocity_min = 2.2
	jet.initial_velocity_max = 4.6
	jet.gravity = Vector3(0.0, -16.0, 0.0)
	jet.scale_amount_min = 0.45
	jet.scale_amount_max = 0.95
	jet.particle_flag_align_y = true
	jet.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	target.add_child(jet)
	jet.emitting = true

	var jet_ref: WeakRef = weakref(jet)
	get_tree().create_timer(duration).timeout.connect(func() -> void:
		var obj: Variant = jet_ref.get_ref()
		if obj == null or not is_instance_valid(obj):
			return
		var p := obj as CPUParticles3D
		p.emitting = false
		get_tree().create_timer(0.65).timeout.connect(func() -> void:
			var o2: Variant = jet_ref.get_ref()
			if o2 != null and is_instance_valid(o2):
				(o2 as Node).queue_free()
		)
	)

func _fade_and_remove_decal(ref: WeakRef) -> void:
	var obj: Variant = ref.get_ref()
	if obj == null or not is_instance_valid(obj):
		return
	var decal := obj as Decal
	_blood_decals.erase(decal)
	if not decal.is_inside_tree():
		decal.queue_free()
		return
	var tw: Tween = decal.create_tween()
	tw.tween_property(decal, "modulate:a", 0.0, 1.2)
	tw.tween_callback(decal.queue_free)

# Procedural 256x256 organic liquid blood splatter texture with radial streaks,
# irregular ragged central pool, fine satellite droplets, and clean circular margin (never square).
func _build_blood_splatter_texture() -> ImageTexture:
	var sz: int = 256
	var img := Image.create(sz, sz, false, Image.FORMAT_RGBA8)
	img.fill(Color(0.0, 0.0, 0.0, 0.0))

	var rng := RandomNumberGenerator.new()
	rng.seed = 19991202
	var center := Vector2(sz * 0.5, sz * 0.5)

	var blobs: Array[Dictionary] = [
		{"pos": center, "r": 38.0, "alpha": 0.98},
	]
	# Organic central lobes
	for i in range(16):
		var ang: float = TAU * float(i) / 16.0 + rng.randf_range(-0.20, 0.20)
		var dist: float = rng.randf_range(16.0, 44.0)
		blobs.append({
			"pos": center + Vector2(cos(ang), sin(ang)) * dist,
			"r": rng.randf_range(11.0, 24.0),
			"alpha": rng.randf_range(0.88, 0.98),
		})
	# Directional tapering radial splash streaks (tapered chains of droplets)
	for s in range(14):
		var ang: float = TAU * float(s) / 14.0 + rng.randf_range(-0.18, 0.18)
		var dir := Vector2(cos(ang), sin(ang))
		var streak_len: float = rng.randf_range(52.0, 102.0)
		var steps: int = 6
		for k in range(steps):
			var frac: float = float(k + 1) / float(steps)
			var pt: Vector2 = center + dir * (30.0 + frac * (streak_len - 30.0))
			var rad: float = lerpf(9.5, 2.6, frac) * rng.randf_range(0.8, 1.2)
			blobs.append({
				"pos": pt,
				"r": rad,
				"alpha": lerpf(0.95, 0.78, frac),
			})
	# Fine satellite splatter droplets kept safely inside circular radius (< 114px)
	for j in range(36):
		var ang: float = rng.randf_range(0.0, TAU)
		var dist: float = rng.randf_range(46.0, 110.0)
		blobs.append({
			"pos": center + Vector2(cos(ang), sin(ang)) * dist,
			"r": rng.randf_range(2.2, 6.8),
			"alpha": rng.randf_range(0.75, 0.95),
		})

	# Fast bounding-box rasterization per blob (~40x faster than scanning all blobs per pixel)
	var alpha_buf := PackedFloat32Array()
	alpha_buf.resize(sz * sz)
	for b in blobs:
		var bpos: Vector2 = b["pos"] as Vector2
		var r: float = float(b["r"])
		var ba: float = float(b["alpha"])
		var x0: int = maxi(int(floor(bpos.x - r)), 0)
		var x1: int = mini(int(ceil(bpos.x + r)), sz - 1)
		var y0: int = maxi(int(floor(bpos.y - r)), 0)
		var y1: int = mini(int(ceil(bpos.y + r)), sz - 1)
		var inv_soft: float = 1.0 / maxf(r * 0.34, 1.8)
		for y in range(y0, y1 + 1):
			var dy: float = float(y) - bpos.y
			var row_off: int = y * sz
			for x in range(x0, x1 + 1):
				var dx: float = float(x) - bpos.x
				var d: float = sqrt(dx * dx + dy * dy)
				if d < r:
					var edge: float = smoothstep(0.0, 1.0, clampf((r - d) * inv_soft, 0.0, 1.0))
					var val: float = edge * ba
					if val > alpha_buf[row_off + x]:
						alpha_buf[row_off + x] = val

	for y in range(sz):
		var dy_c: float = float(y) - center.y
		var row_off: int = y * sz
		for x in range(sz):
			var max_a: float = alpha_buf[row_off + x]
			if max_a <= 0.01:
				continue
			var dx_c: float = float(x) - center.x
			var from_c: float = sqrt(dx_c * dx_c + dy_c * dy_c)
			if from_c > 122.0:
				continue
			var border_fade: float = clampf((122.0 - from_c) / 10.0, 0.0, 1.0)
			var final_a: float = max_a * border_fade
			var dark_core: float = clampf(1.0 - (from_c / 80.0), 0.0, 1.0)
			var r_col: float = lerpf(0.62, 0.34, dark_core * 0.65)
			img.set_pixel(x, y, Color(r_col, r_col * 0.04, r_col * 0.05, final_a))

	return ImageTexture.create_from_image(img)

func spawn_sever_sparks(pos: Vector3, normal_dir: Vector3, spark_color: Color = Color(1.0, 0.72, 0.25)) -> void:
	if DisplayServer.get_name() == "headless":
		return
	var root := Node3D.new()
	add_child(root)
	root.global_position = pos

	var mat := StandardMaterial3D.new()
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.albedo_color = spark_color
	mat.emission_enabled = true
	mat.emission = spark_color
	mat.emission_energy_multiplier = 3.5

	var flash := OmniLight3D.new()
	flash.light_color = spark_color
	flash.light_energy = 4.2
	flash.omni_range = 4.5
	root.add_child(flash)

	var tw: Tween = root.create_tween()
	tw.set_parallel(true)
	var base_dir: Vector3 = normal_dir.normalized() if normal_dir.length_squared() > 0.01 else Vector3.UP
	for i in range(10):
		var sp := MeshInstance3D.new()
		var bm := BoxMesh.new()
		bm.size = Vector3(0.025, 0.025, 0.14)
		sp.mesh = bm
		sp.material_override = mat
		sp.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		root.add_child(sp)
		var dir: Vector3 = (base_dir * 0.7 + Vector3(_rng.randf_range(-1.0, 1.0), _rng.randf_range(0.0, 1.2), _rng.randf_range(-1.0, 1.0))).normalized()
		sp.look_at(pos + dir, Vector3.UP if absf(dir.y) < 0.95 else Vector3.RIGHT)
		tw.tween_property(sp, "position", dir * _rng.randf_range(1.2, 2.8) + Vector3(0.0, -0.4, 0.0), 0.30).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_OUT)

	tw.tween_property(mat, "albedo_color:a", 0.0, 0.30)
	tw.tween_property(flash, "light_energy", 0.0, 0.18)
	tw.chain().tween_callback(root.queue_free)

func place_scorch_decal(surface_pos: Vector3, surface_normal: Vector3, size_meters: float, is_rail_molten: bool) -> void:
	if DisplayServer.get_name() == "headless":
		return
	var tex: ImageTexture = _rail_scorch_tex if is_rail_molten else _blast_scorch_tex
	if tex == null:
		return

	while _scorch_decals.size() >= MAX_SCORCH_DECALS:
		var old_s: Decal = _scorch_decals.pop_front()
		if is_instance_valid(old_s):
			old_s.queue_free()

	var decal := Decal.new()
	decal.texture_albedo = tex
	if is_rail_molten:
		decal.texture_emission = tex
		decal.emission_energy = 2.6
	decal.size = Vector3(size_meters, 0.35, size_meters)
	decal.cull_mask = 1
	decal.upper_fade = 0.2
	decal.lower_fade = 0.25
	add_child(decal)

	var n: Vector3 = surface_normal.normalized()
	if n.length_squared() < 0.01:
		n = Vector3.UP
	var ref_z: Vector3 = Vector3.FORWARD if absf(n.dot(Vector3.FORWARD)) < 0.92 else Vector3.RIGHT
	var x_axis: Vector3 = n.cross(ref_z).normalized()
	var z_axis: Vector3 = x_axis.cross(n).normalized()
	var aligned := Basis(x_axis, n, z_axis).rotated(n, _rng.randf_range(0.0, TAU))
	decal.global_transform = Transform3D(aligned, surface_pos)

	_scorch_decals.append(decal)
	var sref: WeakRef = weakref(decal)
	get_tree().create_timer(SCORCH_DECAL_LIFETIME_SEC).timeout.connect(func() -> void:
		var obj: Variant = sref.get_ref()
		if obj == null or not is_instance_valid(obj):
			return
		var d := obj as Decal
		_scorch_decals.erase(d)
		if not d.is_inside_tree():
			d.queue_free()
			return
		var tw: Tween = d.create_tween()
		tw.tween_property(d, "modulate:a", 0.0, 1.2)
		tw.tween_callback(d.queue_free)
	)

func _build_wet_orm_texture() -> ImageTexture:
	# R = AO (1.0), G = low glossy roughness (0.14), B = slight wet specular (0.12)
	var img := Image.create(4, 4, false, Image.FORMAT_RGBA8)
	img.fill(Color(1.0, 0.14, 0.12, 1.0))
	return ImageTexture.create_from_image(img)

func _build_scorch_texture(is_rail: bool) -> ImageTexture:
	var sz: int = 128
	var img := Image.create(sz, sz, false, Image.FORMAT_RGBA8)
	img.fill(Color(0.0, 0.0, 0.0, 0.0))
	var c := Vector2(sz * 0.5, sz * 0.5)
	var noise := FastNoiseLite.new()
	noise.frequency = 0.09
	noise.seed = 9091 if is_rail else 4042
	for y in range(sz):
		for x in range(sz):
			var p := Vector2(float(x), float(y))
			var d: float = p.distance_to(c) / (sz * 0.48)
			var n: float = noise.get_noise_2d(float(x), float(y)) * 0.22
			var rad: float = d + n
			if rad > 1.0:
				continue
			if is_rail:
				var a: float = clampf((1.0 - rad) * 1.4, 0.0, 0.95)
				var glow: float = clampf(1.0 - d * 2.2, 0.0, 1.0)
				img.set_pixel(x, y, Color(lerpf(0.04, 0.22, glow), lerpf(0.06, 0.92, glow), lerpf(0.08, 1.0, glow), a))
			else:
				var a: float = pow(clampf(1.0 - rad, 0.0, 1.0), 1.35) * 0.88
				var ember: float = clampf(1.0 - d * 3.0, 0.0, 1.0) * 0.28
				img.set_pixel(x, y, Color(0.05 + ember, 0.04 + ember * 0.35, 0.04, a))
	return ImageTexture.create_from_image(img)

func spawn_pellet_tracers(start_pos: Vector3, end_points: PackedVector3Array, tracer_color: Color = Color(1.0, 0.82, 0.34)) -> void:
	if DisplayServer.get_name() == "headless" or end_points.is_empty():
		return
	var imm := ImmediateMesh.new()
	imm.surface_begin(Mesh.PRIMITIVE_LINES)
	for ep in end_points:
		var seg_start: Vector3 = start_pos.lerp(ep, 0.08)
		imm.surface_add_vertex(seg_start)
		imm.surface_add_vertex(ep)
	imm.surface_end()

	var mi := MeshInstance3D.new()
	mi.mesh = imm
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.albedo_color = Color(tracer_color.r, tracer_color.g, tracer_color.b, 0.85)
	mi.material_override = mat
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(mi)

	var tw: Tween = create_tween()
	tw.tween_property(mat, "albedo_color:a", 0.0, 0.14)
	tw.tween_callback(mi.queue_free)

func spawn_conc_wave(center: Vector3, radius: float = 6.2) -> void:
	if DisplayServer.get_name() == "headless":
		return
	var root := Node3D.new()
	root.position = center
	add_child(root)

	var wave := MeshInstance3D.new()
	var sm := SphereMesh.new()
	sm.radius = 0.5
	sm.height = 1.0
	sm.radial_segments = 16
	sm.rings = 10
	wave.mesh = sm
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	mat.albedo_color = Color(0.22, 0.90, 1.0, 0.65)
	wave.material_override = mat
	wave.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	root.add_child(wave)

	var light := OmniLight3D.new()
	light.light_color = Color(0.24, 0.92, 1.0)
	light.light_energy = 7.5
	light.omni_range = radius * 2.2
	light.light_volumetric_fog_energy = 2.6
	root.add_child(light)

	var tw: Tween = create_tween()
	tw.set_parallel(true)
	tw.tween_property(wave, "scale", Vector3.ONE * (radius * 1.9), 0.34).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_OUT)
	tw.tween_property(mat, "albedo_color:a", 0.0, 0.36)
	tw.tween_property(light, "light_energy", 0.0, 0.36)
	tw.chain().tween_callback(root.queue_free)
