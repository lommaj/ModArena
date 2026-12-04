class_name MainMenu
extends CanvasLayer

# Interactive Arena Launcher (Host Listen Server / Join Dedicated Server) & In-Game Pause Overlay.

signal host_requested(port: int, player_name: String, bot_count: int, variant: String)
signal join_requested(host_ip: String, port: int, player_name: String, variant: String)
signal mod_selected(mod_id: String)
signal map_selected(map_id: String)
signal class_selected(class_id: String)
signal start_match_requested()
signal warmup_requested()
signal return_to_lobby_requested()
signal end_match_requested()
signal ready_toggled()
signal team_selected(team_id: int)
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
var _loading_panel: PanelContainer
var _class_panel: PanelContainer
var _class_buttons_box: VBoxContainer
var _lobby_panel: PanelContainer
var _postmatch_panel: PanelContainer

var _lobby_title_lbl: Label
var _lobby_sub_lbl: Label
var _lobby_team_row: HBoxContainer
var _lobby_class_row: HBoxContainer
var _lobby_roster_box: VBoxContainer
var _lobby_host_controls: HBoxContainer
var _lobby_start_btn: Button
var _lobby_warmup_btn: Button
var _lobby_ready_btn: Button

var _post_title_lbl: Label
var _post_sub_lbl: Label
var _post_scores_box: VBoxContainer
var _post_timer_lbl: Label
var _post_rematch_btn: Button
var _post_ready_btn: Button
var _post_lobby_btn: Button
var _pause_end_btn: Button
var _pause_lobby_btn: Button

var _loading_map_label: Label
var _loading_stage_label: Label
var _loading_pct_label: Label
var _loading_bar: ProgressBar
var _loading_pulse_track: Control
var _loading_pulse_bar: ColorRect
var _loading_tip_label: Label
var _loading_anim_t: float = 0.0

const LOADING_TIPS: PackedStringArray = [
	"Hold RMB to zoom with the Railgun or Sniper Rifle. Sensitivity scales with zoom FOV.",
	"Chain strafe-jumps (WASD + Space) to accelerate past 600 ups across the arena.",
	"In Fortress mod, hold G (or F) as Recon to prime a Conc Grenade — pop it mid-jump to conc-jump!",
	"Press B during a Fortress match to switch between Recon, Soldier, Sniper, and Grenadier.",
	"Press F5 at any time to hot-reload JSON weapon, class, bot, and movement configs live.",
]

var _mod_select: OptionButton
var _map_select: OptionButton
var _mod_desc_label: Label
var _mod_ids_list: PackedStringArray = PackedStringArray()
var _map_ids_list: PackedStringArray = PackedStringArray()
var _name_input: LineEdit
var _variant_select: OptionButton
var _host_port_input: SpinBox
var _bot_count_input: SpinBox
var _join_ip_input: LineEdit
var _join_port_input: SpinBox
var _status_label: Label

var _pause_bot_row: HBoxContainer
var _pause_class_btn: Button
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
		set_process(false)
		return
	_build_ui()
	show_launcher()

func _process(delta: float) -> void:
	if _loading_panel == null or not _loading_panel.visible:
		return
	_loading_anim_t += delta * 2.4
	if _loading_pulse_track != null and _loading_pulse_bar != null:
		var track_w: float = maxf(_loading_pulse_track.size.x, 120.0)
		var bar_w: float = track_w * 0.28
		var travel: float = maxf(track_w - bar_w, 1.0)
		var ping_pong: float = 0.5 - 0.5 * cos(_loading_anim_t * PI)
		_loading_pulse_bar.position.x = ping_pong * travel
		_loading_pulse_bar.size.x = bar_w

func _hide_all_panels() -> void:
	if _launcher_panel != null:
		_launcher_panel.visible = false
	if _pause_panel != null:
		_pause_panel.visible = false
	if _loading_panel != null:
		_loading_panel.visible = false
	if _class_panel != null:
		_class_panel.visible = false
	if _lobby_panel != null:
		_lobby_panel.visible = false
	if _postmatch_panel != null:
		_postmatch_panel.visible = false

func show_launcher(status_msg: String = "") -> void:
	if DisplayServer.get_name() == "headless":
		return
	refresh_mod_list()
	visible = true
	_backdrop.visible = true
	_backdrop.color = Color(0.04, 0.055, 0.08, 0.88)
	_hide_all_panels()
	_launcher_panel.visible = true
	if not status_msg.is_empty():
		set_status(status_msg)
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE

func refresh_mod_list() -> void:
	if _mod_select == null:
		return
	ModConfigLoader.discover_mods()
	_mod_ids_list = ModConfigLoader.get_mod_ids()
	_mod_select.clear()
	var active_idx: int = 0
	for i in range(_mod_ids_list.size()):
		var mid: String = _mod_ids_list[i]
		var man: Dictionary = ModConfigLoader.get_mod_manifest(mid)
		_mod_select.add_item(str(man.get("name", mid)), i)
		if mid == ModConfigLoader.active_mod_id:
			active_idx = i
	_mod_select.select(active_idx)
	_update_mod_description(ModConfigLoader.active_mod_id)
	refresh_map_list()

func refresh_map_list(selected_map_id: String = "") -> void:
	if _map_select == null:
		return
	_map_ids_list = ModConfigLoader.get_map_ids()
	_map_select.clear()
	var target_id: String = selected_map_id if not selected_map_id.is_empty() else ModConfigLoader.get_default_map_for_active_mod()
	var sel_idx: int = 0
	for i in range(_map_ids_list.size()):
		var mid: String = _map_ids_list[i]
		var mcfg: Dictionary = ModConfigLoader.get_map(mid)
		_map_select.add_item(str(mcfg.get("display_name", mid)), i)
		if mid == target_id:
			sel_idx = i
	if _map_select.item_count > 0:
		_map_select.select(sel_idx)

func _update_mod_description(mod_id: String) -> void:
	if _mod_desc_label == null:
		return
	var man: Dictionary = ModConfigLoader.get_mod_manifest(mod_id)
	var desc: String = str(man.get("description", ""))
	var def_map: String = str(man.get("default_map", "dm_foundry"))
	var def_gm: String = str(man.get("default_gamemode", "ffa")).to_upper()
	_mod_desc_label.text = "%s  |  Mode: %s  |  Map: %s" % [desc, def_gm, def_map]

func show_loading(map_title: String = "THE FOUNDRY", stage_text: String = "Initializing arena...") -> void:
	if DisplayServer.get_name() == "headless":
		return
	visible = true
	_backdrop.visible = true
	_backdrop.color = Color(0.03, 0.045, 0.07, 0.97)
	_hide_all_panels()
	_loading_panel.visible = true
	_loading_anim_t = 0.0
	_loading_map_label.text = "LOADING ARENA:  %s" % map_title.to_upper()
	_loading_stage_label.text = stage_text
	_loading_bar.value = 0.0
	_loading_pct_label.text = "0%"
	if not LOADING_TIPS.is_empty():
		var tip_idx: int = int(Time.get_ticks_msec() / 1000) % LOADING_TIPS.size()
		_loading_tip_label.text = "TIP:  %s" % LOADING_TIPS[tip_idx]
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE

func update_loading(progress_01: float, stage_text: String) -> void:
	if DisplayServer.get_name() == "headless" or _loading_bar == null:
		return
	var clamped: float = clampf(progress_01, 0.0, 1.0)
	_loading_bar.value = clamped * 100.0
	_loading_pct_label.text = "%d%%" % int(roundf(clamped * 100.0))
	if not stage_text.is_empty():
		_loading_stage_label.text = stage_text

func show_pause(is_server_host: bool, in_warmup: bool = false) -> void:
	if DisplayServer.get_name() == "headless":
		return
	visible = true
	_backdrop.visible = true
	_backdrop.color = Color(0.04, 0.055, 0.08, 0.80)
	_hide_all_panels()
	_pause_panel.visible = true
	_pause_bot_row.visible = is_server_host
	if _pause_end_btn != null:
		_pause_end_btn.visible = is_server_host
		_pause_end_btn.text = "Start Match Now (Exit Warmup)" if in_warmup else "End Match Now (Show Results)"
	if _pause_lobby_btn != null:
		_pause_lobby_btn.visible = is_server_host
	if _pause_class_btn != null:
		_pause_class_btn.visible = ModConfigLoader.uses_classes()
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE

func is_class_picker_visible() -> bool:
	return visible and _class_panel != null and _class_panel.visible

func is_lobby_visible() -> bool:
	return visible and _lobby_panel != null and _lobby_panel.visible

func is_postmatch_visible() -> bool:
	return visible and _postmatch_panel != null and _postmatch_panel.visible

func show_lobby(mm: MatchManager) -> void:
	if DisplayServer.get_name() == "headless" or _lobby_panel == null:
		return
	visible = true
	_backdrop.visible = true
	_backdrop.color = Color(0.03, 0.045, 0.07, 0.52)
	_hide_all_panels()
	_lobby_panel.visible = true
	refresh_lobby(mm)
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE

func refresh_lobby(mm: MatchManager) -> void:
	if DisplayServer.get_name() == "headless" or _lobby_panel == null or mm == null:
		return
	var man: Dictionary = ModConfigLoader.get_mod_manifest()
	_lobby_title_lbl.text = "MATCH LOBBY  —  %s" % str(man.get("name", "QUANKFREE ARENA")).to_upper()
	_lobby_sub_lbl.text = "MAP: %s   |   %s" % [mm.get_active_map_display_name().to_upper(), mm.get_match_objective_summary()]

	var is_teams: bool = ModConfigLoader.is_team_mode()
	var uses_cls: bool = ModConfigLoader.uses_classes()
	_lobby_team_row.visible = is_teams
	_lobby_class_row.visible = uses_cls

	var lp: PlayerCharacter = mm.get_local_player()
	var cur_cls: String = lp.class_id if lp != null else ""

	# Rebuild Class selector buttons in lobby when playing a class mod
	for ch in _lobby_class_row.get_children():
		_lobby_class_row.remove_child(ch)
		ch.queue_free()
	if uses_cls:
		var clbl := Label.new()
		clbl.text = "Class:"
		clbl.add_theme_color_override("font_color", Color(0.75, 0.85, 0.95))
		_lobby_class_row.add_child(clbl)
		for cid in ModConfigLoader.get_class_ids():
			var cdef: Dictionary = ModConfigLoader.get_class_def(cid)
			var btn := Button.new()
			var cname: String = str(cdef.get("display_name", cid.to_upper()))
			btn.text = "* " + cname if cid == cur_cls else cname
			btn.size_flags_horizontal = Control.SIZE_EXPAND_FILL
			btn.pressed.connect(func() -> void: class_selected.emit(cid))
			_lobby_class_row.add_child(btn)

	# Rebuild live Roster table
	for ch in _lobby_roster_box.get_children():
		_lobby_roster_box.remove_child(ch)
		ch.queue_free()

	if is_teams:
		var cols := HBoxContainer.new()
		cols.add_theme_constant_override("separation", 20)
		_lobby_roster_box.add_child(cols)
		for tid in [GameConstants.TeamId.RED, GameConstants.TeamId.BLUE]:
			var tcol_box := VBoxContainer.new()
			tcol_box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
			tcol_box.add_theme_constant_override("separation", 4)
			cols.add_child(tcol_box)

			var thdr := Label.new()
			thdr.text = "%s TEAM" % GameConstants.get_team_name(tid)
			thdr.add_theme_font_size_override("font_size", 15)
			thdr.add_theme_color_override("font_color", GameConstants.get_team_color(tid))
			tcol_box.add_child(thdr)

			var count_t: int = 0
			for pid in mm.players.keys():
				var p: PlayerCharacter = mm.players[pid]
				if not is_instance_valid(p) or p.team_id != tid:
					continue
				count_t += 1
				var tag: String = "BOT" if p.is_bot else ("READY" if p.is_ready else "WAITING")
				var cls_s: String = (" [%s]" % p.class_id.to_upper()) if not p.class_id.is_empty() else ""
				var row_lbl := Label.new()
				row_lbl.text = "• %s%s  (%s)" % [p.display_name, cls_s, tag]
				row_lbl.add_theme_font_size_override("font_size", 13)
				row_lbl.add_theme_color_override("font_color", Color(1.0, 0.90, 0.38) if p.player_id == mm.local_player_id else Color(0.88, 0.93, 0.98))
				tcol_box.add_child(row_lbl)
			if count_t == 0:
				var empty_lbl := Label.new()
				empty_lbl.text = "(empty)"
				empty_lbl.add_theme_font_size_override("font_size", 12)
				empty_lbl.add_theme_color_override("font_color", Color(0.5, 0.56, 0.64))
				tcol_box.add_child(empty_lbl)
	else:
		var hdr := Label.new()
		hdr.text = "ARENA COMBATANTS (%d)" % mm.players.size()
		hdr.add_theme_font_size_override("font_size", 14)
		hdr.add_theme_color_override("font_color", Color(0.30, 0.90, 1.0))
		_lobby_roster_box.add_child(hdr)
		for pid in mm.players.keys():
			var p: PlayerCharacter = mm.players[pid]
			if not is_instance_valid(p):
				continue
			var role: String = "BOT" if p.is_bot else ("HOST" if p.player_id == 1 else ("READY" if p.is_ready else "WAITING"))
			var row_lbl := Label.new()
			row_lbl.text = "• %-20s  [%s]" % [p.display_name, role]
			row_lbl.add_theme_font_size_override("font_size", 13)
			row_lbl.add_theme_color_override("font_color", Color(1.0, 0.90, 0.38) if p.player_id == mm.local_player_id else Color(0.88, 0.93, 0.98))
			_lobby_roster_box.add_child(row_lbl)

	_lobby_host_controls.visible = mm.is_server
	_lobby_start_btn.visible = mm.is_server
	if _lobby_warmup_btn != null:
		_lobby_warmup_btn.visible = mm.is_server
	_lobby_ready_btn.visible = not mm.is_server
	if lp != null and not mm.is_server:
		_lobby_ready_btn.text = "Unready" if lp.is_ready else "Ready Up"

func show_postmatch(mm: MatchManager) -> void:
	if DisplayServer.get_name() == "headless" or _postmatch_panel == null or mm == null:
		return
	visible = true
	_backdrop.visible = true
	_backdrop.color = Color(0.03, 0.045, 0.07, 0.56)
	_hide_all_panels()
	_postmatch_panel.visible = true

	_post_title_lbl.text = mm.match_winner_title if not mm.match_winner_title.is_empty() else "MATCH COMPLETE"
	_post_title_lbl.add_theme_color_override("font_color", mm.match_winner_color)
	_post_sub_lbl.text = mm.match_winner_subtitle
	update_postmatch_timer(mm.phase_timer)

	for ch in _post_scores_box.get_children():
		_post_scores_box.remove_child(ch)
		ch.queue_free()

	var is_teams: bool = ModConfigLoader.is_team_mode()
	var hdr := Label.new()
	hdr.text = "TEAM  PLAYER              CLASS       FRAGS  DEATHS" if is_teams else "RANK  PLAYER                  FRAGS   DEATHS"
	hdr.add_theme_font_size_override("font_size", 13)
	hdr.add_theme_color_override("font_color", Color(0.62, 0.74, 0.86))
	_post_scores_box.add_child(hdr)

	var list: Array[PlayerCharacter] = []
	for pid in mm.players.keys():
		var p: PlayerCharacter = mm.players[pid]
		if is_instance_valid(p):
			list.append(p)
	list.sort_custom(func(a: PlayerCharacter, b: PlayerCharacter) -> bool:
		if a.frags != b.frags:
			return a.frags > b.frags
		return a.deaths < b.deaths
	)

	for i in range(list.size()):
		var p: PlayerCharacter = list[i]
		var row := Label.new()
		var mvp_s: String = "  [MVP]" if i == 0 and p.frags > 0 else ""
		var rdy_s: String = "  [READY]" if (not p.is_bot and p.is_ready) else ""
		if is_teams:
			var ttag: String = GameConstants.get_team_name(p.team_id)
			var clbl: String = p.class_id.to_upper().left(10) if not p.class_id.is_empty() else "-"
			row.text = "%-4s  %-18s  %-10s  %4d    %4d%s%s" % [ttag, p.display_name.left(18), clbl, p.frags, p.deaths, mvp_s, rdy_s]
			row.add_theme_color_override("font_color", Color(1.0, 0.90, 0.36) if p.player_id == mm.local_player_id else GameConstants.get_team_color(p.team_id).lerp(Color.WHITE, 0.35))
		else:
			row.text = "#%-3d  %-22s  %4d     %4d%s%s" % [i + 1, p.display_name.left(20), p.frags, p.deaths, mvp_s, rdy_s]
			row.add_theme_color_override("font_color", Color(1.0, 0.90, 0.36) if p.player_id == mm.local_player_id else Color(0.92, 0.95, 0.98))
		row.add_theme_font_size_override("font_size", 14)
		_post_scores_box.add_child(row)

	_post_rematch_btn.visible = mm.is_server
	_post_lobby_btn.visible = mm.is_server
	if _post_ready_btn != null:
		_post_ready_btn.visible = not mm.is_server
		var lp_p: PlayerCharacter = mm.get_local_player()
		if lp_p != null:
			_post_ready_btn.text = "Ready (Cancel)" if lp_p.is_ready else "Ready for Rematch"
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE

func update_postmatch_timer(sec_remaining: float) -> void:
	if _post_timer_lbl != null:
		_post_timer_lbl.text = "Auto-rematch starting in %ds..." % maxi(int(ceil(sec_remaining)), 0)

func show_class_picker(current_class_id: String = "") -> void:
	if DisplayServer.get_name() == "headless" or not ModConfigLoader.uses_classes():
		return
	visible = true
	_backdrop.visible = true
	_backdrop.color = Color(0.04, 0.055, 0.08, 0.84)
	_hide_all_panels()
	_class_panel.visible = true

	for ch in _class_buttons_box.get_children():
		_class_buttons_box.remove_child(ch)
		ch.queue_free()

	var class_ids: PackedStringArray = ModConfigLoader.get_class_ids()
	for idx in range(class_ids.size()):
		var cid: String = class_ids[idx]
		var cdef: Dictionary = ModConfigLoader.get_class_def(cid)
		var cname: String = str(cdef.get("display_name", cid.to_upper()))
		var role: String = str(cdef.get("role_tag", ""))
		var hp: int = int(cdef.get("max_health", 100))
		var ap: int = int(cdef.get("max_armor", 100))
		var spd: int = int(roundf(float(cdef.get("speed_scale", 1.0)) * 100.0))
		var weps: Array = cdef.get("weapons", [])
		var w_names: PackedStringArray = []
		for wid in weps:
			w_names.append(str(ModConfigLoader.get_weapon(str(wid)).get("display_name", str(wid))))
		var g_name: String = str(cdef.get("grenade", "")).to_upper()
		var g_cnt: int = int(cdef.get("grenade_count", 0))
		var active_mark: String = "  [CURRENT]" if cid == current_class_id else ""

		var btn := Button.new()
		btn.alignment = HORIZONTAL_ALIGNMENT_LEFT
		btn.custom_minimum_size = Vector2(0, 56)
		btn.text = "[%d] %s%s  —  %s\n     HP %d | AP %d | SPD %d%%  |  %s  |  %s x%d" % [
			idx + 1,
			cname,
			active_mark,
			role,
			hp,
			ap,
			spd,
			" + ".join(w_names),
			g_name if not g_name.is_empty() else "NONE",
			g_cnt,
		]
		btn.pressed.connect(func() -> void:
			class_selected.emit(cid)
		)
		_class_buttons_box.add_child(btn)

	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE

func hide_all() -> void:
	if DisplayServer.get_name() == "headless":
		return
	visible = false
	_hide_all_panels()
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
	_launcher_panel.offset_left = -350
	_launcher_panel.offset_right = 350
	_launcher_panel.offset_top = -325
	_launcher_panel.offset_bottom = 325
	add_child(_launcher_panel)

	var lbox := VBoxContainer.new()
	lbox.add_theme_constant_override("separation", 12)
	_launcher_panel.add_child(lbox)

	var title := Label.new()
	title.text = "QUANKFREE ARENA"
	title.add_theme_font_size_override("font_size", 32)
	title.add_theme_color_override("font_color", Color(0.95, 0.97, 1.0))
	lbox.add_child(title)

	var sub := Label.new()
	sub.text = "128Hz Q3 Movement  |  Moddable Arena FPS  |  Lag-Comp Netcode  |  Dismemberment"
	sub.add_theme_font_size_override("font_size", 13)
	sub.add_theme_color_override("font_color", Color(0.62, 0.74, 0.86))
	lbox.add_child(sub)

	lbox.add_child(HSeparator.new())

	# Mod Selector row (discovers res://mods/*/mod.json & user://mods/*/mod.json)
	var mod_row := HBoxContainer.new()
	mod_row.add_theme_constant_override("separation", 12)
	lbox.add_child(mod_row)
	var m_lbl := Label.new()
	m_lbl.text = "Game Mod"
	m_lbl.custom_minimum_size = Vector2(72, 0)
	m_lbl.add_theme_color_override("font_color", Color(0.32, 0.92, 1.0))
	mod_row.add_child(m_lbl)

	_mod_select = OptionButton.new()
	_mod_select.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_mod_select.item_selected.connect(func(idx: int) -> void:
		if idx >= 0 and idx < _mod_ids_list.size():
			var chosen_id: String = _mod_ids_list[idx]
			_update_mod_description(chosen_id)
			if chosen_id == "fortress" and _bot_count_input != null and int(_bot_count_input.value) < 5:
				_bot_count_input.value = 5
			elif chosen_id == "core" and _bot_count_input != null and int(_bot_count_input.value) == 5:
				_bot_count_input.value = 3
			mod_selected.emit(chosen_id)
	)
	mod_row.add_child(_mod_select)

	var map_lbl := Label.new()
	map_lbl.text = "Map"
	map_lbl.add_theme_color_override("font_color", Color(1.0, 0.62, 0.24))
	mod_row.add_child(map_lbl)

	_map_select = OptionButton.new()
	_map_select.custom_minimum_size = Vector2(175, 0)
	_map_select.item_selected.connect(func(idx: int) -> void:
		if idx >= 0 and idx < _map_ids_list.size():
			map_selected.emit(_map_ids_list[idx])
	)
	mod_row.add_child(_map_select)

	_mod_desc_label = Label.new()
	_mod_desc_label.text = ""
	_mod_desc_label.add_theme_font_size_override("font_size", 12)
	_mod_desc_label.add_theme_color_override("font_color", Color(0.72, 0.82, 0.92))
	_mod_desc_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	lbox.add_child(_mod_desc_label)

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

	_pause_class_btn = Button.new()
	_pause_class_btn.text = "Change Class (B)"
	_pause_class_btn.visible = false
	_pause_class_btn.pressed.connect(func() -> void: show_class_picker())
	pbox.add_child(_pause_class_btn)

	_pause_end_btn = Button.new()
	_pause_end_btn.text = "End Match Now (Show Results)"
	_pause_end_btn.visible = false
	_pause_end_btn.pressed.connect(func() -> void: end_match_requested.emit())
	pbox.add_child(_pause_end_btn)

	_pause_lobby_btn = Button.new()
	_pause_lobby_btn.text = "Return to Match Lobby"
	_pause_lobby_btn.visible = false
	_pause_lobby_btn.pressed.connect(func() -> void: return_to_lobby_requested.emit())
	pbox.add_child(_pause_lobby_btn)

	var disc_btn := Button.new()
	disc_btn.text = "Disconnect to Menu"
	disc_btn.custom_minimum_size = Vector2(0, 38)
	disc_btn.pressed.connect(func() -> void: disconnect_requested.emit())
	pbox.add_child(disc_btn)

	# Match Lobby Panel (pre-match roster, team/class select, bot controls, Ready / Start Match)
	_lobby_panel = _make_panel()
	_lobby_panel.set_anchors_preset(Control.PRESET_CENTER)
	_lobby_panel.offset_left = -360
	_lobby_panel.offset_right = 360
	_lobby_panel.offset_top = -270
	_lobby_panel.offset_bottom = 270
	_lobby_panel.visible = false
	add_child(_lobby_panel)

	var lb_box := VBoxContainer.new()
	lb_box.add_theme_constant_override("separation", 12)
	_lobby_panel.add_child(lb_box)

	_lobby_title_lbl = Label.new()
	_lobby_title_lbl.text = "MATCH LOBBY"
	_lobby_title_lbl.add_theme_font_size_override("font_size", 24)
	_lobby_title_lbl.add_theme_color_override("font_color", Color(0.95, 0.98, 1.0))
	_lobby_title_lbl.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	lb_box.add_child(_lobby_title_lbl)

	_lobby_sub_lbl = Label.new()
	_lobby_sub_lbl.text = "MAP: THE FOUNDRY"
	_lobby_sub_lbl.add_theme_font_size_override("font_size", 13)
	_lobby_sub_lbl.add_theme_color_override("font_color", Color(1.0, 0.62, 0.24))
	_lobby_sub_lbl.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	lb_box.add_child(_lobby_sub_lbl)

	lb_box.add_child(HSeparator.new())

	_lobby_team_row = HBoxContainer.new()
	_lobby_team_row.add_theme_constant_override("separation", 12)
	lb_box.add_child(_lobby_team_row)
	var join_red_btn := Button.new()
	join_red_btn.text = "Join RED Team"
	join_red_btn.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	join_red_btn.add_theme_color_override("font_color", GameConstants.get_team_color(GameConstants.TeamId.RED))
	join_red_btn.pressed.connect(func() -> void: team_selected.emit(GameConstants.TeamId.RED))
	_lobby_team_row.add_child(join_red_btn)
	var join_blue_btn := Button.new()
	join_blue_btn.text = "Join BLUE Team"
	join_blue_btn.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	join_blue_btn.add_theme_color_override("font_color", GameConstants.get_team_color(GameConstants.TeamId.BLUE))
	join_blue_btn.pressed.connect(func() -> void: team_selected.emit(GameConstants.TeamId.BLUE))
	_lobby_team_row.add_child(join_blue_btn)

	_lobby_class_row = HBoxContainer.new()
	_lobby_class_row.add_theme_constant_override("separation", 8)
	lb_box.add_child(_lobby_class_row)

	var roster_bg := PanelContainer.new()
	var r_sb := StyleBoxFlat.new()
	r_sb.bg_color = Color(0.05, 0.065, 0.095, 0.92)
	r_sb.border_color = Color(0.20, 0.28, 0.38, 0.9)
	r_sb.set_border_width_all(1)
	r_sb.set_corner_radius_all(4)
	r_sb.set_content_margin_all(12)
	roster_bg.add_theme_stylebox_override("panel", r_sb)
	roster_bg.size_flags_vertical = Control.SIZE_EXPAND_FILL
	lb_box.add_child(roster_bg)

	_lobby_roster_box = VBoxContainer.new()
	_lobby_roster_box.add_theme_constant_override("separation", 6)
	roster_bg.add_child(_lobby_roster_box)

	_lobby_host_controls = HBoxContainer.new()
	_lobby_host_controls.add_theme_constant_override("separation", 10)
	lb_box.add_child(_lobby_host_controls)
	var lb_add_bot := Button.new()
	lb_add_bot.text = "+ Add Bot"
	lb_add_bot.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	lb_add_bot.pressed.connect(func() -> void: add_bot_requested.emit())
	_lobby_host_controls.add_child(lb_add_bot)
	var lb_rem_bot := Button.new()
	lb_rem_bot.text = "- Remove Bot"
	lb_rem_bot.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	lb_rem_bot.pressed.connect(func() -> void: remove_bot_requested.emit())
	_lobby_host_controls.add_child(lb_rem_bot)

	var lb_actions := HBoxContainer.new()
	lb_actions.add_theme_constant_override("separation", 12)
	lb_box.add_child(lb_actions)

	_lobby_start_btn = Button.new()
	_lobby_start_btn.text = "START MATCH"
	_lobby_start_btn.custom_minimum_size = Vector2(0, 42)
	_lobby_start_btn.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_lobby_start_btn.add_theme_color_override("font_color", Color(0.28, 1.0, 0.62))
	_lobby_start_btn.pressed.connect(func() -> void: start_match_requested.emit())
	lb_actions.add_child(_lobby_start_btn)

	_lobby_warmup_btn = Button.new()
	_lobby_warmup_btn.text = "Warmup Free-Roam"
	_lobby_warmup_btn.custom_minimum_size = Vector2(155, 42)
	_lobby_warmup_btn.add_theme_color_override("font_color", Color(0.32, 0.92, 1.0))
	_lobby_warmup_btn.pressed.connect(func() -> void: warmup_requested.emit())
	lb_actions.add_child(_lobby_warmup_btn)

	_lobby_ready_btn = Button.new()
	_lobby_ready_btn.text = "Ready Up"
	_lobby_ready_btn.custom_minimum_size = Vector2(0, 42)
	_lobby_ready_btn.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_lobby_ready_btn.pressed.connect(func() -> void: ready_toggled.emit())
	lb_actions.add_child(_lobby_ready_btn)

	var lb_leave_btn := Button.new()
	lb_leave_btn.text = "Leave to Menu"
	lb_leave_btn.custom_minimum_size = Vector2(150, 42)
	lb_leave_btn.pressed.connect(func() -> void: disconnect_requested.emit())
	lb_actions.add_child(lb_leave_btn)

	# Match End / Victory Summary Panel
	_postmatch_panel = _make_panel()
	_postmatch_panel.set_anchors_preset(Control.PRESET_CENTER)
	_postmatch_panel.offset_left = -360
	_postmatch_panel.offset_right = 360
	_postmatch_panel.offset_top = -255
	_postmatch_panel.offset_bottom = 255
	_postmatch_panel.visible = false
	add_child(_postmatch_panel)

	var pm_box := VBoxContainer.new()
	pm_box.add_theme_constant_override("separation", 12)
	_postmatch_panel.add_child(pm_box)

	_post_title_lbl = Label.new()
	_post_title_lbl.text = "MATCH COMPLETE"
	_post_title_lbl.add_theme_font_size_override("font_size", 30)
	_post_title_lbl.add_theme_color_override("font_color", Color(1.0, 0.84, 0.24))
	_post_title_lbl.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	pm_box.add_child(_post_title_lbl)

	_post_sub_lbl = Label.new()
	_post_sub_lbl.text = ""
	_post_sub_lbl.add_theme_font_size_override("font_size", 15)
	_post_sub_lbl.add_theme_color_override("font_color", Color(0.84, 0.90, 0.98))
	_post_sub_lbl.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	pm_box.add_child(_post_sub_lbl)

	pm_box.add_child(HSeparator.new())

	var pm_scores_bg := PanelContainer.new()
	pm_scores_bg.add_theme_stylebox_override("panel", r_sb)
	pm_scores_bg.size_flags_vertical = Control.SIZE_EXPAND_FILL
	pm_box.add_child(pm_scores_bg)

	_post_scores_box = VBoxContainer.new()
	_post_scores_box.add_theme_constant_override("separation", 5)
	pm_scores_bg.add_child(_post_scores_box)

	_post_timer_lbl = Label.new()
	_post_timer_lbl.text = "Auto-rematch starting in 12s..."
	_post_timer_lbl.add_theme_font_size_override("font_size", 14)
	_post_timer_lbl.add_theme_color_override("font_color", Color(0.32, 0.92, 1.0))
	_post_timer_lbl.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	pm_box.add_child(_post_timer_lbl)

	var pm_actions := HBoxContainer.new()
	pm_actions.add_theme_constant_override("separation", 12)
	pm_box.add_child(pm_actions)

	_post_rematch_btn = Button.new()
	_post_rematch_btn.text = "PLAY AGAIN"
	_post_rematch_btn.custom_minimum_size = Vector2(0, 42)
	_post_rematch_btn.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_post_rematch_btn.add_theme_color_override("font_color", Color(0.28, 1.0, 0.62))
	_post_rematch_btn.pressed.connect(func() -> void: start_match_requested.emit())
	pm_actions.add_child(_post_rematch_btn)

	_post_ready_btn = Button.new()
	_post_ready_btn.text = "Ready for Rematch"
	_post_ready_btn.custom_minimum_size = Vector2(0, 42)
	_post_ready_btn.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_post_ready_btn.add_theme_color_override("font_color", Color(0.32, 0.94, 1.0))
	_post_ready_btn.pressed.connect(func() -> void: ready_toggled.emit())
	pm_actions.add_child(_post_ready_btn)

	_post_lobby_btn = Button.new()
	_post_lobby_btn.text = "Return to Lobby"
	_post_lobby_btn.custom_minimum_size = Vector2(0, 42)
	_post_lobby_btn.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_post_lobby_btn.pressed.connect(func() -> void: return_to_lobby_requested.emit())
	pm_actions.add_child(_post_lobby_btn)

	var pm_menu_btn := Button.new()
	pm_menu_btn.text = "Main Menu"
	pm_menu_btn.custom_minimum_size = Vector2(130, 42)
	pm_menu_btn.pressed.connect(func() -> void: disconnect_requested.emit())
	pm_actions.add_child(pm_menu_btn)

	# In-Game Class Selection Panel (active for class-based mods like Fortress)
	_class_panel = _make_panel()
	_class_panel.set_anchors_preset(Control.PRESET_CENTER)
	_class_panel.offset_left = -330
	_class_panel.offset_right = 330
	_class_panel.offset_top = -230
	_class_panel.offset_bottom = 230
	_class_panel.visible = false
	add_child(_class_panel)

	var cbox := VBoxContainer.new()
	cbox.add_theme_constant_override("separation", 12)
	_class_panel.add_child(cbox)

	var c_title := Label.new()
	c_title.text = "SELECT CLASS"
	c_title.add_theme_font_size_override("font_size", 24)
	c_title.add_theme_color_override("font_color", Color(1.0, 0.62, 0.22))
	c_title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	cbox.add_child(c_title)

	var c_sub := Label.new()
	c_sub.text = "Pick a class to switch immediately (or press B / Esc to cancel). Hold G or F in-game to prime grenades."
	c_sub.add_theme_font_size_override("font_size", 12)
	c_sub.add_theme_color_override("font_color", Color(0.66, 0.76, 0.86))
	c_sub.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	c_sub.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	cbox.add_child(c_sub)

	_class_buttons_box = VBoxContainer.new()
	_class_buttons_box.add_theme_constant_override("separation", 8)
	cbox.add_child(_class_buttons_box)

	var c_close := Button.new()
	c_close.text = "Cancel (B / Esc)"
	c_close.custom_minimum_size = Vector2(0, 34)
	c_close.pressed.connect(func() -> void: resume_requested.emit())
	cbox.add_child(c_close)

	# Loading Screen Panel
	_loading_panel = _make_panel()
	_loading_panel.set_anchors_preset(Control.PRESET_CENTER)
	_loading_panel.offset_left = -310
	_loading_panel.offset_right = 310
	_loading_panel.offset_top = -150
	_loading_panel.offset_bottom = 150
	_loading_panel.visible = false
	add_child(_loading_panel)

	var load_box := VBoxContainer.new()
	load_box.add_theme_constant_override("separation", 14)
	_loading_panel.add_child(load_box)

	var load_title := Label.new()
	load_title.text = "QUANKFREE ARENA"
	load_title.add_theme_font_size_override("font_size", 28)
	load_title.add_theme_color_override("font_color", Color(0.95, 0.98, 1.0))
	load_title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	load_box.add_child(load_title)

	_loading_map_label = Label.new()
	_loading_map_label.text = "LOADING ARENA:  THE FOUNDRY"
	_loading_map_label.add_theme_font_size_override("font_size", 14)
	_loading_map_label.add_theme_color_override("font_color", Color(1.0, 0.56, 0.22))
	_loading_map_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	load_box.add_child(_loading_map_label)

	load_box.add_child(HSeparator.new())

	var bar_row := HBoxContainer.new()
	bar_row.add_theme_constant_override("separation", 12)
	load_box.add_child(bar_row)

	_loading_bar = ProgressBar.new()
	_loading_bar.min_value = 0.0
	_loading_bar.max_value = 100.0
	_loading_bar.value = 0.0
	_loading_bar.show_percentage = false
	_loading_bar.custom_minimum_size = Vector2(0, 22)
	_loading_bar.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var bar_bg := StyleBoxFlat.new()
	bar_bg.bg_color = Color(0.04, 0.055, 0.085, 1.0)
	bar_bg.border_color = Color(0.22, 0.30, 0.42, 0.95)
	bar_bg.set_border_width_all(1)
	bar_bg.set_corner_radius_all(4)
	var bar_fill := StyleBoxFlat.new()
	bar_fill.bg_color = Color(0.18, 0.84, 1.0, 0.96)
	bar_fill.set_corner_radius_all(3)
	_loading_bar.add_theme_stylebox_override("background", bar_bg)
	_loading_bar.add_theme_stylebox_override("fill", bar_fill)
	bar_row.add_child(_loading_bar)

	_loading_pct_label = Label.new()
	_loading_pct_label.text = "0%"
	_loading_pct_label.custom_minimum_size = Vector2(46, 0)
	_loading_pct_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_loading_pct_label.add_theme_font_size_override("font_size", 16)
	_loading_pct_label.add_theme_color_override("font_color", Color(0.32, 0.94, 1.0))
	bar_row.add_child(_loading_pct_label)

	_loading_pulse_track = Control.new()
	_loading_pulse_track.custom_minimum_size = Vector2(0, 4)
	_loading_pulse_track.clip_contents = true
	load_box.add_child(_loading_pulse_track)

	var pulse_bg := ColorRect.new()
	pulse_bg.set_anchors_preset(Control.PRESET_FULL_RECT)
	pulse_bg.color = Color(0.10, 0.14, 0.20, 0.9)
	_loading_pulse_track.add_child(pulse_bg)

	_loading_pulse_bar = ColorRect.new()
	_loading_pulse_bar.color = Color(1.0, 0.56, 0.22, 0.95)
	_loading_pulse_bar.position = Vector2(0.0, 0.0)
	_loading_pulse_bar.size = Vector2(120.0, 4.0)
	_loading_pulse_track.add_child(_loading_pulse_bar)

	_loading_stage_label = Label.new()
	_loading_stage_label.text = "Initializing arena..."
	_loading_stage_label.add_theme_font_size_override("font_size", 14)
	_loading_stage_label.add_theme_color_override("font_color", Color(0.76, 0.86, 0.96))
	_loading_stage_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	load_box.add_child(_loading_stage_label)

	load_box.add_child(HSeparator.new())

	_loading_tip_label = Label.new()
	_loading_tip_label.text = "TIP:  Hold RMB to zoom with the Railgun."
	_loading_tip_label.add_theme_font_size_override("font_size", 12)
	_loading_tip_label.add_theme_color_override("font_color", Color(0.56, 0.66, 0.78))
	_loading_tip_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_loading_tip_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	load_box.add_child(_loading_tip_label)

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
