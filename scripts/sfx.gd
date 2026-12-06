extends RefCounted
## Efek suara: dimuat dari file WAV di res://assets/audio/.
## File dibuat oleh tools/generate_assets.py (dulu disintesis lewat kode saat game dimulai).

const DIR := "res://assets/audio/"

static func _load(file: String, loop: bool = false) -> AudioStream:
    var s: AudioStream = load(DIR + file + ".wav")
    if loop and s is AudioStreamWAV:
        var w: AudioStreamWAV = s
        if w.loop_mode == AudioStreamWAV.LOOP_DISABLED and w.format == AudioStreamWAV.FORMAT_16_BITS:
            w.loop_mode = AudioStreamWAV.LOOP_FORWARD
            w.loop_begin = 0
            w.loop_end = w.data.size() >> 1   # 16-bit mono: 2 byte per sampel
    return s

static func drone() -> AudioStream:
    return _load("drone", true)

static func heartbeat() -> AudioStream:
    return _load("heartbeat", true)

static func whisper() -> AudioStream:
    return _load("whisper")

static func scare() -> AudioStream:
    return _load("scare")

static func pickup() -> AudioStream:
    return _load("pickup")

static func creak() -> AudioStream:
    return _load("creak")

static func door() -> AudioStream:
    return _load("door")

static func step() -> AudioStream:
    return _load("step")

static func click() -> AudioStream:
    return _load("click")
