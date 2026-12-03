class_name PbrTextureFactory
extends RefCounted

# Procedural multi-channel Forward+ PBR material generator (Albedo + Sobel Normal + ORM).
# Bakes crisp 256x256 seamless texture sets once at startup and caches them statically.
# Automatically prefers external CC0/mod textures if present in mods/core/textures/ or user://mods/textures/.

static var _mat_cache: Dictionary = {}

static func clear_cache() -> void:
	_mat_cache.clear()

static func get_material(mat_id: String) -> StandardMaterial3D:
	if _mat_cache.has(mat_id):
		return _mat_cache[mat_id]

	var mat: StandardMaterial3D
	match mat_id:
		"concrete_floor":
			mat = _build_concrete_panels(Color(0.23, 0.245, 0.27), 0.72, 0.08, 0.22)
		"bulkhead_wall":
			mat = _build_bulkhead_steel(Color(0.15, 0.17, 0.20), 0.56, 0.38, 0.20)
		"diamond_catwalk":
			mat = _build_diamond_plate(Color(0.28, 0.31, 0.36), 0.34, 0.82, 0.45)
		"ramp_tread":
			mat = _build_ramp_tread(Color(0.24, 0.26, 0.29), 0.44, 0.62, 0.40)
		"dark_steel_trim":
			mat = _build_bulkhead_steel(Color(0.11, 0.125, 0.15), 0.38, 0.76, 0.35)
		_:
			mat = _build_concrete_panels(Color(0.22, 0.24, 0.26), 0.68, 0.12, 0.22)

	# Allow drop-in external CC0 PBR overrides (mods/core/textures/<mat_id>_{albedo,normal,roughness}.png)
	_apply_external_overrides_if_present(mat, mat_id)

	_mat_cache[mat_id] = mat
	return mat

static func _apply_external_overrides_if_present(mat: StandardMaterial3D, mat_id: String) -> void:
	for root in ["user://mods/textures", "res://mods/core/textures"]:
		var alb_p: String = "%s/%s_albedo.png" % [root, mat_id]
		if FileAccess.file_exists(alb_p):
			var tex := _load_external_tex(alb_p)
			if tex != null:
				mat.albedo_texture = tex
				mat.albedo_color = Color.WHITE
		var nrm_p: String = "%s/%s_normal.png" % [root, mat_id]
		if FileAccess.file_exists(nrm_p):
			var ntex := _load_external_tex(nrm_p)
			if ntex != null:
				mat.normal_enabled = true
				mat.normal_texture = ntex
		var rgh_p: String = "%s/%s_roughness.png" % [root, mat_id]
		if FileAccess.file_exists(rgh_p):
			var rtex := _load_external_tex(rgh_p)
			if rtex != null:
				mat.roughness_texture = rtex

static func _load_external_tex(path: String) -> ImageTexture:
	var img := Image.new()
	if img.load(path) != OK:
		return null
	img.generate_mipmaps()
	return ImageTexture.create_from_image(img)

# 1. Architectural Cast Concrete Panels (formwork panel seams, tie-bolt holes, mineral grime)
static func _build_concrete_panels(base_col: Color, base_rough: float, metallic: float, triplanar_scale: float) -> StandardMaterial3D:
	var sz: int = 256
	var hmap := PackedFloat32Array()
	hmap.resize(sz * sz)

	var noise := FastNoiseLite.new()
	noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	noise.frequency = 0.045
	noise.fractal_octaves = 4
	noise.seed = 20261

	var fine := FastNoiseLite.new()
	fine.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	fine.frequency = 0.18
	fine.fractal_octaves = 2
	fine.seed = 20262

	var alb := Image.create(sz, sz, true, Image.FORMAT_RGBA8)
	var rgh := Image.create(sz, sz, true, Image.FORMAT_RGBA8)

	var tile: int = 64 # 4x4 concrete formwork slabs per 256px tile
	for y in range(sz):
		for x in range(sz):
			var lx: int = x % tile
			var ly: int = y % tile
			var n1: float = noise.get_noise_2d(float(x), float(y)) * 0.5 + 0.5
			var n2: float = fine.get_noise_2d(float(x), float(y)) * 0.5 + 0.5

			var h: float = 0.62 + (n1 - 0.5) * 0.16 + (n2 - 0.5) * 0.08
			var ao: float = 1.0

			# Crisp beveled formwork seam lines
			var dist_edge: int = mini(mini(lx, tile - 1 - lx), mini(ly, tile - 1 - ly))
			if dist_edge == 0:
				h -= 0.42
				ao *= 0.52
			elif dist_edge == 1:
				h -= 0.18
				ao *= 0.78

			# Recessed formwork tie-rod holes near slab corners
			for bx in [10, tile - 11]:
				for by in [10, tile - 11]:
					var d2: int = (lx - bx) * (lx - bx) + (ly - by) * (ly - by)
					if d2 <= 9:
						h -= 0.34
						ao *= 0.55

			hmap[y * sz + x] = clampf(h, 0.0, 1.0)
			var grime: float = lerpf(0.82, 1.12, n1) * ao
			var c := Color(
				clampf(base_col.r * grime, 0.0, 1.0),
				clampf(base_col.g * grime, 0.0, 1.0),
				clampf(base_col.b * grime, 0.0, 1.0),
				1.0
			)
			alb.set_pixel(x, y, c)
			var rv: float = clampf(base_rough + (0.5 - n1) * 0.24 + (1.0 - ao) * 0.2, 0.22, 0.96)
			rgh.set_pixel(x, y, Color(rv, rv, rv, 1.0))

	return _finalize_triplanar_material(alb, rgh, hmap, sz, 2.4, metallic, triplanar_scale)

# 2. Industrial Ribbed Bulkhead Steel (horizontal armor panels, rivets, edge wear)
static func _build_bulkhead_steel(base_col: Color, base_rough: float, metallic: float, triplanar_scale: float) -> StandardMaterial3D:
	var sz: int = 256
	var hmap := PackedFloat32Array()
	hmap.resize(sz * sz)

	var noise := FastNoiseLite.new()
	noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	noise.frequency = 0.06
	noise.fractal_octaves = 3
	noise.seed = 40409

	var alb := Image.create(sz, sz, true, Image.FORMAT_RGBA8)
	var rgh := Image.create(sz, sz, true, Image.FORMAT_RGBA8)

	for y in range(sz):
		for x in range(sz):
			var n: float = noise.get_noise_2d(float(x), float(y)) * 0.5 + 0.5
			var panel_y: int = y % 64
			var panel_x: int = x % 128

			var h: float = 0.55 + (n - 0.5) * 0.08
			var ao: float = 1.0
			var wear: float = 0.0

			# Horizontal structural bulkhead seam + raised armor lip
			if panel_y <= 1 or panel_y >= 62:
				h -= 0.36
				ao *= 0.55
			elif panel_y == 2 or panel_y == 61:
				h += 0.14
				wear = 0.22
			elif panel_y >= 26 and panel_y <= 36:
				# Recessed mid-rib channel
				h -= 0.16
				ao *= 0.80

			# Vertical plate joint
			if panel_x <= 1 or panel_x >= 126:
				h -= 0.32
				ao *= 0.60
			elif panel_x == 2 or panel_x == 125:
				wear = maxf(wear, 0.18)

			# Corner rivets
			if (panel_y == 9 or panel_y == 54) and ((x % 32) >= 14 and (x % 32) <= 17):
				h += 0.18
				wear = maxf(wear, 0.25)

			hmap[y * sz + x] = clampf(h, 0.0, 1.0)
			var shade: float = lerpf(0.86, 1.10, n) * ao
			var c := Color(
				clampf(base_col.r * shade + wear * 0.14, 0.0, 1.0),
				clampf(base_col.g * shade + wear * 0.15, 0.0, 1.0),
				clampf(base_col.b * shade + wear * 0.17, 0.0, 1.0),
				1.0
			)
			alb.set_pixel(x, y, c)
			var rv: float = clampf(base_rough + (0.5 - n) * 0.18 - wear * 0.25, 0.16, 0.90)
			rgh.set_pixel(x, y, Color(rv, rv, rv, 1.0))

	return _finalize_triplanar_material(alb, rgh, hmap, sz, 2.8, metallic, triplanar_scale)

# 3. Industrial Diamond-Plate Catwalk Steel (raised metallic tread lugs catching sharp reflections)
static func _build_diamond_plate(base_col: Color, base_rough: float, metallic: float, triplanar_scale: float) -> StandardMaterial3D:
	var sz: int = 256
	var hmap := PackedFloat32Array()
	hmap.resize(sz * sz)

	var noise := FastNoiseLite.new()
	noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	noise.frequency = 0.07
	noise.seed = 88123

	var alb := Image.create(sz, sz, true, Image.FORMAT_RGBA8)
	var rgh := Image.create(sz, sz, true, Image.FORMAT_RGBA8)

	var cell: int = 32
	for y in range(sz):
		for x in range(sz):
			var n: float = noise.get_noise_2d(float(x), float(y)) * 0.5 + 0.5
			var cx: int = x / cell
			var cy: int = y / cell
			var lx: float = (float(x % cell) / float(cell)) * 2.0 - 1.0
			var ly: float = (float(y % cell) / float(cell)) * 2.0 - 1.0

			# Alternate lug angle +45 / -45 deg in checkerboard
			var rot_x: float
			var rot_y: float
			if ((cx + cy) & 1) == 0:
				rot_x = (lx + ly) * 0.707
				rot_y = (ly - lx) * 0.707
			else:
				rot_x = (lx - ly) * 0.707
				rot_y = (lx + ly) * 0.707

			var lug_dist: float = absf(rot_x) * 2.6 + absf(rot_y) * 0.95
			var lug: float = clampf(1.0 - lug_dist, 0.0, 1.0)
			var h: float = 0.42 + lug * 0.45 + (n - 0.5) * 0.06

			# Catwalk plate border seam
			var border: bool = (x % 128) <= 1 or (y % 128) <= 1
			var ao: float = 0.55 if border else 1.0
			if border:
				h -= 0.28

			hmap[y * sz + x] = clampf(h, 0.0, 1.0)
			var shine: float = lug * 0.16
			var shade: float = lerpf(0.84, 1.12, n) * ao
			var c := Color(
				clampf(base_col.r * shade + shine, 0.0, 1.0),
				clampf(base_col.g * shade + shine, 0.0, 1.0),
				clampf(base_col.b * shade + shine * 1.05, 0.0, 1.0),
				1.0
			)
			alb.set_pixel(x, y, c)
			var rv: float = clampf(base_rough + (0.5 - n) * 0.16 - lug * 0.18, 0.14, 0.85)
			rgh.set_pixel(x, y, Color(rv, rv, rv, 1.0))

	return _finalize_triplanar_material(alb, rgh, hmap, sz, 3.0, metallic, triplanar_scale)

# 4. High-Grip Ribbed Ramp Tread with Subtle Industrial Hazard Accent Strips
static func _build_ramp_tread(base_col: Color, base_rough: float, metallic: float, triplanar_scale: float) -> StandardMaterial3D:
	var sz: int = 256
	var hmap := PackedFloat32Array()
	hmap.resize(sz * sz)

	var noise := FastNoiseLite.new()
	noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	noise.frequency = 0.08
	noise.seed = 55102

	var alb := Image.create(sz, sz, true, Image.FORMAT_RGBA8)
	var rgh := Image.create(sz, sz, true, Image.FORMAT_RGBA8)

	for y in range(sz):
		for x in range(sz):
			var n: float = noise.get_noise_2d(float(x), float(y)) * 0.5 + 0.5
			var rib: float = 1.0 if ((x % 16) < 7) else 0.0
			var h: float = 0.45 + rib * 0.30 + (n - 0.5) * 0.06

			# Subtle painted industrial chevron stripe along narrow edge band
			var in_hazard: bool = (y < 18 or y > sz - 19)
			var diag_stripe: bool = (((x + y) / 14) & 1) == 0
			var c: Color
			if in_hazard and diag_stripe:
				c = Color(0.76 * lerpf(0.8, 1.05, n), 0.44 * lerpf(0.8, 1.05, n), 0.10, 1.0)
			else:
				var shade: float = lerpf(0.85, 1.12, n) * (1.0 + rib * 0.12)
				c = Color(
					clampf(base_col.r * shade, 0.0, 1.0),
					clampf(base_col.g * shade, 0.0, 1.0),
					clampf(base_col.b * shade, 0.0, 1.0),
					1.0
				)

			hmap[y * sz + x] = clampf(h, 0.0, 1.0)
			alb.set_pixel(x, y, c)
			var rv: float = clampf(base_rough + (0.5 - n) * 0.16 - rib * 0.12, 0.20, 0.85)
			rgh.set_pixel(x, y, Color(rv, rv, rv, 1.0))

	return _finalize_triplanar_material(alb, rgh, hmap, sz, 2.6, metallic, triplanar_scale)

static func _finalize_triplanar_material(
	alb_img: Image,
	rgh_img: Image,
	hmap: PackedFloat32Array,
	sz: int,
	normal_strength: float,
	metallic: float,
	triplanar_scale: float
) -> StandardMaterial3D:
	var nrm_img: Image = _heightmap_to_normal_map(hmap, sz, normal_strength)
	alb_img.generate_mipmaps()
	rgh_img.generate_mipmaps()
	nrm_img.generate_mipmaps()

	var mat := StandardMaterial3D.new()
	mat.albedo_texture = ImageTexture.create_from_image(alb_img)
	mat.roughness = 1.0
	mat.roughness_texture = ImageTexture.create_from_image(rgh_img)
	mat.metallic = metallic
	mat.normal_enabled = true
	mat.normal_texture = ImageTexture.create_from_image(nrm_img)
	mat.normal_scale = 1.0
	mat.uv1_triplanar = true
	mat.uv1_world_triplanar = true
	mat.uv1_scale = Vector3.ONE * triplanar_scale
	mat.texture_filter = BaseMaterial3D.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC
	return mat

static func _heightmap_to_normal_map(hmap: PackedFloat32Array, sz: int, strength: float) -> Image:
	var img := Image.create(sz, sz, true, Image.FORMAT_RGBA8)
	for y in range(sz):
		var ym: int = (y - 1 + sz) % sz
		var yp: int = (y + 1) % sz
		for x in range(sz):
			var xm: int = (x - 1 + sz) % sz
			var xp: int = (x + 1) % sz
			var hl: float = hmap[y * sz + xm]
			var hr: float = hmap[y * sz + xp]
			var hu: float = hmap[ym * sz + x]
			var hd: float = hmap[yp * sz + x]
			var dx: float = (hl - hr) * strength
			var dy: float = (hu - hd) * strength
			var n := Vector3(dx, dy, 1.0).normalized()
			img.set_pixel(x, y, Color(n.x * 0.5 + 0.5, n.y * 0.5 + 0.5, n.z * 0.5 + 0.5, 1.0))
	return img
