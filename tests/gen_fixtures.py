# Membuat fixture PNG + hasil RGBA yang diharapkan (golden) dari Pillow. Jalankan: python3 tests/gen_fixtures.py
import os, random, struct
from PIL import Image
random.seed(7)
out = os.path.join(os.path.dirname(__file__), "data")
os.makedirs(out, exist_ok=True)

def save(name, img, golden=None, **kw):
    img.save(os.path.join(out, name + ".png"), **kw)
    # golden = hasil decoder Pillow atas file yang baru disimpan (referensi independen)
    g = golden if golden is not None else Image.open(os.path.join(out, name + ".png")).convert("RGBA").tobytes()
    open(os.path.join(out, name + ".rgba"), "wb").write(g)

def noise_rgba(w, h):
    return bytes(random.randrange(256) for _ in range(w * h * 4))

# RGBA dengan alpha acak, level kompresi berbeda (stored, fixed/dynamic huffman)
rgba = Image.frombytes("RGBA", (23, 17), noise_rgba(23, 17))
save("rgba_l0", rgba, compress_level=0)
save("rgba_l1", rgba, compress_level=1)
save("rgba_l9", rgba, compress_level=9)
# RGB gradien + derau (memicu berbagai filter)
w, h = 160, 120
px = bytearray()
for y in range(h):
    for x in range(w):
        px += bytes(((x * 255) // w, (y * 255) // h, (x ^ y) & 255 if (x + y) % 7 else random.randrange(256)))
save("rgb_big", Image.frombytes("RGB", (w, h), bytes(px)), compress_level=9)
save("gray8", Image.frombytes("L", (31, 9), bytes(random.randrange(256) for _ in range(31 * 9))))
save("graya", Image.frombytes("LA", (12, 12), bytes(random.randrange(256) for _ in range(12 * 12 * 2))))
# Palet 8-bit dengan transparansi (tRNS), dan palet 4-bit
pal = Image.new("P", (10, 10)); pal.putpalette([c for i in range(16) for c in (i * 16, 255 - i * 16, (i * 37) % 256)] + [0] * (768 - 48))
pal.putdata([(x * y) % 16 for y in range(10) for x in range(10)])
save("pal8_trns", pal, transparency=3)
save("pal4", pal, bits=4)
# 1-bit
one = Image.frombytes("1", (19, 7), bytes(random.choice([0, 255]) for _ in range(19 * 7))) if False else Image.new("1", (19, 7))
one.putdata([255 if (x * 3 + y) % 4 == 0 else 0 for y in range(7) for x in range(19)])
save("bw1", one, bits=1)
# 16-bit gray: golden = byte tinggi (sesuai decoder)
vals = [random.randrange(65536) for _ in range(8 * 5)]
g16 = Image.new("I;16", (8, 5)); g16.putdata(vals)
gold = b"".join(bytes((v >> 8, v >> 8, v >> 8, 255)) for v in vals)
save("gray16", g16, golden=gold)
# PNG interlaced (Adam7): dibuat ulang dari PNG non-interlaced di atas (piksel sama, jadi golden .rgba dipakai bersama)
import zlib

def chunks(data):
    pos = 8
    while pos < len(data):
        ln = struct.unpack(">I", data[pos:pos + 4])[0]
        yield data[pos + 4:pos + 8], data[pos + 8:pos + 8 + ln]
        pos += 12 + ln

def mk(t, b):
    return struct.pack(">I", len(b)) + t + b + struct.pack(">I", zlib.crc32(t + b) & 0xFFFFFFFF)

def paeth(a, b, c):
    p = a + b - c; pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    return a if pa <= pb and pa <= pc else (b if pb <= pc else c)

def unfilter_rows(raw, w, h, chans, depth):
    bpp = max(1, (chans * depth + 7) // 8); stride = (w * chans * depth + 7) // 8
    rows, prev = [], bytearray(stride)
    for y in range(h):
        f = raw[y * (stride + 1)]; line = bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a = line[i - bpp] if i >= bpp else 0; b = prev[i]; c = prev[i - bpp] if i >= bpp else 0
            line[i] = (line[i] + [0, a, b, (a + b) // 2, paeth(a, b, c)][f]) & 255
        rows.append(bytes(line)); prev = line
    return rows

def filter_row(f, cur, prev, bpp):
    out = bytearray(len(cur))
    for i in range(len(cur)):
        a = cur[i - bpp] if i >= bpp else 0; b = prev[i]; c = prev[i - bpp] if i >= bpp else 0
        out[i] = (cur[i] - [0, a, b, (a + b) // 2, paeth(a, b, c)][f]) & 255
    return bytes(out)

def get_bits(row, idx, n):  # n bit mulai dari bit idx
    v = 0
    for k in range(n):
        bit = idx + k; v = (v << 1) | ((row[bit >> 3] >> (7 - (bit & 7))) & 1)
    return v

def interlace(name, outname):
    data = open(os.path.join(out, name + ".png"), "rb").read()
    ch = list(chunks(data)); hdr = next(b for t, b in ch if t == b"IHDR")
    w, h, depth, ctype = struct.unpack(">IIBB", hdr[:10]); chans = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[ctype]
    raw = zlib.decompress(b"".join(b for t, b in ch if t == b"IDAT"))
    rows = unfilter_rows(raw, w, h, chans, depth); pb = chans * depth; bpp = max(1, (pb + 7) // 8)
    X0, Y0, DX, DY = [0, 4, 0, 2, 0, 1, 0], [0, 0, 4, 0, 2, 0, 1], [8, 8, 4, 4, 2, 2, 1], [8, 8, 8, 4, 4, 2, 2]
    stream = bytearray()
    for p in range(7):
        ys = list(range(Y0[p], h, DY[p])); xs = list(range(X0[p], w, DX[p]))
        if not ys or not xs: continue
        prev = bytearray((len(xs) * pb + 7) // 8)
        for n, y in enumerate(ys):
            line = bytearray(len(prev))
            for k, x in enumerate(xs):  # salin piksel (pb bit) ke posisi k
                v = get_bits(rows[y], x * pb, pb)
                for bit in range(pb):
                    if (v >> (pb - 1 - bit)) & 1: line[(k * pb + bit) >> 3] |= 1 << (7 - ((k * pb + bit) & 7))
            f = (p + n) % 5
            stream.append(f); stream += filter_row(f, bytes(line), bytes(prev), bpp); prev = line
    newhdr = hdr[:12] + b"\x01"
    png = b"\x89PNG\r\n\x1a\n" + mk(b"IHDR", newhdr)
    png += b"".join(mk(t, b) for t, b in ch if t in (b"PLTE", b"tRNS"))
    png += mk(b"IDAT", zlib.compress(bytes(stream), 9)) + mk(b"IEND", b"")
    open(os.path.join(out, outname + ".png"), "wb").write(png)
    open(os.path.join(out, outname + ".rgba"), "wb").write(open(os.path.join(out, name + ".rgba"), "rb").read())

for base in ["rgba_l9", "rgb_big", "gray8", "graya", "pal8_trns", "pal4", "bw1", "gray16"]:
    interlace(base, base + "_i")
# metode interlace tidak dikenal (2) -> harus ditolak
bad = bytearray(open(os.path.join(out, "gray8.png"), "rb").read()); bad[8 + 8 + 12] = 2
open(os.path.join(out, "interlaced.png"), "wb").write(bytes(bad))
print("OK", sorted(os.listdir(out)))

# ---- JPEG: file + golden RGBA dari decoder libjpeg (Pillow). Gambar dibuat halus agar beda upsampling (4:2:0) kecil ----
import math
def smooth(w, h):
    px = bytearray()
    for y in range(h):
        for x in range(w):
            px += bytes((int(127 + 120 * math.sin(x / 9.0)), int(127 + 120 * math.cos(y / 7.0)), int(127 + 120 * math.sin((x + y) / 13.0))))
    return Image.frombytes("RGB", (w, h), bytes(px))

def savej(name, img, **kw):
    p = os.path.join(out, name + ".jpg")
    img.save(p, **kw)
    open(os.path.join(out, name + ".jrgba"), "wb").write(Image.open(p).convert("RGBA").tobytes())

im = smooth(75, 53)  # ukuran tidak kelipatan 8/16
savej("jpg_444", im, quality=92, subsampling=0)
savej("jpg_420", im, quality=90, subsampling=2)
savej("jpg_422", im, quality=90, subsampling=1)
savej("jpg_gray", im.convert("L"), quality=90)
savej("jpg_prog_444", im, quality=90, subsampling=0, progressive=True)
savej("jpg_prog_420", im, quality=90, subsampling=2, progressive=True)
savej("jpg_prog_gray", im.convert("L"), quality=85, progressive=True)
savej("jpg_opt", im, quality=75, subsampling=0, optimize=True)
savej("jpg_noise_prog", Image.frombytes("RGB", (40, 33), bytes(random.randrange(256) for _ in range(40 * 33 * 3))), quality=95, subsampling=0, progressive=True)
try:
    savej("jpg_restart", im, quality=90, subsampling=0, restart_marker_blocks=3)
except Exception as e:
    print("restart tidak tersedia di Pillow:", e)
