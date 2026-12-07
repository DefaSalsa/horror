#include "audio3d.h"
#include <algorithm>
#include <cmath>

Pan Spatialize(const float lp[3], const float lr[3], const float sp[3], float radius, float volume) {
    const float vol = std::isfinite(volume) ? std::min(1.f, std::max(0.f, volume)) : 0.f;
    if (!(radius > 0.f)) return {vol, vol};
    const V3 d{sp[0] - lp[0], sp[1] - lp[1], sp[2] - lp[2]};
    const float dist = sqrtf(dot3(d, d));
    const float k = std::max(0.f, 1.f - dist / radius), amp = vol * k * k;
    if (amp <= 0.f) return {0.f, 0.f};
    float pan = 0.f; // -1 kiri .. +1 kanan
    if (dist > 1e-4f) {
        const V3 right = rotXYZ(V3{1, 0, 0}, lr);
        pan = std::max(-1.f, std::min(1.f, dot3(d * (1.f / dist), right))) * std::min(1.f, dist);
    }
    const float ang = (pan + 1.f) * 0.78539816f; // 0 .. pi/2
    float back = 0.f; // 0 depan .. 1 tepat di belakang
    if (dist > 1e-4f) { const V3 f = rotXYZ(V3{0, 0, 1}, lr); back = std::max(0.f, -dot3(d * (1.f / dist), f)) * std::min(1.f, dist); }
    const float g = amp * (1.f - 0.15f * back);
    Pan out{g * cosf(ang), g * sinf(ang)};
    out.lp = 0.6f * back;
    out.wet = 0.35f * std::min(1.f, dist / radius);
    return out;
}

void ApplyGainRamp(float* buf, int frames, Pan from, Pan to) {
    if (!buf || frames <= 0) return;
    for (int i = 0; i < frames; i++) {
        const float t = (float)(i + 1) / (float)frames;
        buf[i * 2] *= from.l + (to.l - from.l) * t;
        buf[i * 2 + 1] *= from.r + (to.r - from.r) * t;
    }
}

void BuildOccluders(const std::vector<Obj>& objs, std::vector<OccBox>& out) {
    out.clear();
    for (const Obj& w : objs) {
        if (!w.active || w.type != 2) continue;
        OccBox b;
        for (int k = 0; k < 3; k++) { b.c[k] = w.pos[k]; b.h[k] = fabsf(w.scl[k]) * 0.5f; }
        const V3 ax[3] = {rotXYZ(V3{1, 0, 0}, w.rot), rotXYZ(V3{0, 1, 0}, w.rot), rotXYZ(V3{0, 0, 1}, w.rot)};
        for (int k = 0; k < 3; k++) { b.ax[k * 3] = ax[k].x; b.ax[k * 3 + 1] = ax[k].y; b.ax[k * 3 + 2] = ax[k].z; }
        out.push_back(b);
    }
}

// Garis (a -> b) memotong kotak berotasi?
static bool SegHitsBox(const OccBox& o, V3 a, V3 b) {
    const V3 rel = a - V3{o.c[0], o.c[1], o.c[2]}, dir = b - a;
    float t0 = 0.f, t1 = 1.f;
    for (int k = 0; k < 3; k++) {
        const V3 ax{o.ax[k * 3], o.ax[k * 3 + 1], o.ax[k * 3 + 2]};
        const float s = dot3(rel, ax), v = dot3(dir, ax), half = o.h[k];
        if (fabsf(v) < 1e-6f) { if (fabsf(s) > half) return false; continue; }
        float p = (-half - s) / v, q = (half - s) / v;
        t0 = std::max(t0, std::min(p, q)); t1 = std::min(t1, std::max(p, q));
        if (t0 > t1) return false;
    }
    return true;
}

// Titik di dalam kotak?
static bool InsideBox(const OccBox& o, V3 p) {
    const V3 r = p - V3{o.c[0], o.c[1], o.c[2]};
    for (int k = 0; k < 3; k++) if (fabsf(dot3(r, V3{o.ax[k * 3], o.ax[k * 3 + 1], o.ax[k * 3 + 2]})) > o.h[k]) return false;
    return true;
}

Occl AudioOcclusion(const std::vector<OccBox>& boxes, const float l[3], const float s[3]) {
    Occl o; const V3 a{l[0], l[1], l[2]}, b{s[0], s[1], s[2]};
    for (const OccBox& w : boxes) {
        // Kotak yang berisi pendengar atau sumber (mis. lantai/ruangan sendiri) tidak dianggap penghalang.
        if (InsideBox(w, a) || InsideBox(w, b)) continue;
        if (SegHitsBox(w, a, b)) o.walls++;
    }
    if (o.walls > 0) { o.gain = powf(0.55f, (float)std::min(o.walls, 4)); o.muffle = std::min(0.9f, 0.6f + 0.1f * (float)o.walls); }
    return o;
}

Occl AudioOcclusion(const std::vector<Obj>& objs, const float l[3], const float s[3]) {
    std::vector<OccBox> boxes; BuildOccluders(objs, boxes);
    return AudioOcclusion(boxes, l, s);
}

void AudioOcclusionBatch(const std::vector<OccBox>& boxes, const float l[3], const float* src, int count, Occl* out) {
    for (int i = 0; i < count; i++) out[i] = AudioOcclusion(boxes, l, src + (size_t)i * 3);
}

Pan ApplyOcclusion(Pan p, const Occl& o) {
    p.l *= o.gain; p.r *= o.gain;
    p.lp = 1.f - (1.f - p.lp) * (1.f - o.muffle);
    return p;
}

void ApplyVoiceFx(VoiceFx& fx, float* buf, int frames, int rate, const Pan& to) {
    if (!buf || frames <= 0) return;
    const float lp = std::min(0.95f, std::max(0.f, to.lp)), alpha = 1.f - lp; // alpha 1 = tanpa redaman
    if (lp > 0.001f) for (int i = 0; i < frames; i++) for (int c = 0; c < 2; c++) { fx.y[c] += alpha * (buf[i * 2 + c] - fx.y[c]); buf[i * 2 + c] = fx.y[c]; }
    else { const int i = frames - 1; fx.y[0] = buf[i * 2]; fx.y[1] = buf[i * 2 + 1]; }
    const float wet = std::min(0.6f, std::max(0.f, to.wet));
    if (wet <= 0.001f && fx.echo.empty()) return;
    const int len = std::max(1, rate * 9 / 100); // jeda ~90 ms
    if ((int)fx.echo.size() != len * 2) { fx.echo.assign((size_t)len * 2, 0.f); fx.pos = 0; }
    for (int i = 0; i < frames; i++) for (int c = 0; c < 2; c++) {
        float& d = fx.echo[(size_t)fx.pos * 2 + c];
        const float out = buf[i * 2 + c] + wet * d;
        d = out * 0.5f; // umpan balik: ekor gema meluruh
        buf[i * 2 + c] = out;
        if (c == 1) fx.pos = (fx.pos + 1) % len;
    }
}
