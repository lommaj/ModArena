extends Node

# Application entry point.
# Bootstraps InputMap, parses dedicated server / auto-connect CLI arguments,
# and coordinates MatchManager, HudController, and MainMenu.

var match_manager: MatchManager
var hud: HudController
var menu: MainMenu

var _in_match: bool = false
var _paused: bool = false
var _debug_on: bool = false
var _is_loading_match: bool = false

func _ready() -> void:
	GameConstants.ensure_input_actions()

	match_manager = MatchManager.new()
	match_manager.name = "MatchManager"
	add_child(match_manager)
	match_manager.connection_state_changed.connect(_on_connection_state_changed)
	match_manager.match_phase_changed.connect(_on_match_phase_changed)
	match_manager.lobby_updated.connect(_on_lobby_updated)
	match_manager.match_ended.connect(_on_match_ended)

	hud = HudController.new()
	hud.name = "HudController"
	add_child(hud)
	hud.bind_match(match_manager)

	menu = MainMenu.new()
	menu.name = "MainMenu"
	add_child(menu)
	match_manager.loading_progress.connect(menu.update_loading)
	menu.mod_selected.connect(_on_mod_selected)
	menu.map_selected.connect(_on_map_selected)
	menu.class_selected.connect(_on_class_selected)
	menu.start_match_requested.connect(func() -> void: match_manager.request_start_match())
	menu.warmup_requested.connect(func() -> void: match_manager.request_enter_warmup())
	menu.return_to_lobby_requested.connect(func() -> void:
		_paused = false
		match_manager.request_return_to_lobby()
	)
	menu.end_match_requested.connect(func() -> void:
		_paused = false
		if match_manager.match_phase == GameConstants.MatchPhase.WARMUP:
			match_manager.request_start_match()
		else:
			match_manager.request_end_match()
	)
	menu.ready_toggled.connect(func() -> void: match_manager.request_toggle_ready())
	menu.team_selected.connect(func(tid: int) -> void: match_manager.request_team_change(tid))
	menu.host_requested.connect(_on_host_requested)
	menu.join_requested.connect(_on_join_requested)
	menu.resume_requested.connect(_on_resume_requested)
	menu.disconnect_requested.connect(_on_disconnect_requested)
	menu.add_bot_requested.connect(func() -> void: match_manager.spawn_bot())
	menu.remove_bot_requested.connect(func() -> void: match_manager.remove_one_bot())
	menu.reload_mods_requested.connect(func() -> void: ModConfigLoader.reload_all(true))
	menu.toggle_debug_requested.connect(_toggle_debug_overlay)
	menu.graphics_preset_toggled.connect(func(ultra: bool) -> void: match_manager.set_graphics_preset(ultra))
	menu.sensitivity_changed.connect(func(v: float) -> void: match_manager.set_mouse_sensitivity(v))
	menu.fov_changed.connect(func(v: float) -> void: match_manager.set_local_fov(v))

	_handle_cli_startup()

func _handle_cli_startup() -> void:
	var all_args: PackedStringArray = OS.get_cmdline_user_args()
	for a in OS.get_cmdline_args():
		all_args.append(a)

	var run_selftest: bool = false
	var export_rig_glb: bool = false
	var run_showcase: bool = false
	var run_server: bool = (DisplayServer.get_name() == "headless")
	var wait_in_lobby: bool = false
	var connect_ip: String = ""
	var port: int = GameConstants.DEFAULT_PORT
	var bot_count: int = 3
	var player_name: String = "Ranger"
	var player_variant: String = "armored"
	var requested_mod: String = ""
	var explicit_map: String = ""

	for arg in all_args:
		if arg == "--selftest":
			run_selftest = true
		elif arg == "--export-rig-glb":
			export_rig_glb = true
		elif arg == "--showcase" or arg == "--assetsheet":
			run_showcase = true
		elif arg == "--server":
			run_server = true
		elif arg == "--lobby":
			wait_in_lobby = true
		elif arg.begins_with("--port="):
			port = int(arg.substr(7))
		elif arg.begins_with("--bots="):
			bot_count = int(arg.substr(7))
		elif arg.begins_with("--connect="):
			connect_ip = arg.substr(10)
		elif arg.begins_with("--name="):
			player_name = arg.substr(7)
		elif arg.begins_with("--variant="):
			player_variant = arg.substr(10)
		elif arg.begins_with("--mod="):
			requested_mod = arg.substr(6)
		elif arg.begins_with("--map="):
			explicit_map = arg.substr(6)

	if not requested_mod.is_empty():
		_on_mod_selected(requested_mod)
		menu.refresh_mod_list()
	if not explicit_map.is_empty():
		match_manager.active_map_id = explicit_map

	if export_rig_glb:
		var err_a: Error = HumanoidRig.export_base_rig_glb(self, "res://mods/core/models/humanoid_combat.glb", "armored")
		var err_c: Error = HumanoidRig.export_base_rig_glb(self, "res://mods/core/models/humanoid_commando.glb", "commando")
		print("[QuankFree] Exported humanoid_combat.glb (err=%d) & humanoid_commando.glb (err=%d)" % [err_a, err_c])
		get_tree().quit(0 if (err_a == OK and err_c == OK) else 1)
		return

	if run_selftest:
		var exit_code: int = SelfTest.run(self)
		get_tree().quit(exit_code)
		return

	if run_showcase:
		menu.hide_all()
		hud.visible = false
		var showcase := AssetShowcase.new()
		showcase.name = "AssetShowcase"
		add_child(showcase)
		return

	if run_server:
		var err: Error = match_manager.start_dedicated_server(port, bot_count, wait_in_lobby)
		if err != OK:
			push_error("[QuankFree] Dedicated server failed to start (err %d)" % err)
			get_tree().quit(1)
		_in_match = true
		return

	if not connect_ip.is_empty():
		_on_join_requested(connect_ip, port, player_name, player_variant)

func _process(_delta: float) -> void:
	if DisplayServer.get_name() == "headless":
		return
	if _in_match and menu.is_postmatch_visible():
		menu.update_postmatch_timer(match_manager.phase_timer)

func _unhandled_input(event: InputEvent) -> void:
	if DisplayServer.get_name() == "headless":
		return

	var in_playable_phase: bool = (
		match_manager.match_phase == GameConstants.MatchPhase.WARMUP
		or match_manager.match_phase == GameConstants.MatchPhase.LIVE
		or match_manager.match_phase == GameConstants.MatchPhase.COUNTDOWN
	)

	if event.is_action_pressed("reload_mods"):
		ModConfigLoader.reload_all(true)
	elif event.is_action_pressed("toggle_debug") and _in_match and in_playable_phase:
		_toggle_debug_overlay()
	elif event.is_action_pressed("change_class") and _in_match and not _is_loading_match and in_playable_phase and ModConfigLoader.uses_classes():
		if menu.is_class_picker_visible():
			_on_resume_requested()
		else:
			_paused = true
			var lp: PlayerCharacter = match_manager.get_local_player()
			menu.show_class_picker(lp.class_id if lp != null else "")
	elif event.is_action_pressed("pause"):
		if _is_loading_match and not match_manager.is_loading():
			_on_disconnect_requested()
		elif _in_match and in_playable_phase:
			if _paused or menu.is_class_picker_visible():
				_on_resume_requested()
			else:
				_paused = true
				menu.show_pause(match_manager.is_server, match_manager.match_phase == GameConstants.MatchPhase.WARMUP)

func _on_mod_selected(mod_id: String) -> void:
	if not ModConfigLoader.set_active_mod(mod_id, false):
		menu.refresh_mod_list()
		menu.set_status("Mod selection failed. Fix the weapon errors in the log and try again.", true)
		return
	match_manager.active_map_id = ModConfigLoader.get_default_map_for_active_mod()
	menu.refresh_map_list(match_manager.active_map_id)
	var man: Dictionary = ModConfigLoader.get_mod_manifest(ModConfigLoader.active_mod_id)
	menu.set_status("Selected mod: %s (Map: %s)" % [str(man.get("name", mod_id)), match_manager.get_active_map_display_name()], false)

func _on_map_selected(map_id: String) -> void:
	match_manager.active_map_id = map_id
	menu.set_status("Selected map: %s (%s)" % [match_manager.get_active_map_display_name(), map_id], false)

func _on_class_selected(class_id: String) -> void:
	match_manager.request_class_change(class_id)
	if match_manager.match_phase == GameConstants.MatchPhase.LOBBY:
		menu.refresh_lobby(match_manager)
	else:
		_on_resume_requested()

func _on_match_phase_changed(phase: int, _winner_title: String, _winner_subtitle: String) -> void:
	if DisplayServer.get_name() == "headless" or not _in_match:
		return
	_paused = false
	match phase:
		GameConstants.MatchPhase.LOBBY:
			hud.visible = false
			menu.show_lobby(match_manager)
		GameConstants.MatchPhase.WARMUP, GameConstants.MatchPhase.COUNTDOWN, GameConstants.MatchPhase.LIVE, GameConstants.MatchPhase.ENDING:
			menu.hide_all()
			hud.visible = true
		GameConstants.MatchPhase.POSTMATCH:
			hud.visible = false
			menu.show_postmatch(match_manager)

func _on_lobby_updated() -> void:
	if DisplayServer.get_name() == "headless":
		return
	if _in_match and menu.is_lobby_visible():
		menu.refresh_lobby(match_manager)
	elif _in_match and menu.is_postmatch_visible():
		menu.show_postmatch(match_manager)

func _toggle_debug_overlay() -> void:
	_debug_on = not _debug_on
	var hb_state: bool = match_manager.toggle_debug_hitboxes()
	hud.set_telemetry_state(_debug_on, hb_state)

func _on_host_requested(port: int, player_name: String, bot_count: int, variant: String = "armored") -> void:
	if _is_loading_match:
		return
	_is_loading_match = true
	menu.show_loading(match_manager.get_active_map_display_name(), "Starting local arena server...")
	var err: Error = await match_manager.start_listen_server_async(port, player_name, bot_count, variant)
	_is_loading_match = false
	if err == OK:
		_in_match = true
		_paused = false
		_on_match_phase_changed(match_manager.match_phase, match_manager.match_winner_title, match_manager.match_winner_subtitle)
	else:
		menu.show_launcher()
		menu.set_status("Failed to host on port %d (err %d)" % [port, err], true)

func _on_join_requested(host_ip: String, port: int, player_name: String, variant: String = "armored") -> void:
	if _is_loading_match:
		return
	_is_loading_match = true
	menu.show_loading(match_manager.get_active_map_display_name(), "Connecting to %s:%d..." % [host_ip, port])
	var err: Error = await match_manager.start_client_async(host_ip, port, player_name, variant)
	if err != OK:
		_is_loading_match = false
		menu.show_launcher()
		menu.set_status("Could not connect to %s:%d" % [host_ip, port], true)

func _on_connection_state_changed(connected: bool, status_text: String) -> void:
	if DisplayServer.get_name() == "headless":
		return
	if connected:
		_is_loading_match = false
		_in_match = true
		_paused = false
		_on_match_phase_changed(match_manager.match_phase, match_manager.match_winner_title, match_manager.match_winner_subtitle)
	else:
		menu.set_status(status_text, status_text.contains("fail") or status_text.contains("Disconnect"))

func _on_resume_requested() -> void:
	_paused = false
	menu.hide_all()

func _on_disconnect_requested() -> void:
	match_manager.shutdown_match()
	_on_match_ended()

func _on_match_ended() -> void:
	_is_loading_match = false
	_in_match = false
	_paused = false
	hud.visible = false
	menu.show_launcher("Returned to launcher.")
