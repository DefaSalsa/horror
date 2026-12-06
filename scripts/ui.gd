extends RefCounted

static func place(c: Control, a: Vector4, o: Vector4) -> void:
    c.anchor_left = a.x
    c.anchor_top = a.y
    c.anchor_right = a.z
    c.anchor_bottom = a.w
    c.offset_left = o.x
    c.offset_top = o.y
    c.offset_right = o.z
    c.offset_bottom = o.w

static func full(c: Control) -> void:
    place(c, Vector4(0, 0, 1, 1), Vector4.ZERO)

static func label(text: String, size: int = 28, color: Color = Color.WHITE) -> Label:
    var l := Label.new()
    l.text = text
    l.add_theme_font_size_override("font_size", size)
    l.add_theme_color_override("font_color", color)
    l.add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.9))
    l.add_theme_constant_override("outline_size", 6)
    l.mouse_filter = Control.MOUSE_FILTER_IGNORE
    return l

static func button(text: String, cb: Callable, size: int = 30, min_size: Vector2 = Vector2(360, 76)) -> Button:
    var b := Button.new()
    b.text = text
    b.custom_minimum_size = min_size
    b.add_theme_font_size_override("font_size", size)
    b.focus_mode = Control.FOCUS_NONE
    b.pressed.connect(cb)
    return b

static func panel_style() -> StyleBoxFlat:
    var s := StyleBoxFlat.new()
    s.bg_color = Color(0.04, 0.04, 0.06, 0.96)
    s.set_corner_radius_all(14)
    s.set_content_margin_all(24)
    s.border_color = Color(0.5, 0.05, 0.05)
    s.set_border_width_all(2)
    return s
