#include "ui.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

// ---- Pengaturan pemain ----
static std::string ValidApi(const std::string& v) { // nama driver renderer: huruf kecil/angka/_ saja, maks 24 karakter; selain itu kosong (= Bawaan)
    if (v.empty() || v.size() > 24) return "";
    for (char c : v) if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return "";
    return v;
}
std::string SettingsText(const GameSettings& s) {
    char b[256]; snprintf(b, sizeof b, "volume=%g\nfullscreen=%d\ntouch=%d\nlight=%g\ngrass=%g\nbrightness=%g\nvsync=%d\nexclusive=%d\nres_w=%d\nres_h=%d\n", s.volume, s.fullscreen ? 1 : 0, s.showTouch ? 1 : 0, s.light, s.grass, s.brightness, s.vsync ? 1 : 0, s.exclusive ? 1 : 0, s.resW, s.resH);
    return std::string(b) + "api=" + ValidApi(s.api) + "\n";
}

GameSettings ParseSettings(const std::string& text) {
    GameSettings s; std::istringstream in(text); std::string l;
    while (std::getline(in, l)) {
        while (!l.empty() && (l.back() == '\r' || l.back() == '\n')) l.pop_back();
        size_t e = l.find('='); if (e == std::string::npos) continue;
        std::string k = l.substr(0, e), v = l.substr(e + 1);
        if (k == "api") { s.api = ValidApi(v); continue; } // satu-satunya nilai teks
        char* end = nullptr; float f = strtof(v.c_str(), &end);
        if (end == v.c_str() || !std::isfinite(f)) continue;
        if (k == "volume") s.volume = std::clamp(f, 0.f, 1.f);
        else if (k == "fullscreen") s.fullscreen = f != 0.f;
        else if (k == "touch") s.showTouch = f != 0.f;
        else if (k == "light") s.light = std::clamp(f, 0.f, 1.f);
        else if (k == "grass") s.grass = std::clamp(f, 0.f, 1.f);
        else if (k == "brightness") s.brightness = std::clamp(f, 0.f, 1.f);
        else if (k == "vsync") s.vsync = f != 0.f;
        else if (k == "exclusive") s.exclusive = f != 0.f;
        else if (k == "res_w") s.resW = (int)std::clamp(f, 0.f, 16384.f);
        else if (k == "res_h") s.resH = (int)std::clamp(f, 0.f, 16384.f);
    }
    return s;
}

bool SaveSettings(const char* path, const GameSettings& s) {
    std::ofstream f(path, std::ios::binary); if (!f) return false;
    f << SettingsText(s); return (bool)f;
}

bool LoadSettings(const char* path, GameSettings& out) {
    std::ifstream f(path, std::ios::binary); if (!f) return false;
    std::string t((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    out = ParseSettings(t); return true;
}

// ---- Simpan/muat layar buatan sendiri ----
static std::string Clean(std::string s) { for (char& c : s) if (c == '|' || c == '\n' || c == '\r') c = ' '; return s; }

std::string ScreensText(const std::vector<UIScreen>& v) {
    std::string t = "DSUI|3\n"; char b[256];
    for (const UIScreen& s : v) {
        snprintf(b, sizeof b, "|%g|%d\n", s.dim, s.hud ? 1 : 0); t += "screen|" + Clean(s.name) + b;
        for (const UIElem& e : s.elems) {
            snprintf(b, sizeof b, "elem|%d|%g|%g|%g|%g|%g|%g|", e.kind, e.ax, e.ay, e.ox, e.oy, e.w, e.h);
            t += b + Clean(e.action) + "|" + Clean(e.bind) + "|" + Clean(e.image) + "|" + Clean(e.font) + "|" + Clean(e.text) + "\n";
        }
    }
    return t;
}

static bool Fin(float f) { return std::isfinite(f); }

bool ParseScreens(const std::string& text, std::vector<UIScreen>& out) {
    std::istringstream in(text); std::string l; out.clear();
    if (!std::getline(in, l)) return false;
    while (!l.empty() && (l.back() == '\r' || l.back() == '\n')) l.pop_back();
    const int ver = l == "DSUI|1" ? 1 : l == "DSUI|2" ? 2 : l == "DSUI|3" ? 3 : 0;
    if (!ver) return false;
    while (std::getline(in, l)) {
        while (!l.empty() && (l.back() == '\r' || l.back() == '\n')) l.pop_back();
        if (l.rfind("screen|", 0) == 0) {
            if (out.size() >= 16) break;
            std::string rest = l.substr(7); size_t bar = rest.find('|');
            UIScreen s; s.name = bar == std::string::npos ? rest : rest.substr(0, bar);
            if (bar != std::string::npos) {
                char* end = nullptr; float d = strtof(rest.c_str() + bar + 1, &end); s.dim = Fin(d) ? std::clamp(d, 0.f, 1.f) : 0.6f;
                if (end && *end == '|') s.hud = strtol(end + 1, nullptr, 10) != 0; // field ke-4 (file lama tidak punya = bukan hud)
            }
            if (s.name.empty()) s.name = "layar";
            out.push_back(s);
        } else if (l.rfind("elem|", 0) == 0 && !out.empty() && out.back().elems.size() < 64) {
            // kind|ax|ay|ox|oy|w|h|action|bind[|gambar (v2+)][|font (v3)]|teks (teks = sisa baris)
            const int nf = ver == 1 ? 9 : ver == 2 ? 10 : 11; std::vector<std::string> f; size_t p = 5;
            for (int i = 0; i < nf; i++) { size_t q = l.find('|', p); if (q == std::string::npos) { f.clear(); break; } f.push_back(l.substr(p, q - p)); p = q + 1; }
            if ((int)f.size() != nf) continue;
            UIElem e; e.text = l.substr(p); e.action = f[7]; e.bind = f[8]; if (ver >= 2) e.image = f[9]; if (ver == 3) e.font = f[10];
            e.kind = std::clamp((int)strtol(f[0].c_str(), nullptr, 10), 0, 4);
            float v[6]; for (int i = 0; i < 6; i++) { v[i] = strtof(f[(size_t)i + 1].c_str(), nullptr); if (!Fin(v[i])) v[i] = 0.f; }
            e.ax = std::clamp(v[0], 0.f, 1.f); e.ay = std::clamp(v[1], 0.f, 1.f);
            e.ox = std::clamp(v[2], -4000.f, 4000.f); e.oy = std::clamp(v[3], -4000.f, 4000.f);
            e.w = std::clamp(v[4], 8.f, 4000.f); e.h = std::clamp(v[5], 8.f, 4000.f);
            out.back().elems.push_back(e);
        }
    }
    return true;
}

bool SaveScreens(const char* path, const std::vector<UIScreen>& v) {
    std::ofstream f(path, std::ios::binary); if (!f) return false;
    f << ScreensText(v); return (bool)f;
}

bool LoadScreens(const char* path, std::vector<UIScreen>& out) {
    std::ifstream f(path, std::ios::binary); if (!f) return false;
    std::string t((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return ParseScreens(t, out);
}

// ---- Layar bawaan ----
static UIElem E(int kind, const char* text, float oy, const char* action = "", const char* bind = "", float w = 320, float h = 56) {
    UIElem e; e.kind = kind; e.text = text; e.oy = oy; e.action = action; e.bind = bind; e.w = w; e.h = h; return e;
}

UIMenu::UIMenu() {
    UIScreen p; p.name = "pause";
    p.elems = {E(UI_Panel, "", 0, "", "", 440, 440), E(UI_Label, "Jeda", -160, "", "", 320, 48),
               E(UI_Button, "Lanjutkan", -80, "resume"), E(UI_Button, "Pengaturan", -10, "open:settings"),
               E(UI_Button, "Mulai Ulang", 60, "restart"), E(UI_Button, "Keluar", 130, "quit")};
    UIScreen s; s.name = "settings";
    s.elems = {E(UI_Panel, "", 0, "", "", 520, 440), E(UI_Label, "Pengaturan", -160, "", "", 400, 48),
               E(UI_Slider, "Volume", -80, "", "volume", 400), E(UI_Button, "Grafis", -10, "open:graphics", "", 400),
               E(UI_Toggle, "Kontrol Sentuh", 60, "", "touch", 400), E(UI_Button, "Kembali", 140, "back", "", 400)};
    UIScreen g; g.name = "graphics";
    g.elems = {E(UI_Panel, "", 0, "", "", 520, 640), E(UI_Label, "Grafis", -270, "", "", 400, 48),
               E(UI_Slider, "Kualitas Senter", -205, "", "light", 400), E(UI_Slider, "Rumput", -145, "", "grass", 400),
               E(UI_Slider, "Kecerahan", -85, "", "brightness", 400), E(UI_Toggle, "VSync", -25, "", "vsync", 400),
               E(UI_Slider, "Mode Layar", 35, "", "mode", 400), E(UI_Slider, "Resolusi", 95, "", "resolution", 400),
               E(UI_Slider, "API Grafis", 155, "", "api", 400), E(UI_Button, "Kembali", 245, "back", "", 400)};
    screens = {p, s, g};
}

void UIMenu::Merge(const std::vector<UIScreen>& v) {
    Close();
    for (const UIScreen& n : v) {
        bool found = false;
        for (UIScreen& s : screens) if (s.name == n.name) { s = n; found = true; break; }
        if (!found) screens.push_back(n);
    }
}

const UIScreen* UIMenu::Current() const { return stack_.empty() ? nullptr : &screens[(size_t)stack_.back()]; }

bool UIMenu::Open(const std::string& name) {
    for (size_t i = 0; i < screens.size(); i++) if (screens[i].name == name) {
        stack_.push_back((int)i); focus_ = 0; hover_ = pressed_ = -1;
        auto it = Interactive(); focus_ = it.empty() ? -1 : it[0]; return true;
    }
    return false;
}

void UIMenu::Close() { stack_.clear(); focus_ = -1; hover_ = pressed_ = -1; }

void UIMenu::Back(UIEvents& ev) {
    if (stack_.empty()) return;
    if (stack_.size() == 1) { Close(); ev.resume = true; return; }
    stack_.pop_back(); hover_ = pressed_ = -1;
    auto it = Interactive(); focus_ = it.empty() ? -1 : it[0];
}

void UIMenu::Toggle(UIEvents& ev) { if (!Active()) Open("pause"); else Back(ev); }

// ---- Util ----
std::vector<int> UIMenu::Interactive() const {
    std::vector<int> r; const UIScreen* s = Current(); if (!s) return r;
    for (size_t i = 0; i < s->elems.size(); i++) if (s->elems[i].kind >= UI_Button) r.push_back((int)i);
    return r;
}

float UIMenu::GetBind(const std::string& b) const {
    if (b == "volume") return settings.volume;
    if (b == "fullscreen") return settings.fullscreen ? 1.f : 0.f;
    if (b == "touch") return settings.showTouch ? 1.f : 0.f;
    if (b == "light") return settings.light;
    if (b == "grass") return settings.grass;
    if (b == "brightness") return settings.brightness;
    if (b == "vsync") return settings.vsync ? 1.f : 0.f;
    if (b == "mode") return !settings.fullscreen ? 0.f : settings.exclusive ? 1.f : 0.5f;
    if (b == "api") {
        for (size_t i = 0; i < apis.size(); i++) if (apis[i] == settings.api) return apis.size() > 1 ? (float)i / (float)(apis.size() - 1) : 0.f;
        return 0.f;
    }
    if (b == "resolution") {
        for (size_t i = 0; i < resolutions.size(); i++)
            if (resolutions[i].first == settings.resW && resolutions[i].second == settings.resH)
                return resolutions.size() > 1 ? (float)i / (float)(resolutions.size() - 1) : 0.f;
        return 0.f;
    }
    return 0.f;
}

std::string UIMenu::ApiName(const std::string& d) {
    static const char* const kNames[][2] = {{"opengl", "OpenGL"}, {"opengles2", "OpenGL ES"}, {"opengles", "OpenGL ES 1"}, {"vulkan", "Vulkan"}, {"direct3d", "Direct3D 9"},
                                            {"direct3d11", "Direct3D 11"}, {"direct3d12", "Direct3D 12"}, {"metal", "Metal"}, {"software", "Software"}};
    for (const auto& n : kNames) if (d == n[0]) return n[1];
    return d;
}

void UIMenu::SetBind(const std::string& b, float v, UIEvents& ev) {
    GameSettings old = settings;
    if (b == "volume") settings.volume = std::clamp(v, 0.f, 1.f);
    else if (b == "fullscreen") settings.fullscreen = v >= 0.5f;
    else if (b == "touch") settings.showTouch = v >= 0.5f;
    else if (b == "light") settings.light = std::clamp(v, 0.f, 1.f);
    else if (b == "grass") settings.grass = std::clamp(v, 0.f, 1.f);
    else if (b == "brightness") settings.brightness = std::clamp(v, 0.f, 1.f);
    else if (b == "vsync") settings.vsync = v >= 0.5f;
    else if (b == "mode") { settings.fullscreen = v >= 0.25f; settings.exclusive = v >= 0.75f; }
    else if (b == "api" && !apis.empty()) settings.api = apis[(size_t)std::lround(std::clamp(v, 0.f, 1.f) * (float)(apis.size() - 1))];
    else if (b == "resolution" && !resolutions.empty()) {
        const auto& r = resolutions[(size_t)std::lround(std::clamp(v, 0.f, 1.f) * (float)(resolutions.size() - 1))];
        settings.resW = r.first; settings.resH = r.second;
    }
    if (old.volume != settings.volume || old.fullscreen != settings.fullscreen || old.showTouch != settings.showTouch || old.light != settings.light || old.grass != settings.grass || old.brightness != settings.brightness || old.vsync != settings.vsync || old.exclusive != settings.exclusive || old.resW != settings.resW || old.resH != settings.resH || old.api != settings.api) ev.changed = true;
}

void UIMenu::DoAction(const std::string& a, UIEvents& ev) {
    if (a == "resume") { Close(); ev.resume = true; }
    else if (a == "restart") { Close(); ev.restart = true; }
    else if (a == "quit") ev.quit = true;
    else if (a == "back") Back(ev);
    else if (a.rfind("open:", 0) == 0) Open(a.substr(5));
    else if (a.rfind("tab:", 0) == 0) { // ganti layar teratas, jadi "back" tidak melewati tab sebelumnya
        if (!stack_.empty() && Open(a.substr(4))) stack_.erase(stack_.end() - 2);
    }
    else if (a.rfind("save:", 0) == 0) ev.saveSlot = std::max(1, atoi(a.c_str() + 5)); // menu tetap terbuka
    else if (a.rfind("load:", 0) == 0) { Close(); ev.loadSlot = std::max(1, atoi(a.c_str() + 5)); }
    else if (a.rfind("scene:", 0) == 0 && a.size() > 6) { Close(); ev.loadScene = a.substr(6); }
}

void UIMenu::Activate(int i, UIEvents& ev) {
    const UIScreen* s = Current(); if (!s || i < 0 || i >= (int)s->elems.size()) return;
    const UIElem e = s->elems[(size_t)i]; // salinan: DoAction bisa mengganti layar
    if (e.kind == UI_Button) DoAction(e.action, ev);
    else if (e.kind == UI_Toggle) SetBind(e.bind, GetBind(e.bind) >= 0.5f ? 0.f : 1.f, ev);
}

// Ganti {nama} dengan nilai variabel; "{" tanpa penutup dibiarkan.
std::string UIMenu::Text(const std::string& t) const {
    if (t.find('{') == std::string::npos) return t;
    std::string r;
    for (size_t i = 0; i < t.size(); i++) {
        if (t[i] == '{') {
            size_t e = t.find('}', i + 1);
            if (e != std::string::npos) {
                float v = 0.f; if (vars) { auto it = vars->find(t.substr(i + 1, e - i - 1)); if (it != vars->end()) v = it->second; }
                char b[32]; snprintf(b, sizeof b, "%g", v); r += b; i = e; continue;
            }
        }
        r.push_back(t[i]);
    }
    return r;
}

std::string UIMenu::Label(const UIElem& e) const {
    if (e.kind == UI_Slider && e.bind == "mode") return Text(e.text) + (!settings.fullscreen ? ": Jendela" : settings.exclusive ? ": Eksklusif" : ": Borderless");
    if (e.kind == UI_Slider && e.bind == "api") { // "*" = pilihan baru berlaku setelah game dibuka ulang
        const std::string want = settings.api.empty() ? defaultApi : settings.api;
        return Text(e.text) + ": " + (settings.api.empty() ? std::string("Bawaan") : ApiName(settings.api)) + (!want.empty() && want != activeApi ? " *" : "");
    }
    if (e.kind == UI_Slider && e.bind == "resolution") {
        if (settings.fullscreen && !settings.exclusive) return Text(e.text) + ": Desktop";
        if (settings.resW <= 0) return Text(e.text) + ": Bawaan";
        return Text(e.text) + ": " + std::to_string(settings.resW) + "x" + std::to_string(settings.resH);
    }
    if (e.kind == UI_Slider && e.bind == "light") { float q = GetBind(e.bind); return Text(e.text) + (q < 0.34f ? ": Rendah" : q < 0.67f ? ": Sedang" : ": Tinggi"); }
    if (e.kind == UI_Slider && e.bind == "grass") { float q = GetBind(e.bind); return Text(e.text) + (q < 0.34f ? ": Mati" : q < 0.67f ? ": Sedikit" : ": Penuh"); }
    if (e.kind == UI_Slider) { char b[96]; snprintf(b, sizeof b, "%s: %d%%", Text(e.text).c_str(), (int)std::lround(GetBind(e.bind) * 100.f)); return b; }
    if (e.kind == UI_Toggle) return Text(e.text) + (GetBind(e.bind) >= 0.5f ? ": Hidup" : ": Mati");
    return Text(e.text);
}

// ---- Layout ----
void UIMenu::Rects(float w, float h, std::vector<R>& r) const {
    r.clear(); const UIScreen* s = Current(); if (s) RectsOf(*s, w, h, r);
}

void UIMenu::RectsOf(const UIScreen& s, float w, float h, std::vector<R>& r) {
    r.clear();
    float k = std::max(0.01f, std::min(w / 1280.f, h / 720.f));
    for (const UIElem& e : s.elems) {
        float ew = e.w * k, eh = e.h * k, cx = e.ax * w + e.ox * k, cy = e.ay * h + e.oy * k;
        r.push_back({cx - ew * 0.5f, cy - eh * 0.5f, ew, eh});
    }
}

void UIMenu::Layout(float w, float h, std::vector<UIDraw>& out) const {
    out.clear(); const UIScreen* s = Current(); if (!s) return;
    out.push_back({UI_Panel, 0, 0, w, h, "dim", s->dim, false, false, false});
    std::vector<R> r; Rects(w, h, r);
    for (size_t i = 0; i < s->elems.size(); i++) {
        const UIElem& e = s->elems[i];
        float v = (e.kind == UI_Slider || e.kind == UI_Toggle) ? GetBind(e.bind) : 0.f;
        out.push_back({e.kind, r[i].x, r[i].y, r[i].w, r[i].h, Label(e), v, (int)i == hover_, (int)i == pressed_, (int)i == focus_, e.image, e.font});
    }
}

void UIMenu::SetHud(const std::string& name, bool visible) {
    auto it = std::find(hidden_.begin(), hidden_.end(), name);
    if (visible && it != hidden_.end()) hidden_.erase(it);
    else if (!visible && it == hidden_.end()) hidden_.push_back(name);
}
bool UIMenu::HudVisible(const std::string& name) const { return std::find(hidden_.begin(), hidden_.end(), name) == hidden_.end(); }

void UIMenu::LayoutHud(float w, float h, std::vector<UIDraw>& out) const {
    out.clear(); out.push_back({UI_Panel, 0, 0, w, h, "dim", 0.f, false, false, false});
    for (const UIScreen& s : screens) {
        if (!s.hud || !HudVisible(s.name)) continue;
        std::vector<R> r; RectsOf(s, w, h, r);
        for (size_t i = 0; i < s.elems.size(); i++) {
            const UIElem& e = s.elems[i];
            float v = (e.kind == UI_Slider || e.kind == UI_Toggle) ? GetBind(e.bind) : 0.f;
            out.push_back({e.kind, r[i].x, r[i].y, r[i].w, r[i].h, Label(e), v, false, false, false, e.image, e.font});
        }
    }
    const float k = std::max(0.01f, std::min(w / 1280.f, h / 720.f));
    if (!objective_.empty()) out.push_back({UI_Label, 20 * k, 20 * k, 600 * k, 44 * k, "Tujuan: " + Text(objective_), 0.f, false, false, false});
    if (!dialog_.empty()) out.push_back({UI_Button, w / 2 - 500 * k, h - 130 * k, 1000 * k, 70 * k, Text(dialog_), 0.f, false, false, false});
}

// ---- Input ----
static float SliderValue(float px, const float x, const float w) { return w > 1e-3f ? std::clamp((px - x) / w, 0.f, 1.f) : 0.f; }

void UIMenu::Pointer(float px, float py, bool down, float w, float h, UIEvents& ev) {
    if (!Active()) { prevDown_ = down; return; }
    std::vector<R> r; Rects(w, h, r); const UIScreen* s = Current();
    int hit = -1;
    for (size_t i = 0; i < s->elems.size(); i++)
        if (s->elems[i].kind >= UI_Button && px >= r[i].x && px <= r[i].x + r[i].w && py >= r[i].y && py <= r[i].y + r[i].h) hit = (int)i;
    hover_ = hit;
    if (hit >= 0) focus_ = hit;
    if (down && !prevDown_) pressed_ = hit;
    if (down && pressed_ >= 0 && s->elems[(size_t)pressed_].kind == UI_Slider) {
        const UIElem& e = s->elems[(size_t)pressed_]; SetBind(e.bind, SliderValue(px, r[(size_t)pressed_].x, r[(size_t)pressed_].w), ev);
    }
    if (!down && prevDown_) {
        int p = pressed_; pressed_ = -1;
        if (p >= 0 && p == hit && s->elems[(size_t)p].kind != UI_Slider) Activate(p, ev); // lepas di elemen yang sama = klik
    }
    prevDown_ = down;
}

void UIMenu::Nav(int dy) {
    auto it = Interactive(); if (it.empty() || dy == 0) return;
    size_t cur = 0; for (size_t i = 0; i < it.size(); i++) if (it[i] == focus_) cur = i;
    int n = (int)it.size(); cur = (size_t)(((int)cur + (dy > 0 ? 1 : -1) + n) % n); focus_ = it[cur];
}

void UIMenu::Adjust(int dx, UIEvents& ev) {
    const UIScreen* s = Current(); if (!s || focus_ < 0 || focus_ >= (int)s->elems.size() || dx == 0) return;
    const UIElem& e = s->elems[(size_t)focus_];
    if (e.kind == UI_Slider && (e.bind == "mode" || e.bind == "resolution" || e.bind == "api")) { // pilihan bertahap
        const float steps = e.bind == "mode" ? 2.f : e.bind == "api" ? (float)std::max<size_t>(1, apis.size() - 1) : (float)std::max<size_t>(1, resolutions.size() - 1);
        SetBind(e.bind, std::clamp(GetBind(e.bind) + (dx > 0 ? 1.f : -1.f) / steps, 0.f, 1.f), ev);
    }
    else if (e.kind == UI_Slider) SetBind(e.bind, std::round((GetBind(e.bind) + (dx > 0 ? 0.05f : -0.05f)) * 20.f) / 20.f, ev);
    else if (e.kind == UI_Toggle) SetBind(e.bind, dx > 0 ? 1.f : 0.f, ev);
}

void UIMenu::Confirm(UIEvents& ev) { if (Active()) Activate(focus_, ev); }
