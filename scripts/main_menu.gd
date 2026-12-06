extends "res://scripts/world_builder.gd"
## Menu utama dengan latar lorong sekolah 3D bergerak pelan.

const UI = preload("res://scripts/ui.gd")
const Sfx = preload("res://scripts/sfx.gd")
const SettingsMenu = preload("res://scripts/settings_menu.gd")

var cam: Camera3D
var title: Label
var _layer: CanvasLayer
var _clock := 0.0

func _ready() -> void:
    build_world()
    make_environment()
    cam = Camera3D.new()
    cam.fov = 70.0
    cam.far = 120.0
    cam.position = Vector3(0, 1.6, 2.5)
    add_child(cam)
    cam.current = true
    var tw := create_tween().set_loops()
    tw.tween_property(cam, "position:z", -36.0, 60.0).set_trans(Tween.TRANS_SINE).set_ease(Tween.EASE_IN_OUT)
    tw.tween_property(cam, "position:z", 2.5, 60.0).set_trans(Tween.TRANS_SINE).set_ease(Tween.EASE_IN_OUT)
    var amb := AudioStreamPlayer.new()
    amb.stream = Sfx.drone()
    amb.volume_db = -9.0
    add_child(amb)
    amb.play()
    _build_ui()

func _build_ui() -> void:
    _layer = CanvasLayer.new()
    _layer.layer = 5
    add_child(_layer)
    var shade := ColorRect.new()
    shade.color = Color(0, 0, 0, 0.35)
    shade.mouse_filter = Control.MOUSE_FILTER_IGNORE
    UI.full(shade)
    _layer.add_child(shade)

    var box := VBoxContainer.new()
    box.add_theme_constant_override("separation", 18)
    box.alignment = BoxContainer.ALIGNMENT_CENTER
    UI.place(box, Vector4(0.06, 0.06, 0.62, 0.96), Vector4.ZERO)
    _layer.add_child(box)

    title = UI.label("HORROR\nSCHOOL GANG", 78, Color(0.9, 0.1, 0.1))
    box.add_child(title)
    box.add_child(UI.label("SMA Nusa Bakti, pukul 23.47...", 24, Color(0.8, 0.8, 0.8)))
    var spacer := Control.new()
    spacer.custom_minimum_size = Vector2(0, 14)
    box.add_child(spacer)
    box.add_child(UI.button("MULAI GAME", _on_start, 32))
    box.add_child(UI.button("PENGATURAN", _on_settings, 32))
    box.add_child(UI.button("TENTANG", _on_about, 32))
    box.add_child(UI.button("KELUAR", _on_quit, 32))

    var ver := UI.label("v1.0.0  |  id.dstech.horrorschoolgang  |  Godot 4.4", 18, Color(0.6, 0.6, 0.6))
    UI.place(ver, Vector4(1, 1, 1, 1), Vector4(-640, -40, -20, -8))
    ver.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
    _layer.add_child(ver)

func _process(delta: float) -> void:
    _update_lamps(delta)
    _clock += delta
    cam.rotation.y = sin(_clock * 0.25) * 0.12
    cam.rotation.x = sin(_clock * 0.17) * 0.03
    if title != null:
        title.modulate.a = 0.35 if randf() < 0.02 else 1.0

func _on_start() -> void:
    Settings.skip_intro = false
    get_tree().change_scene_to_file("res://scenes/game.tscn")

func _on_settings() -> void:
    var sm := SettingsMenu.new()
    _layer.add_child(sm)

func _on_about() -> void:
    var sm := Control.new()
    UI.full(sm)
    var bg := ColorRect.new()
    bg.color = Color(0, 0, 0, 0.9)
    UI.full(bg)
    sm.add_child(bg)
    var box := VBoxContainer.new()
    box.add_theme_constant_override("separation", 20)
    UI.place(box, Vector4(0.15, 0.2, 0.85, 0.8), Vector4.ZERO)
    sm.add_child(box)
    var t := UI.label("Raka kembali ke sekolah di tengah malam untuk mencari Dina yang hilang. Tapi sesuatu di lorong itu sudah menunggu sejak satu tahun lalu.\n\nKumpulkan 3 catatan Arif, hindari hantunya, dan temukan kebenaran di atap.\n\nDibuat dengan Godot Engine.", 28)
    t.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
    box.add_child(t)
    box.add_child(UI.button("TUTUP", sm.queue_free, 30, Vector2(300, 70)))
    _layer.add_child(sm)

func _on_quit() -> void:
    get_tree().quit()
