extends Control
## Menu pengaturan: preset, upscaler (FSR 1.0), anti-aliasing (MSAA/FXAA), dll.

const UI = preload("res://scripts/ui.gd")

signal closed

var _list: VBoxContainer
var _hint: Label

func _ready() -> void:
    process_mode = Node.PROCESS_MODE_ALWAYS
    UI.full(self)
    _build()

func _status() -> String:
    return "Renderer: %s  |  GPU: %s" % [RenderingServer.get_current_rendering_method(), RenderingServer.get_video_adapter_name()]

func _hint_text() -> String:
    var m := RenderingServer.get_current_rendering_method()
    if not Settings.renderer_is_active():
        return "Renderer yang dipilih belum aktif. Tutup game sepenuhnya lalu buka lagi. (Kalau sudah dibuka ulang dan tetap begini, perangkat ini tidak mendukung Vulkan.)"
    if m != "mobile" and m != "forward_plus":
        return "Memakai OpenGL: paling kompatibel dan ringan. FSR tidak tersedia. Pilih Vulkan (Mobile) jika HP mendukung."
    return "Tips: FSR 1.0 dengan skala 0.67-0.77 memberi gambar lebih tajam dengan FPS lebih tinggi."

func _build() -> void:
    for c in get_children():
        c.queue_free()
    var bg := ColorRect.new()
    bg.color = Color(0, 0, 0, 0.92)
    UI.full(bg)
    add_child(bg)

    var panel := PanelContainer.new()
    panel.add_theme_stylebox_override("panel", UI.panel_style())
    UI.place(panel, Vector4(0.05, 0.03, 0.95, 0.97), Vector4.ZERO)
    add_child(panel)

    var root := VBoxContainer.new()
    root.add_theme_constant_override("separation", 10)
    panel.add_child(root)
    root.add_child(UI.label("PENGATURAN", 40, Color(0.95, 0.25, 0.25)))
    root.add_child(UI.label(_status(), 18, Color(0.65, 0.65, 0.65)))
    _hint = UI.label(_hint_text(), 20, Color(1, 0.85, 0.5))
    _hint.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
    root.add_child(_hint)

    var scroll := ScrollContainer.new()
    scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
    scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
    root.add_child(scroll)
    _list = VBoxContainer.new()
    _list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
    _list.add_theme_constant_override("separation", 14)
    scroll.add_child(_list)

    _header("PRESET KUALITAS")
    var pr := HBoxContainer.new()
    pr.add_theme_constant_override("separation", 12)
    for i in Settings.PRESETS.size():
        pr.add_child(UI.button(str(Settings.PRESETS[i]), _on_preset.bind(i), 26, Vector2(160, 64)))
    _list.add_child(pr)

    _header("GRAFIS")
    _option("Renderer (perlu buka ulang game)", Settings.RENDERERS, "renderer")
    var rm := RenderingServer.get_current_rendering_method()
    if rm == "mobile" or rm == "forward_plus":
        _option("Upscaler (FSR)", Settings.UPSCALERS, "upscaler")
        _slider("Skala resolusi render", "res_scale", 0.5, 1.0, 0.01)
        _slider("Ketajaman FSR", "fsr_sharp", 0.0, 1.0, 0.05)
    _option("Anti-Aliasing", Settings.AA_MODES, "aa")
    _option("Bayangan", Settings.SHADOWS, "shadows")
    _toggle("Glow / bloom", "glow")
    _slider("Kecerahan", "brightness", 0.6, 1.6, 0.05)
    _option("Batas FPS", ["30 FPS", "60 FPS", "90 FPS", "120 FPS"], "fps_idx")
    _toggle("VSync", "vsync")
    _toggle("Tampilkan FPS", "show_fps")

    _header("KONTROL")
    _slider("Sensitivitas kamera", "sens", 0.4, 3.0, 0.05)
    _toggle("Balik sumbu Y", "invert_y")
    _slider("Ukuran tombol", "ui_scale", 0.7, 1.5, 0.05)
    _slider("Transparansi tombol", "ui_opacity", 0.2, 1.0, 0.05)
    _toggle("Getar saat jumpscare", "vibration")

    _header("AUDIO")
    _slider("Volume utama", "master", 0.0, 1.0, 0.05)

    root.add_child(UI.button("TUTUP", _close, 30, Vector2(300, 70)))

func _close() -> void:
    closed.emit()
    queue_free()

func _on_preset(i: int) -> void:
    Settings.apply_preset(i)
    _build()

func _header(t: String) -> void:
    var l := UI.label(t, 30, Color(0.95, 0.3, 0.3))
    l.custom_minimum_size = Vector2(0, 50)
    _list.add_child(l)

func _row(text: String) -> HBoxContainer:
    var h := HBoxContainer.new()
    h.add_theme_constant_override("separation", 16)
    var l := UI.label(text, 26)
    l.custom_minimum_size = Vector2(340, 0)
    l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
    l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
    h.add_child(l)
    _list.add_child(h)
    return h

func _option(text: String, items: Array, key: String) -> void:
    var h := _row(text)
    var ob := OptionButton.new()
    ob.custom_minimum_size = Vector2(400, 64)
    ob.add_theme_font_size_override("font_size", 24)
    ob.get_popup().add_theme_font_size_override("font_size", 28)
    ob.get_popup().add_theme_constant_override("v_separation", 22)
    for it in items:
        ob.add_item(str(it))
    ob.selected = int(Settings.data[key])
    ob.item_selected.connect(_on_option.bind(key))
    h.add_child(ob)

func _on_option(i: int, key: String) -> void:
    Settings.set_value(key, i)
    _hint.text = _hint_text()

func _slider(text: String, key: String, mn: float, mx: float, st: float) -> void:
    var h := _row(text)
    var box := HBoxContainer.new()
    box.custom_minimum_size = Vector2(400, 64)
    var s := HSlider.new()
    s.min_value = mn
    s.max_value = mx
    s.step = st
    s.value = float(Settings.data[key])
    s.custom_minimum_size = Vector2(290, 64)
    s.size_flags_horizontal = Control.SIZE_EXPAND_FILL
    box.add_child(s)
    var v := UI.label("%.2f" % s.value, 24)
    v.custom_minimum_size = Vector2(90, 0)
    v.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
    box.add_child(v)
    s.value_changed.connect(_on_slider_changed.bind(v))
    s.drag_ended.connect(_on_slider_end.bind(key, s))
    h.add_child(box)

func _on_slider_changed(val: float, lbl: Label) -> void:
    lbl.text = "%.2f" % val

func _on_slider_end(_changed: bool, key: String, s: HSlider) -> void:
    Settings.set_value(key, s.value)

func _toggle(text: String, key: String) -> void:
    var h := _row(text)
    var b := Button.new()
    b.toggle_mode = true
    b.focus_mode = Control.FOCUS_NONE
    b.button_pressed = bool(Settings.data[key])
    b.text = "NYALA" if b.button_pressed else "MATI"
    b.custom_minimum_size = Vector2(400, 64)
    b.add_theme_font_size_override("font_size", 26)
    b.toggled.connect(_on_toggle.bind(key, b))
    h.add_child(b)

func _on_toggle(on: bool, key: String, b: Button) -> void:
    b.text = "NYALA" if on else "MATI"
    Settings.set_value(key, on)
