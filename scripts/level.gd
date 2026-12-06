extends "res://scripts/world_builder.gd"
## Level utama: alur game, objektif, interaksi, hantu, cutscene, game over, ending.

const Sfx = preload("res://scripts/sfx.gd")
const PlayerScript = preload("res://scripts/player.gd")
const GhostScript = preload("res://scripts/ghost.gd")
const HudScript = preload("res://scripts/hud.gd")
const CutsceneScript = preload("res://scripts/cutscene.gd")
const PauseScript = preload("res://scripts/pause_menu.gd")
const Story = preload("res://scripts/story.gd")

var player
var ghost
var hud
var cut
var cutcam: Camera3D
var state := "boot"
var notes_got := 0

var _target: Dictionary = {}
var _shake := 0.0
var _danger := 0.0
var _door_open := false
var _triggers: Array = []
var _pause: Node = null
var _amb: AudioStreamPlayer
var _heart: AudioStreamPlayer
var _a_scare: AudioStreamPlayer
var _a_pick: AudioStreamPlayer
var _a_whisper: AudioStreamPlayer
var _a_creak: AudioStreamPlayer
var _a_door: AudioStreamPlayer

func _ready() -> void:
    build_world()
    make_environment()
    _setup_audio()

    hud = HudScript.new()
    add_child(hud)
    cut = CutsceneScript.new()
    add_child(cut)
    cut.fx.connect(_on_fx)

    player = PlayerScript.new()
    player.name = "Player"
    add_child(player)
    player.global_position = Vector3(0.0, 0.05, 0.5)
    player.setup(hud.touch)

    cutcam = Camera3D.new()
    cutcam.far = 140.0
    add_child(cutcam)
    cutcam.current = true

    ghost = GhostScript.new()
    ghost.name = "Ghost"
    add_child(ghost)
    ghost.visible = false
    ghost.target = player
    ghost.rooms = rooms
    ghost.caught.connect(_on_caught)

    hud.touch.interact_pressed.connect(_on_interact)
    hud.touch.flashlight_pressed.connect(_on_flash)
    hud.touch.pause_pressed.connect(_toggle_pause)

    _make_triggers()
    hud.set_notes(0)
    hud.fade.color.a = 1.0
    _start()

func _mk_audio(stream: AudioStream, db: float, autoplay: bool) -> AudioStreamPlayer:
    var p := AudioStreamPlayer.new()
    p.stream = stream
    p.volume_db = db
    add_child(p)
    if autoplay:
        p.play()
    return p

func _setup_audio() -> void:
    _amb = _mk_audio(Sfx.drone(), -9.0, true)
    _heart = _mk_audio(Sfx.heartbeat(), -80.0, true)
    _a_scare = _mk_audio(Sfx.scare(), -2.0, false)
    _a_pick = _mk_audio(Sfx.pickup(), -4.0, false)
    _a_whisper = _mk_audio(Sfx.whisper(), -6.0, false)
    _a_creak = _mk_audio(Sfx.creak(), -6.0, false)
    _a_door = _mk_audio(Sfx.door(), -3.0, false)

func _make_triggers() -> void:
    _triggers = [
        {"pos": Vector3(0, 1, -22), "r": 3.0, "fx": ["whisper", "flicker"], "text": "Terdengar bisikan dari kejauhan...", "done": false},
        {"pos": Vector3(-6, 1, -30), "r": 3.5, "fx": ["creak", "blackout"], "text": "Pintu UKS berderit sendiri.", "done": false},
        {"pos": Vector3(0, 1, -52), "r": 3.0, "fx": ["shake", "whisper"], "text": "", "done": false},
    ]

# ---------------------------------------------------------------- alur
func _start() -> void:
    await get_tree().process_frame
    if Settings.skip_intro:
        Settings.skip_intro = false
        _begin_play()
        return
    hud.fade.color.a = 0.0
    await _play(Story.intro(), false)
    _begin_play()

func _begin_play() -> void:
    state = "play"
    player.cam.current = true
    player.enabled = true
    ghost.frozen = false
    hud.set_hud_visible(true)
    hud.fade.color.a = 1.0
    hud.fade_to(0.0, 1.2)
    hud.set_objective("Cari 3 catatan Arif: Kelas 9A, Perpustakaan, Lab IPA")
    hud.toast("Geser kiri = jalan, geser kanan = lihat. Tombol AKSI untuk berinteraksi.", 6.0)

func _play(steps: Array, restore: bool = true) -> void:
    state = "cut"
    player.enabled = false
    ghost.frozen = true
    hud.set_hud_visible(false)
    cutcam.global_transform = player.cam.global_transform
    cutcam.fov = 70.0
    cutcam.current = true
    await cut.play(steps, cutcam)
    cutcam.h_offset = 0.0
    cutcam.v_offset = 0.0
    if state == "cut" and restore:
        state = "play"
        player.cam.current = true
        player.enabled = true
        ghost.frozen = false
        hud.set_hud_visible(true)

func _process(delta: float) -> void:
    _update_lamps(delta)
    if state == "play":
        _update_interaction()
        _check_triggers()
    var d := 0.0
    if state == "play" and ghost.active:
        var dist: float = ghost.global_position.distance_to(player.global_position)
        d = clampf(1.0 - dist / 14.0, 0.0, 1.0)
    _danger = lerpf(_danger, d, minf(1.0, delta * 3.0))
    hud.set_danger(_danger)
    _heart.volume_db = linear_to_db(maxf(_danger * 0.9, 0.0001))
    _heart.pitch_scale = 0.9 + _danger * 0.5
    if _shake > 0.0:
        _shake = maxf(0.0, _shake - delta)
        var c: Camera3D = cutcam if cutcam.current else player.cam
        c.h_offset = randf_range(-1.0, 1.0) * _shake * 0.15
        c.v_offset = randf_range(-1.0, 1.0) * _shake * 0.15
        if _shake == 0.0:
            cutcam.h_offset = 0.0
            cutcam.v_offset = 0.0
            player.cam.h_offset = 0.0
            player.cam.v_offset = 0.0

func _check_triggers() -> void:
    var pp: Vector3 = player.global_position + Vector3(0, 1.0, 0)
    for t in _triggers:
        var d: Dictionary = t
        if d["done"]:
            continue
        var p: Vector3 = d["pos"]
        var r: float = d["r"]
        if pp.distance_to(p) < r:
            d["done"] = true
            for f in d["fx"]:
                _on_fx(str(f))
            var txt: String = d["text"]
            if txt != "":
                hud.toast(txt, 3.0)

func _update_interaction() -> void:
    var best: Dictionary = {}
    var best_d := 2.4
    var eye: Vector3 = player.cam.global_position
    var fwd: Vector3 = -player.cam.global_transform.basis.z
    for it in interactables:
        var d: Dictionary = it
        if d["done"]:
            continue
        var p: Vector3 = d["pos"]
        var dist := eye.distance_to(p)
        if dist < best_d and fwd.dot((p - eye).normalized()) > 0.3:
            best = d
            best_d = dist
    _target = best
    if best.is_empty():
        hud.set_prompt("")
    else:
        hud.set_prompt("AKSI: " + str(best["text"]))

func _unhandled_input(event: InputEvent) -> void:
    if event is InputEventKey:
        var k := event as InputEventKey
        if not k.pressed or k.echo:
            return
        match k.keycode:
            KEY_ESCAPE:
                _toggle_pause()
            KEY_E, KEY_ENTER:
                _on_interact()
            KEY_F:
                _on_flash()

func _on_flash() -> void:
    if state == "play":
        player.toggle_flash()

func _on_interact() -> void:
    if state != "play" or _target.is_empty():
        return
    var d := _target
    match str(d["kind"]):
        "note":
            _pickup_note(d)
        "lore":
            hud.toast(str(d["lore"]), 6.0)
        "door":
            _use_door()

func _pickup_note(d: Dictionary) -> void:
    d["done"] = true
    var n: Node3D = d["node"]
    n.queue_free()
    notes_got += 1
    _a_pick.play()
    hud.set_notes(notes_got)
    hud.set_prompt("")
    var idx: int = d["id"]
    if notes_got == 1:
        await _play(Story.note(idx), false)
        await _ghost_reveal()
    elif notes_got == 2:
        await _play(Story.note(idx))
        ghost.speed = 2.6
        hud.set_objective("Satu catatan lagi. Dia semakin dekat...")
    else:
        await _play(Story.note(idx), false)
        await _play(Story.door_unlock(), true)
        hud.set_objective("Lari ke pintu atap di ujung lorong!")
        ghost.speed = 3.1
        ghost.tele_interval = 5.0

func _ghost_spawn() -> Vector3:
    var pp: Vector3 = player.global_position
    for r in rooms:
        var rd: Dictionary = r
        var s := float(rd["side"])
        var rz: float = rd["z"]
        if s * pp.x > 3.4 and absf(pp.z - rz) < 4.6:
            return Vector3(s * 2.0, 0.05, rz)
    var z := pp.z - 18.0 if pp.z > -34.0 else pp.z + 18.0
    return Vector3(0.0, 0.05, clampf(z, -58.0, -3.0))

func _ghost_reveal() -> void:
    var sp := _ghost_spawn()
    ghost.global_position = sp
    ghost.visible = true
    ghost.face_to(player.global_position)
    var eye: Vector3 = player.cam.global_position
    await _play(Story.ghost_reveal(eye, sp + Vector3(0, 1.4, 0)), true)
    ghost.activate()
    hud.set_objective("Cari catatan berikutnya. Jangan biarkan dia menyentuhmu! Sorot dengan senter untuk memperlambatnya.")

func _use_door() -> void:
    if not _door_open:
        hud.toast("Terkunci. Kumpulkan ketiga catatan Arif dulu.", 3.0)
        return
    state = "end"
    ghost.active = false
    player.enabled = false
    hud.set_hud_visible(false)
    cutcam.global_transform = player.cam.global_transform
    cutcam.current = true
    await cut.play(Story.ending(), cutcam)
    Settings.set_value("finished", true)
    hud.fade.color.a = 0.0
    hud.show_ending(_to_menu)

func _open_door() -> void:
    if _door_open:
        return
    _door_open = true
    _a_door.play()
    for c in door_node.get_children():
        c.queue_free()
    var tw := create_tween()
    tw.tween_property(door_node, "position:x", 1.75, 1.6)
    door_light.light_energy = 2.5
    _shake = 0.6

func _on_caught() -> void:
    if state != "play":
        return
    state = "over"
    player.enabled = false
    hud.set_hud_visible(false)
    var gp: Vector3 = ghost.global_position
    var pp: Vector3 = player.global_position
    var dir := pp - gp
    dir.y = 0.0
    dir = dir.normalized()
    cutcam.global_position = gp + dir * 0.85 + Vector3(0, 1.72, 0)
    cutcam.look_at(gp + Vector3(0, 1.72, 0), Vector3.UP)
    cutcam.fov = 60.0
    cutcam.current = true
    _a_scare.play()
    _shake = 1.5
    hud.flash_white()
    if Settings.data["vibration"]:
        Input.vibrate_handheld(400)
    await get_tree().create_timer(1.8).timeout
    hud.show_gameover(_retry, _to_menu)

func _retry() -> void:
    Settings.skip_intro = true
    get_tree().paused = false
    get_tree().reload_current_scene()

func _to_menu() -> void:
    get_tree().paused = false
    get_tree().change_scene_to_file("res://scenes/main_menu.tscn")

func _toggle_pause() -> void:
    if state != "play" or _pause != null:
        return
    hud.touch.reset()
    _pause = PauseScript.new()
    add_child(_pause)
    _pause.resumed.connect(_resume)
    _pause.quit_to_menu.connect(_to_menu)
    get_tree().paused = true

func _resume() -> void:
    get_tree().paused = false
    if _pause != null:
        _pause.queue_free()
        _pause = null

# ---------------------------------------------------------------- efek
func _flicker(t: float) -> void:
    var tw := create_tween()
    var n := int(t * 8.0)
    for i in n:
        tw.tween_property(self, "power", randf_range(0.0, 1.0), 0.06)
    tw.tween_property(self, "power", 1.0, 0.1)

func _on_fx(n: String) -> void:
    match n:
        "flicker":
            _flicker(1.4)
        "blackout":
            var tw := create_tween()
            tw.tween_property(self, "power", 0.0, 0.25)
            tw.tween_interval(1.4)
            tw.tween_property(self, "power", 1.0, 0.4)
        "shake":
            _shake = 0.9
        "scare":
            _a_scare.play()
            _shake = 1.0
            hud.flash_white()
            _flicker(0.8)
        "whisper":
            _a_whisper.play()
        "creak":
            _a_creak.play()
        "door":
            _open_door()
        "ghost_end":
            ghost.global_position = Vector3(0.0, 0.05, -53.0)
            ghost.rotation.y = 0.0
            ghost.active = false
            ghost.visible = true
        "ghost_gone":
            ghost.visible = false
