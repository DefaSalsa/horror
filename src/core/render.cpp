#include "render.h"
#include <algorithm>
#include "terrain.h"
#include "skeleton.h"

static const float kOrthoSize = 5.f; // setengah tinggi tampilan 2D (unit dunia)

bool CameraProject(const Obj& cam, V3 p, float w, float h, bool ortho, float& sx, float& sy, float& depth) {
    V3 eye{cam.pos[0], cam.pos[1], cam.pos[2]};
    V3 f = rotXYZ(V3{0, 0, 1}, cam.rot), r = rotXYZ(V3{1, 0, 0}, cam.rot), u = rotXYZ(V3{0, 1, 0}, cam.rot);
    V3 d = p - eye; float x = dot3(d, r), y = dot3(d, u), z = dot3(d, f);
    depth = z;
    if (ortho) { float sc = h / (2.f * kOrthoSize); sx = w * 0.5f + x * sc; sy = h * 0.5f - y * sc; return true; }
    if (z < 0.05f) return false;
    float foc = h * 0.9f; // sama dengan Scene view
    sx = w * 0.5f + x / z * foc; sy = h * 0.5f - y / z * foc; return true;
}

static const Comp* ActiveComp(const std::vector<Obj>& objs, int kind) {
    for (const Obj& o : objs) if (o.active) for (const Comp& c : o.comps) if (c.kind == kind) return &c;
    return nullptr;
}
float SceneAmbient(const std::vector<Obj>& objs) {
    const Comp* c = ActiveComp(objs, CK_Darkness);
    return c ? std::min(1.f, std::max(0.f, c->v[0])) : 1.f;
}

float LoopGain(const Obj& src, const Comp& c, const float* listener) {
    float vol = std::min(1.f, std::max(0.f, c.v[1]));
    if (c.v[0] <= 0.f) return vol;
    V3 d{src.pos[0] - listener[0], src.pos[1] - listener[1], src.pos[2] - listener[2]};
    float k = std::max(0.f, 1.f - sqrtf(dot3(d, d)) / c.v[0]);
    return vol * k * k;
}

// Apakah sinar dari p ke arah dir terhalang Cube lain (kotak berotasi).
static bool Blocked(const std::vector<Obj>& objs, int self, V3 p, V3 dir, float maxT = 1e9f) {
    for (int i = 0; i < (int)objs.size(); i++) {
        const Obj& o = objs[i];
        if (i == self || !o.active || (o.type != 2 && o.type != 3)) continue;
        if (o.type == 3) { // bola (radius = skala terbesar / 2): sinar-bola
            V3 oc = p - V3{o.pos[0], o.pos[1], o.pos[2]};
            float r = std::max(fabsf(o.scl[0]), std::max(fabsf(o.scl[1]), fabsf(o.scl[2]))) * 0.5f;
            float b = dot3(oc, dir), c = dot3(oc, oc) - r * r, disc = b * b - c;
            if (disc >= 0.f) { float t = -b - sqrtf(disc); if (t > 0.02f && t < maxT) return true; }
            continue;
        }
        const V3 ax[3] = {rotXYZ(V3{1, 0, 0}, o.rot), rotXYZ(V3{0, 1, 0}, o.rot), rotXYZ(V3{0, 0, 1}, o.rot)};
        const V3 rel = p - V3{o.pos[0], o.pos[1], o.pos[2]};
        float t0 = 0.02f, t1 = maxT;
        for (int k = 0; k < 3 && t0 <= t1; k++) {
            float s = dot3(rel, ax[k]), v = dot3(dir, ax[k]), half = fabsf(o.scl[k]) * 0.5f;
            if (fabsf(v) < 1e-6f) { if (fabsf(s) > half) t1 = -1.f; continue; }
            float a = (-half - s) / v, b = (half - s) / v;
            t0 = std::max(t0, std::min(a, b)); t1 = std::min(t1, std::max(a, b));
        }
        if (t0 <= t1) return true;
    }
    return false;
}

bool RenderFromCamera(const std::vector<Obj>& objs, float w, float h, bool ortho, const MeshLookup& meshOf, std::vector<ScreenTri>& out) {
    out.clear();
    const Obj* cam = nullptr;
    for (const Obj& o : objs) if (o.active && o.type == 6) { cam = &o; break; }
    if (!cam || w < 1.f || h < 1.f) return cam != nullptr;
    V3 eye{cam->pos[0], cam->pos[1], cam->pos[2]}, fwd = rotXYZ(V3{0, 0, 1}, cam->rot);
    V3 ldir = norm(V3{-0.4f, -1.f, -0.6f});
    for (const Obj& lo : objs) if (lo.active && lo.type == 5) { ldir = norm(rotXYZ(V3{0, 0, 1}, lo.rot)); break; }

    const float amb = SceneAmbient(objs);
    const Comp* torch = ortho ? nullptr : ActiveComp(objs, CK_Flashlight);
    const bool lit = torch || ActiveComp(objs, CK_Darkness);
    const float maxEdge = g_gfx.light < 0.34f ? 2.f : g_gfx.light < 0.67f ? 1.f : 0.6f;
    const bool shadows = !ortho && ActiveComp(objs, CK_SunShadow);
    const V3 right = rotXYZ(V3{1, 0, 0}, cam->rot), up = rotXYZ(V3{0, 1, 0}, cam->rot);

    for (int i = 0; i < (int)objs.size(); i++) {
        const Obj& o = objs[i];
        if (!o.active || (!(o.type >= 1 && o.type <= 4) && o.type != OT_MESH && o.type != OT_TERRAIN)) continue;
        if (!ortho && o.type != OT_TERRAIN) { // buang objek yang sepenuhnya di luar kerucut pandang (bola pembatas, konservatif)
            const float rad = 0.5f * sqrtf(o.scl[0] * o.scl[0] + o.scl[1] * o.scl[1] + o.scl[2] * o.scl[2]);
            const V3 dv = V3{o.pos[0], o.pos[1], o.pos[2]} - eye;
            const float cz = dot3(dv, fwd), cx = fabsf(dot3(dv, right)), cy = fabsf(dot3(dv, up));
            const float xl = (w * 0.5f) / (h * 0.9f), yl = 0.5f / 0.9f; // setengah lebar/tinggi per satuan kedalaman
            if (cz + rad < 0.05f || cx > cz * xl + rad * sqrtf(1.f + xl * xl) || cy > cz * yl + rad * sqrtf(1.f + yl * yl)) continue;
        }
        const bool texMesh = o.type != 1 && !o.sprite.empty(); // objek bertekstur (cube/sphere/plane/mesh/terrain)
        V3 base = texMesh ? V3{1.f, 1.f, 1.f} : o.type == OT_TERRAIN ? V3{.34f, .52f, .27f} : o.type == 2 ? V3{.62f, .66f, .80f} : o.type == 3 ? V3{.80f, .58f, .50f} : o.type == 4 ? V3{.45f, .55f, .45f}
                : o.type == OT_MESH ? V3{.72f, .72f, .76f} : V3{.9f, .9f, .9f};
        auto toWs = [&](V3 l) {
            V3 wv = rotXYZ(V3{l.x * o.scl[0], l.y * o.scl[1], l.z * o.scl[2]}, o.rot);
            return V3{o.pos[0] + wv.x, o.pos[1] + wv.y, o.pos[2] + wv.z};
        };
        // Satu segitiga dunia: pencahayaan, potong bidang dekat, proyeksi.
        auto emit = [&](V3 wa, V3 wb, V3 wc, V3 wn, const float* uv) {
            V3 cen = (wa + wb + wc) * (1.f / 3.f);
            float lam = std::max(0.f, dot3(wn, ldir * -1.f)), k = 0.f;
            if (shadows && lam > 0.f && Blocked(objs, i, cen, ldir * -1.f)) lam = 0.f;
            k = amb * (0.3f + 0.7f * lam);
            if (torch && torch->v[0] > 0.f) {
                V3 d = cen - eye; float dist = sqrtf(dot3(d, d));
                if (dist < torch->v[0] && dist > 1e-4f) {
                    V3 dn = d * (1.f / dist);
                    float outer = cosf(torch->v[1] * 0.0174533f), inner = cosf(torch->v[1] * 0.6f * 0.0174533f);
                    float cone = std::min(1.f, std::max(0.f, (dot3(dn, fwd) - outer) / std::max(1e-4f, inner - outer)));
                    float fall = 1.f - (dist / torch->v[0]) * (dist / torch->v[0]);
                    float add = torch->v[2] * cone * fall * (0.35f + 0.65f * std::max(0.f, -dot3(wn, dn)));
                    // Bayangan senter: sinar dari permukaan ke mata terhalang Cube/Sphere lain (kualitas senter Rendah = tanpa bayangan).
                    if (add > 0.f && g_gfx.light >= 0.34f && Blocked(objs, i, cen, dn * -1.f, dist - 0.05f)) add = 0.f;
                    k += add;
                }
            }
            struct P { float x, y, z, u, v; } in[3], cl[4];
            const V3 w3[3] = {wa, wb, wc};
            for (int q = 0; q < 3; q++) {
                V3 d = w3[q] - eye;
                in[q] = {dot3(d, right), dot3(d, up), dot3(d, fwd), uv ? uv[q * 2] : 0.f, uv ? uv[q * 2 + 1] : 0.f};
            }
            const float zn = 0.05f; int n = 0;
            for (int q = 0; q < 3; q++) {
                const P &p = in[q], &nx = in[(q + 1) % 3];
                bool pin = ortho || p.z >= zn, nin = ortho || nx.z >= zn;
                if (pin) cl[n++] = p;
                if (pin != nin) { float f = (zn - p.z) / (nx.z - p.z);
                    cl[n++] = {p.x + (nx.x - p.x) * f, p.y + (nx.y - p.y) * f, zn, p.u + (nx.u - p.u) * f, p.v + (nx.v - p.v) * f}; }
            }
            auto c8 = [&](float v) { return (unsigned char)(std::min(1.f, v * k * (0.5f + g_gfx.brightness)) * 255.f + 0.5f); };
            for (int j = 1; j + 1 < n; j++) {
                ScreenTri t; const P* p[3] = {&cl[0], &cl[j], &cl[j + 1]};
                for (int q = 0; q < 3; q++) {
                    float sc = ortho ? h / (2.f * kOrthoSize) : h * 0.9f / p[q]->z;
                    t.x[q] = w * 0.5f + p[q]->x * sc; t.y[q] = h * 0.5f - p[q]->y * sc;
                    if (uv) { t.u[q] = p[q]->u; t.v[q] = p[q]->v; }
                }
                t.r = c8(base.x); t.g = c8(base.y); t.b = c8(base.z);
                t.z = dot3(cen - eye, fwd); t.obj = i;
                if (uv) { t.spr = true; t.shaded = o.type != 1 || lit; }
                out.push_back(t);
            }
        };
        // Saat senter aktif, segitiga besar dipecah agar lingkaran cahayanya terlihat.
        auto split = [&](auto&& self, V3 a, V3 b, V3 c, V3 n, const float* uv, int depth) -> void {
            if ((torch || shadows) && depth < 12) {
                float l[3] = {dot3(b - a, b - a), dot3(c - b, c - b), dot3(a - c, a - c)};
                int e = l[0] >= l[1] && l[0] >= l[2] ? 0 : l[1] >= l[2] ? 1 : 2;
                V3 d = (a + b + c) * (1.f / 3.f) - eye;
                if (l[e] > maxEdge * maxEdge && sqrtf(dot3(d, d)) - sqrtf(l[e]) < (shadows ? 30.f : torch->v[0])) {
                    V3 p[3] = {a, b, c}; int i0 = e, i1 = (e + 1) % 3, i2 = (e + 2) % 3;
                    V3 m = (p[i0] + p[i1]) * 0.5f;
                    float u1[6] = {0, 0, 0, 0, 0, 0}, u2[6] = {0, 0, 0, 0, 0, 0};
                    if (uv) for (int q = 0; q < 2; q++) {
                        float mid = (uv[i0 * 2 + q] + uv[i1 * 2 + q]) * 0.5f;
                        u1[q] = uv[i0 * 2 + q]; u1[2 + q] = mid; u1[4 + q] = uv[i2 * 2 + q];
                        u2[q] = mid; u2[2 + q] = uv[i1 * 2 + q]; u2[4 + q] = uv[i2 * 2 + q];
                    }
                    self(self, p[i0], m, p[i2], n, uv ? u1 : nullptr, depth + 1);
                    self(self, m, p[i1], p[i2], n, uv ? u2 : nullptr, depth + 1);
                    return;
                }
            }
            emit(a, b, c, n, uv);
        };
        auto addT = [&](V3 a, V3 b, V3 c, V3 n, bool two, const float* uv = nullptr) {
            V3 wa = toWs(a), wb = toWs(b), wc = toWs(c);
            V3 wn = norm(rotXYZ(n, o.rot));
            V3 cen = (wa + wb + wc) * (1.f / 3.f);
            float facing = ortho ? dot3(wn, fwd * -1.f) : dot3(wn, eye - cen);
            if (facing < 0.f) { if (!two) return; wn = wn * -1.f; }
            split(split, wa, wb, wc, wn, uv, 0);
        };
        auto quad = [&](V3 a, V3 b, V3 c, V3 d, V3 n, bool two, const float* q = nullptr) { // q = UV 4 sudut (a,b,c,d), v tekstur ke bawah
            if (texMesh && q) { float t1[6] = {q[0], q[1], q[2], q[3], q[4], q[5]}, t2[6] = {q[0], q[1], q[4], q[5], q[6], q[7]}; addT(a, b, c, n, two, t1); addT(a, c, d, n, two, t2); }
            else { addT(a, b, c, n, two); addT(a, c, d, n, two); } };
        static const float kQ[8] = {0, 1, 1, 1, 1, 0, 0, 0};
        switch (o.type) {
            case 2: {
                V3 c[8] = {{-.5f, -.5f, -.5f}, {.5f, -.5f, -.5f}, {.5f, -.5f, .5f}, {-.5f, -.5f, .5f},
                           {-.5f, .5f, -.5f}, {.5f, .5f, -.5f}, {.5f, .5f, .5f}, {-.5f, .5f, .5f}};
                quad(c[0], c[1], c[2], c[3], V3{0, -1, 0}, false, kQ); quad(c[4], c[5], c[6], c[7], V3{0, 1, 0}, false, kQ);
                quad(c[0], c[1], c[5], c[4], V3{0, 0, -1}, false, kQ); quad(c[3], c[2], c[6], c[7], V3{0, 0, 1}, false, kQ);
                quad(c[0], c[3], c[7], c[4], V3{-1, 0, 0}, false, kQ); quad(c[1], c[2], c[6], c[5], V3{1, 0, 0}, false, kQ);
                break;
            }
            case 3: {
                const int SG = 16, RG = 10; const float PI = 3.14159265f;
                auto pt = [&](int rr, int ss) { float ph = PI * rr / RG, th = 2.f * PI * ss / SG;
                    return V3{.5f * sinf(ph) * cosf(th), .5f * cosf(ph), .5f * sinf(ph) * sinf(th)}; };
                for (int a = 0; a < RG; a++) for (int s = 0; s < SG; s++) {
                    V3 p0 = pt(a, s), p1 = pt(a, s + 1), p2 = pt(a + 1, s + 1), p3 = pt(a + 1, s);
                    float u0 = (float)s / SG, u1 = (float)(s + 1) / SG, v0 = (float)a / RG, v1 = (float)(a + 1) / RG; float sq[8] = {u0, v0, u1, v0, u1, v1, u0, v1};
                    quad(p0, p1, p2, p3, norm((p0 + p1 + p2 + p3) * 0.25f), false, sq);
                }
                break;
            }
            case 4: quad(V3{-.5f, 0, -.5f}, V3{.5f, 0, -.5f}, V3{.5f, 0, .5f}, V3{-.5f, 0, .5f}, V3{0, 1, 0}, true, kQ); break;
            case OT_TERRAIN: {
                const Mesh& tm = TerrainMesh(o);
                for (size_t k = 0; k + 2 < tm.idx.size(); k += 3) {
                    V3 a = tm.verts[tm.idx[k]], b = tm.verts[tm.idx[k + 1]], c = tm.verts[tm.idx[k + 2]]; float uvs[6]; bool wu = texMesh;
                    if (wu) for (int q = 0; q < 3; q++) { int u = tm.uvIdx[k + (size_t)q]; uvs[q * 2] = tm.uv[(size_t)u * 2]; uvs[q * 2 + 1] = 1.f - tm.uv[(size_t)u * 2 + 1]; }
                    addT(a, b, c, norm(cross(b - a, c - a)), true, wu ? uvs : nullptr);
                }
                static const GrassData noGrass;
                const GrassData& gr = g_gfx.grass < 0.34f ? noGrass : TerrainGrass(o);
                const V3 baseKeep = base;
                for (size_t k = 0; k + 2 < gr.pts.size(); k += g_gfx.grass < 0.67f ? 9 : 3) { float sh = gr.shade[k / 3]; base = V3{.18f + .14f * sh, .45f + .30f * sh, .12f + .08f * sh}; addT(gr.pts[k], gr.pts[k + 1], gr.pts[k + 2], V3{0, 1, 0}, true); }
                base = baseKeep;
                break;
            }
            case OT_MESH: {
                std::string meshPath = o.mesh;
                for (const Comp& ac : o.comps) if (ac.kind == CK_MeshAnim && ac.v[0] >= 2.f) { // animasi urutan OBJ
                    int fr = AnimFrameAt(ac.st[0], (int)ac.v[0], ac.v[1], ac.v[2] >= 0.5f);
                    if (!o.mesh.empty()) meshPath = AnimFramePath(o.mesh, fr);
                    break;
                }
                const Mesh* mp = (meshOf && !o.mesh.empty()) ? meshOf(meshPath) : nullptr;
                if (!mp && meshPath != o.mesh && meshOf) mp = meshOf(o.mesh); // frame hilang: pakai frame 0
                static thread_local Mesh skinned; static thread_local std::vector<Mat4> skPal; // animasi skeleton: pose dari palet tulang (jalur CPU)
                for (const Comp& ac : o.comps) if (ac.kind == CK_SkelAnim) {
                    if (const SkinnedModel* skm = FindSkinned(o.mesh)) { SkinPalette(*skm, (int)ac.v[0], ac.st[0], ac.v[2] >= 0.5f, skPal); SkinPose(*skm, skPal, skinned); mp = &skinned; }
                    break;
                }
                if (!mp) {
                    V3 px{.5f, 0, 0}, nx{-.5f, 0, 0}, py{0, .5f, 0}, ny{0, -.5f, 0}, pz{0, 0, .5f}, nz{0, 0, -.5f};
                    V3 ph[8][3] = {{px, py, pz}, {py, nx, pz}, {nx, ny, pz}, {ny, px, pz}, {py, px, nz}, {nx, py, nz}, {ny, nx, nz}, {px, ny, nz}};
                    for (auto& tr : ph) addT(tr[0], tr[1], tr[2], norm(cross(tr[1] - tr[0], tr[2] - tr[0])), true);
                    break;
                }
                for (size_t k = 0; k + 2 < mp->idx.size(); k += 3) {
                    int ia = mp->idx[k], ib = mp->idx[k + 1], ic = mp->idx[k + 2], n = (int)mp->verts.size();
                    if (ia < 0 || ib < 0 || ic < 0 || ia >= n || ib >= n || ic >= n) continue;
                    V3 a = mp->verts[ia], b = mp->verts[ib], c = mp->verts[ic];
                    float uvs[6]; bool withUV = false;
                    if (texMesh && mp->hasUV(k)) { // v OBJ ke atas, v tekstur ke bawah
                        for (int q = 0; q < 3; q++) { int u = mp->uvIdx[k + (size_t)q]; uvs[q * 2] = mp->uv[(size_t)u * 2]; uvs[q * 2 + 1] = 1.f - mp->uv[(size_t)u * 2 + 1]; }
                        withUV = true;
                    }
                    addT(a, b, c, norm(cross(b - a, c - a)), true, withUV ? uvs : nullptr);
                }
                break;
            }
            default: { // sprite: quad datar menghadap -z; UV dibalik di sumbu y karena y dunia ke atas (sama dengan Scene view)
                V3 a{-.5f, -.5f, 0}, b{.5f, -.5f, 0}, c{.5f, .5f, 0}, d{-.5f, .5f, 0};
                static const float t1[6] = {0, 1, 1, 1, 1, 0}, t2[6] = {0, 1, 1, 0, 0, 0};
                addT(a, b, c, V3{0, 0, -1}, true, t1); addT(a, c, d, V3{0, 0, -1}, true, t2);
                break;
            }
        }
    }
    std::sort(out.begin(), out.end(), [](const ScreenTri& a, const ScreenTri& b) { return a.z > b.z; });
    return true;
}
