#include "script.h"
#include <cstdio>
#include "log.h"

namespace {
float VarGet(const ScriptInput& in, const std::string& n) {
    if (!in.vars) return 0.f;
    auto it = in.vars->find(n); return it == in.vars->end() ? 0.f : it->second;
}
std::string FmtNum(float v) { char b[32]; snprintf(b, sizeof b, "%g", v); return b; }
// Ganti {nama} dengan nilai variabel; "{" tanpa penutup dibiarkan apa adanya.
std::string Subst(const std::string& t, const ScriptInput& in) {
    std::string r;
    for (size_t i = 0; i < t.size(); i++) {
        if (t[i] == '{') { size_t e = t.find('}', i + 1); if (e != std::string::npos) { r += FmtNum(VarGet(in, t.substr(i + 1, e - i - 1))); i = e; continue; } }
        r.push_back(t[i]);
    }
    return r;
}
bool EvalIf(const VNode& a, const Obj& o, const ScriptInput& in) {
    int src = (int)a.v[1];
    float l = src == 1 ? o.pos[0] : src == 2 ? o.pos[1] : src == 3 ? o.pos[2] : VarGet(in, a.text), r = a.v[0];
    switch (a.key) { case 0: return l == r; case 1: return l != r; case 2: return l < r; case 3: return l <= r; case 4: return l > r; default: return l >= r; }
}
} // namespace

void RunScript(Obj& o, float dt, bool justStarted, const ScriptInput& in, bool collided) {
    if (justStarted) for (VNode& n : o.nodes) n.st = -1.f; // timer Wait mulai dari nol tiap Play/pindah scene
    bool stop = false; // true = hentikan semua skrip objek ini pada langkah ini (scene diganti / objek mematikan diri)
    // Jalankan rantai aksi mulai dari node idx. fresh = kejadian baru (aksi "sekali per kejadian" boleh jalan).
    auto walk = [&](int idx, bool fresh) {
        int steps = 0;
        while (idx >= 0 && idx < (int)o.nodes.size() && steps++ < 32) {
            VNode& a = o.nodes[idx];
            if (a.kind == 10) {
                V3 d{a.v[0] * dt, a.v[1] * dt, a.v[2] * dt};
                if (a.key == 1 || a.key == 2) { float yr[3] = {0.f, a.key == 1 ? in.camYaw : o.rot[1], 0.f}; d = rotXYZ(d, yr); } // putar vektor gerak mengikuti yaw
                o.pos[0] += d.x; o.pos[1] += d.y; o.pos[2] += d.z;
            }
            else if (a.kind == 11) { for (int k = 0; k < 3; k++) o.rot[k] += a.v[k] * dt; }
            else if (a.kind == 12) { for (int k = 0; k < 3; k++) o.pos[k] = a.v[k]; }
            else if (a.kind == 13 && fresh) Log("[" + o.name + "] " + (a.text.empty() ? std::string("node Log dijalankan") : Subst(a.text, in)));
            else if (a.kind == NODE_PLAY_SOUND && fresh) {
                const std::string& snd = a.text.empty() ? o.sound : a.text;
                if (!snd.empty()) {
                    if (a.v[0] > 0.f && in.playSoundAt) in.playSoundAt(snd, V3{o.pos[0], o.pos[1], o.pos[2]}, a.v[0], a.v[1] > 0.f ? a.v[1] : 1.f); // 3D: dari posisi objek ini
                    else if (in.playSound) in.playSound(snd);
                }
            }
            else if (a.kind == NODE_UI_OPEN && fresh && in.openUI && !a.text.empty()) in.openUI(a.text);
            else if (a.kind == NODE_LOAD_SCENE && in.loadScene && !a.text.empty()) { in.loadScene(a.text); stop = true; return; } // scene akan diganti: hentikan skrip objek ini
            else if (a.kind == NODE_SAVE_GAME && fresh && in.saveGame) in.saveGame((int)a.v[0]);
            else if (a.kind == NODE_LOAD_GAME && fresh && in.loadGame) { in.loadGame((int)a.v[0]); stop = true; return; } // scene akan diganti
            else if (a.kind == NODE_GLIDE && fresh && !a.text.empty()) {
                o.glideTo = a.text; o.glideT = 0.f; o.glideDur = a.v[0] > 0.f ? a.v[0] : 0.001f;
                for (int k = 0; k < 3; k++) { o.glideFrom[k] = o.pos[k]; o.glideFrom[k + 3] = o.rot[k]; }
            }
            else if (a.kind == NODE_LOOK_AT && fresh && a.v[2] != 0.f && in.lookCamera) in.lookCamera(a.text, a.v[0], a.v[1]); // memutar Camera aktif
            else if (a.kind == NODE_LOOK_AT && fresh) {
                if (a.text.empty()) { o.looking = false; o.lookAt.clear(); } // nama kosong = lepas kunci
                else {
                    o.lookAt = a.text; o.looking = true; o.lookT = 0.f; o.lookDur = a.v[0] > 0.f ? a.v[0] : 0.001f; o.lookHold = a.v[1];
                    o.lookFrom[0] = o.rot[0]; o.lookFrom[1] = o.rot[1];
                }
            }
            else if (a.kind == NODE_CAM_FX && fresh && in.fx) FxStart(*in.fx, a.key, a.v[0], a.v[1], (int)a.v[2]);
            else if (a.kind == NODE_LOCK_INPUT && in.fx) in.fx->locked = a.v[0] != 0.f;
            else if (a.kind == NODE_DIALOG && fresh && in.dialog) in.dialog(a.text, a.v[0]);
            else if (a.kind == NODE_OBJECTIVE && fresh && in.objective) in.objective(a.text);
            else if (a.kind == NODE_UI_CLOSE && fresh && in.closeUI) in.closeUI();
            else if (a.kind == NODE_UI_HUD && in.setHud && !a.text.empty()) in.setHud(a.text, a.v[0] != 0.f);
            else if (a.kind == NODE_SET_SCALE) { for (int k = 0; k < 3; k++) o.scl[k] = a.v[k]; }
            else if (a.kind == NODE_SET_ROTATION) { for (int k = 0; k < 3; k++) o.rot[k] = a.v[k]; }
            else if (a.kind == NODE_SET_VAR && in.vars && !a.text.empty()) (*in.vars)[a.text] = a.v[0];
            else if (a.kind == NODE_ADD_VAR && fresh && in.vars && !a.text.empty()) (*in.vars)[a.text] += a.v[0];
            else if (a.kind == NODE_JUMP) {
                for (Comp& c : o.comps) if (c.kind == CK_Rigidbody && c.v[2] < 0.5f && (c.ground > 0.f || a.v[1] != 0.f)) { c.st[1] = a.v[0]; c.ground = 0.f; break; }
            }
            else if (a.kind == NODE_IF) { idx = EvalIf(a, o, in) ? a.next : a.next2; continue; }
            else if (a.kind == NODE_SET_ACTIVE) {
                const bool on = a.v[0] != 0.f;
                if (a.text.empty() || a.text == o.name) { o.active = on; if (!on) { stop = true; return; } } // mematikan diri: sisa rantai tidak jalan
                else if (in.setActive) in.setActive(a.text, on);
            }
            else if (a.kind == NODE_WAIT) {
                if (!(a.v[0] > 0.f)) { idx = a.next; continue; } // tanpa jeda: langsung lanjut
                if (a.st < 0.f) a.st = 0.f; // mulai menunggu (bila sudah menunggu, kejadian ini diabaikan)
                return;                      // rantai berhenti di sini; dilanjutkan Wait saat waktunya habis
            }
            idx = a.next;
        }
    };
    // Timer Wait: maju per langkah; habis -> lanjutkan rantai setelah node Wait sebagai kejadian baru.
    for (size_t i = 0; i < o.nodes.size() && !stop; i++) {
        VNode& w = o.nodes[i];
        if (w.kind != NODE_WAIT || w.st < 0.f) continue;
        w.st += dt;
        if (w.st >= w.v[0]) { w.st = -1.f; walk(w.next, true); }
    }
    for (size_t e = 0; e < o.nodes.size() && !stop; e++) {
        const VNode& ev = o.nodes[e];
        if (ev.kind > NODE_ON_COLLISION) continue;
        bool fire = false, fresh = false;
        if (ev.kind == 0) { fire = justStarted; fresh = true; }
        else if (ev.kind == 1) fire = true;
        else if (ev.kind == NODE_ON_COLLISION) { fire = collided; fresh = true; }
        else {
            int k = (ev.key < 0 || ev.key >= kKeyCount) ? 0 : ev.key;
            fire = in.down[k];
            fresh = in.pressed[k];
        }
        if (!fire) continue;
        walk(ev.next, fresh);
    }
}
