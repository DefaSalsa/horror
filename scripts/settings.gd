extends Node
## Autoload "Settings": menyimpan & menerapkan semua pengaturan game.

signal changed

const PATH := "user://settings.cfg"

const UPSCALERS := ["Mati (Native)", "Bilinear", "FSR 1.0"]
const AA_MODES := ["Mati", "FXAA", "MSAA 2x", "MSAA 4x", "MSAA 8x", "MSAA 4x + FXAA"]
# Pemetaan indeks AA lama (ada TAA) -> baru, untuk settings.cfg versi lama
const AA_MIGRATE := [0, 1, 1, 2, 3, 4, 1, 5]
const CFG_VER := 2

# Renderer tidak bisa diganti saat game berjalan, hanya saat start. Pilihan disimpan ke
# file override di user:// (dibaca project.godot lewat project_settings_override).
const RENDERERS := ["OpenGL (Compatibility)", "Vulkan (Mobile)"]
const RENDERER_IDS := ["gl_compatibility", "mobile"]
const OVERRIDE_PATH := "user://renderer_override.cfg"
const SHADOWS := ["Mati", "Rendah", "Tinggi (lampu lorong ikut bayangan)"]
const FPS_LIST := [30, 60, 90, 120]
const PRESETS := ["Rendah", "Sedang", "Tinggi", "Ultra"]

const DEFAULTS := {
    "upscaler": 2,
    "res_scale": 0.75,
    "fsr_sharp": 0.9,
    "aa": 1,
    "shadows": 1,
    "glow": true,
    "brightness": 1.0,
    "fps_idx": 1,
    "vsync": true,
    "show_fps": false,
    "master": 0.9,
    "sens": 1.0,
    "invert_y": false,
    "ui_scale": 1.0,
    "ui_opacity": 0.6,
    "vibration": true,
    "finished": false,
    "cfg_ver": CFG_VER,
    "renderer": 0,
}

var data: Dictionary = {}
var skip_intro := false

func _ready() -> void:
    process_mode = Node.PROCESS_MODE_ALWAYS
    data = DEFAULTS.duplicate()
    var cf := ConfigFile.new()
    if cf.load(PATH) == OK:
        var ver := int(cf.get_value("game", "cfg_ver", 1))
        for k in DEFAULTS.keys():
            data[k] = cf.get_value("game", k, DEFAULTS[k])
        if ver < CFG_VER:
            data["aa"] = AA_MIGRATE[clampi(int(data["aa"]), 0, AA_MIGRATE.size() - 1)]
            data["upscaler"] = mini(int(data["upscaler"]), UPSCALERS.size() - 1)
            data["cfg_ver"] = CFG_VER
            save()
    write_renderer_override()
    apply()

func set_value(key: String, value) -> void:
    data[key] = value
    if key == "renderer":
        write_renderer_override()
    save()
    apply()

func write_renderer_override() -> void:
    var id: String = RENDERER_IDS[clampi(int(data["renderer"]), 0, RENDERER_IDS.size() - 1)]
    var cf := ConfigFile.new()
    cf.set_value("rendering", "renderer/rendering_method", id)
    cf.set_value("rendering", "renderer/rendering_method.mobile", id)
    cf.save(OVERRIDE_PATH)

func renderer_is_active() -> bool:
    return RenderingServer.get_current_rendering_method() == RENDERER_IDS[clampi(int(data["renderer"]), 0, RENDERER_IDS.size() - 1)]

func save() -> void:
    var cf := ConfigFile.new()
    for k in data.keys():
        cf.set_value("game", k, data[k])
    cf.save(PATH)

func apply_preset(i: int) -> void:
    var p: Dictionary = {}
    match i:
        0:
            p = {"upscaler": 1, "res_scale": 0.6, "aa": 0, "shadows": 0, "glow": false, "fps_idx": 1}
        1:
            p = {"upscaler": 2, "res_scale": 0.75, "fsr_sharp": 0.9, "aa": 1, "shadows": 1, "glow": true, "fps_idx": 1}
        2:
            p = {"upscaler": 2, "res_scale": 0.77, "fsr_sharp": 0.9, "aa": 1, "shadows": 2, "glow": true, "fps_idx": 1}
        3:
            p = {"upscaler": 2, "res_scale": 1.0, "fsr_sharp": 0.9, "aa": 5, "shadows": 2, "glow": true, "fps_idx": 2}
    for k in p.keys():
        data[k] = p[k]
    save()
    apply()

func apply() -> void:
    var vp: Window = get_tree().root
    var method := RenderingServer.get_current_rendering_method()
    var can_scale := method == "forward_plus" or method == "mobile"

    # --- Upscaling (FSR) ---
    var up: int = data["upscaler"]
    if not can_scale:
        up = 0
    var mode := Viewport.SCALING_3D_MODE_BILINEAR
    var scale := 1.0
    var rs: float = data["res_scale"]
    match up:
        1:
            scale = rs
        2:
            mode = Viewport.SCALING_3D_MODE_FSR
            scale = rs
    vp.scaling_3d_mode = mode
    vp.scaling_3d_scale = scale
    var sharp: float = data["fsr_sharp"]
    vp.fsr_sharpness = (1.0 - sharp) * 2.0   # 0.0 = paling tajam di Godot

    # --- Anti-aliasing ---
    var aa: int = data["aa"]
    var msaa := Viewport.MSAA_DISABLED
    var fxaa := false
    match aa:
        1:
            fxaa = true
        2:
            msaa = Viewport.MSAA_2X
        3:
            msaa = Viewport.MSAA_4X
        4:
            msaa = Viewport.MSAA_8X
        5:
            msaa = Viewport.MSAA_4X
            fxaa = true
    vp.msaa_3d = msaa
    if fxaa:
        vp.screen_space_aa = Viewport.SCREEN_SPACE_AA_FXAA
    else:
        vp.screen_space_aa = Viewport.SCREEN_SPACE_AA_DISABLED
    vp.use_debanding = true

    # --- Bayangan ---
    var sh: int = data["shadows"]
    if sh >= 2:
        vp.positional_shadow_atlas_size = 4096
    elif sh == 1:
        vp.positional_shadow_atlas_size = 2048
    else:
        vp.positional_shadow_atlas_size = 1024

    # --- FPS / VSync ---
    var fi: int = clampi(int(data["fps_idx"]), 0, FPS_LIST.size() - 1)
    Engine.max_fps = int(FPS_LIST[fi])
    if data["vsync"]:
        DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_ENABLED)
    else:
        DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)

    # --- Audio ---
    var mv: float = data["master"]
    AudioServer.set_bus_volume_db(0, linear_to_db(maxf(mv, 0.0001)))

    changed.emit()
