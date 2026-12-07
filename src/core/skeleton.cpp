#include "skeleton.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>

// ---------------------------------------------------------------- matriks
Mat4 M4Identity() { return Mat4{{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}}; }

Mat4 M4Mul(const Mat4& a, const Mat4& b) {
    Mat4 o;
    for (int c = 0; c < 4; c++)
        for (int r = 0; r < 4; r++) {
            float s = 0.f;
            for (int k = 0; k < 4; k++) s += a.m[k * 4 + r] * b.m[c * 4 + k];
            o.m[c * 4 + r] = s;
        }
    return o;
}

Mat4 M4FromTRS(const float t[3], const float q[4], const float s[3]) {
    float x = q[0], y = q[1], z = q[2], w = q[3];
    const float l = sqrtf(x * x + y * y + z * z + w * w);
    if (l > 1e-8f) { x /= l; y /= l; z /= l; w /= l; } else { x = y = z = 0.f; w = 1.f; }
    const float r00 = 1 - 2 * (y * y + z * z), r01 = 2 * (x * y - z * w), r02 = 2 * (x * z + y * w);
    const float r10 = 2 * (x * y + z * w), r11 = 1 - 2 * (x * x + z * z), r12 = 2 * (y * z - x * w);
    const float r20 = 2 * (x * z - y * w), r21 = 2 * (y * z + x * w), r22 = 1 - 2 * (x * x + y * y);
    return Mat4{{r00 * s[0], r10 * s[0], r20 * s[0], 0, r01 * s[1], r11 * s[1], r21 * s[1], 0,
                 r02 * s[2], r12 * s[2], r22 * s[2], 0, t[0], t[1], t[2], 1}};
}

bool M4Inverse(const Mat4& a, Mat4& out) {
    const float* m = a.m; float inv[16];
    inv[0] = m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] + m[9] * m[7] * m[14] + m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
    inv[4] = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] - m[8] * m[7] * m[14] - m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
    inv[8] = m[4] * m[9] * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] + m[8] * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
    inv[12] = -m[4] * m[9] * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] - m[8] * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
    inv[1] = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] - m[9] * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
    inv[5] = m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] + m[8] * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
    inv[9] = -m[0] * m[9] * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] - m[8] * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
    inv[13] = m[0] * m[9] * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] + m[8] * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
    inv[2] = m[1] * m[6] * m[15] - m[1] * m[7] * m[14] - m[5] * m[2] * m[15] + m[5] * m[3] * m[14] + m[13] * m[2] * m[7] - m[13] * m[3] * m[6];
    inv[6] = -m[0] * m[6] * m[15] + m[0] * m[7] * m[14] + m[4] * m[2] * m[15] - m[4] * m[3] * m[14] - m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
    inv[10] = m[0] * m[5] * m[15] - m[0] * m[7] * m[13] - m[4] * m[1] * m[15] + m[4] * m[3] * m[13] + m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
    inv[14] = -m[0] * m[5] * m[14] + m[0] * m[6] * m[13] + m[4] * m[1] * m[14] - m[4] * m[2] * m[13] - m[12] * m[1] * m[6] + m[12] * m[2] * m[5];
    inv[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] - m[5] * m[3] * m[10] - m[9] * m[2] * m[7] + m[9] * m[3] * m[6];
    inv[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] + m[4] * m[3] * m[10] + m[8] * m[2] * m[7] - m[8] * m[3] * m[6];
    inv[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] - m[4] * m[3] * m[9] - m[8] * m[1] * m[7] + m[8] * m[3] * m[5];
    inv[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] + m[4] * m[2] * m[9] + m[8] * m[1] * m[6] - m[8] * m[2] * m[5];
    const float det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
    if (!std::isfinite(det) || fabsf(det) < 1e-12f) return false;
    for (int i = 0; i < 16; i++) out.m[i] = inv[i] / det;
    return true;
}

V3 M4Point(const Mat4& a, V3 p) {
    return V3{a.m[0] * p.x + a.m[4] * p.y + a.m[8] * p.z + a.m[12],
              a.m[1] * p.x + a.m[5] * p.y + a.m[9] * p.z + a.m[13],
              a.m[2] * p.x + a.m[6] * p.y + a.m[10] * p.z + a.m[14]};
}

// Cermin sumbu X (glTF kanan-tangan -> engine kiri-tangan): M * a * M dengan M = diag(-1, 1, 1, 1).
static Mat4 MirrorX(Mat4 a) {
    for (int c = 0; c < 4; c++)
        for (int r = 0; r < 4; r++)
            if ((c == 0) != (r == 0)) a.m[c * 4 + r] = -a.m[c * 4 + r];
    return a;
}

static void Decompose(const Mat4& a, float t[3], float q[4], float s[3]) {
    t[0] = a.m[12]; t[1] = a.m[13]; t[2] = a.m[14];
    float c[3][3];
    for (int i = 0; i < 3; i++) {
        s[i] = sqrtf(a.m[i * 4] * a.m[i * 4] + a.m[i * 4 + 1] * a.m[i * 4 + 1] + a.m[i * 4 + 2] * a.m[i * 4 + 2]);
        const float k = s[i] > 1e-8f ? 1.f / s[i] : 0.f;
        for (int r = 0; r < 3; r++) c[i][r] = a.m[i * 4 + r] * k;
    }
    const float det = c[0][0] * (c[1][1] * c[2][2] - c[2][1] * c[1][2]) - c[1][0] * (c[0][1] * c[2][2] - c[2][1] * c[0][2]) + c[2][0] * (c[0][1] * c[1][2] - c[1][1] * c[0][2]);
    if (det < 0.f) { s[0] = -s[0]; for (int r = 0; r < 3; r++) c[0][r] = -c[0][r]; }
    const float r00 = c[0][0], r10 = c[0][1], r20 = c[0][2], r01 = c[1][0], r11 = c[1][1], r21 = c[1][2], r02 = c[2][0], r12 = c[2][1], r22 = c[2][2];
    const float tr = r00 + r11 + r22;
    if (tr > 0.f) { const float k = sqrtf(tr + 1.f) * 2.f; q[3] = 0.25f * k; q[0] = (r21 - r12) / k; q[1] = (r02 - r20) / k; q[2] = (r10 - r01) / k; }
    else if (r00 > r11 && r00 > r22) { const float k = sqrtf(1.f + r00 - r11 - r22) * 2.f; q[3] = (r21 - r12) / k; q[0] = 0.25f * k; q[1] = (r01 + r10) / k; q[2] = (r02 + r20) / k; }
    else if (r11 > r22) { const float k = sqrtf(1.f + r11 - r00 - r22) * 2.f; q[3] = (r02 - r20) / k; q[0] = (r01 + r10) / k; q[1] = 0.25f * k; q[2] = (r12 + r21) / k; }
    else { const float k = sqrtf(1.f + r22 - r00 - r11) * 2.f; q[3] = (r10 - r01) / k; q[0] = (r02 + r20) / k; q[1] = (r12 + r21) / k; q[2] = 0.25f * k; }
}

// ---------------------------------------------------------------- JSON minimal
namespace {
struct JV {
    enum T { Null, Bool, Num, Str, Arr, Obj } t = Null;
    double n = 0; std::string s; std::vector<JV> a; std::vector<std::pair<std::string, JV>> o;
    const JV* get(const char* k) const { if (t != Obj) return nullptr; for (const auto& kv : o) if (kv.first == k) return &kv.second; return nullptr; }
    bool isNum() const { return t == Num; }
};
struct JP { const char* p; const char* e; int depth = 0; };

void Ws(JP& j) { while (j.p < j.e && (*j.p == ' ' || *j.p == '\t' || *j.p == '\n' || *j.p == '\r')) j.p++; }

void AppendUtf8(std::string& s, unsigned cp) {
    if (cp < 0x80) s += (char)cp;
    else if (cp < 0x800) { s += (char)(0xC0 | (cp >> 6)); s += (char)(0x80 | (cp & 0x3F)); }
    else { s += (char)(0xE0 | (cp >> 12)); s += (char)(0x80 | ((cp >> 6) & 0x3F)); s += (char)(0x80 | (cp & 0x3F)); }
}

bool ParseStr(JP& j, std::string& out) {
    if (j.p >= j.e || *j.p != '"') return false;
    j.p++;
    while (j.p < j.e && *j.p != '"') {
        char c = *j.p++;
        if (c != '\\') { out += c; continue; }
        if (j.p >= j.e) return false;
        c = *j.p++;
        switch (c) {
            case 'n': out += '\n'; break; case 't': out += '\t'; break; case 'r': out += '\r'; break;
            case 'b': out += '\b'; break; case 'f': out += '\f'; break;
            case 'u': {
                if (j.e - j.p < 4) return false;
                unsigned cp = 0;
                for (int i = 0; i < 4; i++) { const char h = *j.p++; cp <<= 4; if (h >= '0' && h <= '9') cp |= (unsigned)(h - '0'); else if (h >= 'a' && h <= 'f') cp |= (unsigned)(h - 'a' + 10); else if (h >= 'A' && h <= 'F') cp |= (unsigned)(h - 'A' + 10); else return false; }
                AppendUtf8(out, cp); break;
            }
            default: out += c; // " \ /
        }
    }
    if (j.p >= j.e) return false;
    j.p++;
    return true;
}

bool ParseVal(JP& j, JV& v) {
    Ws(j);
    if (j.p >= j.e || j.depth > 64) return false;
    const char c = *j.p;
    if (c == '{' || c == '[') {
        const bool obj = c == '{';
        v.t = obj ? JV::Obj : JV::Arr; j.p++; j.depth++;
        Ws(j);
        if (j.p < j.e && *j.p == (obj ? '}' : ']')) { j.p++; j.depth--; return true; }
        for (;;) {
            Ws(j);
            std::string key;
            if (obj) { if (!ParseStr(j, key)) return false; Ws(j); if (j.p >= j.e || *j.p++ != ':') return false; }
            JV child;
            if (!ParseVal(j, child)) return false;
            if (obj) v.o.emplace_back(std::move(key), std::move(child)); else v.a.push_back(std::move(child));
            Ws(j);
            if (j.p >= j.e) return false;
            const char d = *j.p++;
            if (d == (obj ? '}' : ']')) break;
            if (d != ',') return false;
        }
        j.depth--; return true;
    }
    if (c == '"') { v.t = JV::Str; return ParseStr(j, v.s); }
    if (j.e - j.p >= 4 && !strncmp(j.p, "true", 4)) { v.t = JV::Bool; v.n = 1; j.p += 4; return true; }
    if (j.e - j.p >= 5 && !strncmp(j.p, "false", 5)) { v.t = JV::Bool; v.n = 0; j.p += 5; return true; }
    if (j.e - j.p >= 4 && !strncmp(j.p, "null", 4)) { v.t = JV::Null; j.p += 4; return true; }
    const char* b = j.p;
    while (j.p < j.e && strchr("+-0123456789.eE", *j.p)) j.p++;
    if (j.p == b) return false;
    const std::string tok(b, j.p);
    char* endp = nullptr; v.n = strtod(tok.c_str(), &endp);
    if (!endp || *endp || !std::isfinite(v.n)) return false;
    v.t = JV::Num; return true;
}

int IntOf(const JV* v, int d = -1) { return v && v->isNum() && v->n >= -2147483648.0 && v->n <= 2147483647.0 ? (int)v->n : d; }

bool B64(const std::string& in, std::vector<uint8_t>& out) {
    int val = 0, bits = -8;
    for (char c : in) {
        int d;
        if (c >= 'A' && c <= 'Z') d = c - 'A'; else if (c >= 'a' && c <= 'z') d = c - 'a' + 26; else if (c >= '0' && c <= '9') d = c - '0' + 52;
        else if (c == '+' || c == '-') d = 62; else if (c == '/' || c == '_') d = 63; else if (c == '=' || c == '\n' || c == '\r' || c == ' ') continue; else return false;
        val = (val << 6) | d; bits += 6;
        if (bits >= 0) { out.push_back((uint8_t)((val >> bits) & 0xFF)); bits -= 8; }
    }
    return true;
}

// ---------------------------------------------------------------- accessor glTF
struct Doc { JV j; std::vector<std::vector<uint8_t>> bufs; };

struct Acc { std::vector<float> v; int nc = 0; size_t n = 0; };

bool ReadAcc(const Doc& d, int ai, Acc& out, std::string& err) {
    const JV* accs = d.j.get("accessors"); const JV* views = d.j.get("bufferViews");
    if (!accs || ai < 0 || ai >= (int)accs->a.size()) { err = "accessor tidak ada"; return false; }
    const JV& a = accs->a[(size_t)ai];
    if (a.get("sparse")) { err = "sparse accessor tidak didukung"; return false; }
    const int ct = IntOf(a.get("componentType")); const JV* ty = a.get("type"); const double cnt = a.get("count") ? a.get("count")->n : -1;
    if (!ty || ty->t != JV::Str || !(cnt >= 0 && cnt <= 16777216.0)) { err = "accessor rusak"; return false; }
    int nc = 0; const std::string& ts = ty->s;
    if (ts == "SCALAR") nc = 1; else if (ts == "VEC2") nc = 2; else if (ts == "VEC3") nc = 3; else if (ts == "VEC4") nc = 4; else if (ts == "MAT4") nc = 16;
    int cs = 0;
    switch (ct) { case 5120: case 5121: cs = 1; break; case 5122: case 5123: cs = 2; break; case 5125: case 5126: cs = 4; break; default: break; }
    if (!nc || !cs) { err = "tipe accessor tidak didukung"; return false; }
    const size_t n = (size_t)cnt; const JV* nrm = a.get("normalized"); const bool normalized = nrm && nrm->t == JV::Bool && nrm->n != 0;
    out.nc = nc; out.n = n; out.v.assign(n * (size_t)nc, 0.f);
    const int bv = IntOf(a.get("bufferView"));
    if (bv < 0) return true; // tanpa bufferView = nol semua
    if (!views || bv >= (int)views->a.size()) { err = "bufferView tidak ada"; return false; }
    const JV& vw = views->a[(size_t)bv];
    const int bi = IntOf(vw.get("buffer"));
    if (bi < 0 || bi >= (int)d.bufs.size()) { err = "buffer tidak ada"; return false; }
    const std::vector<uint8_t>& buf = d.bufs[(size_t)bi];
    const uint64_t off = (uint64_t)std::max(0, IntOf(vw.get("byteOffset"), 0)) + (uint64_t)std::max(0, IntOf(a.get("byteOffset"), 0));
    const uint64_t elem = (uint64_t)nc * (uint64_t)cs; uint64_t stride = (uint64_t)std::max(0, IntOf(vw.get("byteStride"), 0)); if (!stride) stride = elem;
    if (n && (off + (n - 1) * stride + elem > buf.size())) { err = "accessor melewati batas buffer"; return false; }
    for (size_t i = 0; i < n; i++) {
        const uint8_t* p = buf.data() + off + i * stride;
        for (int c = 0; c < nc; c++, p += cs) {
            float f = 0.f;
            switch (ct) {
                case 5126: memcpy(&f, p, 4); break;
                case 5120: { int8_t x; memcpy(&x, p, 1); f = normalized ? std::max((float)x / 127.f, -1.f) : (float)x; break; }
                case 5121: { uint8_t x; memcpy(&x, p, 1); f = normalized ? (float)x / 255.f : (float)x; break; }
                case 5122: { int16_t x; memcpy(&x, p, 2); f = normalized ? std::max((float)x / 32767.f, -1.f) : (float)x; break; }
                case 5123: { uint16_t x; memcpy(&x, p, 2); f = normalized ? (float)x / 65535.f : (float)x; break; }
                case 5125: { uint32_t x; memcpy(&x, p, 4); f = (float)x; break; }
            }
            out.v[i * (size_t)nc + (size_t)c] = std::isfinite(f) ? f : 0.f;
        }
    }
    return true;
}

// Indeks 32-bit murni (tanpa lewat float, supaya indeks > 2^24 tetap tepat).
bool ReadIdx(const Doc& d, int ai, std::vector<uint32_t>& out, std::string& err) {
    const JV* accs = d.j.get("accessors");
    if (!accs || ai < 0 || ai >= (int)accs->a.size()) { err = "accessor indeks tidak ada"; return false; }
    const int ct = IntOf(accs->a[(size_t)ai].get("componentType"));
    if (ct != 5121 && ct != 5123 && ct != 5125) { err = "tipe indeks tidak didukung"; return false; }
    Acc a; if (!ReadAcc(d, ai, a, err)) return false;
    if (a.nc != 1) { err = "indeks harus SCALAR"; return false; }
    out.resize(a.n);
    if (ct == 5125) { // ReadAcc membulatkan ke float; baca ulang dari buffer agar tepat
        const JV& ac = accs->a[(size_t)ai]; const JV& vw = d.j.get("bufferViews")->a[(size_t)IntOf(ac.get("bufferView"))];
        const std::vector<uint8_t>& buf = d.bufs[(size_t)IntOf(vw.get("buffer"))];
        const uint64_t off = (uint64_t)std::max(0, IntOf(vw.get("byteOffset"), 0)) + (uint64_t)std::max(0, IntOf(ac.get("byteOffset"), 0));
        uint64_t stride = (uint64_t)std::max(0, IntOf(vw.get("byteStride"), 0)); if (!stride) stride = 4;
        for (size_t i = 0; i < a.n; i++) memcpy(&out[i], buf.data() + off + i * stride, 4);
    } else for (size_t i = 0; i < a.n; i++) out[i] = (uint32_t)a.v[i];
    return true;
}

void Globals(const std::vector<SkelNode>& nodes, const std::vector<Mat4>& local, std::vector<Mat4>& g) {
    const size_t n = nodes.size(); g.assign(n, M4Identity());
    std::vector<char> st(n, 0); // 0 belum, 1 sedang dihitung (deteksi siklus), 2 selesai
    for (size_t s = 0; s < n; s++) {
        if (st[s] == 2) continue;
        std::vector<int> chain; int cur = (int)s;
        while (cur >= 0 && st[(size_t)cur] == 0) { st[(size_t)cur] = 1; chain.push_back(cur); cur = nodes[(size_t)cur].parent; }
        if (cur >= 0 && st[(size_t)cur] == 1) cur = -1; // siklus: anggap akar
        for (size_t k = chain.size(); k-- > 0;) {
            const size_t i = (size_t)chain[k]; const int par = nodes[i].parent;
            g[i] = (par >= 0 && par != (int)i && st[(size_t)par] == 2) ? M4Mul(g[(size_t)par], local[i]) : local[i];
            st[i] = 2;
        }
    }
}
} // namespace

// ---------------------------------------------------------------- pemuat glTF
bool ParseGLTF(const uint8_t* data, size_t size, const BufferResolver& ext, SkinnedModel& out, std::string* err) {
    std::string e;
    auto fail = [&](const std::string& m) { if (err) *err = m; return false; };
    if (!data || size < 2) return fail("file kosong");
    const uint8_t* js = data; size_t jsLen = size; std::vector<uint8_t> glbBin; bool haveBin = false;
    auto rd32 = [&](size_t o) { uint32_t v; memcpy(&v, data + o, 4); return v; };
    if (size >= 12 && !memcmp(data, "glTF", 4)) {
        if (rd32(4) != 2) return fail("versi GLB bukan 2");
        const size_t total = std::min<size_t>(rd32(8), size); size_t pos = 12; bool haveJson = false;
        while (pos + 8 <= total) {
            const size_t len = rd32(pos); const uint32_t type = rd32(pos + 4); pos += 8;
            if (len > total - pos) return fail("chunk GLB melewati batas file");
            if (type == 0x4E4F534Au && !haveJson) { js = data + pos; jsLen = len; haveJson = true; }
            else if (type == 0x004E4942u && !haveBin) { glbBin.assign(data + pos, data + pos + len); haveBin = true; }
            pos += (len + 3) & ~(size_t)3;
        }
        if (!haveJson) return fail("GLB tanpa chunk JSON");
    }
    Doc d; JP jp{(const char*)js, (const char*)js + jsLen};
    if (!ParseVal(jp, d.j) || d.j.t != JV::Obj) return fail("JSON glTF tidak valid");

    const JV* bufs = d.j.get("buffers");
    if (bufs) for (size_t i = 0; i < bufs->a.size(); i++) {
        const JV* uri = bufs->a[i].get("uri"); std::vector<uint8_t> b;
        if (!uri) { if (i != 0 || !haveBin) return fail("buffer tanpa uri dan tanpa chunk BIN"); b = glbBin; }
        else if (uri->s.rfind("data:", 0) == 0) {
            const size_t c = uri->s.find("base64,"); if (c == std::string::npos || !B64(uri->s.substr(c + 7), b)) return fail("data URI buffer tidak valid");
        } else if (!ext || !ext(uri->s, b)) return fail("buffer eksternal tidak bisa dibaca: " + uri->s);
        d.bufs.push_back(std::move(b));
    }

    const JV* jn = d.j.get("nodes"); const JV* skins = d.j.get("skins"); const JV* meshes = d.j.get("meshes");
    if (!jn || jn->a.empty() || jn->a.size() > 65536) return fail("glTF tanpa node");
    if (!skins || skins->a.empty()) return fail("model tidak punya skin (rangka); pakai .obj untuk model statis");
    if (!meshes) return fail("glTF tanpa mesh");

    SkinnedModel m; const size_t nn = jn->a.size();
    m.nodes.resize(nn); std::vector<Mat4> local(nn);
    for (size_t i = 0; i < nn; i++) {
        const JV& n = jn->a[i]; SkelNode& sn = m.nodes[i];
        if (const JV* nm = n.get("name")) sn.name = nm->s;
        const JV* mx = n.get("matrix");
        if (mx && mx->a.size() == 16) {
            Mat4 a; for (int k = 0; k < 16; k++) a.m[k] = (float)mx->a[(size_t)k].n;
            Decompose(MirrorX(a), sn.t, sn.q, sn.s);
        } else {
            const JV* t = n.get("translation"); const JV* r = n.get("rotation"); const JV* s = n.get("scale");
            if (t && t->a.size() == 3) { sn.t[0] = -(float)t->a[0].n; sn.t[1] = (float)t->a[1].n; sn.t[2] = (float)t->a[2].n; }
            if (r && r->a.size() == 4) { sn.q[0] = (float)r->a[0].n; sn.q[1] = -(float)r->a[1].n; sn.q[2] = -(float)r->a[2].n; sn.q[3] = (float)r->a[3].n; }
            if (s && s->a.size() == 3) for (int k = 0; k < 3; k++) sn.s[k] = (float)s->a[(size_t)k].n;
        }
        local[i] = M4FromTRS(sn.t, sn.q, sn.s);
    }
    for (size_t i = 0; i < nn; i++) if (const JV* ch = jn->a[i].get("children")) for (const JV& c : ch->a) { const int ci = IntOf(&c); if (ci >= 0 && ci < (int)nn && ci != (int)i) m.nodes[(size_t)ci].parent = (int)i; }
    std::vector<Mat4> restG; Globals(m.nodes, local, restG);

    // Skin pertama
    const JV& sk = skins->a[0]; const JV* sj = sk.get("joints");
    if (!sj || sj->a.empty()) return fail("skin tanpa tulang");
    if ((int)sj->a.size() > kMaxSkinJoints) return fail("tulang terlalu banyak (" + std::to_string(sj->a.size()) + ", maksimum " + std::to_string(kMaxSkinJoints) + ")");
    for (const JV& j : sj->a) { const int ni = IntOf(&j); if (ni < 0 || ni >= (int)nn) return fail("indeks tulang tidak valid"); m.jointNode.push_back(ni); }
    const int ibm = IntOf(sk.get("inverseBindMatrices"));
    if (ibm >= 0) {
        Acc a; if (!ReadAcc(d, ibm, a, e)) return fail(e);
        if (a.nc != 16 || a.n < m.jointNode.size()) return fail("inverseBindMatrices tidak cocok dengan jumlah tulang");
        for (size_t j = 0; j < m.jointNode.size(); j++) { Mat4 x; for (int k = 0; k < 16; k++) x.m[k] = a.v[j * 16 + (size_t)k]; m.invBind.push_back(MirrorX(x)); }
    } else for (int ni : m.jointNode) { Mat4 iv = M4Identity(); M4Inverse(restG[(size_t)ni], iv); m.invBind.push_back(iv); }

    // Mesh: semua node bermesh yang memakai skin 0
    const int jc = (int)m.jointNode.size();
    for (size_t i = 0; i < nn; i++) {
        const int mi = IntOf(jn->a[i].get("mesh")), si = IntOf(jn->a[i].get("skin"));
        if (mi < 0 || si != 0 || mi >= (int)meshes->a.size()) continue;
        if (m.meshNode < 0) m.meshNode = (int)i;
        const JV* prims = meshes->a[(size_t)mi].get("primitives"); if (!prims) continue;
        for (const JV& pr : prims->a) {
            const JV* mode = pr.get("mode"); if (mode && IntOf(mode) != 4) continue; // hanya segitiga
            const JV* at = pr.get("attributes"); if (!at) continue;
            const int ap = IntOf(at->get("POSITION")), aj = IntOf(at->get("JOINTS_0")), aw = IntOf(at->get("WEIGHTS_0")), au = IntOf(at->get("TEXCOORD_0"));
            if (ap < 0 || aj < 0 || aw < 0) return fail("primitif tanpa POSITION/JOINTS_0/WEIGHTS_0");
            Acc P, J, W, U;
            if (!ReadAcc(d, ap, P, e) || !ReadAcc(d, aj, J, e) || !ReadAcc(d, aw, W, e)) return fail(e);
            if (P.nc != 3 || J.nc != 4 || W.nc != 4 || J.n != P.n || W.n != P.n) return fail("atribut primitif tidak sejajar");
            const bool hasUv = au >= 0; if (hasUv && (!ReadAcc(d, au, U, e) || U.nc != 2 || U.n != P.n)) return fail(hasUv && e.empty() ? "TEXCOORD_0 tidak valid" : e);
            if (m.pos.size() + P.n > 4000000) return fail("model terlalu besar");
            const uint32_t base = (uint32_t)m.pos.size();
            for (size_t v = 0; v < P.n; v++) {
                m.pos.push_back(V3{-P.v[v * 3], P.v[v * 3 + 1], P.v[v * 3 + 2]}); // cermin X
                m.uv.push_back(hasUv ? U.v[v * 2] : 0.f); m.uv.push_back(hasUv ? 1.f - U.v[v * 2 + 1] : 0.f); // v glTF ke bawah -> v OBJ ke atas
                float w[4], sum = 0.f; uint16_t jj[4];
                for (int k = 0; k < 4; k++) {
                    const float jf = J.v[v * 4 + (size_t)k]; int ji = (int)jf; w[k] = std::max(0.f, W.v[v * 4 + (size_t)k]);
                    if (ji < 0 || ji >= jc) { ji = 0; w[k] = 0.f; }
                    jj[k] = (uint16_t)ji; sum += w[k];
                }
                if (sum > 1e-6f) for (int k = 0; k < 4; k++) w[k] /= sum; else { w[0] = 1.f; w[1] = w[2] = w[3] = 0.f; jj[0] = 0; }
                for (int k = 0; k < 4; k++) { m.joints.push_back(jj[k]); m.weights.push_back(w[k]); }
            }
            std::vector<uint32_t> ix;
            const int ai = IntOf(pr.get("indices"));
            if (ai >= 0) { if (!ReadIdx(d, ai, ix, e)) return fail(e); } else { ix.resize(P.n); for (size_t k = 0; k < P.n; k++) ix[k] = (uint32_t)k; }
            for (size_t k = 0; k + 2 < ix.size(); k += 3) {
                if (ix[k] >= P.n || ix[k + 1] >= P.n || ix[k + 2] >= P.n) continue; // segitiga rusak dilewati
                m.idx.push_back((int)(base + ix[k])); m.idx.push_back((int)(base + ix[k + 2])); m.idx.push_back((int)(base + ix[k + 1])); // cermin membalik urutan
            }
        }
    }
    if (m.pos.empty() || m.idx.empty()) return fail("tidak ada segitiga berskin (node bermesh harus memakai skin pertama)");

    // Normalisasi (sama dengan NormalizeMesh): pusat bounding box ke titik asal, sisi terpanjang = 1
    V3 lo = m.pos[0], hi = m.pos[0];
    for (const V3& p : m.pos) { lo = V3{std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}; hi = V3{std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)}; }
    const float ex = std::max(hi.x - lo.x, std::max(hi.y - lo.y, hi.z - lo.z)); const float sc = ex > 1e-6f ? 1.f / ex : 1.f;
    const V3 c{(lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, (lo.z + hi.z) * 0.5f};
    m.norm = Mat4{{sc, 0, 0, 0, 0, sc, 0, 0, 0, 0, sc, 0, -c.x * sc, -c.y * sc, -c.z * sc, 1}};

    // Animasi
    if (const JV* anims = d.j.get("animations")) for (const JV& an : anims->a) {
        AnimClip clip; if (const JV* nm = an.get("name")) clip.name = nm->s;
        const JV* sam = an.get("samplers"); const JV* chs = an.get("channels"); if (!sam || !chs) continue;
        for (const JV& ch : chs->a) {
            const JV* tg = ch.get("target"); const int si = IntOf(ch.get("sampler")); if (!tg || si < 0 || si >= (int)sam->a.size()) continue;
            const int node = IntOf(tg->get("node")); const JV* ps = tg->get("path");
            if (node < 0 || node >= (int)nn || !ps) continue;
            AnimChannel c2; c2.node = node;
            if (ps->s == "translation") c2.path = 0; else if (ps->s == "rotation") c2.path = 1; else if (ps->s == "scale") c2.path = 2; else continue; // weights dilewati
            const JV& sp = sam->a[(size_t)si]; const JV* ip = sp.get("interpolation");
            const bool cubic = ip && ip->s == "CUBICSPLINE"; c2.step = ip && ip->s == "STEP";
            Acc in, outv; if (!ReadAcc(d, IntOf(sp.get("input")), in, e) || !ReadAcc(d, IntOf(sp.get("output")), outv, e)) return fail(e);
            const int nc = c2.path == 1 ? 4 : 3; const size_t per = cubic ? 3 : 1;
            if (in.nc != 1 || outv.nc != nc || in.n == 0 || outv.n < in.n * per) continue;
            bool ok = true; for (size_t k = 1; k < in.n; k++) if (in.v[k] < in.v[k - 1]) ok = false;
            if (!ok) continue; // waktu tidak berurutan: saluran dibuang
            c2.times = in.v; c2.vals.resize(in.n * (size_t)nc);
            for (size_t k = 0; k < in.n; k++) for (int q = 0; q < nc; q++) { // CUBICSPLINE: ambil nilai tengah, interpolasi linear
                float v = outv.v[(k * per + (cubic ? 1 : 0)) * (size_t)nc + (size_t)q];
                if (c2.path == 0 && q == 0) v = -v; else if (c2.path == 1 && (q == 1 || q == 2)) v = -v; // cermin X
                c2.vals[k * (size_t)nc + (size_t)q] = v;
            }
            clip.duration = std::max(clip.duration, c2.times.back());
            clip.ch.push_back(std::move(c2));
        }
        m.clips.push_back(std::move(clip));
    }
    out = std::move(m);
    return true;
}

static bool ReadFileBytes(const std::string& path, std::vector<uint8_t>& out) {
    std::ifstream f(path, std::ios::binary | std::ios::ate); if (!f) return false;
    const std::streamoff n = f.tellg(); if (n < 0 || n > (std::streamoff)256 * 1024 * 1024) return false;
    out.resize((size_t)n); f.seekg(0); f.read((char*)out.data(), n); return (bool)f;
}

bool LoadSkinnedFile(const char* path, SkinnedModel& out, std::string* err) {
    std::vector<uint8_t> bytes;
    if (!ReadFileBytes(path, bytes)) { if (err) *err = "file tidak bisa dibaca"; return false; }
    std::string dir = path; const size_t sl = dir.find_last_of("/\\"); dir = sl == std::string::npos ? std::string() : dir.substr(0, sl + 1);
    BufferResolver res = [dir](const std::string& uri, std::vector<uint8_t>& o) {
        std::string u; // dekode %XX
        for (size_t i = 0; i < uri.size(); i++) {
            if (uri[i] == '%' && i + 2 < uri.size() + 0 && isxdigit((unsigned char)uri[i + 1]) && isxdigit((unsigned char)uri[i + 2])) { u += (char)strtol(uri.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; } else u += uri[i];
        }
        if (u.empty() || u.find("..") != std::string::npos || u.find(':') != std::string::npos || u[0] == '/' || u[0] == '\\') return false; // tetap di folder model
        return ReadFileBytes(dir + u, o);
    };
    return ParseGLTF(bytes.data(), bytes.size(), res, out, err);
}

// ---------------------------------------------------------------- animasi + skinning
namespace {
struct TRS { float t[3], q[4], s[3]; };

void Sample(const AnimChannel& c, float time, TRS& dst) {
    const size_t n = c.times.size(); const int nc = c.path == 1 ? 4 : 3; if (!n || c.vals.size() < n * (size_t)nc) return;
    float v[4] = {0, 0, 0, 1};
    auto key = [&](size_t i, float* o) { for (int k = 0; k < nc; k++) o[k] = c.vals[i * (size_t)nc + (size_t)k]; };
    if (n == 1 || time <= c.times[0]) key(0, v);
    else if (time >= c.times[n - 1]) key(n - 1, v);
    else {
        const size_t i = (size_t)(std::upper_bound(c.times.begin(), c.times.end(), time) - c.times.begin()); // 1..n-1
        const float t0 = c.times[i - 1], t1 = c.times[i], f = t1 > t0 ? (time - t0) / (t1 - t0) : 0.f;
        float a[4], b[4]; key(i - 1, a); key(i, b);
        if (c.step) for (int k = 0; k < nc; k++) v[k] = a[k];
        else if (c.path != 1) for (int k = 0; k < 3; k++) v[k] = a[k] + (b[k] - a[k]) * f;
        else {
            float d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3], sg = 1.f;
            if (d < 0.f) { d = -d; sg = -1.f; }
            float wa, wb;
            if (d > 0.9995f) { wa = 1.f - f; wb = f * sg; }
            else { const float th = acosf(std::min(1.f, d)), sn = sinf(th); wa = sinf((1.f - f) * th) / sn; wb = sinf(f * th) / sn * sg; }
            for (int k = 0; k < 4; k++) v[k] = a[k] * wa + b[k] * wb;
            const float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3]); if (l > 1e-8f) for (int k = 0; k < 4; k++) v[k] /= l;
        }
    }
    if (c.path == 0) for (int k = 0; k < 3; k++) dst.t[k] = v[k];
    else if (c.path == 1) for (int k = 0; k < 4; k++) dst.q[k] = v[k];
    else for (int k = 0; k < 3; k++) dst.s[k] = v[k];
}
} // namespace

void SkinPalette(const SkinnedModel& m, int clip, float t, bool loop, std::vector<Mat4>& out) {
    const size_t nn = m.nodes.size();
    std::vector<TRS> trs(nn);
    for (size_t i = 0; i < nn; i++) { const SkelNode& n = m.nodes[i]; for (int k = 0; k < 3; k++) { trs[i].t[k] = n.t[k]; trs[i].s[k] = n.s[k]; } for (int k = 0; k < 4; k++) trs[i].q[k] = n.q[k]; }
    if (clip >= 0 && clip < (int)m.clips.size()) {
        const AnimClip& c = m.clips[(size_t)clip]; float tt = std::isfinite(t) ? t : 0.f;
        if (c.duration > 1e-6f) { if (loop) { tt = fmodf(tt, c.duration); if (tt < 0.f) tt += c.duration; } else tt = std::min(std::max(tt, 0.f), c.duration); } else tt = 0.f;
        for (const AnimChannel& ch : c.ch) if (ch.node >= 0 && ch.node < (int)nn) Sample(ch, tt, trs[(size_t)ch.node]);
    }
    std::vector<Mat4> local(nn), g;
    for (size_t i = 0; i < nn; i++) local[i] = M4FromTRS(trs[i].t, trs[i].q, trs[i].s);
    Globals(m.nodes, local, g);
    Mat4 mi = M4Identity();
    if (m.meshNode >= 0 && m.meshNode < (int)nn) { if (!M4Inverse(g[(size_t)m.meshNode], mi)) mi = M4Identity(); }
    const Mat4 base = M4Mul(m.norm, mi);
    out.resize(m.jointNode.size());
    for (size_t j = 0; j < m.jointNode.size(); j++) out[j] = M4Mul(base, M4Mul(g[(size_t)m.jointNode[j]], m.invBind[j]));
}

void SkinPose(const SkinnedModel& m, const std::vector<Mat4>& pal, Mesh& out) {
    const size_t nv = m.pos.size(); const bool okPal = pal.size() >= m.jointNode.size();
    out.verts.resize(nv);
    for (size_t v = 0; v < nv; v++) {
        V3 acc{0, 0, 0};
        for (int k = 0; k < 4; k++) {
            const float w = m.weights[v * 4 + (size_t)k]; if (w <= 0.f) continue;
            const V3 p = okPal ? M4Point(pal[m.joints[v * 4 + (size_t)k]], m.pos[v]) : m.pos[v];
            acc = acc + p * w;
        }
        out.verts[v] = acc;
    }
    out.idx.assign(m.idx.begin(), m.idx.end()); out.uv.assign(m.uv.begin(), m.uv.end()); out.uvIdx.assign(m.idx.begin(), m.idx.end());
}

// ---------------------------------------------------------------- registri
static std::map<std::string, SkinnedModel>& Reg() { static std::map<std::string, SkinnedModel> r; return r; }
const SkinnedModel* FindSkinned(const std::string& rel) { auto it = Reg().find(rel); return it == Reg().end() ? nullptr : &it->second; }
void ClearSkinned() { Reg().clear(); }

bool IsSkinnedPath(const std::string& rel) {
    const size_t d = rel.find_last_of('.'); if (d == std::string::npos) return false;
    std::string e = rel.substr(d); for (char& c : e) c = (char)tolower((unsigned char)c);
    return e == ".glb" || e == ".gltf";
}

bool LoadSkinnedAsset(const char* absPath, const std::string& rel, Mesh& bindMesh, std::string* err) {
    SkinnedModel m; if (!LoadSkinnedFile(absPath, m, err)) return false;
    std::vector<Mat4> pal; SkinPalette(m, -1, 0.f, false, pal); SkinPose(m, pal, bindMesh);
    Reg()[rel] = std::move(m);
    return true;
}
