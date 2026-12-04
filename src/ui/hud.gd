class_name HudController
extends CanvasLayer

# Crisp Arena FPS HUD:
# - Center crosshair + hitmarker + dynamic RMB zoom scope brackets + damage flash
# - Top-center match bar (Your Frags | Match Leader | Match Clock)
# - Bottom-left styled Health & Armor bars + limb trauma warning
# - Bottom-center UPS speedometer & movement state bar
# - Bottom-right 2-slot weapon dock + reload charge bar
# - Top-right killfeed, Tab scoreboard, F3 net/hitbox telemetry, F5 mod toast

class CrosshairControl extends Control:
	var hit_timer: float = 0.0
	var hit_is_crit: bool = false
	var hit_is_kill: bool = false
	var zoom_alpha: float = 0.0
	var damage_flash: float = 0.0
	var accent_color: Color = Color(0.22, 0.90, 1.0)

	func _process(delta: float) -> void:
		var dirty: bool = false
		if hit_timer > 0.0:
			hit_timer = maxf(hit_timer - delta, 0.0)
			dirty = true
		if damage_flash > 0.0:
			damage_flash = maxf(damage_flash - delta * 3.4, 0.0)
			dirty = true
		if dirty:
			queue_redraw()

	func set_zoom_alpha(val: float, weapon_accent: Color) -> void:
		if absf(zoom_alpha - val) > 0.005 or accent_color != weapon_accent:
			zoom_alpha = val
			accent_color = weapon_accent
			queue_redraw()

	func trigger_hit(is_crit: bool, is_kill: bool) -> void:
		hit_timer = 0.24 if is_kill else 0.16
		hit_is_crit = is_crit
		hit_is_kill = is_kill
		queue_redraw()

	func trigger_damage_flash() -> void:
		damage_flash = 0.75
		queue_redraw()

	func _draw() -> void:
		var c: Vector2 = size * 0.5

		# Red damage flash edge border
		if damage_flash > 0.01:
			var d_col := Color(0.95, 0.08, 0.08, damage_flash * 0.42)
			var edge: float = 28.0
			draw_rect(Rect2(0, 0, size.x, edge), d_col)
			draw_rect(Rect2(0, size.y - edge, size.x, edge), d_col)
			draw_rect(Rect2(0, edge, edge, size.y - edge * 2.0), d_col)
			draw_rect(Rect2(size.x - edge, edge, edge, size.y - edge * 2.0), d_col)

		# Dynamic RMB precision zoom reticle brackets & fine range ticks
		if zoom_alpha > 0.02:
			var za: float = zoom_alpha
			var scope_col := Color(accent_color.r, accent_color.g, accent_color.b, za * 0.72)
			var radius: float = lerpf(165.0, 96.0, za)
			var brk: float = 26.0
			# Left & right tactical arc brackets
			draw_line(c + Vector2(-radius, -brk), c + Vector2(-radius, brk), scope_col, 2.0)
			draw_line(c + Vector2(-radius, -brk), c + Vector2(-radius + 14.0, -brk), scope_col, 2.0)
			draw_line(c + Vector2(-radius, brk), c + Vector2(-radius + 14.0, brk), scope_col, 2.0)

			draw_line(c + Vector2(radius, -brk), c + Vector2(radius, brk), scope_col, 2.0)
			draw_line(c + Vector2(radius, -brk), c + Vector2(radius - 14.0, -brk), scope_col, 2.0)
			draw_line(c + Vector2(radius, brk), c + Vector2(radius - 14.0, brk), scope_col, 2.0)

			# Fine horizontal stadia ticks
			for t_off in [28.0, 52.0, 76.0]:
				draw_line(c + Vector2(-t_off, -4.0), c + Vector2(-t_off, 4.0), scope_col, 1.4)
				draw_line(c + Vector2(t_off, -4.0), c + Vector2(t_off, 4.0), scope_col, 1.4)

		# Crisp outlined center crosshair (tightens slightly when zoomed)
		var gap: float = lerpf(5.0, 3.0, zoom_alpha)
		var arm: float = lerpf(8.5, 11.0, zoom_alpha)
		var col := Color(0.95, 0.98, 1.0, 0.95)
		var outline := Color(0.0, 0.0, 0.0, 0.78)

		draw_line(c + Vector2(-gap - arm, 0), c + Vector2(-gap, 0), outline, 3.8)
		draw_line(c + Vector2(gap, 0), c + Vector2(gap + arm, 0), outline, 3.8)
		draw_line(c + Vector2(0, -gap - arm), c + Vector2(0, -gap), outline, 3.8)
		draw_line(c + Vector2(0, gap), c + Vector2(0, gap + arm), outline, 3.8)

		draw_line(c + Vector2(-gap - arm, 0), c + Vector2(-gap, 0), col, 1.8)
		draw_line(c + Vector2(gap, 0), c + Vector2(gap + arm, 0), col, 1.8)
		draw_line(c + Vector2(0, -gap - arm), c + Vector2(0, -gap), col, 1.8)
		draw_line(c + Vector2(0, gap), c + Vector2(0, gap + arm), col, 1.8)
		draw_circle(c, 1.6, accent_color if zoom_alpha > 0.35 else col)

		if hit_timer > 0.0:
			var a: float = clampf(hit_timer / 0.22, 0.0, 1.0)
			var hcol: Color = Color(1.0, 0.22, 0.16, a) if (hit_is_kill or hit_is_crit) else Color(0.22, 0.92, 1.0, a)
			var h0: float = 7.0
			var h1: float = 17.0 if hit_is_crit else 13.0
			draw_line(c + Vector2(-h0, -h0), c + Vector2(-h1, -h1), hcol, 2.5)
			draw_line(c + Vector2(h0, -h0), c + Vector2(h1, -h1), hcol, 2.5)
			draw_line(c + Vector2(-h0, h0), c + Vector2(-h1, h1), hcol, 2.5)
			draw_line(c + Vector2(h0, h0), c + Vector2(h1, h1), hcol, 2.5)

var match_manager: MatchManager
var _root: Control
var _crosshair: CrosshairControl

# Top match bar
var _lbl_match_frags: Label
var _lbl_match_clock: Label
var _lbl_match_leader: Label
var _lbl_flag_banner: Label

# Vitals
var _lbl_class_badge: Label
var _lbl_health: Label
var _health_bar: ProgressBar
var _health_fill: StyleBoxFlat
var _lbl_armor: Label
var _armor_bar: ProgressBar
var _lbl_limb_warn: Label

# Speedometer
var _lbl_speed_ups: Label
var _lbl_speed_state: Label
var _speed_bar: ProgressBar
var _speed_fill: StyleBoxFlat

# Weapon dock
var _lbl_slot_rail: Label
var _lbl_slot_rocket: Label
var _lbl_grenade: Label
var _weapon_bar: ProgressBar
var _weapon_fill: StyleBoxFlat
var _lbl_zoom_badge: Label

# Overlays
var _lbl_respawn: Label
var _lbl_toast: Label
var _killfeed_box: VBoxContainer
var _scoreboard_panel: PanelContainer
var _scoreboard_rows: VBoxContainer
var _telemetry_panel: PanelContainer
var _lbl_telemetry: Label

var _toast_timer: float = 0.0
var _telemetry_visible: bool = false
var _hitboxes_on: bool = false
var _match_elapsed: float = 0.0
var _prev_health: float = 100.0

func _ready() -> void:
	layer = 5
	if DisplayServer.get_name() == "headless":
		visible = false
		return
	_build_ui()
	visible = false

func bind_match(mm: MatchManager) -> void:
	match_manager = mm
	_match_elapsed = 0.0
	if not match_manager.killfeed_event.is_connected(_on_killfeed):
		match_manager.killfeed_event.connect(_on_killfeed)
	if not match_manager.hit_confirmed.is_connected(_on_hit_confirmed):
		match_manager.hit_confirmed.connect(_on_hit_confirmed)
	if not match_manager.mod_toast.is_connected(_on_mod_toast):
		match_manager.mod_toast.connect(_on_mod_toast)

func set_telemetry_state(show_panel: bool, hitboxes_enabled: bool) -> void:
	_telemetry_visible = show_panel
	_hitboxes_on = hitboxes_enabled
	if _telemetry_panel != null:
		_telemetry_panel.visible = show_panel

func _build_ui() -> void:
	_root = Control.new()
	_root.set_anchors_preset(Control.PRESET_FULL_RECT)
	_root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_root)

	# Crosshair + Zoom reticle + Damage flash
	_crosshair = CrosshairControl.new()
	_crosshair.set_anchors_preset(Control.PRESET_FULL_RECT)
	_crosshair.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.add_child(_crosshair)

	# Top-Center Match Score & Clock Pill
	var top_bar := _make_hud_panel(Color(0.05, 0.07, 0.10, 0.82))
	top_bar.anchor_left = 0.5
	top_bar.anchor_right = 0.5
	top_bar.anchor_top = 0.0
	top_bar.anchor_bottom = 0.0
	top_bar.offset_left = -290
	top_bar.offset_right = 290
	top_bar.offset_top = 16
	top_bar.offset_bottom = 58
	_root.add_child(top_bar)

	var top_row := HBoxContainer.new()
	top_row.alignment = BoxContainer.ALIGNMENT_CENTER
	top_row.add_theme_constant_override("separation", 24)
	top_bar.add_child(top_row)

	_lbl_match_frags = _make_label("FRAGS 0", 16, Color(0.24, 0.92, 1.0))
	_lbl_match_clock = _make_label("00:00", 16, Color(0.94, 0.96, 1.0))
	_lbl_match_leader = _make_label("LEAD --", 15, Color(1.0, 0.78, 0.24))
	top_row.add_child(_lbl_match_frags)
	top_row.add_child(_lbl_match_clock)
	top_row.add_child(_lbl_match_leader)

	_lbl_flag_banner = _make_label("", 15, Color(1.0, 0.88, 0.24))
	_lbl_flag_banner.set_anchors_preset(Control.PRESET_TOP_WIDE)
	_lbl_flag_banner.offset_top = 86
	_lbl_flag_banner.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_root.add_child(_lbl_flag_banner)

	# Bottom-Left: Styled Health & Armor Bars (+ Class/Team badge for class mods)
	var vitals := _make_hud_panel()
	vitals.set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
	vitals.offset_left = 24
	vitals.offset_bottom = -22
	vitals.offset_right = 325
	vitals.offset_top = -152
	_root.add_child(vitals)

	var v_col := VBoxContainer.new()
	v_col.add_theme_constant_override("separation", 5)
	vitals.add_child(v_col)

	_lbl_class_badge = _make_label("", 13, Color(0.32, 0.92, 1.0))
	_lbl_class_badge.visible = false
	v_col.add_child(_lbl_class_badge)

	var hp_row := HBoxContainer.new()
	hp_row.add_theme_constant_override("separation", 10)
	v_col.add_child(hp_row)
	_lbl_health = _make_label("HP 100", 24, Color(0.24, 0.96, 0.56))
	_lbl_health.custom_minimum_size = Vector2(96, 0)
	hp_row.add_child(_lbl_health)
	var hp_bar_info: Dictionary = _make_styled_bar(0.0, 100.0, Color(0.22, 0.92, 0.52), 14)
	_health_bar = hp_bar_info["bar"]
	_health_fill = hp_bar_info["fill"]
	_health_bar.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_health_bar.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	hp_row.add_child(_health_bar)

	var ap_row := HBoxContainer.new()
	ap_row.add_theme_constant_override("separation", 10)
	v_col.add_child(ap_row)
	_lbl_armor = _make_label("AP 25", 22, Color(1.0, 0.78, 0.22))
	_lbl_armor.custom_minimum_size = Vector2(96, 0)
	ap_row.add_child(_lbl_armor)
	var ap_bar_info: Dictionary = _make_styled_bar(0.0, 150.0, Color(1.0, 0.74, 0.18), 11)
	_armor_bar = ap_bar_info["bar"]
	_armor_bar.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_armor_bar.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	ap_row.add_child(_armor_bar)

	_lbl_limb_warn = _make_label("", 12, Color(1.0, 0.34, 0.28))
	v_col.add_child(_lbl_limb_warn)

	# Bottom-Center: Speedometer (UPS)
	var speed_panel := _make_hud_panel()
	speed_panel.anchor_left = 0.5
	speed_panel.anchor_right = 0.5
	speed_panel.anchor_top = 1.0
	speed_panel.anchor_bottom = 1.0
	speed_panel.offset_left = -125
	speed_panel.offset_right = 125
	speed_panel.offset_bottom = -22
	speed_panel.offset_top = -104
	_root.add_child(speed_panel)

	var s_col := VBoxContainer.new()
	s_col.alignment = BoxContainer.ALIGNMENT_CENTER
	s_col.add_theme_constant_override("separation", 5)
	speed_panel.add_child(s_col)

	_lbl_speed_ups = _make_label("0 UPS", 24, Color(0.94, 0.97, 1.0))
	_lbl_speed_ups.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	s_col.add_child(_lbl_speed_ups)

	var sp_bar_info: Dictionary = _make_styled_bar(0.0, 850.0, Color(0.24, 0.88, 1.0), 8)
	_speed_bar = sp_bar_info["bar"]
	_speed_fill = sp_bar_info["fill"]
	_speed_bar.custom_minimum_size = Vector2(210, 8)
	s_col.add_child(_speed_bar)

	_lbl_speed_state = _make_label("FLOOR | 128Hz", 11, Color(0.68, 0.78, 0.88))
	_lbl_speed_state.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	s_col.add_child(_lbl_speed_state)

	# Bottom-Right: Weapon Dock & Cooldown
	var wep_panel := _make_hud_panel()
	wep_panel.set_anchors_preset(Control.PRESET_BOTTOM_RIGHT)
	wep_panel.offset_right = -24
	wep_panel.offset_left = -365
	wep_panel.offset_bottom = -22
	wep_panel.offset_top = -142
	_root.add_child(wep_panel)

	var w_col := VBoxContainer.new()
	w_col.add_theme_constant_override("separation", 5)
	wep_panel.add_child(w_col)

	var slot_row := HBoxContainer.new()
	slot_row.alignment = BoxContainer.ALIGNMENT_END
	slot_row.add_theme_constant_override("separation", 14)
	w_col.add_child(slot_row)

	_lbl_slot_rail = _make_label("[1] RAILGUN", 16, Color(0.24, 0.90, 1.0))
	_lbl_slot_rocket = _make_label("[2] ROCKET", 16, Color(0.55, 0.60, 0.68))
	slot_row.add_child(_lbl_slot_rail)
	slot_row.add_child(_lbl_slot_rocket)

	_lbl_grenade = _make_label("", 13, Color(1.0, 0.65, 0.24))
	_lbl_grenade.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_lbl_grenade.visible = false
	w_col.add_child(_lbl_grenade)

	var w_bar_info: Dictionary = _make_styled_bar(0.0, 1.0, Color(0.24, 0.90, 1.0), 11)
	_weapon_bar = w_bar_info["bar"]
	_weapon_fill = w_bar_info["fill"]
	_weapon_bar.value = 1.0
	_weapon_bar.custom_minimum_size = Vector2(280, 11)
	w_col.add_child(_weapon_bar)

	var hint_row := HBoxContainer.new()
	hint_row.alignment = BoxContainer.ALIGNMENT_END
	hint_row.add_theme_constant_override("separation", 12)
	w_col.add_child(hint_row)

	_lbl_zoom_badge = _make_label("ZOOM", 11, Color(0.24, 0.90, 1.0))
	_lbl_zoom_badge.visible = false
	hint_row.add_child(_lbl_zoom_badge)
	var hint := _make_label("LMB Fire | RMB Zoom | G Grenade | B Class | Tab Scores", 11, Color(0.68, 0.74, 0.82))
	hint_row.add_child(hint)

	# Top-Right: Killfeed
	_killfeed_box = VBoxContainer.new()
	_killfeed_box.set_anchors_preset(Control.PRESET_TOP_RIGHT)
	_killfeed_box.offset_right = -20
	_killfeed_box.offset_left = -440
	_killfeed_box.offset_top = 20
	_killfeed_box.offset_bottom = 220
	_killfeed_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.add_child(_killfeed_box)

	# Top-Center Toast (below Match Bar) & Respawn Banner
	_lbl_toast = _make_label("", 13, Color(0.32, 0.96, 0.64))
	_lbl_toast.set_anchors_preset(Control.PRESET_TOP_WIDE)
	_lbl_toast.offset_top = 66
	_lbl_toast.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_root.add_child(_lbl_toast)

	_lbl_respawn = _make_label("", 32, Color(1.0, 0.42, 0.25))
	_lbl_respawn.set_anchors_preset(Control.PRESET_CENTER)
	_lbl_respawn.offset_left = -360
	_lbl_respawn.offset_right = 360
	_lbl_respawn.offset_top = -140
	_lbl_respawn.offset_bottom = -65
	_lbl_respawn.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_root.add_child(_lbl_respawn)

	# Top-Left: F3 Telemetry Panel
	_telemetry_panel = _make_hud_panel()
	_telemetry_panel.set_anchors_preset(Control.PRESET_TOP_LEFT)
	_telemetry_panel.offset_left = 20
	_telemetry_panel.offset_top = 20
	_telemetry_panel.offset_right = 370
	_telemetry_panel.offset_bottom = 235
	_telemetry_panel.visible = false
	_root.add_child(_telemetry_panel)

	_lbl_telemetry = _make_label("", 13, Color(0.84, 0.93, 1.0))
	_telemetry_panel.add_child(_lbl_telemetry)

	# Center: Tab Scoreboard
	_scoreboard_panel = _make_hud_panel(Color(0.05, 0.07, 0.10, 0.90))
	_scoreboard_panel.set_anchors_preset(Control.PRESET_CENTER)
	_scoreboard_panel.offset_left = -290
	_scoreboard_panel.offset_right = 290
	_scoreboard_panel.offset_top = -190
	_scoreboard_panel.offset_bottom = 190
	_scoreboard_panel.visible = false
	_root.add_child(_scoreboard_panel)

	_scoreboard_rows = VBoxContainer.new()
	_scoreboard_rows.add_theme_constant_override("separation", 6)
	_scoreboard_panel.add_child(_scoreboard_rows)

func _process(delta: float) -> void:
	if not visible or match_manager == null or DisplayServer.get_name() == "headless":
		return

	# Authoritative Match Clock (WARMUP / STARTING / OVERTIME / LIVE countdown)
	if match_manager.match_phase == GameConstants.MatchPhase.WARMUP:
		_lbl_match_clock.text = "WARMUP"
		_lbl_match_clock.add_theme_color_override("font_color", Color(0.30, 0.94, 1.0))
	elif match_manager.match_phase == GameConstants.MatchPhase.COUNTDOWN:
		_lbl_match_clock.text = "STARTING %d" % maxi(int(ceil(match_manager.phase_timer)), 1)
		_lbl_match_clock.add_theme_color_override("font_color", Color(1.0, 0.78, 0.22))
	elif match_manager.match_phase == GameConstants.MatchPhase.ENDING:
		_lbl_match_clock.text = "FINAL"
		_lbl_match_clock.add_theme_color_override("font_color", Color(1.0, 0.84, 0.24))
	elif match_manager.sudden_death:
		_lbl_match_clock.text = "OVERTIME"
		_lbl_match_clock.add_theme_color_override("font_color", Color(1.0, 0.30, 0.22))
	else:
		var rem_sec: int = maxi(int(ceil(match_manager.phase_timer)), 0)
		var mins: int = rem_sec / 60
		var secs: int = rem_sec % 60
		_lbl_match_clock.text = "%02d:%02d" % [mins, secs]
		_lbl_match_clock.add_theme_color_override(
			"font_color",
			Color(1.0, 0.30, 0.24) if rem_sec <= 30 else Color(0.94, 0.96, 1.0)
		)

	if _toast_timer > 0.0:
		_toast_timer -= delta
		if _toast_timer <= 0.0:
			_lbl_toast.text = ""

	var lp: PlayerCharacter = match_manager.get_local_player()
	if lp != null:
		# Detect incoming damage for red edge vignette flash
		if lp.alive and lp.health < _prev_health - 0.5:
			_crosshair.trigger_damage_flash()
		_prev_health = lp.health if lp.alive else lp.max_health

		if match_manager.match_phase == GameConstants.MatchPhase.ENDING:
			_lbl_respawn.text = "%s\n%s" % [match_manager.match_winner_title, match_manager.match_winner_subtitle]
			_lbl_respawn.add_theme_color_override("font_color", match_manager.match_winner_color)
			_crosshair.visible = false
		elif match_manager.match_phase == GameConstants.MatchPhase.COUNTDOWN:
			var cd_n: int = maxi(int(ceil(match_manager.phase_timer)), 1)
			_lbl_respawn.text = "MATCH STARTING IN  %d" % cd_n
			_lbl_respawn.add_theme_color_override("font_color", Color(1.0, 0.82, 0.24))
			_crosshair.visible = true
		elif match_manager.fight_banner_timer > 0.0:
			_lbl_respawn.text = "SUDDEN DEATH! NEXT SCORE WINS!" if match_manager.sudden_death else "FIGHT!"
			_lbl_respawn.add_theme_color_override("font_color", Color(1.0, 0.34, 0.22) if match_manager.sudden_death else Color(0.28, 1.0, 0.58))
			_crosshair.visible = true
		elif lp.alive:
			_lbl_respawn.text = ""
			_crosshair.visible = true
		else:
			_lbl_respawn.text = "ELIMINATED  |  RESPAWNING..."
			_lbl_respawn.add_theme_color_override("font_color", Color(1.0, 0.42, 0.25))
			_crosshair.visible = false

		# Match bar: Team CTF scores & Flag statuses OR classic FFA Frags & Leader
		if ModConfigLoader.is_team_mode():
			var red_sc: int = int(match_manager.team_scores.get(GameConstants.TeamId.RED, 0))
			var blue_sc: int = int(match_manager.team_scores.get(GameConstants.TeamId.BLUE, 0))
			var red_flag_s: String = ""
			var blue_flag_s: String = ""
			if ModConfigLoader.is_ctf_mode() and match_manager.arena != null:
				var rf: CtfFlag = match_manager.arena.get_flag(GameConstants.TeamId.RED)
				var bf: CtfFlag = match_manager.arena.get_flag(GameConstants.TeamId.BLUE)
				if rf != null:
					red_flag_s = " [%s]" % rf.get_status_text()
				if bf != null:
					blue_flag_s = " [%s]" % bf.get_status_text()
			_lbl_match_frags.text = "RED %d%s" % [red_sc, red_flag_s]
			_lbl_match_frags.add_theme_color_override("font_color", GameConstants.get_team_color(GameConstants.TeamId.RED))
			_lbl_match_leader.text = "BLUE %d%s" % [blue_sc, blue_flag_s]
			_lbl_match_leader.add_theme_color_override("font_color", GameConstants.get_team_color(GameConstants.TeamId.BLUE))
			if lp.carrying_flag_team != 0:
				_lbl_flag_banner.text = "YOU HAVE THE %s FLAG! RETURN TO YOUR UPPER BATTLEMENT PAD!" % GameConstants.get_team_name(lp.carrying_flag_team)
			elif match_manager.match_phase == GameConstants.MatchPhase.WARMUP:
				_lbl_flag_banner.text = "WARMUP FREE-ROAM  —  Press Esc for Lobby or Start Match"
			else:
				_lbl_flag_banner.text = ""
		else:
			_lbl_match_frags.text = "FRAGS %d" % lp.frags
			_lbl_match_frags.add_theme_color_override("font_color", Color(0.24, 0.92, 1.0))
			var top_p: PlayerCharacter = null
			for pid in match_manager.players.keys():
				var p: PlayerCharacter = match_manager.players[pid]
				if is_instance_valid(p) and (top_p == null or p.frags > top_p.frags):
					top_p = p
			if top_p != null:
				_lbl_match_leader.text = "LEAD %s (%d)" % [top_p.display_name.left(10), top_p.frags]
				_lbl_match_leader.add_theme_color_override("font_color", Color(1.0, 0.78, 0.24))
			_lbl_flag_banner.text = "WARMUP FREE-ROAM  —  Press Esc for Lobby or Start Match" if match_manager.match_phase == GameConstants.MatchPhase.WARMUP else ""

		# Team / Class badge for class-based mods
		if ModConfigLoader.uses_classes():
			_lbl_class_badge.visible = true
			var t_str: String = GameConstants.get_team_name(lp.team_id)
			var c_str: String = str(ModConfigLoader.get_class_def(lp.class_id).get("display_name", lp.class_id.to_upper()))
			_lbl_class_badge.text = "%s TEAM  |  %s  [B: Switch]" % [t_str, c_str]
			_lbl_class_badge.add_theme_color_override("font_color", GameConstants.get_team_color(lp.team_id))
		else:
			_lbl_class_badge.visible = false

		# Health & Armor readouts + dynamic bar colors & class caps
		var hp_val: int = maxi(int(ceil(lp.health)), 0)
		var ap_val: int = maxi(int(ceil(lp.armor)), 0)
		_lbl_health.text = "HP %d" % hp_val
		_health_bar.max_value = maxf(lp.max_health, 1.0)
		_health_bar.value = clampf(lp.health, 0.0, _health_bar.max_value)
		var hp_col: Color = Color(0.24, 0.90, 1.0) if lp.health > lp.max_health else (
			Color(1.0, 0.30, 0.24) if lp.health <= lp.max_health * 0.30 else Color(0.24, 0.96, 0.56)
		)
		_lbl_health.add_theme_color_override("font_color", hp_col)
		_health_fill.bg_color = hp_col

		_lbl_armor.text = "AP %d" % ap_val
		_armor_bar.max_value = maxf(lp.max_armor, 1.0)
		_armor_bar.value = clampf(lp.armor, 0.0, _armor_bar.max_value)

		if lp.concussed_timer > 0.0:
			_lbl_limb_warn.text = "CONCUSSED (%.1fs)" % lp.concussed_timer
		elif lp.severed_mask != 0:
			_lbl_limb_warn.text = "LIMB TRAUMA DETECTED"
		else:
			_lbl_limb_warn.text = ""

		# Speedometer
		var ups_scale: float = match_manager.move_params.ups_scale
		var ups: float = lp.horizontal_speed * ups_scale
		_lbl_speed_ups.text = "%d UPS" % int(round(ups))
		_speed_bar.value = minf(ups, 850.0)
		var sp_col: Color = Color(0.24, 0.92, 1.0) if ups > 420.0 else (
			Color(1.0, 0.80, 0.25) if ups > 325.0 else Color(0.86, 0.92, 0.98)
		)
		_lbl_speed_ups.add_theme_color_override("font_color", sp_col)
		_speed_fill.bg_color = sp_col

		var st: String = "RAMP SLIDE" if lp.is_ramp_sliding else ("FLOOR" if lp.was_on_floor else "AIR")
		_lbl_speed_state.text = "%s  |  %.1f m/s  |  %d FPS" % [st, lp.horizontal_speed, int(Engine.get_frames_per_second())]

		# Dynamic Weapon Dock (reads active loadout weapons & per-weapon accent colors)
		var wcfg: Dictionary = ModConfigLoader.get_weapon(lp.active_weapon)
		var active_col := Color(0.24, 0.90, 1.0)
		var ac_arr: Array = wcfg.get("accent_color", [])
		if ac_arr.size() >= 3:
			active_col = Color(float(ac_arr[0]), float(ac_arr[1]), float(ac_arr[2]))
		elif lp.active_weapon != GameConstants.WEAPON_RAILGUN:
			active_col = Color(1.0, 0.52, 0.18)
		var dim_col := Color(0.45, 0.50, 0.58)

		var slot0_id: String = lp.loadout_weapons[0] if lp.loadout_weapons.size() >= 1 else GameConstants.WEAPON_RAILGUN
		var slot1_id: String = lp.loadout_weapons[1] if lp.loadout_weapons.size() >= 2 else ""
		var s0_name: String = str(ModConfigLoader.get_weapon(slot0_id).get("display_name", slot0_id)).to_upper()
		_lbl_slot_rail.text = "[1] %s" % s0_name
		_lbl_slot_rail.add_theme_color_override("font_color", active_col if lp.active_weapon == slot0_id else dim_col)
		if not slot1_id.is_empty():
			_lbl_slot_rocket.visible = true
			var s1_name: String = str(ModConfigLoader.get_weapon(slot1_id).get("display_name", slot1_id)).to_upper()
			_lbl_slot_rocket.text = "[2] %s" % s1_name
			_lbl_slot_rocket.add_theme_color_override("font_color", active_col if lp.active_weapon == slot1_id else dim_col)
		else:
			_lbl_slot_rocket.visible = false

		# Primed hand grenade indicator
		if not lp.grenade_type.is_empty():
			_lbl_grenade.visible = true
			var gcfg: Dictionary = ModConfigLoader.get_grenade(lp.grenade_type)
			var gname: String = str(gcfg.get("display_name", lp.grenade_type.to_upper()))
			if lp.grenade_priming:
				_lbl_grenade.text = "PRIMED %s: %.1fs  (RELEASE TO THROW)" % [gname, maxf(lp.grenade_fuse_remaining, 0.0)]
				_lbl_grenade.add_theme_color_override("font_color", Color(1.0, 0.28, 0.22) if lp.grenade_fuse_remaining < 1.0 else Color(0.24, 0.96, 1.0))
			else:
				_lbl_grenade.text = "[G] %s GRENADE  x%d" % [gname, lp.grenade_count]
				var gc_arr: Array = gcfg.get("hud_color", [1.0, 0.65, 0.24])
				var gcol := Color(float(gc_arr[0]), float(gc_arr[1]), float(gc_arr[2])) if gc_arr.size() >= 3 else Color(1.0, 0.65, 0.24)
				_lbl_grenade.add_theme_color_override("font_color", gcol if lp.grenade_count > 0 else dim_col)
		else:
			_lbl_grenade.visible = false

		_weapon_fill.bg_color = active_col
		var cd_max: float = maxf(float(wcfg.get("fire_cooldown", 1.0)), 0.01)
		_weapon_bar.value = 1.0 - clampf(lp.weapon_cooldown / cd_max, 0.0, 1.0)

		_crosshair.set_zoom_alpha(lp.zoom_alpha, active_col)
		_lbl_zoom_badge.visible = lp.zoom_alpha > 0.15
		if _lbl_zoom_badge.visible and lp.camera != null:
			_lbl_zoom_badge.text = "ZOOM %d°" % int(round(lp.camera.fov))

		if _telemetry_visible:
			_update_telemetry(lp)

	# Scoreboard on Tab hold
	var show_scores: bool = Input.is_action_pressed("scoreboard") and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED
	_scoreboard_panel.visible = show_scores
	if show_scores:
		_refresh_scoreboard()

func _update_telemetry(lp: PlayerCharacter) -> void:
	var mode: String = "LISTEN SERVER" if match_manager.is_server else "CLIENT"
	var tick_val: int = match_manager.server_tick if match_manager.is_server else match_manager.client_tick
	_lbl_telemetry.text = (
		"QUANKFREE NET/SIM TELEMETRY (F3)\n"
		+ "Mod: %s  |  Mode: %s  |  Tick: %d (128Hz)\n" % [ModConfigLoader.active_mod_id, mode, tick_val]
		+ "RTT: %d ms  |  Rewind: %.1f ms\n" % [match_manager.client_rtt_ms, match_manager.last_rewind_ms]
		+ "Pending Inputs: %d  |  Reconciles: %d\n" % [lp.pending_inputs.size(), lp.reconciliation_count]
		+ "Pred Error: %.3f m  |  Hitboxes: %s\n" % [lp.last_prediction_error, "ON" if _hitboxes_on else "OFF"]
		+ "Pos: (%.1f, %.1f, %.1f)\n" % [lp.global_position.x, lp.global_position.y, lp.global_position.z]
		+ "Vel: (%.1f, %.1f, %.1f)  |  Players: %d\n" % [lp.velocity.x, lp.velocity.y, lp.velocity.z, match_manager.players.size()]
		+ "Mods Rev #%d  (F5 Hot-Reload)" % ModConfigLoader.reload_count
	)

func _refresh_scoreboard() -> void:
	for child in _scoreboard_rows.get_children():
		_scoreboard_rows.remove_child(child)
		child.queue_free()

	var is_teams: bool = ModConfigLoader.is_team_mode()
	var mod_name: String = str(ModConfigLoader.get_mod_manifest().get("name", "QUANKFREE ARENA")).to_upper()
	var title := _make_label(mod_name + "  —  SCOREBOARD", 17, Color(0.24, 0.88, 1.0))
	title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_scoreboard_rows.add_child(title)

	if is_teams:
		var t_hdr := _make_label(
			"RED TEAM: %d    |    BLUE TEAM: %d" % [
				int(match_manager.team_scores.get(GameConstants.TeamId.RED, 0)),
				int(match_manager.team_scores.get(GameConstants.TeamId.BLUE, 0)),
			],
			15,
			Color(1.0, 0.84, 0.34)
		)
		t_hdr.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		_scoreboard_rows.add_child(t_hdr)

	var header := _make_label(
		"TEAM  PLAYER              CLASS       FRAGS  DEATHS  PING" if is_teams else "PLAYER                  ROLE     FRAGS   DEATHS   PING",
		13,
		Color(0.66, 0.74, 0.84)
	)
	_scoreboard_rows.add_child(header)

	var list: Array[PlayerCharacter] = []
	for pid in match_manager.players.keys():
		var p: PlayerCharacter = match_manager.players[pid]
		if is_instance_valid(p):
			list.append(p)
	list.sort_custom(func(a: PlayerCharacter, b: PlayerCharacter) -> bool:
		if is_teams and a.team_id != b.team_id:
			return a.team_id < b.team_id
		if a.frags != b.frags:
			return a.frags > b.frags
		return a.deaths < b.deaths
	)

	for p in list:
		var line: String
		var col: Color
		if is_teams:
			var ttag: String = GameConstants.get_team_name(p.team_id)
			var clbl: String = p.class_id.to_upper().left(10) if not p.class_id.is_empty() else "-"
			line = "%-4s  %-18s  %-10s  %4d    %4d    %3dms" % [
				ttag,
				p.display_name.left(18),
				clbl,
				p.frags,
				p.deaths,
				p.ping_ms,
			]
			col = Color(1.0, 0.92, 0.42) if p.player_id == match_manager.local_player_id else GameConstants.get_team_color(p.team_id).lerp(Color.WHITE, 0.35)
		else:
			var role: String = "BOT" if p.is_bot else ("HOST" if p.player_id == 1 else "PEER")
			line = "%-22s  %-6s   %4d     %4d    %3dms" % [
				p.display_name.left(20),
				role,
				p.frags,
				p.deaths,
				p.ping_ms,
			]
			col = Color(1.0, 0.86, 0.35) if p.player_id == match_manager.local_player_id else Color(0.92, 0.95, 0.98)
		_scoreboard_rows.add_child(_make_label(line, 14, col))

func _on_killfeed(text: String, color: Color) -> void:
	if _killfeed_box == null:
		return
	var lbl := _make_label(text, 14, color)
	lbl.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_killfeed_box.add_child(lbl)
	while _killfeed_box.get_child_count() > 5:
		var old_lbl: Node = _killfeed_box.get_child(0)
		_killfeed_box.remove_child(old_lbl)
		old_lbl.queue_free()
	var lbl_ref: WeakRef = weakref(lbl)
	var t: SceneTreeTimer = get_tree().create_timer(6.5)
	t.timeout.connect(func() -> void:
		var obj: Variant = lbl_ref.get_ref()
		if obj != null and is_instance_valid(obj):
			(obj as Node).queue_free()
	)

func _on_hit_confirmed(is_crit: bool, is_kill: bool, _bone_name: String) -> void:
	if _crosshair != null:
		_crosshair.trigger_hit(is_crit, is_kill)

func _on_mod_toast(message: String) -> void:
	if _lbl_toast == null:
		return
	_lbl_toast.text = "[MOD HOT-RELOAD] " + message
	_toast_timer = 4.0

func _make_styled_bar(min_v: float, max_v: float, fill_col: Color, height_px: int) -> Dictionary:
	var bar := ProgressBar.new()
	bar.min_value = min_v
	bar.max_value = max_v
	bar.show_percentage = false
	bar.custom_minimum_size = Vector2(120, height_px)
	bar.mouse_filter = Control.MOUSE_FILTER_IGNORE

	var bg := StyleBoxFlat.new()
	bg.bg_color = Color(0.10, 0.13, 0.18, 0.90)
	bg.set_corner_radius_all(3)

	var fill := StyleBoxFlat.new()
	fill.bg_color = fill_col
	fill.set_corner_radius_all(3)

	bar.add_theme_stylebox_override("background", bg)
	bar.add_theme_stylebox_override("fill", fill)
	return {"bar": bar, "fill": fill}

func _make_hud_panel(bg_col: Color = Color(0.06, 0.08, 0.11, 0.82)) -> PanelContainer:
	var panel := PanelContainer.new()
	var sb := StyleBoxFlat.new()
	sb.bg_color = bg_col
	sb.border_color = Color(0.24, 0.34, 0.46, 0.88)
	sb.set_border_width_all(1)
	sb.set_corner_radius_all(4)
	sb.set_content_margin_all(10)
	panel.add_theme_stylebox_override("panel", sb)
	panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return panel

func _make_label(text: String, font_size: int, color: Color) -> Label:
	var lbl := Label.new()
	lbl.text = text
	lbl.add_theme_font_size_override("font_size", font_size)
	lbl.add_theme_color_override("font_color", color)
	lbl.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return lbl
