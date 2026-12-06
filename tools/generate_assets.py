#!/usr/bin/env python3
"""Membuat aset (suara WAV + tekstur PNG) yang dulu dibuat lewat kode saat game berjalan.

Jalankan dari mana saja:  python3 tools/generate_assets.py
Butuh: numpy, scipy, Pillow. Hasil ada di assets/audio dan assets/textures.
File tidak perlu dibuat ulang kecuali ingin mengubah suara/teksturnya.
"""
import hashlib
import os
import wave

import numpy as np
from PIL import Image
from scipy.signal import lfilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
AUDIO = os.path.join(ROOT, "assets", "audio")
TEX = os.path.join(ROOT, "assets", "textures")
RATE = 22050
TAU = 2.0 * np.pi


# ------------------------------------------------------------------ audio
def tvec(secs):
    n = int(RATE * secs)
    return n, np.arange(n) / RATE


def noise(seed, n):
    return np.random.default_rng(seed).uniform(-1.0, 1.0, n)


def onepole(x, k):
    """y[i] = y[i-1] + k * (x[i] - y[i-1])  (sama dengan lerpf(lp, x, k) di GDScript)."""
    return lfilter([k], [1.0, -(1.0 - k)], x)


def drone():
    n, t = tvec(6.0)
    v = np.sin(TAU * 55.0 * t) * 0.30 + np.sin(TAU * 55.5 * t) * 0.22 + np.sin(TAU * 82.5 * t) * 0.10
    v += np.sin(TAU * 0.5 * t) * np.sin(TAU * 110.0 * t) * 0.06
    lp = onepole(noise(11, n), 0.015)
    return (v + lp * 0.5) * 0.55


def heartbeat():
    n, t = tvec(1.0)
    v = np.sin(TAU * 52.0 * t) * np.exp(-t * 14.0) * 0.9
    t2 = t - 0.28
    m = t2 >= 0.0
    v[m] += np.sin(TAU * 46.0 * t2[m]) * np.exp(-t2[m] * 16.0) * 0.7
    return v


def whisper():
    n, t = tvec(3.0)
    a = onepole(noise(5, n), 0.25)
    b = onepole(a, 0.06)
    env = 0.5 + 0.5 * np.sin(TAU * 0.667 * t)
    return (a - b) * env * 0.9


def scare():
    n, t = tvec(1.4)
    env = np.exp(-t * 2.6)
    v = noise(3, n) * 0.6 + np.sin(TAU * (180.0 + 500.0 * t) * t) * 0.35 + np.sin(TAU * 233.0 * t) * 0.2
    return v * env


def pickup():
    n, t = tvec(0.6)
    env = np.exp(-t * 6.0)
    return (np.sin(TAU * 660.0 * t) * 0.4 + np.sin(TAU * 990.0 * t) * 0.25) * env


def creak():
    n, t = tvec(1.4)
    f = 95.0 + 45.0 * np.sin(TAU * 5.0 * t) - 30.0 * t
    phase = np.cumsum(f / RATE)
    env = np.sin(np.pi * t / 1.4)
    return (np.mod(phase, 1.0) * 2.0 - 1.0) * 0.25 * env


def door():
    n, t = tvec(1.8)
    lp = onepole(noise(9, n), 0.05)
    env = np.sin(np.pi * t / 1.8)
    return (np.sin(TAU * 38.0 * t) * 0.5 + lp * 0.7) * env


def step():
    n, t = tvec(0.2)
    return np.sin(TAU * 70.0 * t) * np.exp(-t * 28.0) * 0.8 + noise(21, n) * np.exp(-t * 60.0) * 0.2


def click():
    n, t = tvec(0.06)
    return noise(2, n) * np.exp(-t * 90.0) * 0.6


SOUNDS = {
    "drone": drone, "heartbeat": heartbeat, "whisper": whisper, "scare": scare,
    "pickup": pickup, "creak": creak, "door": door, "step": step, "click": click,
}


def write_wav(name, samples):
    pcm = (np.clip(samples, -1.0, 1.0) * 32000.0).astype("<i2")  # potong ke nol, seperti int() di GDScript
    path = os.path.join(AUDIO, name + ".wav")
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(pcm.tobytes())
    return path


# ---------------------------------------------------------------- tekstur
def fade(t):
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0)


def tileable_perlin(size, cells, rng):
    """Noise gradien yang bisa diulang mulus (tiling) tiap `cells` sel."""
    g = rng.normal(size=(cells, cells, 2))
    g /= np.linalg.norm(g, axis=2, keepdims=True)
    c = np.arange(size) / size * cells
    i0 = np.floor(c).astype(int)
    f = c - i0
    i0 %= cells
    i1 = (i0 + 1) % cells
    u = fade(f)

    def dot(ix, iy, dx, dy):
        gg = g[iy[:, None], ix[None, :]]
        return gg[..., 0] * dx[None, :] + gg[..., 1] * dy[:, None]

    n00 = dot(i0, i0, f, f)
    n10 = dot(i1, i0, f - 1.0, f)
    n01 = dot(i0, i1, f, f - 1.0)
    n11 = dot(i1, i1, f - 1.0, f - 1.0)
    nx0 = n00 + u[None, :] * (n10 - n00)
    nx1 = n01 + u[None, :] * (n11 - n01)
    return nx0 + u[:, None] * (nx1 - nx0)


def grime_height(size=512):
    rng = np.random.default_rng(1337)
    h = np.zeros((size, size))
    amp, cells = 1.0, 15  # 0.03 * 512 ~ 15 sel dasar, 4 oktaf
    for _ in range(4):
        h += tileable_perlin(size, cells, rng) * amp
        amp *= 0.5
        cells *= 2
    # NoiseTexture2D di Godot menormalkan ke [0,1] dengan sebaran sempit di sekitar 0.5
    return np.clip(0.5 + (h - h.mean()) / h.std() * 0.16, 0.0, 1.0)


def write_textures():
    h = grime_height()
    # color ramp lama: abu 0.45 di nilai 0.3 -> putih di nilai 0.8
    k = np.clip((h - 0.3) / 0.5, 0.0, 1.0)
    grey = 0.45 + (1.0 - 0.45) * k
    img = (np.stack([grey] * 3, axis=2) * 255.0 + 0.5).astype(np.uint8)
    Image.fromarray(img, "RGB").save(os.path.join(TEX, "grime_albedo.png"), optimize=True)

    # normal map dari tinggi (selisih piksel tetangga, tepi diulang)
    s = 20.0
    dx = (np.roll(h, -1, axis=1) - np.roll(h, 1, axis=1)) * 0.5 * s
    dy = (np.roll(h, -1, axis=0) - np.roll(h, 1, axis=0)) * 0.5 * s
    nrm = np.stack([-dx, -dy, np.ones_like(h)], axis=2)
    nrm /= np.linalg.norm(nrm, axis=2, keepdims=True)
    img = ((nrm * 0.5 + 0.5) * 255.0 + 0.5).astype(np.uint8)
    Image.fromarray(img, "RGB").save(os.path.join(TEX, "grime_normal.png"), optimize=True)

    # vinyet merah radial (dulu GradientTexture2D 128x128)
    n = 128
    c = np.arange(n) / (n - 1)
    xx, yy = np.meshgrid(c, c)
    r = np.clip(np.hypot(xx - 0.5, yy - 0.5) / 0.5, 0.0, 1.0)
    k = np.clip((r - 0.55) / 0.45, 0.0, 1.0)
    rgba = np.zeros((n, n, 4))
    rgba[..., 0] = 0.6 + (0.55 - 0.6) * k
    rgba[..., 3] = 0.9 * k
    Image.fromarray((rgba * 255.0 + 0.5).astype(np.uint8), "RGBA").save(os.path.join(TEX, "vignette.png"), optimize=True)


def write_import(png, normal):
    """File .import supaya tekstur 3D dikompres VRAM + punya mipmap (Godot tidak mendeteksi
    pemakaian 3D untuk tekstur yang dimuat lewat kode)."""
    src = "res://assets/textures/%s" % png
    md5 = hashlib.md5(src.encode()).hexdigest()
    dest = "res://.godot/imported/%s-%s.ctex" % (png, md5)
    txt = f'''[remap]

importer="texture"
type="CompressedTexture2D"
path="{dest}"
metadata={{
"vram_texture": true
}}

[deps]

source_file="{src}"
dest_files=["{dest}"]

[params]

compress/mode=2
compress/high_quality=false
compress/lossy_quality=0.7
compress/hdr_compression=1
compress/normal_map={1 if normal else 0}
compress/channel_pack=0
mipmaps/generate=true
mipmaps/limit=-1
roughness/mode=0
roughness/src_normal=""
process/fix_alpha_border=true
process/premult_alpha=false
process/normal_map_invert_y=false
process/hdr_as_srgb=false
process/hdr_clamp_exposure=false
process/size_limit=0
detect_3d/compress_to=1
'''
    with open(os.path.join(TEX, png + ".import"), "w", newline="\n") as f:
        f.write(txt)


if __name__ == "__main__":
    os.makedirs(AUDIO, exist_ok=True)
    os.makedirs(TEX, exist_ok=True)
    for name, fn in SOUNDS.items():
        print("wav", write_wav(name, fn()))
    write_textures()
    write_import("grime_albedo.png", False)
    write_import("grime_normal.png", True)
    print("selesai")
