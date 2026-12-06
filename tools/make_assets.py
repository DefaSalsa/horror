#!/usr/bin/env python3
"""Membuat semua aset game (tekstur PNG, suara WAV, model GLB) ke app/src/main/assets."""
import math, os, random, struct, wave, zlib, json
OUT = os.path.join(os.path.dirname(__file__), '..', 'app', 'src', 'main', 'assets')
os.makedirs(OUT, exist_ok=True)
random.seed(7)

# ---------------- TEKSTUR ----------------
def png(name, w, h, fn):
    rows = []
    for y in range(h):
        row = bytearray([0])
        for x in range(w):
            row += bytes(max(0, min(255, int(v))) for v in fn(x, y))
        rows.append(bytes(row))
    def ch(t, d):
        return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    data = b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) \
        + ch(b'IDAT', zlib.compress(b''.join(rows), 9)) + ch(b'IEND', b'')
    open(os.path.join(OUT, name), 'wb').write(data)

brick = {}
def wall(x, y):
    row = y // 16
    xo = x + (16 if row % 2 else 0)
    bx = (xo // 32, row)
    if bx not in brick:
        k = random.randint(-22, 22)
        brick[bx] = (150 + k, 108 + k, 88 + k)
    if y % 16 < 2 or xo % 32 < 2:
        n = random.randint(-8, 8)
        return (70 + n, 66 + n, 62 + n)
    r, g, b = brick[bx]
    n = random.randint(-14, 14)
    stain = 25 if (x // 24 + y // 40) % 5 == 0 else 0
    return (r + n - stain, g + n - stain, b + n - stain)
png('wall.png', 128, 128, wall)

def floor(x, y):
    if x % 64 < 2 or y % 64 < 2:
        return (25, 22, 20)
    light = ((x // 64) + (y // 64)) % 2 == 0
    base = 135 if light else 85
    n = random.randint(-12, 12)
    return (base + n, base - 12 + n, base - 25 + n)
png('floor.png', 128, 128, floor)

def ceil(x, y):
    n = random.randint(-10, 10)
    stain = 30 if math.sin(x * 0.2) * math.cos(y * 0.17) > 0.6 else 0
    return (120 + n - stain, 120 + n - stain, 125 + n - stain)
png('ceiling.png', 64, 64, ceil)

def wood(x, y):
    g = math.sin(y * 0.9 + math.sin(x * 0.15) * 2) * 14 + random.randint(-8, 8)
    return (175 + g, 112 + g * 0.7, 62 + g * 0.4)
png('wood.png', 64, 64, wood)

def road(x, y):
    n = random.randint(-9, 9)
    crack = -18 if (x * 3 + y * 5) % 47 == 0 else 0
    return (62 + n + crack, 62 + n + crack, 66 + n + crack)
png('road.png', 64, 64, road)

def grass(x, y):
    n = random.randint(-14, 14)
    blade = 18 if (x * 7 + y * 3) % 11 == 0 else 0
    return (38 + n // 2, 72 + n + blade, 34 + n // 2)
png('grass.png', 64, 64, grass)

# ---------------- SUARA ----------------
SR = 22050
TAU = 2 * math.pi
rs = [12345]
def rnd():
    rs[0] = (rs[0] * 1664525 + 1013904223) & 0xffffffff
    return ((rs[0] >> 8) & 0xFFFF) / 32768.0 - 1.0
def wav(name, samples):
    with wave.open(os.path.join(OUT, name), 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes(b''.join(struct.pack('<h', max(-32767, min(32767, int(s)))) for s in samples))

lp = 0.0; step = []
for i in range(2200):
    lp = lp * 0.9 + rnd() * 0.1
    step.append(lp * math.exp(-i / 500) * 26000)
wav('step.wav', step)

beat = [0.0] * 9000
for k in range(2):
    o = k * 4000
    for i in range(4500):
        if o + i < 9000:
            t = i / SR
            beat[o + i] = math.sin(TAU * 55 * t) * math.exp(-t * 18) * (20000 if k else 28000)
wav('beat.wav', beat)

wav('chime.wav', [(math.sin(TAU * 880 * (i / SR)) + 0.6 * math.sin(TAU * 1320 * (i / SR))) * math.exp(-(i / SR) * 6) * 12000 for i in range(8000)])

ph = 0.0; scare = []
for i in range(16000):
    t = i / SR; f = max(60, 520 - 600 * t)
    ph += TAU * f / SR
    saw = (ph % TAU) / math.pi - 1
    scare.append((rnd() * 0.6 + saw * 0.5) * math.exp(-t * 2.2) * 30000)
wav('scare.wav', scare)

drone = []
for i in range(SR * 4):
    t = i / SR
    trem = 0.7 + 0.3 * math.sin(TAU * 0.5 * t)
    drone.append((math.sin(TAU * 55 * t) * 0.5 + math.sin(TAU * 82 * t) * 0.3 + math.sin(TAU * 110 * t + 1) * 0.1) * trem * 9000)
wav('drone.wav', drone)

# ---------------- MODEL HANTU (GLB) ----------------
P, N, UV, C, IDX = [], [], [], [], []
def box(cx, cy, cz, sx, sy, sz, col):
    hx, hy, hz = sx / 2, sy / 2, sz / 2
    faces = [((1,0,0),[(hx,-hy,-hz),(hx,hy,-hz),(hx,hy,hz),(hx,-hy,hz)]),
             ((-1,0,0),[(-hx,-hy,hz),(-hx,hy,hz),(-hx,hy,-hz),(-hx,-hy,-hz)]),
             ((0,1,0),[(-hx,hy,-hz),(-hx,hy,hz),(hx,hy,hz),(hx,hy,-hz)]),
             ((0,-1,0),[(-hx,-hy,hz),(-hx,-hy,-hz),(hx,-hy,-hz),(hx,-hy,hz)]),
             ((0,0,1),[(hx,-hy,hz),(hx,hy,hz),(-hx,hy,hz),(-hx,-hy,hz)]),
             ((0,0,-1),[(-hx,-hy,-hz),(-hx,hy,-hz),(hx,hy,-hz),(hx,-hy,-hz)])]
    for n, vs in faces:
        b = len(P)
        for v in vs:
            P.append((cx + v[0], cy + v[1], cz + v[2])); N.append(n); UV.append((0, 0)); C.append(col)
        IDX.extend([b, b + 1, b + 2, b, b + 2, b + 3])
def sphere(cx, cy, cz, r, col, la=8, lo=12):
    b = len(P)
    for i in range(la + 1):
        th = math.pi * i / la
        for j in range(lo + 1):
            ph_ = TAU * j / lo
            n = (math.sin(th) * math.cos(ph_), math.cos(th), math.sin(th) * math.sin(ph_))
            P.append((cx + r * n[0], cy + r * n[1], cz + r * n[2])); N.append(n); UV.append((0, 0)); C.append(col)
    for i in range(la):
        for j in range(lo):
            a = b + i * (lo + 1) + j; c = a + lo + 1
            IDX.extend([a, c, a + 1, a + 1, c, c + 1])
box(0, 0.45, 0, 0.6, 0.9, 0.5, (40, 40, 45, 255))        # jubah
box(0, 1.3, 0, 0.45, 0.9, 0.28, (70, 70, 80, 255))       # badan
sphere(0, 1.95, 0, 0.22, (210, 210, 200, 255))           # kepala
box(0.35, 1.4, 0.3, 0.7, 0.1, 0.1, (200, 200, 190, 255)) # tangan kanan
box(0.35, 1.4, -0.3, 0.7, 0.1, 0.1, (200, 200, 190, 255))# tangan kiri

binb = b''
views = []
def add(data):
    global binb
    while len(binb) % 4: binb += b'\0'
    off = len(binb); binb += data
    views.append({"buffer": 0, "byteOffset": off, "byteLength": len(data)})
    return len(views) - 1
vp = add(b''.join(struct.pack('<3f', *p) for p in P))
vn = add(b''.join(struct.pack('<3f', *n) for n in N))
vt = add(b''.join(struct.pack('<2f', *u) for u in UV))
vc = add(b''.join(struct.pack('<4B', *c) for c in C))
vi = add(b''.join(struct.pack('<H', i) for i in IDX))
mn = [min(p[k] for p in P) for k in range(3)]; mx = [max(p[k] for p in P) for k in range(3)]
gltf = {
    "asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0}],
    "materials": [{"pbrMetallicRoughness": {"baseColorFactor": [1, 1, 1, 1], "metallicFactor": 0, "roughnessFactor": 1}}],
    "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2, "COLOR_0": 3}, "indices": 4, "material": 0}]}],
    "accessors": [
        {"bufferView": vp, "componentType": 5126, "count": len(P), "type": "VEC3", "min": mn, "max": mx},
        {"bufferView": vn, "componentType": 5126, "count": len(N), "type": "VEC3"},
        {"bufferView": vt, "componentType": 5126, "count": len(UV), "type": "VEC2"},
        {"bufferView": vc, "componentType": 5121, "normalized": True, "count": len(C), "type": "VEC4"},
        {"bufferView": vi, "componentType": 5123, "count": len(IDX), "type": "SCALAR"}],
    "bufferViews": views, "buffers": [{"byteLength": len(binb)}]}
js = json.dumps(gltf, separators=(',', ':')).encode()
while len(js) % 4: js += b' '
while len(binb) % 4: binb += b'\0'
total = 12 + 8 + len(js) + 8 + len(binb)
open(os.path.join(OUT, 'ghost.glb'), 'wb').write(
    struct.pack('<4sII', b'glTF', 2, total) + struct.pack('<I4s', len(js), b'JSON') + js +
    struct.pack('<I4s', len(binb), b'BIN\0') + binb)
print('selesai ->', os.path.abspath(OUT))
