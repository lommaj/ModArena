class_name PbrTextureFactory
extends RefCounted

# Procedural multi-channel Forward+ PBR material generator (Albedo + Sobel Normal + ORM).
# Bakes crisp 256x256 seamless texture sets once at startup and caches them statically.
# Automatically prefers external CC0/mod textures if present in mods/core/textures/ or user://mods/textures/.

static var _mat_cache: Dictionary = {}

static func clear_cache() -> void:
	_mat_cache.clear()

static func get_all_core_material_ids() -> PackedStringArray:
	return PackedStringArray([
		"concrete_floor",
		"bulkhead_wall",
		"diamond_catwalk",
		"ramp_tread",
		"dark_steel_trim",
		"historic_stone_wall",
		"cobble_courtyard",
		"weathered_timber",
		"canyon_rock",
	])

static func get_material(mat_id: String) -> StandardMaterial3D:
	if _mat_cache.has(mat_id):
		return _mat_cache[mat_id]

	var mat: StandardMaterial3D
	match mat_id:
		"concrete_floor":
			mat = _build_concrete_panels(Color(0.28, 0.30, 0.33), 0.72, 0.08, 0.22)
		"bulkhead_wall":
			mat = _build_bulkhead_steel(Color(0.20, 0.22, 0.26), 0.56, 0.38, 0.20)
		"diamond_catwalk":
			mat = _build_diamond_plate(Color(0.32, 0.35, 0.40), 0.34, 0.82, 0.45)
		"ramp_tread":
			mat = _build_ramp_tread(Color(0.28, 0.30, 0.34), 0.44, 0.62, 0.40)
		"dark_steel_trim":
			mat = _build_bulkhead_steel(Color(0.16, 0.18, 0.21), 0.38, 0.72, 0.35)
		"historic_stone_wall":
			mat = _build_historic_stone_masonry(Color(0.64, 0.58, 0.49), 0.82, 0.24)
		"cobble_courtyard":
			mat = _build_cobble_paving(Color(0.56, 0.53, 0.47), 0.78, 0.34)
		"weathered_timber":
			mat = _build_weathered_timber(Color(0.48, 0.35, 0.23), 0.76, 0.32)
		"canyon_rock":
			mat = _build_canyon_rock(Color(0.62, 0.46, 0.34), 0.88, 0.14)
		_:
			mat = _build_concrete_panels(Color(0.26, 0.28, 0.31), 0.68, 0.12, 0.22)

	# Drop-in external PBR / Quixel Megascans overrides (no file renaming required!)
	_apply_external_overrides_if_present(mat, mat_id)

	_mat_cache[mat_id] = mat
	return mat

static func _apply_external_overrides_if_present(mat: StandardMaterial3D, mat_id: String) -> void:
	var search_roots: PackedStringArray = [
		"user://mods/textures",
		"res://mods/%s/textures" % ModConfigLoader.active_mod_id,
		"res://mods/core/textures",
	]
	for root in search_roots:
		# 1. Check Quixel Megascans / Fab subfolder: <root>/<mat_id>/*_{Albedo,Normal,Roughness,AO,Metalness}.{jpg,png,webp}
		var sub_dir_path: String = "%s/%s" % [root, mat_id]
		var sub_dir := DirAccess.open(sub_dir_path)
		if sub_dir != null:
			var found_any: bool = _load_megascans_folder(mat, sub_dir, sub_dir_path)
			if found_any:
				return

		# 2. Check flat files: <root>/<mat_id>_{albedo,normal,roughness,ao}.{png,jpg,webp}
		var loaded_flat: bool = false
		for ext in ["png", "jpg", "jpeg", "webp"]:
			var alb_p: String = "%s/%s_albedo.%s" % [root, mat_id, ext]
			if FileAccess.file_exists(alb_p):
				var tex := _load_external_tex(alb_p)
				if tex != null:
					mat.albedo_texture = tex
					mat.albedo_color = Color.WHITE
					loaded_flat = true
			var nrm_p: String = "%s/%s_normal.%s" % [root, mat_id, ext]
			if FileAccess.file_exists(nrm_p):
				var ntex := _load_external_tex(nrm_p)
				if ntex != null:
					mat.normal_enabled = true
					mat.normal_texture = ntex
					loaded_flat = true
			var rgh_p: String = "%s/%s_roughness.%s" % [root, mat_id, ext]
			if FileAccess.file_exists(rgh_p):
				var rtex := _load_external_tex(rgh_p)
				if rtex != null:
					mat.roughness = 1.0
					mat.roughness_texture = rtex
					loaded_flat = true
			var ao_p: String = "%s/%s_ao.%s" % [root, mat_id, ext]
			if FileAccess.file_exists(ao_p):
				var aotex := _load_external_tex(ao_p)
				if aotex != null:
					mat.ao_enabled = true
					mat.ao_texture = aotex
					loaded_flat = true
		if loaded_flat:
			return

static func _load_megascans_folder(mat: StandardMaterial3D, dir: DirAccess, dir_path: String, depth: int = 0) -> bool:
	var any_loaded: bool = false
	var subdirs: PackedStringArray = []
	dir.list_dir_begin()
	var fname: String = dir.get_next()
	while fname != "":
		if fname == "." or fname == "..":
			fname = dir.get_next()
			continue
		if dir.current_is_dir():
			if depth < 2:
				subdirs.append("%s/%s" % [dir_path, fname])
		else:
			var low: String = fname.to_lower()
			var is_img: bool = low.ends_with(".jpg") or low.ends_with(".jpeg") or low.ends_with(".png") or low.ends_with(".webp")
			if is_img:
				var full_p: String = "%s/%s" % [dir_path, fname]
				var stem: String = low.get_basename()
				if low.contains("albedo") or low.contains("basecolor") or low.contains("base_color") or low.contains("diffuse") or low.contains("_col") or stem.ends_with("_b"):
					var t := _load_external_tex(full_p)
					if t != null:
						mat.albedo_texture = t
						mat.albedo_color = Color.WHITE
						mat.uv1_scale = Vector3(0.35, 0.35, 0.35)
						any_loaded = true
				elif low.contains("normal") or low.contains("_nrm") or low.contains("_nor") or stem.ends_with("_n"):
					# Prefer OpenGL normals over DirectX if both exist in a pack
					if not low.contains("dx") or mat.normal_texture == null:
						var nt := _load_external_tex(full_p)
						if nt != null:
							mat.normal_enabled = true
							mat.normal_texture = nt
							mat.normal_scale = 1.25
							any_loaded = true
				elif low.contains("_orm") or stem.ends_with("_orm"):
					# Fab / Quixel Megascans packed ORM map: R = AO, G = Roughness, B = Metallic
					var ormt := _load_external_tex(full_p)
					if ormt != null:
						mat.ao_enabled = true
						mat.ao_texture = ormt
						mat.ao_texture_channel = BaseMaterial3D.TEXTURE_CHANNEL_RED
						mat.ao_light_affect = 0.65
						mat.roughness = 1.0
						mat.roughness_texture = ormt
						mat.roughness_texture_channel = BaseMaterial3D.TEXTURE_CHANNEL_GREEN
						mat.metallic = 1.0
						mat.metallic_texture = ormt
						mat.metallic_texture_channel = BaseMaterial3D.TEXTURE_CHANNEL_BLUE
						any_loaded = true
				elif low.contains("roughness") or low.contains("_rough") or low.contains("_rgh"):
					var rt := _load_external_tex(full_p)
					if rt != null:
						mat.roughness = 1.0
						mat.roughness_texture = rt
						mat.roughness_texture_channel = BaseMaterial3D.TEXTURE_CHANNEL_RED
						any_loaded = true
				elif low.contains("_ao") or low.contains("ambientocclusion") or low.contains("occlusion"):
					var aot := _load_external_tex(full_p)
					if aot != null:
						mat.ao_enabled = true
						mat.ao_texture = aot
						mat.ao_texture_channel = BaseMaterial3D.TEXTURE_CHANNEL_RED
						mat.ao_light_affect = 0.65
						any_loaded = true
				elif low.contains("metalness") or low.contains("metallic") or low.contains("_met"):
					var mt := _load_external_tex(full_p)
					if mt != null:
						mat.metallic = 1.0
						mat.metallic_texture = mt
						mat.metallic_texture_channel = BaseMaterial3D.TEXTURE_CHANNEL_RED
						any_loaded = true
		fname = dir.get_next()
	dir.list_dir_end()

	# Also check nested Fab/GLTF subfolders (e.g. <mat_id>/textures/ or <mat_id>/source/)
	for sub_p in subdirs:
		var sub_d := DirAccess.open(sub_p)
		if sub_d != null and _load_megascans_folder(mat, sub_d, sub_p, depth + 1):
			any_loaded = true
	return any_loaded

static func _load_external_tex(path: String) -> ImageTexture:
	var abs_p: String = ProjectSettings.globalize_path(path)
	var img := Image.new()
	if img.load(abs_p) != OK:
		return null
	# Cap oversized 8K Megascans cleanly to 2048px for snappy loading & VRAM efficiency
	if img.get_width() > 2048 or img.get_height() > 2048:
		img.resize(mini(img.get_width(), 2048), mini(img.get_height(), 2048), Image.INTERPOLATE_LANCZOS)
	img.generate_mipmaps()
	return ImageTexture.create_from_image(img)

# 1. Architectural Cast Concrete Panels (formwork panel seams, tie-bolt holes, mineral grime)
static func _build_concrete_panels(base_col: Color, base_rough: float, metallic: float, triplanar_scale: float) -> StandardMaterial3D:
	var sz: int = 128
	var hmap := PackedFloat32Array()
	hmap.resize(sz * sz)

	var noise := FastNoiseLite.new()
	noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	noise.frequency = 0.08
	noise.fractal_octaves = 3
	noise.seed = 20261

	var fine := FastNoiseLite.new()
	fine.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	fine.frequency = 0.30
	fine.fractal_octaves = 2
	fine.seed = 20262

	var alb := Image.create(sz, sz, true, Image.FORMAT_RGBA8)
	var rgh := Image.create(sz, sz, true, Image.FORMAT_RGBA8)

	var tile: int = 64 # 2x2 concrete formwork slabs per 128px tile
	for y in range(sz):
		var ly: int = y % tile
		for x in range(sz):
			var lx: int = x % tile
			var n1: float = noise.get_noise_2d(float(x), float(y)) * 0.5 + 0.5
			var n2: float = fine.get_noise_2d(float(x), float(y)) * 0.5 + 0.5

			var h: float = 0.62 + (n1 - 0.5) * 0.16 + (n2 - 0.5) * 0.08
			var ao: float = 1.0

			var dist_edge: int = mini(mini(lx, tile - 1 - lx), mini(ly, tile - 1 - ly))
			if dist_edge == 0:
				h -= 0.42
				ao *= 0.52
			elif dist_edge == 1:
				h -= 0.18
				ao *= 0.78

			for bx in [8, tile - 9]:
				for by in [8, tile - 9]:
					var d2: int = (lx - bx) * (lx - bx) + (ly - by) * (ly - by)
					if d2 <= 5:
						h -= 0.34
						ao *= 0.55

			hmap[y * sz + x] = clampf(h, 0.0, 1.0)
			var grime: float = lerpf(0.82, 1.12, n1) * ao
			alb.set_pixel(x, y, Color(
				clampf(base_col.r * grime, 0.0, 1.0),
				clampf(base_col.g * grime, 0.0, 1.0),
				clampf(base_col.b * grime, 0.0, 1.0),
				1.0
			))
			var rv: float = clampf(base_rough + (0.5 - n1) * 0.24 + (1.0 - ao) * 0.2, 0.22, 0.96)
			rgh.set_pixel(x, y, Color(rv, rv, rv, 1.0))

	return _finalize_triplanar_material(alb, rgh, hmap, sz, 2.4, metallic, triplanar_scale * 1.45)

# 2. Industrial Ribbed Bulkhead Steel (horizontal armor panels, rivets, edge wear)
static func _build_bulkhead_steel(base_col: Color, base_rough: float, metallic: float, triplanar_scale: float) -> StandardMaterial3D:
	var sz: int = 128
	var hmap := PackedFloat32Array()
	hmap.resize(sz * sz)

	var noise := FastNoiseLite.new()
	noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	noise.frequency = 0.11
	noise.fractal_octaves = 3
	noise.seed = 40409

	var alb := Image.create(sz, sz, true, Image.FORMAT_RGBA8)
	var rgh := Image.create(sz, sz, true, Image.FORMAT_RGBA8)

	for y in range(sz):
		var panel_y: int = y % 32
		for x in range(sz):
			var n: float = noise.get_noise_2d(float(x), float(y)) * 0.5 + 0.5
			var panel_x: int = x % 64

			var h: float = 0.55 + (n - 0.5) * 0.08
			var ao: float = 1.0
			var wear: float = 0.0

			if panel_y == 0 or panel_y == 31:
				h -= 0.36
				ao *= 0.55
			elif panel_y == 1 or panel_y == 30:
				h += 0.14
				wear = 0.22
			elif panel_y >= 13 and panel_y <= 18:
				h -= 0.16
				ao *= 0.80

			if panel_x == 0 or panel_x == 63:
				h -= 0.32
				ao *= 0.60
			elif panel_x == 1 or panel_x == 62:
				wear = maxf(wear, 0.18)

			if (panel_y == 5 or panel_y == 26) and ((x % 16) >= 7 and (x % 16) <= 8):
				h += 0.18
				wear = maxf(wear, 0.25)

			hmap[y * sz + x] = clampf(h, 0.0, 1.0)
			var shade: float = lerpf(0.86, 1.10, n) * ao
			alb.set_pixel(x, y, Color(
				clampf(base_col.r * shade + wear * 0.14, 0.0, 1.0),
				clampf(base_col.g * shade + wear * 0.15, 0.0, 1.0),
				clampf(base_col.b * shade + wear * 0.17, 0.0, 1.0),
				1.0
			))
			var rv: float = clampf(base_rough + (0.5 - n) * 0.18 - wear * 0.25, 0.16, 0.90)
			rgh.set_pixel(x, y, Color(rv, rv, rv, 1.0))

	return _finalize_triplanar_material(alb, rgh, hmap, sz, 2.8, metallic, triplanar_scale)

# 3. Industrial Diamond-Plate Catwalk Steel (raised metallic tread lugs catching sharp reflections)
static func _build_diamond_plate(base_col: Color, base_rough: float, metallic: float, triplanar_scale: float) -> StandardMaterial3D:
	var sz: int = 128
	var hmap := PackedFloat32Array()
	hmap.resize(sz * sz)

	var noise := FastNoiseLite.new()
	noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	noise.frequency = 0.12
	noise.seed = 88123

	var alb := Image.create(sz, sz, true, Image.FORMAT_RGBA8)
	var rgh := Image.create(sz, sz, true, Image.FORMAT_RGBA8)

	var cell: int = 16
	for y in range(sz):
		var cy: int = y / cell
		var ly: float = (float(y % cell) / float(cell)) * 2.0 - 1.0
		var border_y: bool = (y % 64) == 0
		for x in range(sz):
			var n: float = noise.get_noise_2d(float(x), float(y)) * 0.5 + 0.5
			var cx: int = x / cell
			var lx: float = (float(x % cell) / float(cell)) * 2.0 - 1.0

			var rot_x: float
			var rot_y: float
			if ((cx + cy) & 1) == 0:
				rot_x = (lx + ly) * 0.707
				rot_y = (ly - lx) * 0.707
			else:
				rot_x = (lx - ly) * 0.707
				rot_y = (lx + ly) * 0.707

			var lug: float = clampf(1.0 - (absf(rot_x) * 2.6 + absf(rot_y) * 0.95), 0.0, 1.0)
			var h: float = 0.42 + lug * 0.45 + (n - 0.5) * 0.06
			var border: bool = border_y or ((x % 64) == 0)
			var ao: float = 0.55 if border else 1.0
			if border:
				h -= 0.28

			hmap[y * sz + x] = clampf(h, 0.0, 1.0)
			var shine: float = lug * 0.16
			var shade: float = lerpf(0.84, 1.12, n) * ao
			alb.set_pixel(x, y, Color(
				clampf(base_col.r * shade + shine, 0.0, 1.0),
				clampf(base_col.g * shade + shine, 0.0, 1.0),
				clampf(base_col.b * shade + shine * 1.05, 0.0, 1.0),
				1.0
			))
			var rv: float = clampf(base_rough + (0.5 - n) * 0.16 - lug * 0.18, 0.14, 0.85)
			rgh.set_pixel(x, y, Color(rv, rv, rv, 1.0))

	return _finalize_triplanar_material(alb, rgh, hmap, sz, 3.0, metallic, triplanar_scale)

# 4. High-Grip Ribbed Ramp Tread with Subtle Industrial Hazard Accent Strips
static func _build_ramp_tread(base_col: Color, base_rough: float, metallic: float, triplanar_scale: float) -> StandardMaterial3D:
	var sz: int = 128
	var hmap := PackedFloat32Array()
	hmap.resize(sz * sz)

	var noise := FastNoiseLite.new()
	noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	noise.frequency = 0.14
	noise.seed = 55102

	var alb := Image.create(sz, sz, true, Image.FORMAT_RGBA8)
	var rgh := Image.create(sz, sz, true, Image.FORMAT_RGBA8)

	for y in range(sz):
		var in_hazard: bool = (y < 9 or y > sz - 10)
		for x in range(sz):
			var n: float = noise.get_noise_2d(float(x), float(y)) * 0.5 + 0.5
			var rib: float = 1.0 if ((x % 8) < 4) else 0.0
			var h: float = 0.45 + rib * 0.30 + (n - 0.5) * 0.06
			var diag_stripe: bool = (((x + y) / 7) & 1) == 0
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

# 5. Historic Dressed Stone Ashlar Masonry (staggered carved limestone/sandstone blocks + mortar)
static func _build_historic_stone_masonry(base_col: Color, base_rough: float, triplanar_scale: float) -> StandardMaterial3D:
	var sz: int = 128
	var hmap := PackedFloat32Array()
	hmap.resize(sz * sz)

	var noise := FastNoiseLite.new()
	noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	noise.frequency = 0.09
	noise.fractal_octaves = 3
	noise.seed = 71001

	var grain := FastNoiseLite.new()
	grain.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	grain.frequency = 0.32
	grain.seed = 71002

	var alb := Image.create(sz, sz, true, Image.FORMAT_RGBA8)
	var rgh := Image.create(sz, sz, true, Image.FORMAT_RGBA8)

	var row_h: int = 32
	var col_w: int = 64
	for y in range(sz):
		var row_idx: int = y / row_h
		var ly: int = y % row_h
		var x_off: int = (col_w / 2) if ((row_idx & 1) == 1) else 0
		for x in range(sz):
			var sx: int = (x + x_off) % sz
			var col_idx: int = sx / col_w
			var lx: int = sx % col_w
			var n1: float = noise.get_noise_2d(float(x), float(y)) * 0.5 + 0.5
			var n2: float = grain.get_noise_2d(float(x), float(y)) * 0.5 + 0.5

			# Subtle per-stone tint variation
			var block_hash: float = float(((row_idx * 17 + col_idx * 31) % 11)) / 10.0
			var block_tint: float = lerpf(0.86, 1.12, block_hash)

			var edge_d: int = mini(mini(lx, col_w - 1 - lx), mini(ly, row_h - 1 - ly))
			var h: float = 0.68 + (n1 - 0.5) * 0.16 + (n2 - 0.5) * 0.10
			var is_mortar: bool = (edge_d <= 1)
			var ao: float = 1.0
			if edge_d == 0:
				h = 0.15
				ao = 0.58
			elif edge_d == 1:
				h = 0.28
				ao = 0.74
			elif edge_d == 2:
				h -= 0.14
				ao = 0.88

			hmap[y * sz + x] = clampf(h, 0.0, 1.0)
			if is_mortar:
				var mv: float = lerpf(0.38, 0.48, n2) * ao
				alb.set_pixel(x, y, Color(mv * 1.04, mv * 0.98, mv * 0.88, 1.0))
			else:
				var shade: float = block_tint * lerpf(0.86, 1.12, n1) * ao
				alb.set_pixel(x, y, Color(
					clampf(base_col.r * shade, 0.0, 1.0),
					clampf(base_col.g * shade, 0.0, 1.0),
					clampf(base_col.b * shade, 0.0, 1.0),
					1.0
				))
			var rv: float = clampf(base_rough + (0.5 - n2) * 0.18 + (0.12 if is_mortar else 0.0), 0.45, 0.98)
			rgh.set_pixel(x, y, Color(rv, rv, rv, 1.0))

	return _finalize_triplanar_material(alb, rgh, hmap, sz, 3.1, 0.02, triplanar_scale)

# 6. Weathered Historic Courtyard Cobblestone / Flagstone Paving
static func _build_cobble_paving(base_col: Color, base_rough: float, triplanar_scale: float) -> StandardMaterial3D:
	var sz: int = 128
	var hmap := PackedFloat32Array()
	hmap.resize(sz * sz)

	var noise := FastNoiseLite.new()
	noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	noise.frequency = 0.12
	noise.fractal_octaves = 3
	noise.seed = 72001

	var alb := Image.create(sz, sz, true, Image.FORMAT_RGBA8)
	var rgh := Image.create(sz, sz, true, Image.FORMAT_RGBA8)

	var tile: int = 32
	for y in range(sz):
		var ry: int = y / tile
		var ly: int = y % tile
		var x_shift: int = 16 if ((ry & 1) == 1) else 0
		for x in range(sz):
			var sx: int = (x + x_shift) % sz
			var rx: int = sx / tile
			var lx: int = sx % tile
			var n: float = noise.get_noise_2d(float(x), float(y)) * 0.5 + 0.5
			var stone_var: float = lerpf(0.84, 1.14, float((rx * 13 + ry * 29) % 9) / 8.0)

			var dx: float = absf((float(lx) + 0.5) / float(tile) - 0.5) * 2.0
			var dy: float = absf((float(ly) + 0.5) / float(tile) - 0.5) * 2.0
			var round_edge: float = maxf(dx, dy) + 0.18 * (dx * dy)
			var is_gap: bool = round_edge > 0.90
			var h: float = 0.18 if is_gap else clampf(0.75 - pow(round_edge, 3.0) * 0.35 + (n - 0.5) * 0.14, 0.0, 1.0)
			var ao: float = 0.55 if is_gap else lerpf(0.76, 1.0, clampf(1.0 - round_edge * 0.4, 0.0, 1.0))

			hmap[y * sz + x] = h
			if is_gap:
				alb.set_pixel(x, y, Color(0.26 * n + 0.12, 0.25 * n + 0.11, 0.20 * n + 0.09, 1.0))
			else:
				var s: float = stone_var * lerpf(0.86, 1.10, n) * ao
				alb.set_pixel(x, y, Color(
					clampf(base_col.r * s, 0.0, 1.0),
					clampf(base_col.g * s, 0.0, 1.0),
					clampf(base_col.b * s, 0.0, 1.0),
					1.0
				))
			var rv: float = clampf(base_rough + (0.5 - n) * 0.20 + (0.14 if is_gap else 0.0), 0.40, 0.97)
			rgh.set_pixel(x, y, Color(rv, rv, rv, 1.0))

	return _finalize_triplanar_material(alb, rgh, hmap, sz, 2.9, 0.02, triplanar_scale)

# 7. Aged Timber Planks (bridge decking, roof rafters & fortress beams)
static func _build_weathered_timber(base_col: Color, base_rough: float, triplanar_scale: float) -> StandardMaterial3D:
	var sz: int = 128
	var hmap := PackedFloat32Array()
	hmap.resize(sz * sz)

	var grain := FastNoiseLite.new()
	grain.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	grain.frequency = 0.06
	grain.fractal_octaves = 3
	grain.seed = 73001

	var alb := Image.create(sz, sz, true, Image.FORMAT_RGBA8)
	var rgh := Image.create(sz, sz, true, Image.FORMAT_RGBA8)

	var plank_h: int = 21
	for y in range(sz):
		var plank_idx: int = y / plank_h
		var py: int = y % plank_h
		var p_tint: float = lerpf(0.85, 1.15, float((plank_idx * 7) % 5) / 4.0)
		for x in range(sz):
			var g: float = grain.get_noise_2d(float(x) * 0.35, float(y) * 2.8) * 0.5 + 0.5
			var is_seam: bool = (py == 0 or py == plank_h - 1)
			var h: float = 0.14 if is_seam else clampf(0.62 + (g - 0.5) * 0.24, 0.0, 1.0)
			var ao: float = 0.52 if is_seam else 1.0
			hmap[y * sz + x] = h
			var s: float = p_tint * lerpf(0.82, 1.14, g) * ao
			alb.set_pixel(x, y, Color(
				clampf(base_col.r * s, 0.0, 1.0),
				clampf(base_col.g * s, 0.0, 1.0),
				clampf(base_col.b * s, 0.0, 1.0),
				1.0
			))
			var rv: float = clampf(base_rough + (0.5 - g) * 0.22, 0.42, 0.96)
			rgh.set_pixel(x, y, Color(rv, rv, rv, 1.0))

	return _finalize_triplanar_material(alb, rgh, hmap, sz, 2.5, 0.0, triplanar_scale)

# 8. Stratified Sunlit Canyon Mesa Rock (outdoor cliff walls surrounding 2Fort valley)
static func _build_canyon_rock(base_col: Color, base_rough: float, triplanar_scale: float) -> StandardMaterial3D:
	var sz: int = 128
	var hmap := PackedFloat32Array()
	hmap.resize(sz * sz)

	var strata := FastNoiseLite.new()
	strata.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	strata.frequency = 0.07
	strata.fractal_octaves = 4
	strata.seed = 74001

	var alb := Image.create(sz, sz, true, Image.FORMAT_RGBA8)
	var rgh := Image.create(sz, sz, true, Image.FORMAT_RGBA8)

	for y in range(sz):
		var band: float = sin(float(y) * 0.28) * 0.5 + 0.5
		for x in range(sz):
			var n: float = strata.get_noise_2d(float(x) * 0.6, float(y) * 1.9) * 0.5 + 0.5
			var h: float = clampf(0.5 + (n - 0.5) * 0.48 + (band - 0.5) * 0.18, 0.0, 1.0)
			hmap[y * sz + x] = h
			var shade: float = lerpf(0.76, 1.18, h)
			alb.set_pixel(x, y, Color(
				clampf(base_col.r * shade, 0.0, 1.0),
				clampf(base_col.g * shade * lerpf(0.92, 1.04, band), 0.0, 1.0),
				clampf(base_col.b * shade * lerpf(0.86, 1.02, band), 0.0, 1.0),
				1.0
			))
			var rv: float = clampf(base_rough + (0.5 - n) * 0.16, 0.65, 0.98)
			rgh.set_pixel(x, y, Color(rv, rv, rv, 1.0))

	return _finalize_triplanar_material(alb, rgh, hmap, sz, 3.6, 0.0, triplanar_scale)
