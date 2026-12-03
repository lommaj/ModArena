class_name PlayerInput
extends RefCounted

# Shared input command structure produced by both human clients and server-side bots.
var tick: int = 0
var move_forward: float = 0.0 # -1.0 (back) to +1.0 (forward)
var move_right: float = 0.0   # -1.0 (left) to +1.0 (right)
var yaw: float = 0.0          # radians around Y
var pitch: float = 0.0        # radians around local X
var buttons: int = 0          # GameConstants.BTN_* bitmask
var interp_tick: float = 0.0  # Client render tick used for server-side lag compensation

func duplicate_input() -> PlayerInput:
	var copy := PlayerInput.new()
	copy.tick = tick
	copy.move_forward = move_forward
	copy.move_right = move_right
	copy.yaw = yaw
	copy.pitch = pitch
	copy.buttons = buttons
	copy.interp_tick = interp_tick
	return copy

func is_button_pressed(flag: int) -> bool:
	return (buttons & flag) != 0

func set_button(flag: int, pressed: bool) -> void:
	if pressed:
		buttons |= flag
	else:
		buttons &= ~flag

func to_packed_array() -> Array:
	return [
		tick,
		clampf(move_forward, -1.0, 1.0),
		clampf(move_right, -1.0, 1.0),
		yaw,
		clampf(pitch, -1.53, 1.53),
		buttons,
		interp_tick,
	]

static func from_packed_array(data: Array) -> PlayerInput:
	var cmd := PlayerInput.new()
	if data.size() < 7:
		return cmd
	cmd.tick = int(data[0])
	cmd.move_forward = clampf(float(data[1]), -1.0, 1.0)
	cmd.move_right = clampf(float(data[2]), -1.0, 1.0)
	cmd.yaw = float(data[3])
	cmd.pitch = clampf(float(data[4]), -1.53, 1.53)
	cmd.buttons = int(data[5])
	cmd.interp_tick = float(data[6])
	return cmd
