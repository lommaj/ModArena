class_name MainMenu
extends CanvasLayer

# Interactive Arena Launcher (Host Listen Server / Join Dedicated Server) & In-Game Pause Overlay.

signal host_requested(port: int, player_name: String, bot_count: int, variant: String)
signal join_requested(host_ip: String, port: int, player_name: String, variant: String)
signal resume_requested()
signal disconnect_requested()
signal add_bot_requested()
signal remove_bot_requested()
signal reload_mods_requested()
signal toggle_debug_requested()
signal graphics_preset_toggled(ultra_2026: bool)
signal sensitivity_changed(value: float)
signal fov_changed(value: float)

var _backdrop: ColorRect
var _launcher_panel: PanelContainer
var _pause_panel: PanelContainer

var _name_input: LineEdit
var _variant_select: OptionButton
var _host_port_input: SpinBox
var _bot_count_input: SpinBox
var _join_ip_input: LineEdit
var _join_port_input: SpinBox
var _status_label: Label

var _pause_bot_row: HBoxContainer
var _gfx_btn: Button
var _ultra_gfx: bool = true
var _sens_slider: HSlider
var _sens_val_lbl: Label
var _fov_slider: HSlider
var _fov_val_lbl: Label

func _ready() -> void:
	layer = 10
	if DisplayServer.get_name() == "headless":
		visible = false
		return
	_build_ui()
	show_launcher()

func show_launcher(status_msg: String = "") -> void:
	if DisplayServer.get_name() == "headless":
		return
	visible = true
	_backdrop.visible = true
	_launcher_panel.visible = true
	_pause_panel.visible = false
	if not status_msg.is_empty():
		set_status(status_msg)
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE

func show_pause(is_server_host: bool) -> void:
	if DisplayServer.get_name() == "headless":
		return
	visible = true
	_backdrop.visible = true
	_launcher_panel.visible = false
	_pause_panel.visible = true
	_pause_bot_row.visible = is_server_host
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE

func hide_all() -> void:
	if DisplayServer.get_name() == "headless":
		return
	visible = false
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED

func set_status(msg: String, is_error: bool = false) -> void:
	if _status_label == null:
		return
	_status_label.text = msg
	_status_label.add_theme_color_override(
		"font_color",
		Color(1.0, 0.38, 0.32) if is_error else Color(0.32, 0.92, 0.72)
	)

func _build_ui() -> void:
	_backdrop = ColorRect.new()
	_backdrop.set_anchors_preset(Control.PRESET_FULL_RECT)
	_backdrop.color = Color(0.04, 0.055, 0.08, 0.88)
	add_child(_backdrop)

	# Launcher Panel
	_launcher_panel = _make_panel()
	_launcher_panel.set_anchors_preset(Control.PRESET_CENTER)
	_launcher_panel.offset_left = -330
	_launcher_panel.offset_right = 330
	_launcher_panel.offset_top = -280
	_launcher_panel.offset_bottom = 280
	add_child(_launcher_panel)

	var lbox := VBoxContainer.new()
	lbox.add_theme_constant_override("separation", 14)
	_launcher_panel.add_child(lbox)

	var title := Label.new()
	title.text = "QUANKFREE ARENA"
	title.add_theme_font_size_override("font_size", 32)
	title.add_theme_color_override("font_color", Color(0.95, 0.97, 1.0))
	lbox.add_child(title)

	var sub := Label.new()
	sub.text = "128Hz Q3 Movement  |  Railgun Dismemberment  |  Rocket Gibs  |  Lag-Comp Netcode"
	sub.add_theme_font_size_override("font_size", 13)
	sub.add_theme_color_override("font_color", Color(0.62, 0.74, 0.86))
	lbox.add_child(sub)

	lbox.add_child(HSeparator.new())

	# Callsign & Character Model row
	var name_row := HBoxContainer.new()
	name_row.add_theme_constant_override("separation", 12)
	lbox.add_child(name_row)
	var name_lbl := Label.new()
	name_lbl.text = "Callsign"
	name_lbl.custom_minimum_size = Vector2(72, 0)
	name_row.add_child(name_lbl)
	_name_input = LineEdit.new()
	_name_input.text = "Ranger"
	_name_input.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	name_row.add_child(_name_input)

	var mod_lbl := Label.new()
	mod_lbl.text = "Model"
	name_row.add_child(mod_lbl)
	_variant_select = OptionButton.new()
	_variant_select.add_item("Armored Gladiator", 0)
	_variant_select.add_item("Commando", 1)
	_variant_select.custom_minimum_size = Vector2(175, 0)
	name_row.add_child(_variant_select)

	# Host section
	var host_hdr := Label.new()
	host_hdr.text = "HOST ARENA (LISTEN SERVER + BOTS)"
	host_hdr.add_theme_font_size_override("font_size", 14)
	host_hdr.add_theme_color_override("font_color", Color(1.0, 0.56, 0.22))
	lbox.add_child(host_hdr)

	var host_row := HBoxContainer.new()
	host_row.add_theme_constant_override("separation", 12)
	lbox.add_child(host_row)

	var hp_lbl := Label.new()
	hp_lbl.text = "Port"
	host_row.add_child(hp_lbl)
	_host_port_input = SpinBox.new()
	_host_port_input.min_value = 1024
	_host_port_input.max_value = 65535
	_host_port_input.value = GameConstants.DEFAULT_PORT
	host_row.add_child(_host_port_input)

	var bc_lbl := Label.new()
	bc_lbl.text = "Bots"
	host_row.add_child(bc_lbl)
	_bot_count_input = SpinBox.new()
	_bot_count_input.min_value = 0
	_bot_count_input.max_value = 8
	_bot_count_input.value = 3
	host_row.add_child(_bot_count_input)

	var host_btn := Button.new()
	host_btn.text = "Launch Arena"
	host_btn.custom_minimum_size = Vector2(150, 38)
	host_btn.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	host_btn.pressed.connect(func() -> void:
		var chosen_var: String = "commando" if _variant_select.selected == 1 else "armored"
		host_requested.emit(int(_host_port_input.value), _name_input.text, int(_bot_count_input.value), chosen_var)
	)
	host_row.add_child(host_btn)

	lbox.add_child(HSeparator.new())

	# Join section
	var join_hdr := Label.new()
	join_hdr.text = "JOIN DEDICATED OR LAN SERVER"
	join_hdr.add_theme_font_size_override("font_size", 14)
	join_hdr.add_theme_color_override("font_color", Color(0.24, 0.88, 1.0))
	lbox.add_child(join_hdr)

	var join_row := HBoxContainer.new()
	join_row.add_theme_constant_override("separation", 10)
	lbox.add_child(join_row)

	_join_ip_input = LineEdit.new()
	_join_ip_input.text = "127.0.0.1"
	_join_ip_input.placeholder_text = "Server IP"
	_join_ip_input.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	join_row.add_child(_join_ip_input)

	_join_port_input = SpinBox.new()
	_join_port_input.min_value = 1024
	_join_port_input.max_value = 65535
	_join_port_input.value = GameConstants.DEFAULT_PORT
	join_row.add_child(_join_port_input)

	var join_btn := Button.new()
	join_btn.text = "Connect"
	join_btn.custom_minimum_size = Vector2(130, 38)
	join_btn.pressed.connect(func() -> void:
		var chosen_var: String = "commando" if _variant_select.selected == 1 else "armored"
		join_requested.emit(_join_ip_input.text.strip_edges(), int(_join_port_input.value), _name_input.text, chosen_var)
	)
	join_row.add_child(join_btn)

	lbox.add_child(HSeparator.new())

	var cli_note := Label.new()
	cli_note.text = "Dedicated Headless Server CLI:\n  godot --headless -- --server --port=7777 --bots=3\nControls: WASD + Space (Strafe-Jump) | LMB Fire | RMB Hold Zoom | 1 Railgun | 2 Rocket | Tab Scores | F3 Net | F5 Mods"
	cli_note.add_theme_font_size_override("font_size", 12)
	cli_note.add_theme_color_override("font_color", Color(0.68, 0.75, 0.84))
	cli_note.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	lbox.add_child(cli_note)

	_status_label = Label.new()
	_status_label.text = "Ready."
	_status_label.add_theme_font_size_override("font_size", 13)
	_status_label.add_theme_color_override("font_color", Color(0.32, 0.92, 0.72))
	lbox.add_child(_status_label)

	# Pause Overlay Panel
	_pause_panel = _make_panel()
	_pause_panel.set_anchors_preset(Control.PRESET_CENTER)
	_pause_panel.offset_left = -220
	_pause_panel.offset_right = 220
	_pause_panel.offset_top = -220
	_pause_panel.offset_bottom = 220
	_pause_panel.visible = false
	add_child(_pause_panel)

	var pbox := VBoxContainer.new()
	pbox.add_theme_constant_override("separation", 12)
	_pause_panel.add_child(pbox)

	var p_title := Label.new()
	p_title.text = "MATCH PAUSED"
	p_title.add_theme_font_size_override("font_size", 24)
	p_title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	pbox.add_child(p_title)

	var resume_btn := Button.new()
	resume_btn.text = "Resume Match (Esc)"
	resume_btn.custom_minimum_size = Vector2(0, 38)
	resume_btn.pressed.connect(func() -> void: resume_requested.emit())
	pbox.add_child(resume_btn)

	# Sensitivity slider
	var sens_row := HBoxContainer.new()
	pbox.add_child(sens_row)
	var slbl := Label.new()
	slbl.text = "Sensitivity"
	slbl.custom_minimum_size = Vector2(90, 0)
	sens_row.add_child(slbl)
	_sens_slider = HSlider.new()
	_sens_slider.min_value = 0.0006
	_sens_slider.max_value = 0.006
	_sens_slider.step = 0.0002
	_sens_slider.value = 0.0022
	_sens_slider.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_sens_slider.value_changed.connect(func(v: float) -> void:
		_sens_val_lbl.text = "%.1f" % (v * 1000.0)
		sensitivity_changed.emit(v)
	)
	sens_row.add_child(_sens_slider)
	_sens_val_lbl = Label.new()
	_sens_val_lbl.text = "2.2"
	_sens_val_lbl.custom_minimum_size = Vector2(36, 0)
	sens_row.add_child(_sens_val_lbl)

	# FOV slider
	var fov_row := HBoxContainer.new()
	pbox.add_child(fov_row)
	var flbl := Label.new()
	flbl.text = "FOV"
	flbl.custom_minimum_size = Vector2(90, 0)
	fov_row.add_child(flbl)
	_fov_slider = HSlider.new()
	_fov_slider.min_value = 80.0
	_fov_slider.max_value = 120.0
	_fov_slider.step = 1.0
	_fov_slider.value = 105.0
	_fov_slider.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_fov_slider.value_changed.connect(func(v: float) -> void:
		_fov_val_lbl.text = "%d" % int(v)
		fov_changed.emit(v)
	)
	fov_row.add_child(_fov_slider)
	_fov_val_lbl = Label.new()
	_fov_val_lbl.text = "105"
	_fov_val_lbl.custom_minimum_size = Vector2(36, 0)
	fov_row.add_child(_fov_val_lbl)

	# Host-only live bot spawn/remove controls
	_pause_bot_row = HBoxContainer.new()
	_pause_bot_row.add_theme_constant_override("separation", 10)
	pbox.add_child(_pause_bot_row)

	var add_bot_btn := Button.new()
	add_bot_btn.text = "+ Add Bot"
	add_bot_btn.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	add_bot_btn.pressed.connect(func() -> void: add_bot_requested.emit())
	_pause_bot_row.add_child(add_bot_btn)

	var rem_bot_btn := Button.new()
	rem_bot_btn.text = "- Remove Bot"
	rem_bot_btn.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	rem_bot_btn.pressed.connect(func() -> void: remove_bot_requested.emit())
	_pause_bot_row.add_child(rem_bot_btn)

	var reload_btn := Button.new()
	reload_btn.text = "Hot-Reload JSON Mods (F5)"
	reload_btn.pressed.connect(func() -> void: reload_mods_requested.emit())
	pbox.add_child(reload_btn)

	var dbg_btn := Button.new()
	dbg_btn.text = "Toggle Net Telemetry & Hitboxes (F3)"
	dbg_btn.pressed.connect(func() -> void: toggle_debug_requested.emit())
	pbox.add_child(dbg_btn)

	_gfx_btn = Button.new()
	_gfx_btn.text = "Graphics: 2026 Ultra (SDFGI + Fog)"
	_gfx_btn.pressed.connect(func() -> void:
		_ultra_gfx = not _ultra_gfx
		_gfx_btn.text = "Graphics: 2026 Ultra (SDFGI + Fog)" if _ultra_gfx else "Graphics: Competitive High-FPS"
		graphics_preset_toggled.emit(_ultra_gfx)
	)
	pbox.add_child(_gfx_btn)

	var disc_btn := Button.new()
	disc_btn.text = "Disconnect to Menu"
	disc_btn.custom_minimum_size = Vector2(0, 38)
	disc_btn.pressed.connect(func() -> void: disconnect_requested.emit())
	pbox.add_child(disc_btn)

func _make_panel() -> PanelContainer:
	var panel := PanelContainer.new()
	var sb := StyleBoxFlat.new()
	sb.bg_color = Color(0.08, 0.10, 0.14, 0.96)
	sb.border_color = Color(0.28, 0.36, 0.48, 0.95)
	sb.set_border_width_all(1)
	sb.set_corner_radius_all(6)
	sb.set_content_margin_all(22)
	panel.add_theme_stylebox_override("panel", sb)
	return panel
