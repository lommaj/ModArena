extends Node

# Procedural in-memory WAV sound bank for zero-asset-dependency playback.
# Automatically becomes a no-op on dedicated headless servers.

const SAMPLE_RATE: int = 22050

var _streams: Dictionary = {}
var _enabled: bool = true
var _players_2d: Array[AudioStreamPlayer] = []
var _next_2d: int = 0

func _ready() -> void:
	if DisplayServer.get_name() == "headless":
		_enabled = false
		return
	_build_sound_bank()
	for i in range(12):
		var p := AudioStreamPlayer.new()
		p.bus = "Master"
		add_child(p)
		_players_2d.append(p)

func play_2d(sound_id: String, volume_db: float = -4.0, pitch_scale: float = 1.0) -> void:
	if not _enabled or not _streams.has(sound_id):
		return
	var p: AudioStreamPlayer = _players_2d[_next_2d]
	_next_2d = (_next_2d + 1) % _players_2d.size()
	p.stream = _streams[sound_id]
	p.volume_db = volume_db
	p.pitch_scale = pitch_scale
	p.play()

func play_3d(sound_id: String, world_pos: Vector3, parent: Node, volume_db: float = -2.0, pitch_scale: float = 1.0, max_dist: float = 55.0) -> void:
	if not _enabled or not _streams.has(sound_id) or not is_instance_valid(parent):
		return
	var p := AudioStreamPlayer3D.new()
	p.stream = _streams[sound_id]
	p.volume_db = volume_db
	p.pitch_scale = pitch_scale
	p.max_distance = max_dist
	p.unit_size = 6.0
	parent.add_child(p)
	p.global_position = world_pos
	p.finished.connect(p.queue_free)
	p.play()

func _build_sound_bank() -> void:
	_streams["rail_fire"] = _gen_rail_fire()
	_streams["rocket_fire"] = _gen_rocket_fire()
	_streams["rocket_explode"] = _gen_explosion()
	_streams["jump_pad"] = _gen_jump_pad()
	_streams["jump"] = _gen_jump()
	_streams["hit_beep"] = _gen_hit_beep(920.0, 0.065)
	_streams["hit_crit"] = _gen_hit_beep(1380.0, 0.09)
	_streams["sever"] = _gen_sever()
	_streams["gib"] = _gen_gib()
	_streams["pickup"] = _gen_pickup()
	_streams["frag"] = _gen_frag()

func _make_wav(samples: PackedFloat32Array) -> AudioStreamWAV:
	var pcm := PackedByteArray()
	pcm.resize(samples.size() * 2)
	for i in range(samples.size()):
		var v: int = clampi(int(samples[i] * 32767.0), -32768, 32767)
		pcm[i * 2] = v & 0xFF
		pcm[i * 2 + 1] = (v >> 8) & 0xFF
	var wav := AudioStreamWAV.new()
	wav.format = AudioStreamWAV.FORMAT_16_BITS
	wav.mix_rate = SAMPLE_RATE
	wav.stereo = false
	wav.data = pcm
	return wav

func _gen_rail_fire() -> AudioStreamWAV:
	var dur: float = 0.55
	var count: int = int(dur * SAMPLE_RATE)
	var buf := PackedFloat32Array()
	buf.resize(count)
	var rng := RandomNumberGenerator.new()
	rng.seed = 4041
	var phase: float = 0.0
	for i in range(count):
		var t: float = float(i) / float(SAMPLE_RATE)
		var crack: float = rng.randf_range(-1.0, 1.0) * exp(-t * 36.0) * 0.9
		var freq: float = lerpf(1600.0, 140.0, minf(t * 2.2, 1.0))
		phase += TAU * freq / float(SAMPLE_RATE)
		var zap: float = sin(phase) * exp(-t * 6.5) * 0.65
		var hum: float = sin(TAU * 110.0 * t) * exp(-t * 4.0) * 0.35
		buf[i] = clampf(crack + zap + hum, -1.0, 1.0)
	return _make_wav(buf)

func _gen_rocket_fire() -> AudioStreamWAV:
	var dur: float = 0.36
	var count: int = int(dur * SAMPLE_RATE)
	var buf := PackedFloat32Array()
	buf.resize(count)
	var rng := RandomNumberGenerator.new()
	rng.seed = 7712
	var lp: float = 0.0
	for i in range(count):
		var t: float = float(i) / float(SAMPLE_RATE)
		var noise: float = rng.randf_range(-1.0, 1.0)
		lp = lerpf(lp, noise, 0.16)
		var thump: float = sin(TAU * lerpf(185.0, 48.0, minf(t * 4.5, 1.0)) * t) * exp(-t * 14.0)
		var whoosh: float = lp * exp(-t * 7.5) * 1.15
		buf[i] = clampf(thump * 0.8 + whoosh * 0.7, -1.0, 1.0)
	return _make_wav(buf)

func _gen_explosion() -> AudioStreamWAV:
	var dur: float = 0.78
	var count: int = int(dur * SAMPLE_RATE)
	var buf := PackedFloat32Array()
	buf.resize(count)
	var rng := RandomNumberGenerator.new()
	rng.seed = 9901
	var lp: float = 0.0
	for i in range(count):
		var t: float = float(i) / float(SAMPLE_RATE)
		var n: float = rng.randf_range(-1.0, 1.0)
		lp = lerpf(lp, n, 0.085)
		var sub: float = sin(TAU * lerpf(110.0, 26.0, minf(t * 2.5, 1.0)) * t) * exp(-t * 5.2)
		var rumble: float = lp * exp(-t * 3.8) * 1.65
		var snap: float = n * exp(-t * 42.0) * 0.55
		buf[i] = clampf(sub * 0.75 + rumble + snap, -1.0, 1.0)
	return _make_wav(buf)

func _gen_jump_pad() -> AudioStreamWAV:
	var dur: float = 0.34
	var count: int = int(dur * SAMPLE_RATE)
	var buf := PackedFloat32Array()
	buf.resize(count)
	var phase: float = 0.0
	for i in range(count):
		var t: float = float(i) / float(SAMPLE_RATE)
		var freq: float = lerpf(160.0, 880.0, pow(t / dur, 0.65))
		phase += TAU * freq / float(SAMPLE_RATE)
		var env: float = sin(PI * minf(t / dur, 1.0)) * exp(-t * 2.5)
		buf[i] = clampf((sin(phase) + 0.35 * sin(phase * 2.0)) * env * 0.75, -1.0, 1.0)
	return _make_wav(buf)

func _gen_jump() -> AudioStreamWAV:
	var dur: float = 0.11
	var count: int = int(dur * SAMPLE_RATE)
	var buf := PackedFloat32Array()
	buf.resize(count)
	var phase: float = 0.0
	for i in range(count):
		var t: float = float(i) / float(SAMPLE_RATE)
		var freq: float = lerpf(140.0, 310.0, t / dur)
		phase += TAU * freq / float(SAMPLE_RATE)
		buf[i] = sin(phase) * exp(-t * 24.0) * 0.45
	return _make_wav(buf)

func _gen_hit_beep(freq: float, dur: float) -> AudioStreamWAV:
	var count: int = int(dur * SAMPLE_RATE)
	var buf := PackedFloat32Array()
	buf.resize(count)
	for i in range(count):
		var t: float = float(i) / float(SAMPLE_RATE)
		var env: float = exp(-t * 22.0)
		buf[i] = (sin(TAU * freq * t) + 0.3 * sin(TAU * freq * 1.5 * t)) * env * 0.65
	return _make_wav(buf)

func _gen_sever() -> AudioStreamWAV:
	var dur: float = 0.22
	var count: int = int(dur * SAMPLE_RATE)
	var buf := PackedFloat32Array()
	buf.resize(count)
	var rng := RandomNumberGenerator.new()
	rng.seed = 31337
	for i in range(count):
		var t: float = float(i) / float(SAMPLE_RATE)
		var crunch: float = rng.randf_range(-1.0, 1.0) * exp(-t * 18.0)
		var tear: float = sin(TAU * lerpf(540.0, 110.0, t / dur) * t) * exp(-t * 14.0)
		buf[i] = clampf((crunch * 0.7 + tear * 0.5), -1.0, 1.0)
	return _make_wav(buf)

func _gen_gib() -> AudioStreamWAV:
	var dur: float = 0.38
	var count: int = int(dur * SAMPLE_RATE)
	var buf := PackedFloat32Array()
	buf.resize(count)
	var rng := RandomNumberGenerator.new()
	rng.seed = 6667
	var lp: float = 0.0
	for i in range(count):
		var t: float = float(i) / float(SAMPLE_RATE)
		var n: float = rng.randf_range(-1.0, 1.0)
		lp = lerpf(lp, n, 0.22)
		var splat: float = (lp * 1.2 + n * 0.45) * exp(-t * 9.0)
		var thud: float = sin(TAU * lerpf(150.0, 42.0, minf(t * 4.0, 1.0)) * t) * exp(-t * 12.0)
		buf[i] = clampf(splat * 0.75 + thud * 0.6, -1.0, 1.0)
	return _make_wav(buf)

func _gen_pickup() -> AudioStreamWAV:
	var dur: float = 0.24
	var count: int = int(dur * SAMPLE_RATE)
	var buf := PackedFloat32Array()
	buf.resize(count)
	for i in range(count):
		var t: float = float(i) / float(SAMPLE_RATE)
		var freq: float = 520.0 if t < 0.09 else 780.0
		buf[i] = sin(TAU * freq * t) * exp(-t * 9.0) * 0.55
	return _make_wav(buf)

func _gen_frag() -> AudioStreamWAV:
	var dur: float = 0.30
	var count: int = int(dur * SAMPLE_RATE)
	var buf := PackedFloat32Array()
	buf.resize(count)
	for i in range(count):
		var t: float = float(i) / float(SAMPLE_RATE)
		var freq: float = 660.0 if t < 0.1 else 990.0
		buf[i] = (sin(TAU * freq * t) + 0.4 * sin(TAU * freq * 2.0 * t)) * exp(-t * 7.0) * 0.55
	return _make_wav(buf)
