#include "sim.h"
#include <cmath>

bool WantsMouseCapture(const std::vector<Obj>& objs) {
    for (const Obj& o : objs) if (o.active) for (const Comp& c : o.comps) if (c.kind == CK_MouseLook && c.v[2] < 0.5f) return true;
    return false;
}

void SimStep(std::vector<Obj>& objs, Physics& phys, std::vector<char>& hit, float dt, bool justStarted, const ScriptInput& in) {
    if (justStarted && in.vars && !in.keepVars) in.vars->clear();
    if (justStarted && in.fx && !in.keepVars) *in.fx = CamFx{}; // efek/kunci dibersihkan saat Play/Mulai Ulang; pindah scene (keepVars) membawanya (mis. fade keluar -> scene baru -> fade masuk)
    ScriptInput ctx = in; // salinan + yaw kamera aktif (untuk Move relatif kamera)
    if (in.fx && in.fx->locked) { // Lock Input: skrip tidak melihat tombol/mouse pemain
        for (int k = 0; k < kKeyCount; k++) ctx.down[k] = ctx.pressed[k] = false;
        ctx.mouseDX = ctx.mouseDY = 0.f; ctx.lookTouch = false;
    }
    for (const Obj& c : objs) if (c.active && c.type == 6) { ctx.camYaw = c.rot[1]; break; }
    ctx.lookCamera = [&objs](const std::string& target, float dur, float hold) { // Look At pada Camera aktif
        for (Obj& c : objs) if (c.active && c.type == 6) {
            if (target.empty()) { c.looking = false; c.lookAt.clear(); }
            else { c.lookAt = target; c.looking = true; c.lookT = 0.f; c.lookDur = dur > 0.f ? dur : 0.001f; c.lookHold = hold; c.lookFrom[0] = c.rot[0]; c.lookFrom[1] = c.rot[1]; }
            break;
        }
    };
    ctx.setActive = [&objs](const std::string& name, bool on) { for (Obj& t : objs) if (t.name == name) t.active = on; }; // node Set Active untuk objek lain
    for (size_t oi = 0; oi < objs.size(); oi++) {
        Obj& o = objs[oi];
        if (!o.active) continue;
        RunScript(o, dt, justStarted, ctx, oi < hit.size() && hit[oi]);
        for (auto& c : o.comps) {
            if (c.kind == 0) { for (int k = 0; k < 3; k++) o.rot[k] += c.v[k] * dt; }
            else if (c.kind == CK_MeshAnim) c.st[0] += dt;
            else if (c.kind == CK_SkelAnim) c.st[0] += dt * c.v[1];
            else if (c.kind == 1) { for (int k = 0; k < 3; k++) o.pos[k] += c.v[k] * dt; }
            else if (c.kind == 2) {
                if (c.st[2] == 0.f) { c.st[1] = o.pos[1]; c.st[2] = 1.f; }
                c.st[0] += dt * c.v[1];
                o.pos[1] = c.st[1] + fabsf(sinf(c.st[0])) * c.v[0];
            } else if (c.kind == CK_MouseLook) {
                if (c.v[2] >= 0.5f && !ctx.down[47] && !ctx.lookTouch) continue; // mode "klik kanan": hanya saat Mouse Kanan ditahan (atau jari menggeser di layar sentuh)
                float sens = std::isfinite(c.v[0]) ? c.v[0] : 0.f, inv = c.v[1] >= 0.5f ? -1.f : 1.f;
                o.rot[1] += ctx.mouseDX * sens;
                o.rot[0] += ctx.mouseDY * sens * inv;
                if (o.rot[0] > 89.f) o.rot[0] = 89.f; else if (o.rot[0] < -89.f) o.rot[0] = -89.f;
            } else if (c.kind == CK_Darkness && c.v[2] > 0.f && c.st[0] < c.v[2]) {
                if (c.st[0] == 0.f) c.st[1] = c.v[0]; // cahaya awal
                c.st[0] += dt;
                const float f = c.st[0] < c.v[2] ? c.st[0] / c.v[2] : 1.f;
                c.v[0] = c.st[1] + (c.v[1] - c.st[1]) * f;
            } else if (c.kind == 3) {
                c.st[0] -= c.v[0] * dt;
                o.pos[1] += c.st[0] * dt;
                if (o.pos[1] < c.v[1]) { o.pos[1] = c.v[1]; c.st[0] = -c.st[0] * 0.5f; if (fabsf(c.st[0]) < 0.3f) c.st[0] = 0.f; }
            }
        }
    }
    phys.Step(objs, dt, hit); // hasil enter dipakai event On Collision pada langkah berikutnya
    // Follow: objek yang punya target mengikuti posisi target + offset (mis. Camera yang "ada di dalam" Player)
    for (size_t oi = 0; oi < objs.size(); oi++) {
        Obj& o = objs[oi];
        if (!o.active || o.follow.empty()) continue;
        for (size_t ti = 0; ti < objs.size(); ti++) {
            const Obj& t = objs[ti];
            if (ti == oi || !t.active || t.name != o.follow) continue;
            for (int k = 0; k < 3; k++) o.pos[k] = t.pos[k] + o.followOff[k];
            break;
        }
    }
    // Glide To (cutscene): diproses setelah Follow supaya menimpanya selama bergerak.
    for (Obj& o : objs) {
        if (!o.active || o.glideTo.empty()) continue;
        const Obj* dst = nullptr;
        for (const Obj& t : objs) if (&t != &o && t.name == o.glideTo) { dst = &t; break; }
        if (!dst) { o.glideTo.clear(); continue; }
        o.glideT += dt;
        float f = o.glideT < o.glideDur ? o.glideT / o.glideDur : 1.f;
        const float e = f * f * (3.f - 2.f * f);
        for (int k = 0; k < 3; k++) {
            o.pos[k] = o.glideFrom[k] + (dst->pos[k] - o.glideFrom[k]) * e;
            o.rot[k] = o.glideFrom[k + 3] + std::remainder(dst->rot[k] - o.glideFrom[k + 3], 360.f) * e;
        }
        if (f >= 1.f) o.glideTo.clear();
    }
    // Look At: setelah Glide To (menimpa rotasi X/Y), supaya jumpscare bisa meluncur ke titik lalu menatap monster.
    for (Obj& o : objs) {
        if (!o.active || !o.looking) continue;
        const Obj* dst = nullptr;
        for (const Obj& t : objs) if (&t != &o && t.active && t.name == o.lookAt) { dst = &t; break; }
        if (!dst) { o.looking = false; continue; }
        float want[2];
        if (!LookAngles(V3{o.pos[0], o.pos[1], o.pos[2]}, V3{dst->pos[0], dst->pos[1], dst->pos[2]}, want[0], want[1])) continue; // tepat di titik yang sama: pertahankan arah
        o.lookT += dt;
        const float f = o.lookT < o.lookDur ? o.lookT / o.lookDur : 1.f;
        const float e = f * f * (3.f - 2.f * f);
        o.rot[0] = o.lookFrom[0] + (want[0] - o.lookFrom[0]) * e;
        o.rot[1] = std::remainder(o.lookFrom[1] + std::remainder(want[1] - o.lookFrom[1], 360.f) * e, 360.f); // dirapikan ke -180..180
        if (f >= 1.f && o.lookHold >= 0.f && o.lookT - o.lookDur >= o.lookHold) o.looking = false; // hold 0 = berhenti begitu selesai menoleh; hold < 0 = terkunci terus
    }
    if (in.fx) FxTick(*in.fx, dt);
}

bool LookAngles(V3 from, V3 to, float& pitch, float& yaw) {
    const V3 d = to - from;
    const float hz = sqrtf(d.x * d.x + d.z * d.z), len = sqrtf(hz * hz + d.y * d.y);
    if (len < 1e-5f) return false;
    yaw = hz < 1e-5f ? 0.f : atan2f(d.x, d.z) * 57.29578f;      // forward = (cos p sin y, -sin p, cos p cos y)
    pitch = atan2f(-d.y, hz) * 57.29578f;
    if (pitch > 89.f) pitch = 89.f; else if (pitch < -89.f) pitch = -89.f;
    return true;
}
