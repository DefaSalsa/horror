extends CanvasLayer

const UI = preload("res://scripts/ui.gd")
const SettingsMenu = preload("res://scripts/settings_menu.gd")

signal resumed
signal quit_to_menu

var _box: VBoxContainer

func _ready() -> void:
    layer = 60
    process_mode = Node.PROCESS_MODE_ALWAYS
    var bg := ColorRect.new()
    bg.color = Color(0, 0, 0, 0.8)
    UI.full(bg)
    add_child(bg)
    _box = VBoxContainer.new()
    _box.alignment = BoxContainer.ALIGNMENT_CENTER
    _box.add_theme_constant_override("separation", 20)
    UI.place(_box, Vector4(0.5, 0.5, 0.5, 0.5), Vector4(-220, -230, 220, 230))
    add_child(_box)
    var t := UI.label("JEDA", 60, Color(0.95, 0.2, 0.2))
    t.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
    _box.add_child(t)
    _box.add_child(UI.button("LANJUTKAN", _on_resume))
    _box.add_child(UI.button("PENGATURAN", _open_settings))
    _box.add_child(UI.button("MENU UTAMA", _on_quit))

func _open_settings() -> void:
    var sm := SettingsMenu.new()
    add_child(sm)

func _on_resume() -> void:
    resumed.emit()

func _on_quit() -> void:
    quit_to_menu.emit()
