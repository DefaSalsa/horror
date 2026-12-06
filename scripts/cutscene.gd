extends CanvasLayer
## Pemutar cutscene sinematik: kamera 3D + letterbox + teks bertahap (ketuk untuk lanjut).

const UI = preload("res://scripts/ui.gd")

signal fx(fx_name: String)

var cam: Camera3D
var _black: ColorRect
var _top: ColorRect
var _bot: ColorRect
var _who: Label
var _text: Label
var _hint: Label
var _skip: Button
var _t := 0.0
var _total := 0
var _advance := false
var _skip_all := false
var _playing := false

func _ready() -> void:
    layer = 20
    visible = false
    _black = ColorRect.new()
    _black.color = Color.BLACK
    _black.mouse_filter = Control.MOUSE_FILTER_IGNORE
    UI.full(_black)
    add_child(_black)

    _top = ColorRect.new()
    _top.color = Color.BLACK
    _top.mouse_filter = Control.MOUSE_FILTER_IGNORE
    UI.place(_top, Vector4(0, 0, 1, 0), Vector4(0, 0, 0, 90))
    add_child(_top)

    _bot = ColorRect.new()
    _bot.color = Color(0, 0, 0, 0.92)
    _bot.mouse_filter = Control.MOUSE_FILTER_IGNORE
    UI.place(_bot, Vector4(0, 1, 1, 1), Vector4(0, -250, 0, 0))
    add_child(_bot)

    _who = UI.label("", 30, Color(0.95, 0.35, 0.35))
    UI.place(_who, Vector4(0, 1, 1, 1), Vector4(70, -240, -70, -200))
    add_child(_who)

    _text = UI.label("", 32, Color(1, 1, 1))
    UI.place(_text, Vector4(0, 1, 1, 1), Vector4(70, -198, -70, -40))
    _text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
    add_child(_text)

    _hint = UI.label("ketuk untuk lanjut", 20, Color(0.6, 0.6, 0.6))
    UI.place(_hint, Vector4(1, 1, 1, 1), Vector4(-300, -44, -30, -10))
    _hint.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
    add_child(_hint)

    _skip = UI.button("LEWATI >>", _do_skip, 24, Vector2(190, 56))
    UI.place(_skip, Vector4(1, 0, 1, 0), Vector4(-210, 16, -20, 72))
    add_child(_skip)

func _do_skip() -> void:
    _skip_all = true

func play(steps: Array, camera: Camera3D) -> void:
    cam = camera
    _skip_all = false
    _playing = true
    visible = true
    for s in steps:
        if _skip_all:
            break
        var st: Dictionary = s
        await _run_step(st)
    visible = false
    _playing = false

func _input(event: InputEvent) -> void:
    if not _playing or not visible:
        return
    if event is InputEventScreenTouch and (event as InputEventScreenTouch).pressed:
        var p := (event as InputEventScreenTouch).position
        if _skip.get_global_rect().has_point(p):
            return
        if _text.visible_characters < _total:
            _t = float(_total) / 38.0 + 0.01
        else:
            _advance = true
    elif event is InputEventKey and (event as InputEventKey).pressed and not (event as InputEventKey).echo:
        var k := (event as InputEventKey).keycode
        if k == KEY_SPACE or k == KEY_ENTER:
            if _text.visible_characters < _total:
                _t = float(_total) / 38.0 + 0.01
            else:
                _advance = true

func _run_step(s: Dictionary) -> void:
    var txt: String = s.get("text", "")
    var who: String = s.get("who", "")
    var hold: float = s.get("hold", 1.8)
    var dur: float = s.get("dur", 4.0)
    _black.visible = s.get("black", false)
    if s.has("cam"):
        var cp: Vector3 = s["cam"]
        cam.global_position = cp
        var lk: Vector3 = s.get("look", cp + Vector3(0, 0, -1))
        if lk.distance_to(cp) > 0.01:
            cam.look_at(lk, Vector3.UP)
        cam.fov = s.get("fov", 70.0)
        if s.has("drift"):
            var dr: Vector3 = s["drift"]
            var tw := create_tween()
            tw.tween_property(cam, "global_position", cp + dr, dur + hold + 1.0).set_trans(Tween.TRANS_SINE)
    if s.has("fx"):
        var fxs: Array = s["fx"] if s["fx"] is Array else [s["fx"]]
        for f in fxs:
            fx.emit(str(f))
    _who.text = who
    _text.text = txt
    _text.visible_characters = 0
    _total = txt.length()
    _t = 0.0
    _advance = false
    var wait_total := maxf(dur, float(_total) / 38.0 + hold)
    while not _skip_all:
        await get_tree().process_frame
        _t += get_process_delta_time()
        _text.visible_characters = mini(int(_t * 38.0), _total)
        if _advance:
            break
        if _t > wait_total and _text.visible_characters >= _total:
            break
    _text.visible_characters = _total
