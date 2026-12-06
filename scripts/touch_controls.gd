extends Control
## Kontrol sentuh: joystick kiri (jalan), geser kanan (lihat), tombol aksi.

signal interact_pressed
signal flashlight_pressed
signal pause_pressed

const JOY_R := 110.0

var move := Vector2.ZERO
var look_delta := Vector2.ZERO
var sprint := false
var enabled := true

var _joy_id := -1
var _joy_origin := Vector2.ZERO
var _joy_pos := Vector2.ZERO
var _look_id := -1
var _sprint_id := -1

func _ready() -> void:
    mouse_filter = Control.MOUSE_FILTER_IGNORE

func _process(_d: float) -> void:
    queue_redraw()

func reset() -> void:
    move = Vector2.ZERO
    look_delta = Vector2.ZERO
    sprint = false
    _joy_id = -1
    _look_id = -1
    _sprint_id = -1

func _buttons() -> Dictionary:
    var s: float = Settings.data["ui_scale"]
    return {
        "interact": [Vector2(size.x - 130.0 * s, size.y - 150.0 * s), 62.0 * s, "AKSI"],
        "flash": [Vector2(size.x - 300.0 * s, size.y - 90.0 * s), 46.0 * s, "SENTER"],
        "sprint": [Vector2(size.x - 120.0 * s, size.y - 300.0 * s), 46.0 * s, "LARI"],
        "pause": [Vector2(size.x - 60.0, 60.0), 34.0, "II"],
    }

func _hit(p: Vector2) -> String:
    var b := _buttons()
    for k in b.keys():
        var info: Array = b[k]
        var c: Vector2 = info[0]
        var r: float = info[1]
        if p.distance_to(c) <= r + 14.0:
            return str(k)
    return ""

func _input(event: InputEvent) -> void:
    if not enabled or not is_visible_in_tree() or get_tree().paused:
        return
    if event is InputEventScreenTouch:
        var t := event as InputEventScreenTouch
        if t.pressed:
            var h := _hit(t.position)
            if h != "":
                match h:
                    "interact":
                        interact_pressed.emit()
                    "flash":
                        flashlight_pressed.emit()
                    "pause":
                        pause_pressed.emit()
                    "sprint":
                        sprint = true
                        _sprint_id = t.index
                return
            if t.position.x < size.x * 0.45:
                if _joy_id == -1:
                    _joy_id = t.index
                    _joy_origin = t.position
                    _joy_pos = t.position
            elif _look_id == -1:
                _look_id = t.index
        else:
            if t.index == _joy_id:
                _joy_id = -1
                move = Vector2.ZERO
            elif t.index == _look_id:
                _look_id = -1
            if t.index == _sprint_id:
                _sprint_id = -1
                sprint = false
    elif event is InputEventScreenDrag:
        var d := event as InputEventScreenDrag
        if d.index == _joy_id:
            var off := d.position - _joy_origin
            if off.length() > JOY_R:
                _joy_origin += off.normalized() * (off.length() - JOY_R)
                off = d.position - _joy_origin
            _joy_pos = d.position
            var m := off / JOY_R
            if m.length() < 0.12:
                m = Vector2.ZERO
            move = m.limit_length(1.0)
        elif d.index == _look_id:
            look_delta += d.relative

func _draw() -> void:
    if not enabled:
        return
    var op: float = Settings.data["ui_opacity"]
    var font := ThemeDB.fallback_font
    var jc: Vector2 = _joy_origin if _joy_id != -1 else Vector2(190.0, size.y - 170.0)
    var kc: Vector2 = _joy_pos if _joy_id != -1 else jc
    draw_circle(jc, JOY_R, Color(1, 1, 1, 0.08 * op))
    draw_arc(jc, JOY_R, 0.0, TAU, 48, Color(1, 1, 1, op * 0.7), 3.0)
    draw_circle(kc, 42.0, Color(1, 1, 1, op * 0.55))
    var b := _buttons()
    for k in b.keys():
        var info: Array = b[k]
        var c: Vector2 = info[0]
        var r: float = info[1]
        var col := Color(0.8, 0.1, 0.1, op * 0.45)
        if k == "sprint" and sprint:
            col = Color(1.0, 0.3, 0.1, op * 0.8)
        draw_circle(c, r, col)
        draw_arc(c, r, 0.0, TAU, 40, Color(1, 1, 1, op * 0.8), 2.5)
        draw_string(font, c + Vector2(-r, 8.0), str(info[2]), HORIZONTAL_ALIGNMENT_CENTER, r * 2.0, 22, Color(1, 1, 1, 0.95))
