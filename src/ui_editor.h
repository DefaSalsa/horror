// Panel "UI Editor" (ImGui): membuat/mengedit layar UI game (menu pause, pengaturan, layar buatan sendiri).
// Pratinjau memakai UIMenu::Layout yang sama dengan DSPlayer, jadi tampilannya identik. Klik elemen di pratinjau untuk memilih, seret untuk memindah.
#pragma once
#include "imgui.h"
#include "core/ui.h"
#include "core/fonts.h"
#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <functional>
#include <map>
#include <string>
#include <vector>

// Font UI yang sudah dimuat ke atlas ImGui (path relatif Assets -> font). Diisi main.cpp sebelum frame pertama
// (ImGui 1.91 tidak bisa menambah font saat frame berjalan); kosong = hanya font bawaan.
inline std::map<std::string, ImFont*>& UIFonts() { static std::map<std::string, ImFont*> m; return m; }

struct UIEditorState { UIMenu menu; int screen = 0, elem = -1; bool dirty = false; std::string status; };

namespace uied {
inline bool Str(const char* label, std::string& s) {
    char b[200]; snprintf(b, sizeof b, "%s", s.c_str());
    if (ImGui::InputText(label, b, sizeof b)) { s = b; return true; }
    return false;
}
inline const char* kKinds[] = {"Panel", "Label", "Button", "Slider", "Toggle"};
inline const char* kActions[] = {"(tidak ada)", "resume", "restart", "quit", "back", "open:...", "scene:...", "save:...", "load:...", "tab:..."};
inline const char* kBinds[] = {"volume", "fullscreen", "touch", "light", "grass", "brightness", "vsync", "mode", "resolution", "api"};
}

// Menggambar hasil UIMenu::Layout dengan ImDrawList (dipakai pratinjau UI Editor dan menu saat Play di editor).
// ds[0] = peredup latar, ds[i+1] = elemen i. sel = elemen yang diberi bingkai (-1 = tidak ada); state = tampilkan hover/tekan/fokus.
using UITexFn = std::function<ImTextureID(const std::string&)>;      // path aset -> texture (0 = gagal/tidak ada)
using UIImagesFn = std::function<std::vector<std::string>()>;        // daftar gambar di Assets
inline void UIDrawImGui(ImDrawList* dl, ImVec2 p0, const std::vector<UIDraw>& ds, int sel, bool state, const UITexFn& tex = nullptr) {
    ImFont* defFont = ImGui::GetFont();
    for (size_t i = 0; i < ds.size(); i++) {
        const UIDraw& d = ds[i]; ImVec2 a(p0.x + d.x, p0.y + d.y), b(p0.x + d.x + d.w, p0.y + d.y + d.h);
        if (i == 0) { dl->AddRectFilled(a, b, IM_COL32(0, 0, 0, (int)(std::clamp(d.value, 0.f, 1.f) * 255.f))); continue; }
        ImTextureID tid = (tex && !d.image.empty()) ? tex(d.image) : (ImTextureID)0;
        if (tid) { // gambar menggantikan warna polos; hover/tekan lewat pewarnaan
            int c = (state && d.down) ? 150 : (state && (d.hot || d.focus)) ? 255 : 225;
            dl->AddImage(tid, a, b, ImVec2(0, 0), ImVec2(1, 1), IM_COL32(c, c, c, 255));
            if (d.kind == UI_Slider) dl->AddRectFilled(a, ImVec2(a.x + d.w * std::clamp(d.value, 0.f, 1.f), b.y), IM_COL32(70, 110, 200, 110));
            if (state && d.focus && d.kind >= UI_Button) dl->AddRect(a, b, IM_COL32(255, 220, 80, 255));
        }
        else if (d.kind == UI_Panel) { dl->AddRectFilled(a, b, IM_COL32(28, 30, 40, 240)); dl->AddRect(a, b, IM_COL32(255, 255, 255, 90)); }
        else if (d.kind != UI_Label) {
            ImU32 bg = (d.kind == UI_Toggle && d.value >= 0.5f) ? IM_COL32(45, 100, 75, 255) : IM_COL32(50, 55, 75, 255);
            if (state && d.down) bg = IM_COL32(90, 120, 200, 255); else if (state && (d.hot || d.focus)) bg = (d.kind == UI_Toggle && d.value >= 0.5f) ? IM_COL32(70, 130, 130, 255) : IM_COL32(75, 85, 130, 255);
            dl->AddRectFilled(a, b, bg);
            if (d.kind == UI_Slider) dl->AddRectFilled(a, ImVec2(a.x + d.w * std::clamp(d.value, 0.f, 1.f), b.y), IM_COL32(70, 110, 200, 255));
            dl->AddRect(a, b, (state && d.focus) ? IM_COL32(255, 220, 80, 255) : IM_COL32(255, 255, 255, 110));
        }
        if (!d.text.empty()) {
            ImFont* font = defFont; if (!d.font.empty()) { auto fi = UIFonts().find(d.font); if (fi != UIFonts().end() && fi->second) font = fi->second; }
            float fs = std::clamp(d.h * (d.kind == UI_Label ? 0.6f : 0.42f), 8.f, 200.f); ImVec2 ts = font->CalcTextSizeA(fs, FLT_MAX, 0.f, d.text.c_str());
            dl->AddText(font, fs, ImVec2(a.x + (d.w - ts.x) * 0.5f, a.y + (d.h - ts.y) * 0.5f), IM_COL32(255, 255, 255, 255), d.text.c_str());
        }
        if ((int)i - 1 == sel) dl->AddRect(a, b, IM_COL32(255, 220, 80, 255), 0.f, 0, 2.f);
    }
}

// path = Assets/UI/screens.dsui. Kembalikan true bila pengguna menyimpan (supaya pemanggil bisa me-refresh daftar aset).
inline bool UIEditorPanel(bool* open, UIEditorState& st, const std::string& path, const UITexFn& tex = nullptr, const UIImagesFn& images = nullptr) {
    using namespace uied; bool saved = false;
    ImGui::SetNextWindowSize(ImVec2(760, 520), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("UI Editor", open)) { ImGui::End(); return false; }
    std::vector<UIScreen>& sc = st.menu.screens;
    st.screen = std::clamp(st.screen, 0, (int)sc.size() - 1);
    UIScreen& cur = sc[(size_t)st.screen];
    if (st.elem >= (int)cur.elems.size()) st.elem = -1;

    // ---- Bar atas ----
    if (ImGui::Button("Simpan")) { st.status = SaveScreens(path.c_str(), sc) ? "Tersimpan: Assets/UI/screens.dsui" : "Gagal menyimpan"; st.dirty = false; saved = true; }
    ImGui::SameLine(); if (ImGui::Button("Muat")) { std::vector<UIScreen> v; if (LoadScreens(path.c_str(), v)) { st.menu = UIMenu(); st.menu.Merge(v); st.screen = 0; st.elem = -1; st.dirty = false; st.status = "Dimuat"; } else st.status = "Belum ada file UI"; }
    ImGui::SameLine(); if (ImGui::Button("Reset bawaan")) { st.menu = UIMenu(); st.screen = 0; st.elem = -1; st.dirty = true; st.status = "Dikembalikan ke menu bawaan (belum disimpan)"; }
    ImGui::SameLine(); ImGui::TextDisabled("%s%s", st.dirty ? "* " : "", st.status.c_str());
    ImGui::TextDisabled("Layar \"pause\" dan \"settings\" menggantikan menu bawaan. Tombol dengan aksi open:<nama> membuka layar lain.");
    ImGui::Separator();

    // ---- Kolom kiri: daftar layar + elemen ----
    ImGui::BeginChild("uiLeft", ImVec2(210, 0), true);
    ImGui::TextUnformatted("Layar");
    for (int i = 0; i < (int)sc.size(); i++) {
        if (ImGui::Selectable((sc[(size_t)i].name + "##s" + std::to_string(i)).c_str(), i == st.screen)) { st.screen = i; st.elem = -1; }
    }
    if (ImGui::SmallButton("+ Layar")) {
        UIScreen n; n.name = "layar" + std::to_string(sc.size() + 1); sc.push_back(n); st.screen = (int)sc.size() - 1; st.elem = -1; st.dirty = true;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Hapus layar") && sc.size() > 1) { sc.erase(sc.begin() + st.screen); st.screen = 0; st.elem = -1; st.dirty = true; }
    ImGui::Separator();
    UIScreen& s = sc[(size_t)std::clamp(st.screen, 0, (int)sc.size() - 1)];
    if (Str("Nama", s.name)) st.dirty = true;
    if (ImGui::Checkbox("HUD (selalu tampil, tidak menjeda)", &s.hud)) st.dirty = true;
    if (!s.hud && ImGui::SliderFloat("Gelap latar", &s.dim, 0.f, 1.f)) st.dirty = true;
    ImGui::Separator(); ImGui::TextUnformatted("Elemen");
    for (int i = 0; i < (int)s.elems.size(); i++) {
        const UIElem& e = s.elems[(size_t)i]; std::string lab = std::string(kKinds[e.kind]) + ": " + (e.text.empty() ? "-" : e.text) + "##e" + std::to_string(i);
        if (ImGui::Selectable(lab.c_str(), i == st.elem)) st.elem = i;
    }
    for (int k = 0; k < 5; k++) {
        if (k) ImGui::SameLine(0, 2);
        std::string b = std::string("+") + std::string(kKinds[k]).substr(0, 3);
        if (ImGui::SmallButton(b.c_str()) && s.elems.size() < 64) {
            UIElem e; e.kind = k; e.text = k == UI_Panel ? "" : kKinds[k];
            if (k == UI_Panel) { e.w = 440; e.h = 360; } else if (k == UI_Slider || k == UI_Toggle) { e.bind = "volume"; e.w = 400; } else if (k == UI_Button) e.action = "back";
            s.elems.push_back(e); st.elem = (int)s.elems.size() - 1; st.dirty = true;
        }
    }
    if (st.elem >= 0) {
        if (ImGui::SmallButton("Naik") && st.elem > 0) { std::swap(s.elems[(size_t)st.elem], s.elems[(size_t)st.elem - 1]); st.elem--; st.dirty = true; }
        ImGui::SameLine(); if (ImGui::SmallButton("Turun") && st.elem + 1 < (int)s.elems.size()) { std::swap(s.elems[(size_t)st.elem], s.elems[(size_t)st.elem + 1]); st.elem++; st.dirty = true; }
        ImGui::SameLine(); if (ImGui::SmallButton("Hapus")) { s.elems.erase(s.elems.begin() + st.elem); st.elem = -1; st.dirty = true; }
    }
    ImGui::EndChild(); ImGui::SameLine();

    // ---- Kolom kanan: properti + pratinjau ----
    ImGui::BeginGroup();
    if (st.elem >= 0 && st.elem < (int)s.elems.size()) {
        UIElem& e = s.elems[(size_t)st.elem]; bool ch = false;
        ch |= ImGui::Combo("Jenis", &e.kind, kKinds, 5);
        { // gambar elemen (kosong = warna bawaan)
            if (images) {
                if (ImGui::BeginCombo("Gambar", e.image.empty() ? "(tanpa gambar)" : e.image.c_str())) {
                    if (ImGui::Selectable("(tanpa gambar)", e.image.empty())) { e.image.clear(); ch = true; }
                    for (const std::string& a : images()) if (ImGui::Selectable(a.c_str(), a == e.image)) { e.image = a; ch = true; }
                    ImGui::EndCombo();
                }
            } else ch |= Str("Gambar", e.image);
        }
        if (e.kind != UI_Panel) { // font elemen (kosong = font bawaan); daftar = font di Assets/Fonts yang dimuat saat editor dibuka
            const std::map<std::string, ImFont*>& uf = UIFonts();
            if (!uf.empty()) {
                const std::string cur = e.font.empty() ? std::string("(bawaan)") : FontLabel(e.font);
                if (ImGui::BeginCombo("Font", cur.c_str())) {
                    if (ImGui::Selectable("(bawaan)", e.font.empty())) { e.font.clear(); ch = true; }
                    for (const auto& kv : uf) if (ImGui::Selectable(FontLabel(kv.first).c_str(), kv.first == e.font)) { e.font = kv.first; ch = true; }
                    ImGui::EndCombo();
                }
            } else ch |= Str("Font", e.font);
        }
        if (e.kind != UI_Panel) { ch |= Str("Teks", e.text); ImGui::TextDisabled("{nama} = isi variabel, mis. Skor: {skor}"); }
        if (e.kind == UI_Button) {
            int ai = 0; for (int i = 1; i < 5; i++) if (e.action == kActions[i]) ai = i; if (e.action.rfind("open:", 0) == 0) ai = 5; if (e.action.rfind("scene:", 0) == 0) ai = 6; if (e.action.rfind("save:", 0) == 0) ai = 7; if (e.action.rfind("load:", 0) == 0) ai = 8;
            if (e.action.rfind("tab:", 0) == 0) ai = 9;
            if (ImGui::Combo("Aksi", &ai, kActions, 10)) { e.action = ai == 9 ? "tab:graphics" : ai == 0 ? "" : ai == 7 ? "save:1" : ai == 8 ? "load:1" : ai == 6 ? "scene:Assets/Scenes/SampleScene.dsscene" : ai == 5 ? "open:" + (s.name == "pause" ? std::string("settings") : std::string("pause")) : kActions[ai]; ch = true; }
            if (e.action.rfind("save:", 0) == 0 || e.action.rfind("load:", 0) == 0) { int sl = std::max(1, atoi(e.action.c_str() + 5)); if (sl > 9) sl = 9; if (ImGui::SliderInt("Slot", &sl, 1, 9)) { e.action = e.action.substr(0, 5) + std::to_string(sl); ch = true; } }
            if (e.action.rfind("scene:", 0) == 0) { std::string nm = e.action.substr(6); if (Str("Path scene", nm)) { e.action = "scene:" + nm; ch = true; } ImGui::TextDisabled("Relatif folder proyek, mis. Assets/Scenes/Game.dsscene"); }
            if (e.action.rfind("tab:", 0) == 0) { std::string nm = e.action.substr(4); if (Str("Layar tab", nm)) { e.action = "tab:" + nm; ch = true; } }
            if (e.action.rfind("open:", 0) == 0) { std::string nm = e.action.substr(5); if (Str("Buka layar", nm)) { e.action = "open:" + nm; ch = true; } }
        }
        if (e.kind == UI_Slider || e.kind == UI_Toggle) {
            int bi = 0; for (int i = 0; i < 10; i++) if (e.bind == kBinds[i]) bi = i;
            if (ImGui::Combo("Pengaturan", &bi, kBinds, 10)) { e.bind = kBinds[bi]; ch = true; }
        }
        ch |= ImGui::SliderFloat2("Anchor", &e.ax, 0.f, 1.f);
        ch |= ImGui::DragFloat2("Offset", &e.ox, 1.f, -4000.f, 4000.f);
        ch |= ImGui::DragFloat2("Ukuran", &e.w, 1.f, 8.f, 4000.f);
        if (ch) st.dirty = true;
    } else ImGui::TextDisabled("Pilih elemen di daftar atau klik di pratinjau.");

    // Pratinjau 16:9 (acuan 1280x720)
    ImVec2 avail = ImGui::GetContentRegionAvail(); float pw = std::max(120.f, avail.x), ph = pw * 9.f / 16.f;
    if (ph > avail.y && avail.y > 90.f) { ph = avail.y; pw = ph * 16.f / 9.f; }
    ImVec2 p0 = ImGui::GetCursorScreenPos(); ImGui::InvisibleButton("uiPreview", ImVec2(pw, ph));
    const bool pvClicked = ImGui::IsItemClicked(0), pvActive = ImGui::IsItemActive(); // status InvisibleButton, diambil sebelum item lain digambar
    ImDrawList* dl = ImGui::GetWindowDrawList(); dl->PushClipRect(p0, ImVec2(p0.x + pw, p0.y + ph), true);
    dl->AddRectFilled(p0, ImVec2(p0.x + pw, p0.y + ph), IM_COL32(71, 71, 71, 255));
    UIMenu pv; pv.screens = {s}; pv.settings = st.menu.settings; pv.Open(s.name);
    std::vector<UIDraw> ds; if (s.hud) pv.LayoutHud(pw, ph, ds); else pv.Layout(pw, ph, ds); // ds[0] = peredup latar, ds[i+1] = elemen i
    float k = std::max(0.01f, std::min(pw / 1280.f, ph / 720.f));
    UIDrawImGui(dl, p0, ds, st.elem, false, tex);
    dl->PopClipRect();
    ImGui::TextDisabled("Pratinjau: klik untuk memilih, seret untuk memindah.");
    // pilih / seret (pilih dari yang paling depan; panel tidak dipilih bila ada elemen lain di atasnya)
    ImGuiIO& io = ImGui::GetIO();
    if (pvClicked) {
        int pick = -1;
        for (int i = (int)ds.size() - 1; i >= 1; i--) { const UIDraw& d = ds[(size_t)i]; float mx = io.MousePos.x - p0.x, my = io.MousePos.y - p0.y; if (mx >= d.x && mx <= d.x + d.w && my >= d.y && my <= d.y + d.h) { pick = i - 1; break; } }
        st.elem = pick;
    }
    if (pvActive && ImGui::IsMouseDragging(0, 2.f) && st.elem >= 0 && st.elem < (int)s.elems.size()) {
        UIElem& e = s.elems[(size_t)st.elem]; e.ox += io.MouseDelta.x / k; e.oy += io.MouseDelta.y / k; st.dirty = true;
    }
    ImGui::EndGroup();
    ImGui::End();
    return saved;
}
