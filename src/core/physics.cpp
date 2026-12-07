#include "physics.h"
#include "terrain.h"
#include <algorithm>
#include <cmath>

static const float kGravity = 9.8f;
static const float kMaxSub = 1.f / 120.f;

static const Comp* FindComp(const Obj& o, int kind) {
    for (const Comp& c : o.comps) if (c.kind == kind) return &c;
    return nullptr;
}
static Comp* FindComp(Obj& o, int kind) {
    for (Comp& c : o.comps) if (c.kind == kind) return &c;
    return nullptr;
}
static float Axis(const V3& v, int i) { return i == 0 ? v.x : (i == 1 ? v.y : v.z); }
static void SetAxis(V3& v, int i, float f) { if (i == 0) v.x = f; else if (i == 1) v.y = f; else v.z = f; }

bool ShapeOf(const Obj& o, Shape& s) {
    const Comp* c = FindComp(o, CK_Collider);
    if (!c) return false;
    float hx = 0.5f * std::fabs(o.scl[0]), hy = 0.5f * std::fabs(o.scl[1]), hz = 0.5f * std::fabs(o.scl[2]);
    s.c = V3{o.pos[0], o.pos[1], o.pos[2]};
    s.type = c->v[0] >= 0.5f ? 1 : 0;
    s.half = V3{hx, hy, hz};
    s.r = std::max(hx, std::max(hy, hz));
    s.trigger = c->v[1] >= 0.5f;
    return true;
}

// Box a vs box b: dorong a keluar lewat sumbu penetrasi terkecil.
static bool BoxBox(V3 ca, V3 ha, V3 cb, V3 hb, V3& mtv) {
    V3 d = ca - cb;
    float pen[3], sgn[3];
    for (int i = 0; i < 3; i++) {
        float di = Axis(d, i);
        pen[i] = Axis(ha, i) + Axis(hb, i) - std::fabs(di);
        if (pen[i] <= 0.f) return false;
        sgn[i] = di < 0.f ? -1.f : 1.f;
    }
    int m = 0;
    for (int i = 1; i < 3; i++) if (pen[i] < pen[m]) m = i;
    mtv = V3{0, 0, 0};
    SetAxis(mtv, m, pen[m] * sgn[m]);
    return true;
}

// Bola a vs box b.
static bool SphereBox(V3 c, float r, V3 cb, V3 hb, V3& mtv) {
    V3 d = c - cb;
    V3 q{std::max(-hb.x, std::min(hb.x, d.x)), std::max(-hb.y, std::min(hb.y, d.y)), std::max(-hb.z, std::min(hb.z, d.z))};
    V3 diff = d - q;
    float dist2 = dot3(diff, diff);
    if (dist2 > 1e-10f) {
        float dist = std::sqrt(dist2);
        if (dist >= r) return false;
        mtv = diff * ((r - dist) / dist);
        return true;
    }
    // pusat bola di dalam box: pakai AABB bola
    return BoxBox(c, V3{r, r, r}, cb, hb, mtv);
}

bool Overlap(const Shape& a, const Shape& b, V3& mtv) {
    if (a.type == 0 && b.type == 0) return BoxBox(a.c, a.half, b.c, b.half, mtv);
    if (a.type == 1 && b.type == 1) {
        V3 d = a.c - b.c;
        float dist = std::sqrt(dot3(d, d)), pen = a.r + b.r - dist;
        if (pen <= 0.f) return false;
        V3 n = dist > 1e-6f ? d * (1.f / dist) : V3{0, 1, 0};
        mtv = n * pen;
        return true;
    }
    if (a.type == 1) return SphereBox(a.c, a.r, b.c, b.half, mtv);
    V3 m;
    if (!SphereBox(b.c, b.r, a.c, a.half, m)) return false; // bola b vs box a, lalu balik arah
    mtv = m * -1.f;
    return true;
}

static V3 Vel(const Comp* rb) { return V3{rb->st[0], rb->st[1], rb->st[2]}; }
static void SetVel(Comp* rb, V3 v) { rb->st[0] = v.x; rb->st[1] = v.y; rb->st[2] = v.z; }
static void Move(Obj& o, V3 d) { o.pos[0] += d.x; o.pos[1] += d.y; o.pos[2] += d.z; }

void Physics::Step(std::vector<Obj>& objs, float dt, std::vector<char>& enter) {
    enter.assign(objs.size(), 0);
    if (dt <= 0.f) return;
    for (Obj& o : objs) if (Comp* g = FindComp(o, CK_Rigidbody)) g->ground = 0.f; // diisi ulang oleh tumbukan di bawah
    int n = std::min(8, std::max(1, (int)std::ceil(dt / kMaxSub)));
    float h = dt / (float)n;
    int N = (int)objs.size();
    for (int s = 0; s < n; s++) {
        // 1) integrasi benda dinamis
        for (Obj& o : objs) {
            if (!o.active) continue;
            Comp* rb = FindComp(o, CK_Rigidbody);
            if (!rb || rb->v[2] >= 0.5f) continue;
            V3 v = Vel(rb);
            v.y -= kGravity * rb->v[0] * h;
            SetVel(rb, v);
            Move(o, v * h);
        }
        // 1b) terrain: benda dinamis tidak boleh menembus permukaan terrain (dihitung dari tinggi di titik pusat benda)
        for (const Obj& t : objs) {
            if (!t.active || t.type != OT_TERRAIN) continue;
            for (Obj& o : objs) {
                if (!o.active || &o == &t) continue;
                Comp* rb = FindComp(o, CK_Rigidbody);
                if (!rb || rb->v[2] >= 0.5f) continue;
                float gy;
                if (!TerrainWorldY(t, o.pos[0], o.pos[2], gy)) continue;
                Shape sh; float hy = ShapeOf(o, sh) ? (sh.type == 1 ? sh.r : sh.half.y) : 0.5f * std::fabs(o.scl[1]);
                if (o.pos[1] - hy < gy) {
                    o.pos[1] = gy + hy; rb->ground = 1.f;
                    V3 v = Vel(rb);
                    if (v.y < 0.f) { float e = (-v.y < 1.f) ? 0.f : rb->v[1]; v.y = -v.y * e; SetVel(rb, v); }
                }
            }
        }
        // 2) tumbukan antar pasangan
        std::set<std::pair<int, int>> cur;
        for (int i = 0; i < N; i++) {
            if (!objs[i].active) continue;
            Shape sa;
            if (!ShapeOf(objs[i], sa)) continue;
            for (int j = i + 1; j < N; j++) {
                if (!objs[j].active) continue;
                Comp* ra = FindComp(objs[i], CK_Rigidbody);
                Comp* rb = FindComp(objs[j], CK_Rigidbody);
                if (!ra && !rb) continue; // statis vs statis: abaikan
                Shape sb;
                if (!ShapeOf(objs[j], sb)) continue;
                ShapeOf(objs[i], sa); // posisi bisa berubah oleh resolusi sebelumnya
                V3 mtv;
                if (!Overlap(sa, sb, mtv)) continue;
                cur.insert({i, j});
                if (!prev_.count({i, j})) { enter[i] = 1; enter[j] = 1; }
                if (sa.trigger || sb.trigger) continue;
                bool dynA = ra && ra->v[2] < 0.5f, dynB = rb && rb->v[2] < 0.5f;
                if (!dynA && !dynB) continue;
                float len = std::sqrt(dot3(mtv, mtv));
                if (len < 1e-9f) continue;
                V3 nrm = mtv * (1.f / len); // arah dari b ke a
                if (dynA && dynB) {
                    Move(objs[i], mtv * 0.5f); Move(objs[j], mtv * -0.5f);
                    V3 va = Vel(ra), vb = Vel(rb);
                    if (nrm.y > 0.5f) ra->ground = 1.f; else if (nrm.y < -0.5f) rb->ground = 1.f;
                    float vrel = dot3(va - vb, nrm);
                    if (vrel < 0.f) {
                        float e = std::min(ra->v[1], rb->v[1]);
                        if (-vrel < 1.f) e = 0.f;
                        float imp = -(1.f + e) * vrel * 0.5f;
                        SetVel(ra, va + nrm * imp); SetVel(rb, vb - nrm * imp);
                    }
                } else if (dynA) {
                    Move(objs[i], mtv);
                    V3 v = Vel(ra); float vn = dot3(v, nrm);
                    if (nrm.y > 0.5f) ra->ground = 1.f; // didorong ke atas = menapak
                    if (vn < 0.f) { float e = (-vn < 1.f) ? 0.f : ra->v[1]; SetVel(ra, v - nrm * ((1.f + e) * vn)); }
                } else {
                    Move(objs[j], mtv * -1.f);
                    V3 v = Vel(rb); float vn = dot3(v, nrm * -1.f);
                    if (nrm.y < -0.5f) rb->ground = 1.f;
                    if (vn < 0.f) { float e = (-vn < 1.f) ? 0.f : rb->v[1]; SetVel(rb, v - (nrm * -1.f) * ((1.f + e) * vn)); }
                }
            }
        }
        prev_ = cur;
    }
}
