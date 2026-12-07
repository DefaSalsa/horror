#include "terrain.h"
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <cstdio>

static const Comp* Find(const Obj& o, int kind) { for (const Comp& c : o.comps) if (c.kind == kind) return &c; return nullptr; }

static float Hash01(int x, int y, int seed) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)seed * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16;
    return (float)(h & 0xFFFFFF) / (float)0x1000000;
}
static float ValueNoise(float x, float y, int seed) {
    int xi = (int)floorf(x), yi = (int)floorf(y); float fx = x - xi, fy = y - yi;
    fx = fx * fx * (3.f - 2.f * fx); fy = fy * fy * (3.f - 2.f * fy);
    float a = Hash01(xi, yi, seed), b = Hash01(xi + 1, yi, seed), c = Hash01(xi, yi + 1, seed), d = Hash01(xi + 1, yi + 1, seed);
    return (a + (b - a) * fx) + ((c + (d - c) * fx) - (a + (b - a) * fx)) * fy;
}
struct TP { float hills; int seed; float tile; };
static TP Params(const Obj& o) {
    TP p{4.f, 1, 8.f};
    if (const Comp* c = Find(o, CK_Terrain)) { p.hills = c->v[0] < 0.5f ? 0.5f : (c->v[0] > 64.f ? 64.f : c->v[0]); p.seed = (int)c->v[1]; p.tile = c->v[2] < 0.1f ? 0.1f : c->v[2]; }
    return p;
}
static float H01(const TP& p, float lx, float lz) {
    float u = (lx + 0.5f) * p.hills, v = (lz + 0.5f) * p.hills;
    float h = 0.65f * ValueNoise(u, v, p.seed) + 0.35f * ValueNoise(u * 2.3f + 11.f, v * 2.3f + 5.f, p.seed + 7);
    return h < 0.f ? 0.f : (h > 1.f ? 1.f : h);
}
float TerrainHeight01(const Obj& o, float lx, float lz) { return H01(Params(o), lx, lz); }

bool TerrainWorldY(const Obj& o, float wx, float wz, float& y) {
    float sx = o.scl[0] == 0.f ? 1e-6f : o.scl[0], sz = o.scl[2] == 0.f ? 1e-6f : o.scl[2];
    float lx = (wx - o.pos[0]) / sx, lz = (wz - o.pos[2]) / sz;
    if (fabsf(lx) > 0.5f || fabsf(lz) > 0.5f) return false;
    y = o.pos[1] + H01(Params(o), lx, lz) * o.scl[1];
    return true;
}

// SDL 3.2 tidak mengulang (wrap) tekstur di luar 0..1, jadi pengulangan dibuat dengan membagi terrain jadi ubin: tiap ubin memakai UV 0..1.
const Mesh& TerrainMesh(const Obj& o) {
    static std::map<std::string, Mesh> cache;
    TP p = Params(o); int T = (int)(p.tile + 0.5f); if (T < 1) T = 1; if (T > 20) T = 20;
    char key[96]; snprintf(key, sizeof key, "%g|%d|%d", p.hills, p.seed, T);
    auto it = cache.find(key); if (it != cache.end()) return it->second;
    if (cache.size() > 16) cache.clear();
    Mesh& m = cache[key];
    int cpt = 40 / T; if (cpt < 2) cpt = 2; const int G = T * cpt;
    for (int j = 0; j <= G; j++) for (int i = 0; i <= G; i++) {
        float lx = (float)i / G - 0.5f, lz = (float)j / G - 0.5f;
        m.verts.push_back(V3{lx, H01(p, lx, lz), lz});
    }
    auto vi = [&](int i, int j) { return j * (G + 1) + i; };
    for (int j = 0; j < G; j++) for (int i = 0; i < G; i++) {
        float u0 = (float)(i % cpt) / cpt, u1 = (float)(i % cpt + 1) / cpt, v0 = (float)(j % cpt) / cpt, v1 = (float)(j % cpt + 1) / cpt;
        int ub = (int)m.uv.size() / 2; // 4 sudut: a(i,j) b(i+1,j) c(i+1,j+1) d(i,j+1); v gaya OBJ = 1 - v tekstur
        float uvs[8] = {u0, 1.f - v0, u1, 1.f - v0, u1, 1.f - v1, u0, 1.f - v1};
        for (float f : uvs) m.uv.push_back(f);
        int a = vi(i, j), b2 = vi(i + 1, j), c = vi(i + 1, j + 1), d = vi(i, j + 1);
        int vt[6] = {a, d, c, a, c, b2}, ut[6] = {0, 3, 2, 0, 2, 1};
        for (int k = 0; k < 6; k++) { m.idx.push_back(vt[k]); m.uvIdx.push_back(ub + ut[k]); }
    }
    return m;
}

const GrassData& TerrainGrass(const Obj& o) {
    static std::map<std::string, GrassData> cache;
    static const GrassData empty;
    const Comp* g = Find(o, CK_Grass);
    if (!g || g->v[0] < 1.f) return empty;
    TP p = Params(o);
    int count = (int)(g->v[0] > 4000.f ? 4000.f : g->v[0]); float bh = g->v[1] < 0.05f ? 0.05f : g->v[1]; int seed = (int)g->v[2];
    char key[160]; snprintf(key, sizeof key, "%g|%d|%g|%d|%g|%g|%g|%g", p.hills, p.seed, 0.f, count, bh, o.scl[0], o.scl[1], o.scl[2] + 1000.f * seed);
    auto it = cache.find(key); if (it != cache.end()) return it->second;
    if (cache.size() > 8) cache.clear();
    GrassData& gd = cache[key];
    float sx = o.scl[0] == 0.f ? 1e-6f : fabsf(o.scl[0]), sy = o.scl[1] == 0.f ? 1e-6f : fabsf(o.scl[1]), sz = o.scl[2] == 0.f ? 1e-6f : fabsf(o.scl[2]);
    for (int i = 0; i < count; i++) {
        float lx = Hash01(i, 1, seed) - 0.5f, lz = Hash01(i, 2, seed) - 0.5f, ly = H01(p, lx, lz);
        float ang = Hash01(i, 3, seed) * 6.2831853f, lean = (Hash01(i, 4, seed) - 0.5f) * 0.5f, hh = bh * (0.6f + 0.8f * Hash01(i, 5, seed)), shade = Hash01(i, 6, seed);
        float w = 0.07f + 0.05f * Hash01(i, 7, seed);
        for (int cr = 0; cr < 2; cr++) { // dua bilah bersilang membentuk "X"
            float a = ang + cr * 1.5708f, dx = cosf(a) * w / sx, dz = sinf(a) * w / sz;
            V3 base{lx, ly, lz};
            gd.pts.push_back(V3{base.x - dx, base.y, base.z - dz});
            gd.pts.push_back(V3{base.x + dx, base.y, base.z + dz});
            gd.pts.push_back(V3{base.x + lean * hh / sx, base.y + hh / sy, base.z + lean * hh / sz});
            gd.shade.push_back(shade);
        }
    }
    return gd;
}
