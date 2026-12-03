class_name HudController
extends CanvasLayer

# High-contrast Arena FPS HUD: crosshair + hitmarker, UPS speedometer, health/armor,
# weapon reload bar, killfeed, Tab scoreboard, F3 net/hitbox telemetry, and mod hot-reload toast.

class CrosshairControl extends Control:
	var hit_timer: float = 0.0
	var hit_is_crit: bool = false
	var hit_is_kill: bool = false

	func _process(delta: float) -> void:
		if hit_timer > 0.0:
			hit_timer = maxf(hit_timer - delta, 0.0)
			queue_redraw()

	func trigger_hit(is_crit: bool, is_kill: bool) -> void:
		hit_timer = 0.22 if is_kill else 0.16
		hit_is_crit = is_crit
		hit_is_kill = is_kill
		queue_redraw()

	func _draw() -> void:
		var c: Vector2 = size * 0.5
		var gap: float = 5.0
		var arm: float = 8.0
		var col := Color(0.92, 0.97, 1.0, 0.92)
		var outline := Color(0.0, 0.0, 0.0, 0.75)

		# Crisp outlined crosshair
		draw_line(c + Vector2(-gap - arm, 0), c + Vector2(-gap, 0), outline, 4.0)
		draw_line(c + Vector2(gap, 0), c + Vector2(gap + arm, 0), outline, 4.0)
		draw_line(c + Vector2(0, -gap - arm), c + Vector2(0, -gap), outline, 4.0)
		draw_line(c + Vector2(0, gap), c + Vector2(0, gap + arm), outline, 4.0)

		draw_line(c + Vector2(-gap - arm, 0), c + Vector2(-gap, 0), col, 2.0)
		draw_line(c + Vector2(gap, 0), c + Vector2(gap + arm, 0), col, 2.0)
		draw_line(c + Vector2(0, -gap - arm), c + Vector2(0, -gap), col, 2.0)
		draw_line(c + Vector2(0, gap), c + Vector2(0, gap + arm), col, 2.0)
		draw_circle(c, 1.6, col)

		if hit_timer > 0.0:
			var a: float = clampf(hit_timer / 0.2, 0.0, 1.0)
			var hcol: Color = Color(1.0, 0.24, 0.18, a) if (hit_is_kill or hit_is_crit) else Color(0.22, 0.92, 1.0, a)
			var h0: float = 7.0
			var h1: float = 16.0 if hit_is_crit else 13.0
			draw_line(c + Vector2(-h0, -h0), c + Vector2(-h1, -h1), hcol, 2.4)
			draw_line(c + Vector2(h0, -h0), c + Vector2(h1, -h1), hcol, 2.4)
			draw_line(c + Vector2(-h0, h0), c + Vector2(-h1, h1), hcol, 2.4)
			draw_line(c + Vector2(h0, h0), c + Vector2(h1, h1), hcol, 2.4)

var match_manager: MatchManager
var _root: Control
var _crosshair: CrosshairControl
var _lbl_health: Label
var _lbl_armor: Label
var _lbl_limb_warn: Label
var _lbl_speed_ups: Label
var _lbl_speed_state: Label
var _speed_bar: ProgressBar
var _lbl_weapon: Label
var _weapon_bar: ProgressBar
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

func _ready() -> void:
	layer = 5
	if DisplayServer.get_name() == "headless":
		visible = false
		return
	_build_ui()
	visible = false

func bind_match(mm: MatchManager) -> void:
	match_manager = mm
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

	# Crosshair
	_crosshair = CrosshairControl.new()
	_crosshair.set_anchors_preset(Control.PRESET_FULL_RECT)
	_crosshair.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.add_child(_crosshair)

	# Bottom-Left: Vitals (HP + AP)
	var vitals := _make_hud_panel()
	vitals.set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
	vitals.offset_left = 24
	vitals.offset_bottom = -24
	vitals.offset_right = 270
	vitals.offset_top = -114
	_root.add_child(vitals)

	var v_col := VBoxContainer.new()
	vitals.add_child(v_col)

	var v_row := HBoxContainer.new()
	v_row.add_theme_constant_override("separation", 22)
	v_col.add_child(v_row)

	_lbl_health = _make_label("HP 100", 28, Color(0.24, 0.96, 0.56))
	_lbl_armor = _make_label("AP 25", 28, Color(1.0, 0.76, 0.22))
	v_row.add_child(_lbl_health)
	v_row.add_child(_lbl_armor)

	_lbl_limb_warn = _make_label("", 13, Color(1.0, 0.36, 0.32))
	v_col.add_child(_lbl_limb_warn)

	# Bottom-Center: Speedometer (UPS)
	var speed_panel := _make_hud_panel()
	speed_panel.set_anchors_preset(Control.PRESET_BOTTOM_WIDE)
	speed_panel.anchor_left = 0.5
	speed_panel.anchor_right = 0.5
	speed_panel.offset_left = -125
	speed_panel.offset_right = 125
	speed_panel.offset_bottom = -24
	speed_panel.offset_top = -104
	_root.add_child(speed_panel)

	var s_col := VBoxContainer.new()
	s_col.alignment = BoxContainer.ALIGNMENT_CENTER
	speed_panel.add_child(s_col)

	_lbl_speed_ups = _make_label("0 UPS", 24, Color(0.92, 0.96, 1.0))
	_lbl_speed_ups.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	s_col.add_child(_lbl_speed_ups)

	_speed_bar = ProgressBar.new()
	_speed_bar.min_value = 0.0
	_speed_bar.max_value = 900.0
	_speed_bar.show_percentage = false
	_speed_bar.custom_minimum_size = Vector2(210, 8)
	s_col.add_child(_speed_bar)

	_lbl_speed_state = _make_label("FLOOR | 128Hz", 12, Color(0.68, 0.78, 0.88))
	_lbl_speed_state.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	s_col.add_child(_lbl_speed_state)

	# Bottom-Right: Weapon & Cooldown
	var wep_panel := _make_hud_panel()
	wep_panel.set_anchors_preset(Control.PRESET_BOTTOM_RIGHT)
	wep_panel.offset_right = -24
	wep_panel.offset_left = -290
	wep_panel.offset_bottom = -24
	wep_panel.offset_top = -114
	_root.add_child(wep_panel)

	var w_col := VBoxContainer.new()
	wep_panel.add_child(w_col)

	_lbl_weapon = _make_label("[1] RAILGUN", 22, Color(0.24, 0.88, 1.0))
	_lbl_weapon.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	w_col.add_child(_lbl_weapon)

	_weapon_bar = ProgressBar.new()
	_weapon_bar.min_value = 0.0
	_weapon_bar.max_value = 1.0
	_weapon_bar.value = 1.0
	_weapon_bar.show_percentage = false
	_weapon_bar.custom_minimum_size = Vector2(220, 10)
	w_col.add_child(_weapon_bar)

	var hint := _make_label("[1] Railgun   [2] Rocket   [Tab] Scores   [F3] Net", 11, Color(0.68, 0.74, 0.82))
	hint.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	w_col.add_child(hint)

	# Top-Right: Killfeed
	_killfeed_box = VBoxContainer.new()
	_killfeed_box.set_anchors_preset(Control.PRESET_TOP_RIGHT)
	_killfeed_box.offset_right = -20
	_killfeed_box.offset_left = -420
	_killfeed_box.offset_top = 20
	_killfeed_box.offset_bottom = 220
	_killfeed_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.add_child(_killfeed_box)

	# Top-Center: Toast & Respawn banner
	_lbl_toast = _make_label("", 14, Color(0.32, 0.96, 0.64))
	_lbl_toast.set_anchors_preset(Control.PRESET_TOP_WIDE)
	_lbl_toast.offset_top = 18
	_lbl_toast.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_root.add_child(_lbl_toast)

	_lbl_respawn = _make_label("", 28, Color(1.0, 0.42, 0.25))
	_lbl_respawn.set_anchors_preset(Control.PRESET_CENTER)
	_lbl_respawn.offset_left = -240
	_lbl_respawn.offset_right = 240
	_lbl_respawn.offset_top = -110
	_lbl_respawn.offset_bottom = -60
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
	_scoreboard_panel = _make_hud_panel()
	_scoreboard_panel.set_anchors_preset(Control.PRESET_CENTER)
	_scoreboard_panel.offset_left = -280
	_scoreboard_panel.offset_right = 280
	_scoreboard_panel.offset_top = -180
	_scoreboard_panel.offset_bottom = 180
	_scoreboard_panel.visible = false
	_root.add_child(_scoreboard_panel)

	_scoreboard_rows = VBoxContainer.new()
	_scoreboard_rows.add_theme_constant_override("separation", 6)
	_scoreboard_panel.add_child(_scoreboard_rows)

func _process(delta: float) -> void:
	if not visible or match_manager == null or DisplayServer.get_name() == "headless":
		return

	if _toast_timer > 0.0:
		_toast_timer -= delta
		if _toast_timer <= 0.0:
			_lbl_toast.text = ""

	var lp: PlayerCharacter = match_manager.get_local_player()
	if lp != null:
		if lp.alive:
			_lbl_respawn.text = ""
			_crosshair.visible = true
		else:
			_lbl_respawn.text = "ELIMINATED  |  RESPAWNING..."
			_crosshair.visible = false

		_lbl_health.text = "HP %d" % maxi(int(ceil(lp.health)), 0)
		_lbl_health.add_theme_color_override("font_color", Color(1.0, 0.32, 0.28) if lp.health <= 30.0 else Color(0.24, 0.96, 0.56))
		_lbl_armor.text = "AP %d" % maxi(int(ceil(lp.armor)), 0)

		if lp.severed_mask != 0:
			_lbl_limb_warn.text = "LIMB TRAUMA DETECTED"
		else:
			_lbl_limb_warn.text = ""

		var ups_scale: float = match_manager.move_params.ups_scale
		var ups: float = lp.horizontal_speed * ups_scale
		_lbl_speed_ups.text = "%d UPS" % int(round(ups))
		_speed_bar.value = minf(ups, 900.0)
		if ups > 420.0:
			_lbl_speed_ups.add_theme_color_override("font_color", Color(0.24, 0.92, 1.0))
		elif ups > 325.0:
			_lbl_speed_ups.add_theme_color_override("font_color", Color(1.0, 0.80, 0.25))
		else:
			_lbl_speed_ups.add_theme_color_override("font_color", Color(0.92, 0.96, 1.0))

		var st: String = "RAMP SLIDE" if lp.is_ramp_sliding else ("FLOOR" if lp.was_on_floor else "AIR")
		_lbl_speed_state.text = "%s  |  %.1f m/s  |  128Hz" % [st, lp.horizontal_speed]

		var wcfg: Dictionary = ModConfigLoader.get_weapon(lp.active_weapon)
		var wname: String = str(wcfg.get("display_name", lp.active_weapon.to_upper()))
		var slot: int = int(wcfg.get("slot", 1))
		_lbl_weapon.text = "[%d] %s" % [slot, wname]
		_lbl_weapon.add_theme_color_override(
			"font_color",
			Color(0.24, 0.88, 1.0) if lp.active_weapon == GameConstants.WEAPON_RAILGUN else Color(1.0, 0.52, 0.20)
		)
		var cd_max: float = maxf(float(wcfg.get("fire_cooldown", 1.0)), 0.01)
		_weapon_bar.value = 1.0 - clampf(lp.weapon_cooldown / cd_max, 0.0, 1.0)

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
		+ "Mode: %s  |  Tick: %d (128Hz)\n" % [mode, tick_val]
		+ "RTT: %d ms  |  Rewind: %.1f ms\n" % [match_manager.client_rtt_ms, match_manager.last_rewind_ms]
		+ "Pending Inputs: %d  |  Reconciles: %d\n" % [lp.pending_inputs.size(), lp.reconciliation_count]
		+ "Pred Error: %.3f m  |  Hitboxes: %s\n" % [lp.last_prediction_error, "ON" if _hitboxes_on else "OFF"]
		+ "Pos: (%.1f, %.1f, %.1f)\n" % [lp.global_position.x, lp.global_position.y, lp.global_position.z]
		+ "Vel: (%.1f, %.1f, %.1f)  |  Players: %d\n" % [lp.velocity.x, lp.velocity.y, lp.velocity.z, match_manager.players.size()]
		+ "Mods Rev #%d  (F5 Hot-Reload)" % ModConfigLoader.reload_count
	)

func _refresh_scoreboard() -> void:
	for child in _scoreboard_rows.get_children():
		child.queue_free()

	var title := _make_label("ARENA SCOREBOARD", 18, Color(0.24, 0.88, 1.0))
	title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_scoreboard_rows.add_child(title)

	var header := _make_label("PLAYER                  ROLE     FRAGS   DEATHS   PING", 13, Color(0.66, 0.74, 0.84))
	_scoreboard_rows.add_child(header)

	var list: Array[PlayerCharacter] = []
	for pid in match_manager.players.keys():
		var p: PlayerCharacter = match_manager.players[pid]
		if is_instance_valid(p):
			list.append(p)
	list.sort_custom(func(a: PlayerCharacter, b: PlayerCharacter) -> bool:
		if a.frags != b.frags:
			return a.frags > b.frags
		return a.deaths < b.deaths
	)

	for p in list:
		var role: String = "BOT" if p.is_bot else ("HOST" if p.player_id == 1 else "PEER")
		var line: String = "%-22s  %-6s   %4d     %4d    %3dms" % [
			p.display_name.left(20),
			role,
			p.frags,
			p.deaths,
			p.ping_ms,
		]
		var col: Color = Color(1.0, 0.86, 0.35) if p.player_id == match_manager.local_player_id else Color(0.92, 0.95, 0.98)
		_scoreboard_rows.add_child(_make_label(line, 14, col))

func _on_killfeed(text: String, color: Color) -> void:
	if _killfeed_box == null:
		return
	var lbl := _make_label(text, 14, color)
	lbl.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_killfeed_box.add_child(lbl)
	while _killfeed_box.get_child_count() > 5:
		_killfeed_box.get_child(0).queue_free()
	var t: SceneTreeTimer = get_tree().create_timer(6.5)
	t.timeout.connect(func() -> void:
		if is_instance_valid(lbl):
			lbl.queue_free()
	)

func _on_hit_confirmed(is_crit: bool, is_kill: bool, _bone_name: String) -> void:
	if _crosshair != null:
		_crosshair.trigger_hit(is_crit, is_kill)

func _on_mod_toast(message: String) -> void:
	if _lbl_toast == null:
		return
	_lbl_toast.text = "[MOD HOT-RELOAD] " + message
	_toast_timer = 4.0

func _make_hud_panel() -> PanelContainer:
	var panel := PanelContainer.new()
	var sb := StyleBoxFlat.new()
	sb.bg_color = Color(0.06, 0.08, 0.11, 0.78)
	sb.border_color = Color(0.24, 0.32, 0.42, 0.85)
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
