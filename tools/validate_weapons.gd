extends SceneTree

const Definitions = preload("res://src/modding/weapon_definitions.gd")

func _initialize() -> void:
	var roots: PackedStringArray = []
	var json_output: bool = false
	for arg in OS.get_cmdline_user_args():
		if arg == "--json":
			json_output = true
		elif arg.begins_with("--"):
			printerr("Unknown option: %s" % arg)
			quit(2)
			return
		else:
			roots.append(arg)
	if roots.is_empty():
		printerr("Usage: tools/qf validate-weapons <mod-directory> [<override-directory> ...] [--json]")
		quit(2)
		return
	var report: Dictionary = Definitions.load_layers(roots, true)
	for folder in roots:
		if not DirAccess.dir_exists_absolute(folder.path_join("weapons")):
			report["errors"].append(Definitions.diagnostic(folder, "weapons", "Weapon directory does not exist."))
	if report["files_checked"] == 0:
		report["errors"].append(Definitions.diagnostic("", "weapons", "No weapon JSON files found."))
	report["weapon_count"] = report["weapons"].size()
	report.erase("weapons")
	report["ok"] = report["errors"].is_empty()
	if json_output:
		print(JSON.stringify(report))
	else:
		for issue in report["errors"]:
			print("%s: %s: %s" % [issue["file"], issue["field"], issue["message"]])
		print("%s: %d weapon files, %d resolved weapons, %d model references." % ["PASS" if report["ok"] else "FAIL", report["files_checked"], report["weapon_count"], report["assets"].size()])
	quit(0 if report["ok"] else 1)
