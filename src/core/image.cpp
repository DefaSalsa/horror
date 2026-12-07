#include "image.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>

namespace {

struct Bits {
    const uint8_t* p; size_t n, pos = 0; uint32_t buf = 0; int cnt = 0; bool err = false;
    int get(int need) {
        while (cnt < need) {
            if (pos >= n) { err = true; return 0; }
            buf |= (uint32_t)p[pos++] << cnt; cnt += 8;
        }
        int v = (int)(buf & ((1u << need) - 1)); buf >>= need; cnt -= need; return v;
    }
};

struct Huff { short count[16]; short symbol[288]; };

static void Build(Huff& h, const short* len, int n) {
    std::memset(h.count, 0, sizeof h.count);
    for (int i = 0; i < n; i++) h.count[len[i]]++;
    short offs[16]; offs[1] = 0;
    for (int i = 1; i < 15; i++) offs[i + 1] = (short)(offs[i] + h.count[i]);
    for (int i = 0; i < n; i++) if (len[i]) h.symbol[offs[len[i]]++] = (short)i;
}
static int Decode(Bits& b, const Huff& h) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len <= 15; len++) {
        code |= b.get(1);
        if (b.err) return -1;
        int count = h.count[len];
        if (code - count < first) return h.symbol[index + (code - first)];
        index += count; first += count; first <<= 1; code <<= 1;
    }
    return -1;
}

static const short kLBase[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
static const short kLExt[29]  = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
static const short kDBase[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
static const short kDExt[30]  = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};

static bool Codes(Bits& b, std::vector<uint8_t>& out, const Huff& lit, const Huff& dist, size_t limit) {
    for (;;) {
        int sym = Decode(b, lit);
        if (sym < 0) return false;
        if (sym < 256) { if (out.size() >= limit) return false; out.push_back((uint8_t)sym); }
        else if (sym == 256) return true;
        else {
            sym -= 257;
            if (sym >= 29) return false;
            int len = kLBase[sym] + b.get(kLExt[sym]);
            int ds = Decode(b, dist);
            if (ds < 0 || ds >= 30) return false;
            size_t d = (size_t)kDBase[ds] + (size_t)b.get(kDExt[ds]);
            if (b.err || d > out.size() || out.size() + len > limit) return false;
            for (int i = 0; i < len; i++) out.push_back(out[out.size() - d]);
        }
    }
}

static uint32_t Be32(const uint8_t* p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }

} // namespace

bool Inflate(const uint8_t* src, size_t n, std::vector<uint8_t>& out) {
    out.clear();
    if (n < 6 || (src[0] & 0x0F) != 8 || ((src[0] << 8) | src[1]) % 31 != 0 || (src[1] & 0x20)) return false;
    const size_t kLimit = 512u * 1024u * 1024u;
    Bits b{src + 2, n - 2};
    int last;
    do {
        last = b.get(1);
        int type = b.get(2);
        if (b.err) return false;
        if (type == 0) {
            b.buf = 0; b.cnt = 0; // buang bit sisa sampai batas byte
            if (b.pos + 4 > b.n) return false;
            unsigned len = b.p[b.pos] | (b.p[b.pos + 1] << 8), nlen = b.p[b.pos + 2] | (b.p[b.pos + 3] << 8);
            b.pos += 4;
            if ((len ^ 0xFFFF) != nlen || b.pos + len > b.n || out.size() + len > kLimit) return false;
            out.insert(out.end(), b.p + b.pos, b.p + b.pos + len);
            b.pos += len;
        } else if (type == 1) {
            static Huff lit, dist; static bool ready = false;
            if (!ready) {
                short l[288]; int i = 0;
                for (; i < 144; i++) l[i] = 8;
                for (; i < 256; i++) l[i] = 9;
                for (; i < 280; i++) l[i] = 7;
                for (; i < 288; i++) l[i] = 8;
                Build(lit, l, 288);
                short d[30]; for (int k = 0; k < 30; k++) d[k] = 5;
                Build(dist, d, 30);
                ready = true;
            }
            if (!Codes(b, out, lit, dist, kLimit)) return false;
        } else if (type == 2) {
            int nlen = b.get(5) + 257, ndist = b.get(5) + 1, ncode = b.get(4) + 4;
            if (b.err || nlen > 286 || ndist > 30) return false;
            static const short order[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
            short lengths[320] = {0};
            for (int i = 0; i < ncode; i++) lengths[order[i]] = (short)b.get(3);
            if (b.err) return false;
            Huff lencode; Build(lencode, lengths, 19);
            int idx = 0; short ll[320] = {0};
            while (idx < nlen + ndist) {
                int sym = Decode(b, lencode);
                if (sym < 0) return false;
                if (sym < 16) ll[idx++] = (short)sym;
                else {
                    int len = 0, rep;
                    if (sym == 16) { if (idx == 0) return false; len = ll[idx - 1]; rep = 3 + b.get(2); }
                    else if (sym == 17) rep = 3 + b.get(3);
                    else rep = 11 + b.get(7);
                    if (b.err || idx + rep > nlen + ndist) return false;
                    while (rep--) ll[idx++] = (short)len;
                }
            }
            if (ll[256] == 0) return false;
            Huff lit, dist; Build(lit, ll, nlen); Build(dist, ll + nlen, ndist);
            if (!Codes(b, out, lit, dist, kLimit)) return false;
        } else return false;
    } while (!last);
    return true;
}

bool DecodePNG(const uint8_t* d, size_t n, Image& out, std::string* err) {
    auto fail = [&](const char* m) { if (err) *err = m; return false; };
    static const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (n < 33 || std::memcmp(d, sig, 8) != 0) return fail("bukan file PNG");
    size_t pos = 8;
    uint32_t w = 0, h = 0; int depth = 0, ctype = 0, interlace = 0; bool haveHdr = false;
    std::vector<uint8_t> idat, pal, trns;
    while (pos + 12 <= n) {
        uint32_t len = Be32(d + pos); const uint8_t* type = d + pos + 4;
        if ((size_t)len > n - pos - 12) return fail("chunk PNG terpotong");
        const uint8_t* body = d + pos + 8;
        if (!std::memcmp(type, "IHDR", 4)) {
            if (len < 13) return fail("IHDR rusak");
            w = Be32(body); h = Be32(body + 4); depth = body[8]; ctype = body[9]; interlace = body[12]; haveHdr = true;
        } else if (!std::memcmp(type, "PLTE", 4)) pal.assign(body, body + len);
        else if (!std::memcmp(type, "tRNS", 4)) trns.assign(body, body + len);
        else if (!std::memcmp(type, "IDAT", 4)) idat.insert(idat.end(), body, body + len);
        else if (!std::memcmp(type, "IEND", 4)) break;
        pos += 12 + len;
    }
    if (!haveHdr) return fail("IHDR tidak ada");
    if (w == 0 || h == 0 || w > 16384 || h > 16384) return fail("ukuran gambar tidak valid");
    if (interlace > 1) return fail("metode interlace PNG tidak dikenal");
    int chans = ctype == 0 ? 1 : ctype == 2 ? 3 : ctype == 3 ? 1 : ctype == 4 ? 2 : ctype == 6 ? 4 : 0;
    if (!chans) return fail("tipe warna PNG tidak dikenal");
    bool okDepth = (depth == 1 || depth == 2 || depth == 4 || depth == 8 || depth == 16);
    if (ctype == 2 || ctype == 4 || ctype == 6) okDepth = depth == 8 || depth == 16;
    if (ctype == 3) okDepth = depth != 16;
    if (!okDepth) return fail("bit depth tidak valid");
    if (ctype == 3 && pal.empty()) return fail("palet tidak ada");

    std::vector<uint8_t> raw;
    if (!Inflate(idat.data(), idat.size(), raw)) return fail("data gambar rusak");
    size_t bpp = (size_t)(chans * depth + 7) / 8;
    size_t stride = ((size_t)w * chans * depth + 7) / 8;

    // Un-filter satu gambar (atau satu pass Adam7) berukuran pw x ph dari src ke dst (stride ps).
    auto unfilter = [&](const uint8_t* src, size_t pw, size_t ph, uint8_t* dst, size_t ps) -> bool {
        (void)pw;
        for (size_t y = 0; y < ph; y++) {
            const uint8_t* in = src + y * (ps + 1);
            uint8_t* cur = dst + y * ps;
            const uint8_t* up = y ? cur - ps : nullptr;
            int f = in[0];
            for (size_t i = 0; i < ps; i++) {
                int a = i >= bpp ? cur[i - bpp] : 0, b = up ? up[i] : 0, c = (up && i >= bpp) ? up[i - bpp] : 0, x = in[1 + i], v;
                switch (f) {
                    case 0: v = x; break;
                    case 1: v = x + a; break;
                    case 2: v = x + b; break;
                    case 3: v = x + ((a + b) >> 1); break;
                    case 4: { int p = a + b - c, pa = std::abs(p - a), pb = std::abs(p - b), pc = std::abs(p - c);
                              v = x + ((pa <= pb && pa <= pc) ? a : (pb <= pc ? b : c)); break; }
                    default: return false;
                }
                cur[i] = (uint8_t)v;
            }
        }
        return true;
    };

    std::vector<uint8_t> px(stride * h);
    if (!interlace) {
        if (raw.size() < (stride + 1) * h) return fail("data gambar terlalu pendek");
        if (!unfilter(raw.data(), w, h, px.data(), stride)) return fail("filter PNG tidak valid");
    } else {
        // Adam7: 7 pass; tiap pass difilter sendiri lalu pikselnya disebar ke posisi akhir.
        static const int X0[7] = {0, 4, 0, 2, 0, 1, 0}, Y0[7] = {0, 0, 4, 0, 2, 0, 1};
        static const int DX[7] = {8, 8, 4, 4, 2, 2, 1}, DY[7] = {8, 8, 8, 4, 4, 2, 2};
        size_t off = 0, pixBits = (size_t)chans * depth;
        for (int p = 0; p < 7; p++) {
            size_t pw = (w > (uint32_t)X0[p]) ? (w - X0[p] + DX[p] - 1) / DX[p] : 0;
            size_t ph = (h > (uint32_t)Y0[p]) ? (h - Y0[p] + DY[p] - 1) / DY[p] : 0;
            if (!pw || !ph) continue;
            size_t ps = (pw * pixBits + 7) / 8;
            if (raw.size() - off < (ps + 1) * ph) return fail("data gambar terlalu pendek");
            std::vector<uint8_t> sub(ps * ph);
            if (!unfilter(raw.data() + off, pw, ph, sub.data(), ps)) return fail("filter PNG tidak valid");
            off += (ps + 1) * ph;
            for (size_t sy = 0; sy < ph; sy++) {
                const uint8_t* srow = sub.data() + sy * ps;
                uint8_t* drow = px.data() + (size_t)(Y0[p] + sy * DY[p]) * stride;
                for (size_t sx = 0; sx < pw; sx++) {
                    size_t dx = (size_t)X0[p] + sx * DX[p];
                    if (pixBits % 8 == 0) std::memcpy(drow + dx * (pixBits / 8), srow + sx * (pixBits / 8), pixBits / 8);
                    else { // piksel < 1 byte (bit depth 1/2/4, 1 kanal): salin per bit
                        for (size_t k = 0; k < pixBits; k++) {
                            size_t sb = sx * pixBits + k, db = dx * pixBits + k;
                            int bit = (srow[sb >> 3] >> (7 - (sb & 7))) & 1;
                            drow[db >> 3] = (uint8_t)((drow[db >> 3] & ~(1 << (7 - (db & 7)))) | (bit << (7 - (db & 7))));
                        }
                    }
                }
            }
        }
    }

    out.w = (int)w; out.h = (int)h; out.rgba.assign((size_t)w * h * 4, 255);
    auto sample = [&](const uint8_t* row, size_t idx) -> int { // idx = indeks sampel dalam baris
        if (depth == 8) return row[idx];
        if (depth == 16) return (row[idx * 2] << 8) | row[idx * 2 + 1];
        size_t bit = idx * depth; int sh = 8 - depth - (int)(bit & 7);
        return (row[bit >> 3] >> sh) & ((1 << depth) - 1);
    };
    int maxv = (1 << depth) - 1;
    auto to8 = [&](int v) -> uint8_t { return depth == 8 ? (uint8_t)v : depth == 16 ? (uint8_t)(v >> 8) : (uint8_t)(v * 255 / maxv); };
    int trGray = -1, trR = -1, trG = -1, trB = -1;
    if (ctype == 0 && trns.size() >= 2) trGray = (trns[0] << 8) | trns[1];
    if (ctype == 2 && trns.size() >= 6) { trR = (trns[0] << 8) | trns[1]; trG = (trns[2] << 8) | trns[3]; trB = (trns[4] << 8) | trns[5]; }
    for (uint32_t y = 0; y < h; y++) {
        const uint8_t* row = px.data() + (size_t)y * stride;
        uint8_t* o = out.rgba.data() + (size_t)y * w * 4;
        for (uint32_t x = 0; x < w; x++, o += 4) {
            if (ctype == 0) { int g = sample(row, x); o[0] = o[1] = o[2] = to8(g); if (g == trGray) o[3] = 0; }
            else if (ctype == 2) {
                int r = sample(row, x * 3), g = sample(row, x * 3 + 1), b = sample(row, x * 3 + 2);
                o[0] = to8(r); o[1] = to8(g); o[2] = to8(b); if (r == trR && g == trG && b == trB) o[3] = 0;
            } else if (ctype == 3) {
                size_t pi = (size_t)sample(row, x);
                if (pi * 3 + 2 >= pal.size()) return fail("indeks palet di luar jangkauan");
                o[0] = pal[pi * 3]; o[1] = pal[pi * 3 + 1]; o[2] = pal[pi * 3 + 2]; if (pi < trns.size()) o[3] = trns[pi];
            } else if (ctype == 4) { o[0] = o[1] = o[2] = to8(sample(row, x * 2)); o[3] = to8(sample(row, x * 2 + 1)); }
            else { o[0] = to8(sample(row, x * 4)); o[1] = to8(sample(row, x * 4 + 1)); o[2] = to8(sample(row, x * 4 + 2)); o[3] = to8(sample(row, x * 4 + 3)); }
        }
    }
    return true;
}

bool LoadPNGFile(const char* path, Image& out, std::string* err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { if (err) *err = "file tidak bisa dibuka"; return false; }
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return DecodePNG(data.data(), data.size(), out, err);
}

// ======================= JPEG =======================
#include <cmath>
#include <fstream>
#include <iterator>
#include <algorithm>

namespace {
const int kZig[80] = {0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
                      35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63,
                      63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63}; // padding agar indeks rusak tidak keluar batas

struct JHuff {
    bool ok = false;
    int mincode[17] = {}, maxcode[18] = {}, valptr[17] = {};
    uint8_t vals[256] = {};
};
struct JComp {
    int id = 0, h = 1, v = 1, tq = 0, bw = 0, bh = 0; // bw/bh = jumlah blok (sudah dibulatkan ke MCU)
    int td = 0, ta = 0, pred = 0;
    std::vector<int16_t> coef;
};
struct JBits {
    const uint8_t* d; size_t n, pos; uint32_t buf = 0; int cnt = 0; bool marker = false;
    JBits(const uint8_t* dd, size_t nn, size_t p) : d(dd), n(nn), pos(p) {}
    void fill() {
        while (cnt <= 24) {
            uint32_t b = 0;
            if (!marker && pos < n) {
                b = d[pos];
                if (b == 0xFF) {
                    if (pos + 1 < n && d[pos + 1] == 0) pos += 2;
                    else { marker = true; b = 0; }
                } else pos++;
            } else marker = true;
            buf |= b << (24 - cnt); cnt += 8;
        }
    }
    int bit() { if (cnt < 1) fill(); int r = (int)(buf >> 31); buf <<= 1; cnt--; return r; }
    int bits(int k) { int r = 0; while (k-- > 0) r = (r << 1) | bit(); return r; }
    void reset() { buf = 0; cnt = 0; }
};
int Extend(int v, int t) { return t == 0 ? 0 : (v < (1 << (t - 1)) ? v - (1 << t) + 1 : v); }
int HuffDecode(JBits& b, const JHuff& h) {
    int code = 0;
    for (int l = 1; l <= 16; l++) {
        code = (code << 1) | b.bit();
        if (h.maxcode[l] >= 0 && code <= h.maxcode[l] && code >= h.mincode[l]) return h.vals[(h.valptr[l] + code - h.mincode[l]) & 255];
    }
    return 0; // kode tidak valid pada data rusak
}
void BuildHuff(JHuff& h, const uint8_t counts[16], const uint8_t* syms, int total) {
    int code = 0, k = 0;
    for (int l = 1; l <= 16; l++) {
        h.valptr[l] = k; h.mincode[l] = code;
        k += counts[l - 1]; code += counts[l - 1];
        h.maxcode[l] = counts[l - 1] ? code - 1 : -1;
        code <<= 1;
    }
    for (int i = 0; i < total && i < 256; i++) h.vals[i] = syms[i];
    h.ok = true;
}
} // namespace

bool DecodeJPEG(const uint8_t* d, size_t n, Image& out, std::string* err) {
    auto fail = [&](const char* m) { if (err) *err = m; return false; };
    if (n < 4 || d[0] != 0xFF || d[1] != 0xD8) return fail("bukan file JPEG");
    uint16_t qt[4][64] = {}; bool haveQ[4] = {};
    JHuff dcT[4], acT[4];
    std::vector<JComp> comps;
    int W = 0, H = 0, hmax = 1, vmax = 1, mcusX = 0, mcusY = 0, ri = 0, adobe = -1;
    bool prog = false, haveFrame = false;
    size_t pos = 2;
    while (pos + 4 <= n) {
        if (d[pos] != 0xFF) { pos++; continue; }
        int m = d[pos + 1];
        if (m == 0xFF) { pos++; continue; }
        if (m == 0 || m == 0x01 || (m >= 0xD0 && m <= 0xD7)) { pos += 2; continue; }
        if (m == 0xD9) break;
        size_t len = ((size_t)d[pos + 2] << 8) | d[pos + 3];
        if (len < 2 || pos + 2 + len > n) return fail("segmen JPEG terpotong");
        const uint8_t* p = d + pos + 4; size_t L = len - 2;
        if (m == 0xDB) {
            size_t i = 0;
            while (i < L) {
                int pq = p[i] >> 4, tq = p[i] & 15; i++;
                if (tq > 3) return fail("tabel kuantisasi tidak valid");
                size_t need = pq ? 128 : 64;
                if (i + need > L) return fail("DQT terpotong");
                for (int k = 0; k < 64; k++) { qt[tq][kZig[k]] = pq ? (uint16_t)((p[i + k * 2] << 8) | p[i + k * 2 + 1]) : p[i + k]; }
                haveQ[tq] = true; i += need;
            }
        } else if (m == 0xC4) {
            size_t i = 0;
            while (i + 17 <= L) {
                int tc = p[i] >> 4, th = p[i] & 15; i++;
                if (tc > 1 || th > 3) return fail("tabel Huffman tidak valid");
                int total = 0; for (int k = 0; k < 16; k++) total += p[i + k];
                if (total > 256 || i + 16 + (size_t)total > L) return fail("DHT terpotong");
                BuildHuff(tc ? acT[th] : dcT[th], p + i, p + i + 16, total);
                i += 16 + (size_t)total;
            }
        } else if (m == 0xDD) { if (L >= 2) ri = (p[0] << 8) | p[1]; }
        else if (m == 0xEE) { if (L >= 12 && memcmp(p, "Adobe", 5) == 0) adobe = p[11]; }
        else if (m == 0xC0 || m == 0xC1 || m == 0xC2) {
            if (haveFrame) return fail("JPEG multi-frame tidak didukung");
            if (L < 6) return fail("SOF terpotong");
            if (p[0] != 8) return fail("JPEG hanya 8-bit yang didukung");
            H = (p[1] << 8) | p[2]; W = (p[3] << 8) | p[4]; int nc = p[5];
            if (W <= 0 || H <= 0 || (size_t)W * (size_t)H > 100000000ull) return fail("ukuran JPEG tidak valid atau terlalu besar");
            if (nc == 4) return fail("JPEG CMYK tidak didukung");
            if (nc != 1 && nc != 3) return fail("jumlah komponen JPEG tidak didukung");
            if (L < 6 + (size_t)nc * 3) return fail("SOF terpotong");
            comps.assign((size_t)nc, JComp());
            for (int c = 0; c < nc; c++) {
                JComp& cc = comps[(size_t)c];
                cc.id = p[6 + c * 3]; cc.h = p[7 + c * 3] >> 4; cc.v = p[7 + c * 3] & 15; cc.tq = p[8 + c * 3];
                if (cc.h < 1 || cc.h > 4 || cc.v < 1 || cc.v > 4 || cc.tq > 3) return fail("parameter komponen JPEG tidak valid");
                hmax = std::max(hmax, cc.h); vmax = std::max(vmax, cc.v);
            }
            mcusX = (W + 8 * hmax - 1) / (8 * hmax); mcusY = (H + 8 * vmax - 1) / (8 * vmax);
            for (JComp& cc : comps) {
                cc.bw = mcusX * cc.h; cc.bh = mcusY * cc.v;
                cc.coef.assign((size_t)cc.bw * (size_t)cc.bh * 64, 0);
            }
            prog = (m == 0xC2); haveFrame = true;
        } else if ((m >= 0xC3 && m <= 0xCF) && m != 0xC4 && m != 0xC8 && m != 0xCC) {
            return fail("jenis JPEG tidak didukung (lossless/arithmetic)");
        } else if (m == 0xDA) {
            if (!haveFrame) return fail("SOS sebelum SOF");
            if (L < 1) return fail("SOS terpotong");
            int ns = p[0];
            if (ns < 1 || ns > (int)comps.size() || L < (size_t)(1 + ns * 2 + 3)) return fail("header SOS tidak valid");
            std::vector<int> sc;
            for (int i = 0; i < ns; i++) {
                int cid = p[1 + i * 2], tbl = p[2 + i * 2], ci = -1;
                for (size_t k = 0; k < comps.size(); k++) if (comps[k].id == cid) ci = (int)k;
                if (ci < 0) return fail("komponen SOS tidak dikenal");
                comps[(size_t)ci].td = (tbl >> 4) & 3; comps[(size_t)ci].ta = tbl & 3;
                sc.push_back(ci);
            }
            int ss = p[1 + ns * 2], se = p[2 + ns * 2], ah = p[3 + ns * 2] >> 4, al = p[3 + ns * 2] & 15;
            if (!prog) { ss = 0; se = 63; ah = al = 0; }
            if (ss > se || se > 63 || al > 13) return fail("parameter scan JPEG tidak valid");
            if (prog && ss == 0 && se != 0) return fail("scan progressive tidak valid");
            if (prog && ss > 0 && ns != 1) return fail("scan AC progressive harus satu komponen");

            JBits br(d, n, pos + 2 + len);
            int eobrun = 0;
            for (int ci : sc) comps[(size_t)ci].pred = 0;
            auto block = [&](JComp& c, int row, int col) {
                if (row >= c.bh || col >= c.bw) return;
                int16_t* blk = &c.coef[((size_t)row * (size_t)c.bw + (size_t)col) * 64];
                if (!prog) {
                    const JHuff& dh = dcT[c.td]; const JHuff& ah2 = acT[c.ta];
                    int t = HuffDecode(br, dh); t &= 15;
                    c.pred += t ? Extend(br.bits(t), t) : 0; blk[0] = (int16_t)c.pred;
                    for (int k = 1; k < 64;) {
                        int rs = HuffDecode(br, ah2), s = rs & 15, r = rs >> 4;
                        if (s == 0) { if (r < 15) break; k += 16; continue; }
                        k += r; if (k > 63) break;
                        blk[kZig[k]] = (int16_t)Extend(br.bits(s), s); k++;
                    }
                } else if (ss == 0) {
                    if (ah == 0) {
                        int t = HuffDecode(br, dcT[c.td]) & 15;
                        c.pred += t ? Extend(br.bits(t), t) : 0; blk[0] = (int16_t)(c.pred * (1 << al));
                    } else if (br.bit()) blk[0] |= (int16_t)(1 << al);
                } else if (ah == 0) {
                    if (eobrun > 0) { eobrun--; return; }
                    const JHuff& ah2 = acT[c.ta];
                    for (int k = ss; k <= se;) {
                        int rs = HuffDecode(br, ah2), s = rs & 15, r = rs >> 4;
                        if (s == 0) {
                            if (r < 15) { eobrun = (1 << r) - 1; if (r) eobrun += br.bits(r); break; }
                            k += 16; continue;
                        }
                        k += r; if (k > 63) break;
                        blk[kZig[k]] = (int16_t)(Extend(br.bits(s), s) * (1 << al)); k++;
                    }
                } else {
                    const JHuff& ah2 = acT[c.ta];
                    int p1 = 1 << al, m1 = -(1 << al), k = ss;
                    auto refine = [&](int16_t& co) { if (br.bit() && (co & p1) == 0) co = (int16_t)(co + (co >= 0 ? p1 : m1)); };
                    if (eobrun == 0) {
                        for (; k <= se; k++) {
                            int rs = HuffDecode(br, ah2), s = rs & 15, r = rs >> 4;
                            if (s) s = br.bit() ? p1 : m1;
                            else if (r != 15) { eobrun = 1 << r; if (r) eobrun += br.bits(r); break; }
                            do {
                                int16_t& co = blk[kZig[k]];
                                if (co != 0) refine(co);
                                else if (--r < 0) break;
                                k++;
                            } while (k <= se);
                            if (s && k <= se) blk[kZig[k]] = (int16_t)s;
                        }
                    }
                    if (eobrun > 0) {
                        for (; k <= se; k++) { int16_t& co = blk[kZig[k]]; if (co != 0) refine(co); }
                        eobrun--;
                    }
                }
            };
            int total, bwS = 0;
            if (ns == 1) {
                JComp& c = comps[(size_t)sc[0]];
                int cw = (W * c.h + hmax - 1) / hmax, chh = (H * c.v + vmax - 1) / vmax;
                bwS = (cw + 7) / 8; total = bwS * ((chh + 7) / 8);
            } else total = mcusX * mcusY;
            for (int mcu = 0; mcu < total; mcu++) {
                if (ri && mcu > 0 && mcu % ri == 0) {
                    // sinkron ke marker RSTn berikutnya, lalu reset prediktor
                    size_t q = br.marker ? br.pos : br.pos;
                    while (q + 1 < n && !(d[q] == 0xFF && d[q + 1] >= 0xD0 && d[q + 1] <= 0xD7)) {
                        if (d[q] == 0xFF && d[q + 1] != 0 && d[q + 1] != 0xFF && !(d[q + 1] >= 0xD0 && d[q + 1] <= 0xD7)) break; // marker lain
                        q++;
                    }
                    if (q + 1 < n && d[q] == 0xFF && d[q + 1] >= 0xD0 && d[q + 1] <= 0xD7) q += 2;
                    br.pos = q; br.marker = false; br.reset(); eobrun = 0;
                    for (int ci : sc) comps[(size_t)ci].pred = 0;
                }
                if (ns == 1) block(comps[(size_t)sc[0]], mcu / bwS, mcu % bwS);
                else {
                    int mr = mcu / mcusX, mc = mcu % mcusX;
                    for (int ci : sc) {
                        JComp& c = comps[(size_t)ci];
                        for (int vv = 0; vv < c.v; vv++) for (int hh = 0; hh < c.h; hh++) block(c, mr * c.v + vv, mc * c.h + hh);
                    }
                }
            }
            // cari marker berikutnya setelah data entropi
            size_t q = br.pos;
            while (q + 1 < n && !(d[q] == 0xFF && d[q + 1] != 0 && d[q + 1] != 0xFF && !(d[q + 1] >= 0xD0 && d[q + 1] <= 0xD7))) q++;
            pos = q; continue;
        }
        pos += 2 + len;
    }
    if (!haveFrame) return fail("JPEG tanpa frame");
    for (const JComp& c : comps) if (!haveQ[c.tq]) return fail("tabel kuantisasi hilang");

    // IDCT per komponen -> bidang piksel 8-bit
    static float cs[8][8]; static bool csInit = false;
    if (!csInit) {
        for (int x = 0; x < 8; x++) for (int u = 0; u < 8; u++) cs[x][u] = (u == 0 ? std::sqrt(0.125f) : 0.5f) * std::cos((2 * x + 1) * u * 3.14159265358979f / 16.f);
        csInit = true;
    }
    std::vector<std::vector<uint8_t>> planes(comps.size());
    for (size_t ci = 0; ci < comps.size(); ci++) {
        const JComp& c = comps[ci]; const uint16_t* q = qt[c.tq];
        int pw = c.bw * 8; planes[ci].assign((size_t)pw * (size_t)c.bh * 8, 0);
        for (int by = 0; by < c.bh; by++) for (int bx = 0; bx < c.bw; bx++) {
            const int16_t* blk = &c.coef[((size_t)by * (size_t)c.bw + (size_t)bx) * 64];
            float in[64], tmp[64];
            for (int k = 0; k < 64; k++) in[k] = (float)blk[k] * (float)q[k];
            for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { float s = 0; for (int u = 0; u < 8; u++) s += cs[x][u] * in[y * 8 + u]; tmp[y * 8 + x] = s; }
            for (int x = 0; x < 8; x++) for (int y = 0; y < 8; y++) {
                float s = 0; for (int v = 0; v < 8; v++) s += cs[y][v] * tmp[v * 8 + x];
                int val = (int)std::lround(s + 128.f);
                planes[ci][(size_t)(by * 8 + y) * (size_t)pw + (size_t)(bx * 8 + x)] = (uint8_t)std::clamp(val, 0, 255);
            }
        }
    }
    out.w = W; out.h = H; out.rgba.assign((size_t)W * (size_t)H * 4, 255);
    // Komponen yang di-subsample di-upsample bilinear (titik sampel di tengah blok, seperti libjpeg "fancy upsampling")
    auto sample = [&](size_t ci, int x, int y) -> float {
        const JComp& c = comps[ci]; const int pw = c.bw * 8, ph = c.bh * 8;
        auto at = [&](int sx, int sy) { return (float)planes[ci][(size_t)std::clamp(sy, 0, ph - 1) * (size_t)pw + (size_t)std::clamp(sx, 0, pw - 1)]; };
        if (c.h == hmax && c.v == vmax) return at(x, y);
        float fx = ((float)x + 0.5f) * (float)c.h / (float)hmax - 0.5f, fy = ((float)y + 0.5f) * (float)c.v / (float)vmax - 0.5f;
        int x0 = (int)std::floor(fx), y0 = (int)std::floor(fy); float ax = fx - (float)x0, ay = fy - (float)y0;
        return (at(x0, y0) * (1 - ax) + at(x0 + 1, y0) * ax) * (1 - ay) + (at(x0, y0 + 1) * (1 - ax) + at(x0 + 1, y0 + 1) * ax) * ay;
    };
    bool ycc = comps.size() == 3 && adobe != 0;
    if (comps.size() == 3 && comps[0].id == 'R' && comps[1].id == 'G' && comps[2].id == 'B') ycc = false;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        uint8_t* o = &out.rgba[((size_t)y * (size_t)W + (size_t)x) * 4];
        if (comps.size() == 1) { o[0] = o[1] = o[2] = (uint8_t)sample(0, x, y); continue; }
        float a = sample(0, x, y), b = sample(1, x, y), c = sample(2, x, y);
        if (ycc) {
            float r = a + 1.402f * (c - 128.f), g = a - 0.344136f * (b - 128.f) - 0.714136f * (c - 128.f), bl = a + 1.772f * (b - 128.f);
            o[0] = (uint8_t)std::clamp((int)std::lround(r), 0, 255); o[1] = (uint8_t)std::clamp((int)std::lround(g), 0, 255); o[2] = (uint8_t)std::clamp((int)std::lround(bl), 0, 255);
        } else { o[0] = (uint8_t)std::clamp((int)std::lround(a), 0, 255); o[1] = (uint8_t)std::clamp((int)std::lround(b), 0, 255); o[2] = (uint8_t)std::clamp((int)std::lround(c), 0, 255); }
    }
    return true;
}

bool LoadJPEGFile(const char* path, Image& out, std::string* err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { if (err) *err = "file tidak bisa dibuka"; return false; }
    std::vector<uint8_t> buf((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return DecodeJPEG(buf.data(), buf.size(), out, err);
}
