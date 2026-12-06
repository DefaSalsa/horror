extends CharacterBody3D
## Pemain orang pertama: joystick sentuh + geser kamera, senter, langkah kaki.

const SfxS = preload("res://scripts/sfx.gd")
const WALK := 2.8
const RUN := 4.8

var touch = null
var enabled := false
var cam: Camera3D
var head: Node3D
var flash: SpotLight3D
var flash_on := true
var yaw := 0.0
var pitch := 0.0

var _bob := 0.0
var _step_t := 0.0
var _step: AudioStreamPlayer
var _click: AudioStreamPlayer

func _ready() -> void:
    collision_layer = 4
    collision_mask = 9
    var cs := CollisionShape3D.new()
    var cap := CapsuleShape3D.new()
    cap.radius = 0.32
    cap.height = 1.7
    cs.shape = cap
    cs.position.y = 0.85
    add_child(cs)

    head = Node3D.new()
    head.position.y = 1.6
    add_child(head)
    cam = Camera3D.new()
    cam.fov = 75.0
    cam.near = 0.05
    cam.far = 120.0
    head.add_child(cam)

    flash = SpotLight3D.new()
    flash.spot_range = 20.0
    flash.spot_angle = 30.0
    flash.light_energy = 4.0
    flash.light_color = Color(1.0, 0.95, 0.8)
    cam.add_child(flash)
    var fill := OmniLight3D.new()
    fill.omni_range = 3.0
    fill.light_energy = 0.12
    fill.light_color = Color(0.7, 0.8, 1.0)
    cam.add_child(fill)

    _step = AudioStreamPlayer.new()
    _step.stream = SfxS.step()
    _step.volume_db = -10.0
    add_child(_step)
    _click = AudioStreamPlayer.new()
    _click.stream = SfxS.click()
    _click.volume_db = -6.0
    add_child(_click)

    Settings.changed.connect(apply_settings)
    apply_settings()

func setup(t) -> void:
    touch = t

func apply_settings() -> void:
    flash.shadow_enabled = int(Settings.data["shadows"]) > 0

func toggle_flash() -> void:
    if not enabled:
        return
    flash_on = not flash_on
    flash.visible = flash_on
    _click.play()

func _physics_process(delta: float) -> void:
    if not enabled:
        velocity = Vector3.ZERO
        return
    # --- kamera ---
    var ld := Vector2.ZERO
    var m := Vector2.ZERO
    var run := Input.is_key_pressed(KEY_SHIFT)
    if touch != null:
        ld = touch.look_delta
        touch.look_delta = Vector2.ZERO
        m = touch.move
        if touch.sprint:
            run = true
    var sens := 0.0045 * float(Settings.data["sens"])
    var inv := -1.0 if bool(Settings.data["invert_y"]) else 1.0
    yaw -= ld.x * sens
    pitch = clampf(pitch - ld.y * sens * inv, -1.35, 1.35)
    rotation.y = yaw
    head.rotation.x = pitch

    # --- gerak ---
    if Input.is_key_pressed(KEY_W) or Input.is_key_pressed(KEY_UP):
        m.y -= 1.0
    if Input.is_key_pressed(KEY_S) or Input.is_key_pressed(KEY_DOWN):
        m.y += 1.0
    if Input.is_key_pressed(KEY_A) or Input.is_key_pressed(KEY_LEFT):
        m.x -= 1.0
    if Input.is_key_pressed(KEY_D) or Input.is_key_pressed(KEY_RIGHT):
        m.x += 1.0
    m = m.limit_length(1.0)
    var spd := RUN if run else WALK
    var dir := transform.basis * Vector3(m.x, 0.0, m.y)
    velocity.x = lerpf(velocity.x, dir.x * spd, minf(1.0, 12.0 * delta))
    velocity.z = lerpf(velocity.z, dir.z * spd, minf(1.0, 12.0 * delta))
    if is_on_floor():
        velocity.y = -0.5
    else:
        velocity.y -= 20.0 * delta
    move_and_slide()

    # --- head bob & langkah ---
    var hs := Vector2(velocity.x, velocity.z).length()
    if hs > 0.3:
        _bob += hs * delta * 2.4
        head.position.y = 1.6 + sin(_bob) * 0.04
        _step_t += hs * delta
        if _step_t > 2.0:
            _step_t = 0.0
            _step.pitch_scale = randf_range(0.85, 1.1)
            _step.play()
    else:
        head.position.y = lerpf(head.position.y, 1.6, 8.0 * delta)
