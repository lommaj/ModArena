class_name WeaponEffects
extends Node3D

# Client-side procedural VFX for railgun spiral beams, rocket explosions, and gore bursts.
# Automatically no-ops when running on a headless dedicated server.

var _rng := RandomNumberGenerator.new()

func _ready() -> void:
	_rng.randomize()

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

	# Impact flash at endpoint
	var flash := OmniLight3D.new()
	flash.light_color = spiral_color
	flash.light_energy = 5.0
	flash.omni_range = 6.0
	flash.position = Vector3(0.0, 0.0, -dist + 0.15)
	container.add_child(flash)

	var tw: Tween = create_tween()
	tw.set_parallel(true)
	tw.tween_property(core_mat, "albedo_color:a", 0.0, lifetime)
	tw.tween_property(spiral_mat, "albedo_color:a", 0.0, lifetime)
	tw.tween_property(flash, "light_energy", 0.0, minf(lifetime * 0.45, 0.25))
	tw.tween_property(spiral, "rotation:z", TAU * 0.75, lifetime)
	tw.chain().tween_callback(container.queue_free)

func spawn_explosion(pos: Vector3, radius: float, color: Color = Color(1.0, 0.45, 0.12)) -> void:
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
	fb_mat.albedo_color = Color(color.r, color.g, color.b, 0.92)
	fb_mat.emission_enabled = true
	fb_mat.emission = color
	fb_mat.emission_energy_multiplier = 4.0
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
	ring_mat.albedo_color = Color(1.0, 0.85, 0.55, 0.75)
	ring.material_override = ring_mat
	root.add_child(ring)

	var light := OmniLight3D.new()
	light.light_color = color
	light.light_energy = 10.0
	light.omni_range = radius * 2.4
	root.add_child(light)

	var target_scale: float = maxf(radius * 0.75, 1.8)
	var tw: Tween = create_tween()
	tw.set_parallel(true)
	tw.tween_property(fireball, "scale", Vector3.ONE * target_scale, 0.28).set_trans(Tween.TRANS_EXPO).set_ease(Tween.EASE_OUT)
	tw.tween_property(fb_mat, "albedo_color:a", 0.0, 0.36)
	tw.tween_property(ring, "scale", Vector3.ONE * (target_scale * 1.45), 0.32).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_OUT)
	tw.tween_property(ring_mat, "albedo_color:a", 0.0, 0.32)
	tw.tween_property(light, "light_energy", 0.0, 0.26)
	tw.chain().tween_callback(root.queue_free)

func spawn_blood_burst(pos: Vector3, normal_dir: Vector3, heavy: bool = false) -> void:
	if DisplayServer.get_name() == "headless":
		return

	var root := Node3D.new()
	add_child(root)
	root.global_position = pos

	var count: int = 16 if heavy else 8
	var mat := StandardMaterial3D.new()
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.albedo_color = Color(0.72, 0.03, 0.04, 0.92)

	var tw: Tween = create_tween()
	tw.set_parallel(true)

	var base_dir: Vector3 = normal_dir.normalized() if normal_dir.length_squared() > 0.01 else Vector3.UP
	for i in range(count):
		var drop := MeshInstance3D.new()
		var bm := BoxMesh.new()
		var sz: float = _rng.randf_range(0.06, 0.14 if heavy else 0.09)
		bm.size = Vector3.ONE * sz
		drop.mesh = bm
		drop.material_override = mat
		drop.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		root.add_child(drop)

		var spread := Vector3(
			_rng.randf_range(-1.0, 1.0),
			_rng.randf_range(-0.2, 1.1),
			_rng.randf_range(-1.0, 1.0)
		)
		var travel: Vector3 = (base_dir * 0.8 + spread).normalized() * _rng.randf_range(0.9, 2.8 if heavy else 1.7)
		tw.tween_property(drop, "position", travel + Vector3(0.0, -0.55, 0.0), 0.38).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_OUT)
		tw.tween_property(drop, "scale", Vector3.ONE * 0.15, 0.40)

	tw.tween_property(mat, "albedo_color:a", 0.0, 0.40)
	tw.chain().tween_callback(root.queue_free)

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

	var tw: Tween = create_tween()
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
