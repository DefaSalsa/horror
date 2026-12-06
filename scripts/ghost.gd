extends CharacterBody3D
## Hantu "Arif": mengejar pemain, melambat saat disorot senter.

const SfxS = preload("res://scripts/sfx.gd")

signal caught

var target = null
var rooms: Array = []
var active := false
var frozen := false
var speed := 2.2
var tele_interval := 9.0

var _tele_t := 0.0
var _body: Node3D
var _t := 0.0
var _whisper: AudioStreamPlayer3D

func _m(c: Color, e: float = 0.0, a: float = 1.0) -> StandardMaterial3D:
    var m := StandardMaterial3D.new()
    m.albedo_color = Color(c.r, c.g, c.b, a)
    if a < 1.0:
        m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
    if e > 0.0:
        m.emission_enabled = true
        m.emission = c
        m.emission_energy_multiplier = e
    m.roughness = 0.7
    return m

func _part(mesh: Mesh, mat: Material, pos: Vector3) -> MeshInstance3D:
    var mi := MeshInstance3D.new()
    mi.mesh = mesh
    mi.material_override = mat
    mi.position = pos
    _body.add_child(mi)
    return mi

func _ready() -> void:
    collision_layer = 2
    collision_mask = 1
    var cs := CollisionShape3D.new()
    var cap := CapsuleShape3D.new()
    cap.radius = 0.32
    cap.height = 1.8
    cs.shape = cap
    cs.position.y = 0.9
    add_child(cs)

    _body = Node3D.new()
    add_child(_body)
    # celana
    var legs := CylinderMesh.new()
    legs.top_radius = 0.2
    legs.bottom_radius = 0.22
    legs.height = 0.8
    _part(legs, _m(Color(0.25, 0.25, 0.3), 0.0, 0.95), Vector3(0, 0.45, 0))
    # kemeja putih seragam
    var torso := CylinderMesh.new()
    torso.top_radius = 0.2
    torso.bottom_radius = 0.24
    torso.height = 0.7
    _part(torso, _m(Color(0.85, 0.87, 0.9), 0.15, 0.92), Vector3(0, 1.15, 0))
    # kepala
    var head := SphereMesh.new()
    head.radius = 0.18
    head.height = 0.36
    _part(head, _m(Color(0.68, 0.74, 0.7), 0.05, 0.95), Vector3(0, 1.72, 0))
    # rambut acak-acakan
    var hair := SphereMesh.new()
    hair.radius = 0.2
    hair.height = 0.26
    _part(hair, _m(Color(0.03, 0.03, 0.03)), Vector3(0, 1.84, 0.04))
    # mata merah menyala
    var eye := SphereMesh.new()
    eye.radius = 0.03
    eye.height = 0.06
    var em := _m(Color(1.0, 0.05, 0.05), 6.0)
    _part(eye, em, Vector3(-0.07, 1.74, -0.16))
    _part(eye, em, Vector3(0.07, 1.74, -0.16))
    # mulut
    var mouth := BoxMesh.new()
    mouth.size = Vector3(0.1, 0.03, 0.02)
    _part(mouth, _m(Color(0.02, 0.0, 0.0)), Vector3(0, 1.65, -0.17))
    # tangan terjulur
    var arm := CapsuleMesh.new()
    arm.radius = 0.05
    arm.height = 0.7
    var a1 := _part(arm, _m(Color(0.68, 0.74, 0.7)), Vector3(-0.27, 1.3, -0.3))
    a1.rotation_degrees.x = 80.0
    var a2 := _part(arm, _m(Color(0.68, 0.74, 0.7)), Vector3(0.27, 1.3, -0.3))
    a2.rotation_degrees.x = 80.0

    var l := OmniLight3D.new()
    l.light_color = Color(0.9, 0.1, 0.1)
    l.light_energy = 0.6
    l.omni_range = 4.0
    l.position = Vector3(0, 1.5, 0)
    add_child(l)

    _whisper = AudioStreamPlayer3D.new()
    _whisper.stream = SfxS.whisper()
    _whisper.unit_size = 6.0
    _whisper.max_distance = 30.0
    _whisper.volume_db = 0.0
    add_child(_whisper)

func activate() -> void:
    active = true
    frozen = false
    _tele_t = 0.0
    if not _whisper.playing:
        _whisper.play()

func face_to(p: Vector3) -> void:
    var d := p - global_position
    d.y = 0.0
    if d.length() > 0.01:
        rotation.y = atan2(-d.x, -d.z)

func _room_of(p: Vector3) -> int:
    for i in rooms.size():
        var r: Dictionary = rooms[i]
        var s := float(r["side"])
        var rz: float = r["z"]
        if s * p.x > 3.4 and absf(p.z - rz) < 4.6:
            return i
    return -1

func _pick_dest(gp: Vector3, tp: Vector3) -> Vector3:
    var gr := _room_of(gp)
    var pr := _room_of(tp)
    if gr == pr:
        return tp
    if gr != -1:
        var r: Dictionary = rooms[gr]
        var s := float(r["side"])
        var rz: float = r["z"]
        if absf(gp.x) > 4.6:
            return Vector3(s * 4.0, 0.0, rz)
        return Vector3(s * 2.0, 0.0, rz)
    if pr != -1:
        var r2: Dictionary = rooms[pr]
        var s2 := float(r2["side"])
        var rz2: float = r2["z"]
        if Vector2(gp.x - s2 * 2.0, gp.z - rz2).length() < 1.0 or absf(gp.x) > 2.5:
            return Vector3(s2 * 5.0, 0.0, rz2)
        return Vector3(s2 * 2.0, 0.0, rz2)
    return tp

func _physics_process(delta: float) -> void:
    _t += delta
    _body.position.y = sin(_t * 2.0) * 0.04
    if not active or frozen or target == null:
        return
    var gp := global_position
    var tp: Vector3 = target.global_position
    var eye_g := gp + Vector3(0, 1.4, 0)
    var eye_p := tp + Vector3(0, 1.4, 0)
    var q := PhysicsRayQueryParameters3D.create(eye_g, eye_p, 1)
    var los := get_world_3d().direct_space_state.intersect_ray(q).is_empty()
    var dest := tp
    if not los:
        dest = _pick_dest(gp, tp)
    var dir := dest - gp
    dir.y = 0.0
    var spd := speed
    if los and target.flash_on:
        var cam: Camera3D = target.cam
        var to_g := eye_g - cam.global_position
        if to_g.length() < 10.0 and (-cam.global_transform.basis.z).dot(to_g.normalized()) > 0.88:
            spd *= 0.35
    if dir.length() > 0.05:
        dir = dir.normalized()
        velocity = Vector3(dir.x * spd, -2.0, dir.z * spd)
        rotation.y = lerp_angle(rotation.y, atan2(-dir.x, -dir.z), minf(1.0, delta * 6.0))
    else:
        velocity = Vector3(0, -2.0, 0)
    move_and_slide()

    var flat := Vector2(gp.x - tp.x, gp.z - tp.z).length()
    if los and flat < 1.2:
        active = false
        caught.emit()
        return
    _tele_t += delta
    if _tele_t > tele_interval:
        _tele_t = 0.0
        if flat > 20.0 and absf(tp.x) < 3.0:
            var z := clampf(tp.z + (14.0 if randf() < 0.5 else -14.0), -58.0, -2.0)
            global_position = Vector3(0.0, 0.05, z)
