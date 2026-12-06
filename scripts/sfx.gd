extends RefCounted
## Efek suara prosedural (tanpa file audio) supaya proyek ringan.

const RATE := 22050

static func _make(s: PackedFloat32Array, loop: bool = false) -> AudioStreamWAV:
    var bytes := PackedByteArray()
    bytes.resize(s.size() * 2)
    for i in s.size():
        bytes.encode_s16(i * 2, int(clampf(s[i], -1.0, 1.0) * 32000.0))
    var w := AudioStreamWAV.new()
    w.format = AudioStreamWAV.FORMAT_16_BITS
    w.mix_rate = RATE
    w.stereo = false
    w.data = bytes
    if loop:
        w.loop_mode = AudioStreamWAV.LOOP_FORWARD
        w.loop_begin = 0
        w.loop_end = s.size()
    return w

static func _buf(secs: float) -> PackedFloat32Array:
    var s := PackedFloat32Array()
    s.resize(int(RATE * secs))
    return s

static func drone() -> AudioStreamWAV:
    var s := _buf(6.0)
    var rng := RandomNumberGenerator.new()
    rng.seed = 11
    var lp := 0.0
    for i in s.size():
        var t := float(i) / RATE
        var v := sin(TAU * 55.0 * t) * 0.30 + sin(TAU * 55.5 * t) * 0.22 + sin(TAU * 82.5 * t) * 0.10
        v += sin(TAU * 0.5 * t) * sin(TAU * 110.0 * t) * 0.06
        lp = lerpf(lp, rng.randf_range(-1.0, 1.0), 0.015)
        s[i] = (v + lp * 0.5) * 0.55
    return _make(s, true)

static func heartbeat() -> AudioStreamWAV:
    var s := _buf(1.0)
    for i in s.size():
        var t := float(i) / RATE
        var v := sin(TAU * 52.0 * t) * exp(-t * 14.0) * 0.9
        var t2 := t - 0.28
        if t2 >= 0.0:
            v += sin(TAU * 46.0 * t2) * exp(-t2 * 16.0) * 0.7
        s[i] = v
    return _make(s, true)

static func whisper() -> AudioStreamWAV:
    var s := _buf(3.0)
    var rng := RandomNumberGenerator.new()
    rng.seed = 5
    var a := 0.0
    var b := 0.0
    for i in s.size():
        var t := float(i) / RATE
        a = lerpf(a, rng.randf_range(-1.0, 1.0), 0.25)
        b = lerpf(b, a, 0.06)
        var env := 0.5 + 0.5 * sin(TAU * 0.667 * t)
        s[i] = (a - b) * env * 0.9
    return _make(s, false)

static func scare() -> AudioStreamWAV:
    var s := _buf(1.4)
    var rng := RandomNumberGenerator.new()
    rng.seed = 3
    for i in s.size():
        var t := float(i) / RATE
        var env := exp(-t * 2.6)
        var v := rng.randf_range(-1.0, 1.0) * 0.6 + sin(TAU * (180.0 + 500.0 * t) * t) * 0.35 + sin(TAU * 233.0 * t) * 0.2
        s[i] = v * env
    return _make(s, false)

static func pickup() -> AudioStreamWAV:
    var s := _buf(0.6)
    for i in s.size():
        var t := float(i) / RATE
        var env := exp(-t * 6.0)
        s[i] = (sin(TAU * 660.0 * t) * 0.4 + sin(TAU * 990.0 * t) * 0.25) * env
    return _make(s, false)

static func creak() -> AudioStreamWAV:
    var s := _buf(1.4)
    var phase := 0.0
    for i in s.size():
        var t := float(i) / RATE
        var f := 95.0 + 45.0 * sin(TAU * 5.0 * t) - 30.0 * t
        phase += f / RATE
        var env := sin(PI * t / 1.4)
        s[i] = (fposmod(phase, 1.0) * 2.0 - 1.0) * 0.25 * env
    return _make(s, false)

static func door() -> AudioStreamWAV:
    var s := _buf(1.8)
    var rng := RandomNumberGenerator.new()
    rng.seed = 9
    var lp := 0.0
    for i in s.size():
        var t := float(i) / RATE
        lp = lerpf(lp, rng.randf_range(-1.0, 1.0), 0.05)
        var env := sin(PI * t / 1.8)
        s[i] = (sin(TAU * 38.0 * t) * 0.5 + lp * 0.7) * env
    return _make(s, false)

static func step() -> AudioStreamWAV:
    var s := _buf(0.2)
    var rng := RandomNumberGenerator.new()
    rng.seed = 21
    for i in s.size():
        var t := float(i) / RATE
        s[i] = sin(TAU * 70.0 * t) * exp(-t * 28.0) * 0.8 + rng.randf_range(-1.0, 1.0) * exp(-t * 60.0) * 0.2
    return _make(s, false)

static func click() -> AudioStreamWAV:
    var s := _buf(0.06)
    var rng := RandomNumberGenerator.new()
    rng.seed = 2
    for i in s.size():
        var t := float(i) / RATE
        s[i] = rng.randf_range(-1.0, 1.0) * exp(-t * 90.0) * 0.6
    return _make(s, false)
