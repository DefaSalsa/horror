extends CanvasLayer

const UI = preload("res://scripts/ui.gd")
const TouchControls = preload("res://scripts/touch_controls.gd")

var touch: Control
var objective: Label
var notes_label: Label
var prompt: Label
var toast_label: Label
var fps_label: Label
var vignette: TextureRect
var fade: ColorRect
var flash: ColorRect
var overlay: Control
var _toast_tw: Tween

func _ready() -> void:
    layer = 10
    # Vinyet merah saat hantu dekat
    var g := Gradient.new()
    g.offsets = PackedFloat32Array([0.0, 0.55, 1.0])
    g.colors = PackedColorArray([Color(0.6, 0, 0, 0), Color(0.6, 0, 0, 0), Color(0.55, 0, 0, 0.9)])
    var gt := GradientTexture2D.new()
    gt.gradient = g
    gt.width = 128
    gt.height = 128
    gt.fill = GradientTexture2D.FILL_RADIAL
    gt.fill_from = Vector2(0.5, 0.5)
    gt.fill_to = Vector2(1.0, 0.5)
    vignette = TextureRect.new()
    vignette.texture = gt
    vignette.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
    vignette.stretch_mode = TextureRect.STRETCH_SCALE
    vignette.mouse_filter = Control.MOUSE_FILTER_IGNORE
    UI.full(vignette)
    vignette.modulate.a = 0.0
    add_child(vignette)

    touch = TouchControls.new()
    UI.full(touch)
    add_child(touch)

    objective = UI.label("", 26, Color(1, 0.9, 0.7))
    UI.place(objective, Vector4(0, 0, 0.7, 0), Vector4(28, 18, 0, 70))
    objective.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
    add_child(objective)

    notes_label = UI.label("", 24, Color(0.9, 0.4, 0.4))
    UI.place(notes_label, Vector4(0, 0, 0.6, 0), Vector4(28, 96, 0, 130))
    add_child(notes_label)

    fps_label = UI.label("", 20, Color(0.7, 1, 0.7))
    UI.place(fps_label, Vector4(1, 0, 1, 0), Vector4(-260, 110, -20, 140))
    fps_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
    add_child(fps_label)

    prompt = UI.label("", 30, Color(1, 1, 1))
    UI.place(prompt, Vector4(0.5, 1, 0.5, 1), Vector4(-300, -250, 300, -190))
    prompt.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
    prompt.visible = false
    add_child(prompt)

    toast_label = UI.label("", 26, Color(1, 1, 1))
    UI.place(toast_label, Vector4(0.5, 0, 0.5, 0), Vector4(-420, 150, 420, 240))
    toast_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
    toast_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
    toast_label.modulate.a = 0.0
    add_child(toast_label)

    flash = ColorRect.new()
    flash.color = Color(1, 1, 1, 0)
    flash.mouse_filter = Control.MOUSE_FILTER_IGNORE
    UI.full(flash)
    add_child(flash)

    fade = ColorRect.new()
    fade.color = Color(0, 0, 0, 1)
    fade.mouse_filter = Control.MOUSE_FILTER_IGNORE
    UI.full(fade)
    add_child(fade)

func _process(_d: float) -> void:
    if Settings.data["show_fps"]:
        fps_label.text = "%d FPS" % Engine.get_frames_per_second()
    else:
        fps_label.text = ""

func set_hud_visible(v: bool) -> void:
    touch.visible = v
    objective.visible = v
    notes_label.visible = v
    if not v:
        touch.reset()
        prompt.visible = false

func set_objective(t: String) -> void:
    objective.text = "> " + t

func set_notes(n: int) -> void:
    notes_label.text = "Catatan Arif: %d / 3" % n

func set_prompt(t: String) -> void:
    prompt.text = t
    prompt.visible = t != ""

func set_danger(v: float) -> void:
    vignette.modulate.a = clampf(v, 0.0, 1.0)

func toast(t: String, secs: float = 4.0) -> void:
    toast_label.text = t
    if _toast_tw != null:
        _toast_tw.kill()
    _toast_tw = create_tween()
    _toast_tw.tween_property(toast_label, "modulate:a", 1.0, 0.25)
    _toast_tw.tween_interval(secs)
    _toast_tw.tween_property(toast_label, "modulate:a", 0.0, 0.6)

func fade_to(a: float, t: float) -> Tween:
    var tw := create_tween()
    tw.tween_property(fade, "color:a", a, t)
    return tw

func flash_white() -> void:
    flash.color.a = 0.95
    var tw := create_tween()
    tw.tween_property(flash, "color:a", 0.0, 0.5)

func _overlay(title: String, sub: String, color: Color) -> VBoxContainer:
    if overlay != null:
        overlay.queue_free()
    overlay = Control.new()
    UI.full(overlay)
    add_child(overlay)
    var bg := ColorRect.new()
    bg.color = color
    UI.full(bg)
    overlay.add_child(bg)
    var box := VBoxContainer.new()
    box.alignment = BoxContainer.ALIGNMENT_CENTER
    box.add_theme_constant_override("separation", 22)
    UI.place(box, Vector4(0.5, 0.5, 0.5, 0.5), Vector4(-260, -230, 260, 230))
    overlay.add_child(box)
    var t := UI.label(title, 64, Color(0.95, 0.2, 0.2))
    t.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
    box.add_child(t)
    var s := UI.label(sub, 26, Color(0.85, 0.85, 0.85))
    s.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
    s.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
    box.add_child(s)
    return box

func show_gameover(retry: Callable, menu: Callable) -> void:
    var box := _overlay("KAMU TERTANGKAP", "Arif tidak akan membiarkanmu pergi...", Color(0.1, 0, 0, 0.88))
    box.add_child(UI.button("COBA LAGI", retry))
    box.add_child(UI.button("MENU UTAMA", menu))

func show_ending(menu: Callable) -> void:
    var box := _overlay("TAMAT", "Terima kasih sudah bermain Horror School Gang.", Color(0, 0, 0, 0.92))
    box.add_child(UI.button("MENU UTAMA", menu))
