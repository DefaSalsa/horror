extends Node3D
## Membangun sekolah 3D prosedural: lorong, kelas, perpustakaan, lab, loker, lampu, lingkungan.

const H := 3.2
const LEN := 62.0
const DW := 1.8
const LAYER_WORLD := 1
const LAYER_PROP := 8

var env: Environment
var lamps: Array = []
var rooms: Array = []
var interactables: Array = []
var power := 1.0
var world: Node3D
var door_node: MeshInstance3D
var door_light: OmniLight3D

var _tex_a: NoiseTexture2D
var _tex_n: NoiseTexture2D
var _mats: Dictionary = {}
var _t := 0.0
var _rng := RandomNumberGenerator.new()

# ---------------------------------------------------------------- bahan & util
func _make_textures() -> void:
    var n := FastNoiseLite.new()
    n.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
    n.frequency = 0.03
    n.fractal_octaves = 4
    _tex_a = NoiseTexture2D.new()
    _tex_a.noise = n
    _tex_a.width = 512
    _tex_a.height = 512
    _tex_a.seamless = true
    var g := Gradient.new()
    g.colors = PackedColorArray([Color(0.45, 0.45, 0.45), Color(1, 1, 1)])
    g.offsets = PackedFloat32Array([0.3, 0.8])
    _tex_a.color_ramp = g
    _tex_n = NoiseTexture2D.new()
    _tex_n.noise = n
    _tex_n.width = 512
    _tex_n.height = 512
    _tex_n.seamless = true
    _tex_n.as_normal_map = true
    _tex_n.bump_strength = 4.0

func _mat(key: String, color: Color, rough: float = 0.85, metal: float = 0.0, emit_e: float = 0.0, textured: bool = true) -> StandardMaterial3D:
    if _mats.has(key):
        return _mats[key]
    var m := StandardMaterial3D.new()
    m.albedo_color = color
    m.roughness = rough
    m.metallic = metal
    if textured:
        m.albedo_texture = _tex_a
        m.normal_enabled = true
        m.normal_texture = _tex_n
        m.normal_scale = 0.6
        m.uv1_triplanar = true
        m.uv1_world_triplanar = true
        m.uv1_scale = Vector3(0.4, 0.4, 0.4)
    if emit_e > 0.0:
        m.emission_enabled = true
        m.emission = color
        m.emission_energy_multiplier = emit_e
    _mats[key] = m
    return m

func _box(parent: Node, pos: Vector3, size: Vector3, m: Material, collide: bool = true, layer: int = 1) -> MeshInstance3D:
    var mi := MeshInstance3D.new()
    var bm := BoxMesh.new()
    bm.size = size
    mi.mesh = bm
    mi.material_override = m
    mi.position = pos
    parent.add_child(mi)
    if collide:
        var sb := StaticBody3D.new()
        sb.collision_layer = layer
        sb.collision_mask = 0
        var cs := CollisionShape3D.new()
        var sh := BoxShape3D.new()
        sh.size = size
        cs.shape = sh
        sb.add_child(cs)
        mi.add_child(sb)
    return mi

func _label3d(text: String, pos: Vector3, rot_y: float, size: int = 64, color: Color = Color(0.9, 0.9, 0.85), px: float = 0.005) -> Label3D:
    var l := Label3D.new()
    l.text = text
    l.font_size = size
    l.pixel_size = px
    l.modulate = color
    l.outline_size = 6
    l.position = pos
    l.rotation_degrees.y = rot_y
    world.add_child(l)
    return l

func _lamp(pos: Vector3, color: Color, energy: float, rng_m: float, flick: bool) -> OmniLight3D:
    var l := OmniLight3D.new()
    l.position = pos
    l.light_color = color
    l.light_energy = energy
    l.omni_range = rng_m
    world.add_child(l)
    lamps.append({"light": l, "base": energy, "ph": _rng.randf() * 10.0, "flick": flick})
    return l

# ---------------------------------------------------------------- dunia
func build_world() -> void:
    _rng.seed = 1337
    _make_textures()
    world = Node3D.new()
    world.name = "World"
    add_child(world)

    var wall := _mat("wall", Color(0.66, 0.63, 0.55), 0.9)
    var floor_m := _mat("floor", Color(0.42, 0.44, 0.4), 0.3)
    var ceil_m := _mat("ceil", Color(0.58, 0.58, 0.55), 0.95)
    var cz := -(LEN - 4.0) / 2.0
    var cl := LEN + 4.0
    _box(world, Vector3(0, -0.15, cz), Vector3(6.3, 0.3, cl), floor_m)
    _box(world, Vector3(0, H + 0.15, cz), Vector3(6.3, 0.3, cl), ceil_m)
    _box(world, Vector3(0, H / 2.0, -LEN - 0.15), Vector3(6.3, H, 0.3), wall)
    _box(world, Vector3(0, H / 2.0, 4.15), Vector3(6.3, H, 0.3), wall)
    _wall_z(-3.15, [-12.0, -30.0, -48.0], wall)
    _wall_z(3.15, [-20.0, -40.0], wall)

    # Ruangan
    _room(-1, -12.0, "KELAS 9A", "class", "KENAPA KALIAN TERTAWA?")
    _room(1, -20.0, "RUANG GURU", "teacher", "")
    _room(-1, -30.0, "UKS", "uks", "")
    _room(1, -40.0, "PERPUSTAKAAN", "library", "")
    _room(-1, -48.0, "LAB IPA", "lab", "")

    _lockers()
    _windows()
    _corridor_lamps()
    _final_door()

    # Catatan Arif (3 buah)
    _note(Vector3(-7.0, 0.83, -12.0), 1)
    _note(Vector3(7.0, 0.93, -40.0), 2)
    _note(Vector3(-7.0, 0.93, -48.0), 3)

    # Poster/mading cerita
    _poster(Vector3(-2.95, 1.6, -3.0), 90.0, "PENGUMUMAN", "Mading: 'Geng Sekolah dilarang berkumpul di lab IPA setelah jam pulang. - Kepala Sekolah'")
    _poster(Vector3(2.95, 1.6, -25.0), -90.0, "ORANG HILANG", "Selebaran lusuh: 'ARIF PRATAMA, kelas 9A. Terakhir terlihat di sekolah malam hari. Hubungi keluarga.'")
    _poster(Vector3(-2.95, 1.6, -38.0), 90.0, "JADWAL RONDA", "Jadwal ronda: 'Lab IPA dikunci permanen sejak kejadian tahun lalu. Jangan dibuka.'")

func _wall_z(x: float, doors: Array, m: Material) -> void:
    var cur := 4.0
    for d in doors:
        var dz: float = d
        var hi := dz + DW / 2.0
        var lo := dz - DW / 2.0
        if cur - hi > 0.01:
            _box(world, Vector3(x, H / 2.0, (cur + hi) / 2.0), Vector3(0.3, H, cur - hi), m)
        _box(world, Vector3(x, 2.2 + (H - 2.2) / 2.0, dz), Vector3(0.3, H - 2.2, DW), m, false)
        cur = lo
    _box(world, Vector3(x, H / 2.0, (cur - LEN) / 2.0), Vector3(0.3, H, cur + LEN), m)

func _room(side: int, dz: float, title: String, kind: String, chalk: String) -> void:
    var s := float(side)
    var wall := _mat("wall", Color(0.66, 0.63, 0.55), 0.9)
    var floor_m := _mat("floor", Color(0.42, 0.44, 0.4), 0.3)
    var ceil_m := _mat("ceil", Color(0.58, 0.58, 0.55), 0.95)
    var rd := 9.0
    var cx := s * 7.15
    _box(world, Vector3(cx, -0.15, dz), Vector3(8.3, 0.3, rd + 0.6), floor_m)
    _box(world, Vector3(cx, H + 0.15, dz), Vector3(8.3, 0.3, rd + 0.6), ceil_m)
    _box(world, Vector3(s * 11.15, H / 2.0, dz), Vector3(0.3, H, rd + 0.6), wall)
    _box(world, Vector3(cx, H / 2.0, dz - rd / 2.0 - 0.15), Vector3(8.3, H, 0.3), wall)
    _box(world, Vector3(cx, H / 2.0, dz + rd / 2.0 + 0.15), Vector3(8.3, H, 0.3), wall)
    rooms.append({"side": side, "z": dz, "name": title})
    _lamp(Vector3(s * 7.0, 2.7, dz), Color(1.0, 0.9, 0.7), 0.8, 8.0, kind != "teacher")
    # papan nama di atas pintu
    _label3d(title, Vector3(s * 2.82, 2.65, dz), -90.0 * s, 56, Color(0.9, 0.85, 0.6), 0.006)

    match kind:
        "class":
            _furniture_class(s, dz, chalk)
        "library":
            _furniture_library(s, dz)
        "lab":
            _furniture_lab(s, dz)
        "uks":
            _furniture_uks(s, dz)
        "teacher":
            _furniture_teacher(s, dz)

func _furniture_class(s: float, dz: float, chalk: String) -> void:
    var desk_m := _mat("wood", Color(0.35, 0.22, 0.12), 0.7)
    var chair_m := _mat("chair", Color(0.2, 0.25, 0.35), 0.6)
    for r in 3:
        for c in 3:
            var x := s * (5.0 + 2.0 * c)
            var z := dz + (r - 1) * 3.0
            _box(world, Vector3(x, 0.74, z), Vector3(0.55, 0.05, 0.9), desk_m, true, LAYER_PROP)
            _box(world, Vector3(x, 0.38, z), Vector3(0.45, 0.72, 0.8), desk_m, true, LAYER_PROP)
            if _rng.randf() > 0.25:
                var off := _rng.randf_range(-0.2, 0.2)
                _box(world, Vector3(x - s * 0.75, 0.45, z + off), Vector3(0.4, 0.05, 0.4), chair_m, false)
                _box(world, Vector3(x - s * 0.95, 0.7, z + off), Vector3(0.05, 0.45, 0.4), chair_m, false)
    var board := _mat("board", Color(0.05, 0.14, 0.09), 0.9, 0.0, 0.0, false)
    _box(world, Vector3(s * 10.95, 1.7, dz), Vector3(0.05, 1.2, 4.5), board, false)
    if chalk != "":
        _label3d(chalk, Vector3(s * 10.9, 1.7, dz), -90.0 * s, 60, Color(0.9, 0.9, 0.9), 0.006)

func _furniture_library(s: float, dz: float) -> void:
    var shelf := _mat("shelf", Color(0.25, 0.15, 0.08), 0.75)
    _box(world, Vector3(s * 8.0, 1.15, dz - 3.2), Vector3(5.5, 2.3, 0.5), shelf, true, LAYER_PROP)
    _box(world, Vector3(s * 8.0, 1.15, dz + 3.2), Vector3(5.5, 2.3, 0.5), shelf, true, LAYER_PROP)
    _box(world, Vector3(s * 7.0, 0.45, dz), Vector3(2.6, 0.9, 1.2), shelf, true, LAYER_PROP)
    for i in 10:
        var bc := Color.from_hsv(_rng.randf(), 0.5, 0.45)
        var bm := _mat("book%d" % i, bc, 0.8)
        _box(world, Vector3(s * (5.5 + i * 0.5), 2.0, dz - 2.93), Vector3(0.2, 0.3, 0.1), bm, false)

func _furniture_lab(s: float, dz: float) -> void:
    var tbl := _mat("labtable", Color(0.12, 0.12, 0.14), 0.4, 0.3)
    var glass := _mat("beaker", Color(0.2, 1.0, 0.4), 0.2, 0.0, 2.0, false)
    for i in 3:
        var z := dz + (i - 1) * 3.0
        _box(world, Vector3(s * 7.2, 0.45, z), Vector3(6.0, 0.9, 1.0), tbl, true, LAYER_PROP)
    for i in 4:
        var b := MeshInstance3D.new()
        var cm := CylinderMesh.new()
        cm.top_radius = 0.07
        cm.bottom_radius = 0.07
        cm.height = 0.2
        b.mesh = cm
        b.material_override = glass
        b.position = Vector3(s * (5.0 + i * 1.3), 1.0, dz + 3.0)
        world.add_child(b)
    _lamp(Vector3(s * 6.5, 1.2, dz + 3.0), Color(0.2, 1.0, 0.4), 0.5, 3.5, false)

func _furniture_uks(s: float, dz: float) -> void:
    var bed := _mat("bed", Color(0.8, 0.8, 0.82), 0.8)
    var curtain := _mat("curtain", Color(0.35, 0.5, 0.5), 0.9)
    _box(world, Vector3(s * 8.5, 0.3, dz - 2.5), Vector3(2.0, 0.6, 1.0), bed, true, LAYER_PROP)
    _box(world, Vector3(s * 8.5, 0.3, dz + 2.5), Vector3(2.0, 0.6, 1.0), bed, true, LAYER_PROP)
    _box(world, Vector3(s * 8.5, 1.4, dz), Vector3(0.05, 2.0, 2.0), curtain, false)

func _furniture_teacher(s: float, dz: float) -> void:
    var wood := _mat("wood", Color(0.35, 0.22, 0.12), 0.7)
    _box(world, Vector3(s * 8.0, 0.4, dz), Vector3(2.4, 0.8, 1.2), wood, true, LAYER_PROP)
    _box(world, Vector3(s * 10.5, 1.0, dz - 2.5), Vector3(0.8, 2.0, 1.6), wood, true, LAYER_PROP)
    _box(world, Vector3(s * 10.5, 1.0, dz + 2.5), Vector3(0.8, 2.0, 1.6), wood, true, LAYER_PROP)

func _lockers() -> void:
    var cols := [Color(0.12, 0.25, 0.2), Color(0.2, 0.25, 0.35), Color(0.4, 0.2, 0.12)]
    var left := [-6, -7, -8, -9, -15, -16, -17, -18, -22, -23, -24, -25, -33, -34, -35, -52, -53, -54, -55, -56]
    var right := [-6, -7, -8, -9, -10, -11, -12, -13, -14, -30, -31, -32, -33, -45, -46, -47, -48, -52, -53, -54, -55, -56]
    var i := 0
    for z in left:
        var m := _mat("locker%d" % (i % 3), cols[i % 3], 0.45, 0.4)
        _box(world, Vector3(-2.72, 0.95, float(z)), Vector3(0.5, 1.9, 0.95), m, true, LAYER_PROP)
        i += 1
    for z in right:
        var m2 := _mat("locker%d" % (i % 3), cols[i % 3], 0.45, 0.4)
        _box(world, Vector3(2.72, 0.95, float(z)), Vector3(0.5, 1.9, 0.95), m2, true, LAYER_PROP)
        i += 1

func _windows() -> void:
    var wm := _mat("window", Color(0.45, 0.55, 0.9), 0.3, 0.0, 1.6, false)
    var zs := [-5.0, -14.0, -26.0, -36.0, -45.0, -56.0]
    for i in zs.size():
        var side := -1.0 if i % 2 == 0 else 1.0
        var z: float = zs[i]
        _box(world, Vector3(side * 2.97, 2.5, z), Vector3(0.06, 0.6, 1.5), wm, false)
        _lamp(Vector3(side * 2.2, 2.4, z), Color(0.5, 0.6, 1.0), 0.6, 5.0, false)

func _corridor_lamps() -> void:
    var fix := _mat("lampfix", Color(0.9, 0.95, 1.0), 0.3, 0.0, 2.5, false)
    for i in 7:
        var z := -4.0 - 9.0 * i
        _box(world, Vector3(0, H - 0.05, z), Vector3(0.4, 0.06, 1.2), fix, false)
        var e := 1.2
        if i == 3:
            e = 0.0
        _lamp(Vector3(0, H - 0.3, z), Color(0.85, 0.95, 1.0), e, 7.5, i == 1 or i == 4 or i == 5)

func _final_door() -> void:
    var frame_m := _mat("frame", Color(0.1, 0.1, 0.12), 0.5, 0.6)
    var door_m := _mat("door", Color(0.3, 0.05, 0.05), 0.5, 0.5)
    var sky := _mat("sky", Color(0.7, 0.85, 1.0), 0.5, 0.0, 3.0, false)
    _box(world, Vector3(0, 1.2, -LEN + 0.04), Vector3(1.8, 2.4, 0.05), sky, false)
    _box(world, Vector3(-1.0, 1.25, -LEN + 0.15), Vector3(0.2, 2.5, 0.3), frame_m)
    _box(world, Vector3(1.0, 1.25, -LEN + 0.15), Vector3(0.2, 2.5, 0.3), frame_m)
    _box(world, Vector3(0, 2.55, -LEN + 0.15), Vector3(2.2, 0.2, 0.3), frame_m)
    door_node = _box(world, Vector3(0, 1.2, -LEN + 0.15), Vector3(1.8, 2.4, 0.12), door_m)
    _label3d("ATAP", Vector3(0, 2.95, -LEN + 0.3), 0.0, 64, Color(0.9, 0.2, 0.2), 0.006)
    door_light = OmniLight3D.new()
    door_light.position = Vector3(0, 1.5, -LEN + 1.2)
    door_light.light_color = Color(0.6, 0.8, 1.0)
    door_light.light_energy = 0.0
    door_light.omni_range = 7.0
    world.add_child(door_light)
    interactables.append({"node": door_node, "pos": Vector3(0, 1.2, -LEN + 0.8), "kind": "door", "id": 0, "text": "Buka pintu atap", "done": false})

func _note(pos: Vector3, id: int) -> void:
    var holder := Node3D.new()
    holder.position = pos
    world.add_child(holder)
    var paper := MeshInstance3D.new()
    var bm := BoxMesh.new()
    bm.size = Vector3(0.28, 0.01, 0.38)
    paper.mesh = bm
    paper.material_override = _mat("paper", Color(1.0, 0.9, 0.55), 0.6, 0.0, 1.8, false)
    paper.rotation_degrees.y = 25.0
    holder.add_child(paper)
    var l := OmniLight3D.new()
    l.light_color = Color(1.0, 0.85, 0.4)
    l.light_energy = 0.9
    l.omni_range = 3.0
    l.position = Vector3(0, 0.3, 0)
    holder.add_child(l)
    interactables.append({"node": holder, "pos": pos, "kind": "note", "id": id, "text": "Ambil catatan", "done": false})

func _poster(pos: Vector3, rot_y: float, title: String, lore: String) -> void:
    var pm := _mat("poster", Color(0.8, 0.75, 0.6), 0.9, 0.0, 0.0, false)
    var sx := 0.04
    _box(world, pos, Vector3(sx, 1.0, 0.75), pm, false)
    var dir := 1.0 if rot_y > 0.0 else -1.0
    _label3d(title, pos + Vector3(dir * 0.03, 0.3, 0.0), rot_y, 36, Color(0.15, 0.05, 0.05), 0.004)
    interactables.append({"node": world, "pos": Vector3(pos.x + dir * 0.9, 1.5, pos.z), "kind": "lore", "id": 0, "text": "Baca " + title.to_lower(), "lore": lore, "done": false})

# ---------------------------------------------------------------- lingkungan
func make_environment() -> void:
    env = Environment.new()
    env.background_mode = Environment.BG_COLOR
    env.background_color = Color(0.005, 0.006, 0.01)
    env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
    env.ambient_light_color = Color(0.16, 0.18, 0.26)
    env.ambient_light_energy = 0.5
    env.tonemap_mode = Environment.TONE_MAPPER_FILMIC
    env.fog_enabled = true
    env.fog_light_color = Color(0.03, 0.04, 0.05)
    env.fog_density = 0.02
    env.adjustment_enabled = true
    env.adjustment_saturation = 0.75
    env.adjustment_contrast = 1.08
    var we := WorldEnvironment.new()
    we.environment = env
    add_child(we)
    Settings.changed.connect(apply_env)
    apply_env()

func apply_env() -> void:
    if env == null:
        return
    env.glow_enabled = bool(Settings.data["glow"])
    env.glow_intensity = 0.7
    env.glow_bloom = 0.08
    env.ssao_enabled = bool(Settings.data["ssao"])
    env.ssao_radius = 1.5
    env.ssao_intensity = 2.0
    env.volumetric_fog_enabled = bool(Settings.data["vfog"])
    env.volumetric_fog_density = 0.035
    env.volumetric_fog_length = 35.0
    env.volumetric_fog_albedo = Color(0.5, 0.55, 0.6)
    env.adjustment_brightness = float(Settings.data["brightness"])
    var high := int(Settings.data["shadows"]) >= 2
    for l in lamps:
        var d: Dictionary = l
        var light: OmniLight3D = d["light"]
        if is_instance_valid(light):
            light.shadow_enabled = high

func _update_lamps(delta: float) -> void:
    _t += delta
    for l in lamps:
        var d: Dictionary = l
        var light: OmniLight3D = d["light"]
        if not is_instance_valid(light):
            continue
        var base: float = d["base"]
        var ph: float = d["ph"]
        var k := 1.0
        if d["flick"]:
            var f := sin(_t * 37.0 + ph) * sin(_t * 11.0 + ph * 1.7)
            k = 1.0 if f > -0.25 else 0.06
        light.light_energy = base * power * k
