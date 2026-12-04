class_name GameConstants
extends RefCounted

const TICK_RATE: int = 128
const TICK_DT: float = 1.0 / 128.0
const SNAPSHOT_SEND_INTERVAL_TICKS: int = 2 # 64 Hz authoritative snapshots
const DEFAULT_PORT: int = 7777
const MAX_PLAYERS: int = 16
const MAX_LAG_COMP_TICKS: int = 64 # 500 ms history @ 128 Hz
const INTERP_DELAY_TICKS: int = 6 # ~46.9 ms remote render interpolation buffer

# Physics collision layers (bitmasks)
const LAYER_WORLD: int = 1 << 0
const LAYER_PLAYER: int = 1 << 1
const LAYER_PROJECTILE: int = 1 << 2
const LAYER_RAGDOLL_DEBRIS: int = 1 << 3
const LAYER_TRIGGER: int = 1 << 4
const LAYER_HITBOX: int = 1 << 5

# PlayerInput button bitmask flags
const BTN_JUMP: int = 1 << 0
const BTN_CROUCH: int = 1 << 1
const BTN_FIRE: int = 1 << 2
const BTN_WEAPON_1: int = 1 << 3
const BTN_WEAPON_2: int = 1 << 4
const BTN_WEAPON_3: int = 1 << 5
const BTN_GRENADE: int = 1 << 6

# Team identifiers for team-based mods (0 = FFA / no team)
enum TeamId {
	NONE = 0,
	RED = 1,
	BLUE = 2,
}

# Authoritative match lifecycle phases (inspired by Quake 3 Arena's warmup/live/intermission flow)
enum MatchPhase {
	LOBBY = 0,
	WARMUP = 1,
	COUNTDOWN = 2,
	LIVE = 3,
	ENDING = 4,
	POSTMATCH = 5,
}

static func get_team_color(team_id: int) -> Color:
	if team_id == TeamId.RED:
		return Color(1.0, 0.24, 0.20)
	if team_id == TeamId.BLUE:
		return Color(0.20, 0.62, 1.0)
	return Color(0.22, 0.88, 1.0)

static func get_team_name(team_id: int) -> String:
	if team_id == TeamId.RED:
		return "RED"
	if team_id == TeamId.BLUE:
		return "BLUE"
	return "FFA"

# Minimal server-to-client gore/dismemberment event types
enum GoreEventType {
	LIMB_SEVER = 0,
	DEATH_RAGDOLL = 1,
	GIB_EXPLOSION = 2,
}

# Standardized humanoid bone indices (order matches HumanoidRig & HitboxProfile)
enum BoneId {
	HIPS = 0,
	SPINE = 1,
	CHEST = 2,
	HEAD = 3,
	UPPER_ARM_L = 4,
	LOWER_ARM_L = 5,
	UPPER_ARM_R = 6,
	LOWER_ARM_R = 7,
	UPPER_LEG_L = 8,
	LOWER_LEG_L = 9,
	UPPER_LEG_R = 10,
	LOWER_LEG_R = 11,
}

const BONE_NAMES: PackedStringArray = [
	"Pelvis",
	"Abdomen",
	"Chest",
	"Head",
	"UpperArm_L",
	"Forearm_L",
	"UpperArm_R",
	"Forearm_R",
	"Thigh_L",
	"Shin_L",
	"Thigh_R",
	"Shin_R",
]

const DEFAULT_RIG_ID: String = "humanoid_combat_base"

const WEAPON_RAILGUN: String = "railgun"
const WEAPON_ROCKET: String = "rocket_launcher"

const PLAYER_STAND_HEIGHT: float = 1.82
const PLAYER_CROUCH_HEIGHT: float = 1.18
const PLAYER_RADIUS: float = 0.40
const PLAYER_EYE_STAND: float = 1.62
const PLAYER_EYE_CROUCH: float = 0.98
const CHARACTER_VISUAL_SCALE: Vector3 = Vector3(1.28, 1.28, 1.28)

const MAX_HEALTH: float = 100.0
const OVERSTACK_HEALTH: float = 200.0
const MAX_ARMOR: float = 150.0
const RESPAWN_DELAY_SEC: float = 2.4

static func bone_index_from_name(bone_name: String) -> int:
	for i in range(BONE_NAMES.size()):
		if BONE_NAMES[i] == bone_name or BONE_NAMES[i].to_lower() == bone_name.to_lower():
			return i
	return BoneId.CHEST

static func bone_name_from_index(idx: int) -> String:
	if idx >= 0 and idx < BONE_NAMES.size():
		return BONE_NAMES[idx]
	return "Chest"

static func ensure_input_actions() -> void:
	var key_bindings: Dictionary = {
		"move_forward": [KEY_W, KEY_UP],
		"move_back": [KEY_S, KEY_DOWN],
		"move_left": [KEY_A, KEY_LEFT],
		"move_right": [KEY_D, KEY_RIGHT],
		"jump": [KEY_SPACE],
		"crouch": [KEY_CTRL, KEY_C],
		"weapon_1": [KEY_1],
		"weapon_2": [KEY_2],
		"weapon_3": [KEY_3],
		"grenade": [KEY_G, KEY_F],
		"change_class": [KEY_B],
		"scoreboard": [KEY_TAB],
		"toggle_debug": [KEY_F3],
		"reload_mods": [KEY_F5],
		"pause": [KEY_ESCAPE],
	}
	for action_name in key_bindings.keys():
		if not InputMap.has_action(action_name):
			InputMap.add_action(action_name)
		var keys: Array = key_bindings[action_name]
		if InputMap.action_get_events(action_name).is_empty():
			for keycode in keys:
				var ev := InputEventKey.new()
				ev.physical_keycode = int(keycode)
				InputMap.action_add_event(action_name, ev)

	if not InputMap.has_action("fire"):
		InputMap.add_action("fire")
	if InputMap.action_get_events("fire").is_empty():
		var mb := InputEventMouseButton.new()
		mb.button_index = MOUSE_BUTTON_LEFT
		InputMap.action_add_event("fire", mb)

	if not InputMap.has_action("zoom"):
		InputMap.add_action("zoom")
	if InputMap.action_get_events("zoom").is_empty():
		var mb_r := InputEventMouseButton.new()
		mb_r.button_index = MOUSE_BUTTON_RIGHT
		InputMap.action_add_event("zoom", mb_r)

	if not InputMap.has_action("weapon_next"):
		InputMap.add_action("weapon_next")
	if InputMap.action_get_events("weapon_next").is_empty():
		var wu := InputEventMouseButton.new()
		wu.button_index = MOUSE_BUTTON_WHEEL_UP
		InputMap.action_add_event("weapon_next", wu)

	if not InputMap.has_action("weapon_prev"):
		InputMap.add_action("weapon_prev")
	if InputMap.action_get_events("weapon_prev").is_empty():
		var wd := InputEventMouseButton.new()
		wd.button_index = MOUSE_BUTTON_WHEEL_DOWN
		InputMap.action_add_event("weapon_prev", wd)
