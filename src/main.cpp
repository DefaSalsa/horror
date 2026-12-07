// DS Engine - editor dengan layout & tema ala Unity
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"
#include "core/types.h"
#include "core/log.h"
#include "core/scene.h"
#include "core/script.h"
#include "core/physics.h"
#include "core/image.h"
#include "core/obj.h"
#include "core/skeleton.h"
#include "core/assets.h"
#include "core/fonts.h"
#include "core/save.h"
#include "core/render.h"
#include "core/gfx.h"
#include "core/sim.h"
#include "core/fx.h"
#include "core/touch.h"
#include "core/keys.h"
#include "core/terrain.h"
#include "core/ui.h"
#include "ui_editor.h"
#include <vector>
#include <string>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <thread>
#include <mutex>
#include <atomic>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <map>
#include <filesystem>
namespace fs = std::filesystem;
#include <functional>
#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif
#if defined(__ANDROID__) || (defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE)
#define DS_NATIVE_MOBILE 1
#endif
#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif
#if defined(DS_NATIVE_MOBILE) || defined(__EMSCRIPTEN__)
#define DS_NO_DESKTOP 1
#endif
#ifndef DS_ENGINE_PACKAGE
#define DS_ENGINE_PACKAGE "id.dstech.dsengine"
#endif

// Tombol virtual dari kontrol layar sentuh (digabung dengan keyboard menjadi ScriptInput)
static bool g_vkDown[5] = {}, g_vkPressed[5] = {};
struct TFinger { SDL_FingerID id; float x, y; };
static std::vector<TFinger> g_fingers;

static const ImGuiKey kKeys[5] = {ImGuiKey_Space, ImGuiKey_LeftArrow, ImGuiKey_RightArrow, ImGuiKey_UpArrow, ImGuiKey_DownArrow};
static const char* kKeyNames[5] = {"Space", "Left", "Right", "Up", "Down"};
// Indeks tombol (core/keys.h) -> ImGuiKey
static ImGuiKey EdKey(int k) {
    if (k >= 0 && k <= 4) return kKeys[k];
    if (k <= 30) return (ImGuiKey)(ImGuiKey_A + (k - 5));
    if (k <= 39) return (ImGuiKey)(ImGuiKey_1 + (k - 31));
    if (k == 40) return ImGuiKey_0;
    if (k == 41) return ImGuiKey_Enter;
    if (k == 42) return ImGuiKey_Tab;
    if (k == 43) return ImGuiKey_LeftShift;
    if (k == 44) return ImGuiKey_LeftCtrl;
    return ImGuiKey_Backspace;
}
static std::string g_playScene; // scene yang sedang dimainkan (relatif folder proyek), disimpan di file save
static int g_pendSave = 0, g_pendLoad = 0; // slot yang diminta node Save/Load Game atau tombol UI, diproses di awal frame berikutnya
static std::string g_pendingScene; // permintaan pindah scene (node Load Scene / tombol UI), diterapkan di awal frame berikutnya
static CamFx g_fx; // efek kamera + kunci input saat Play (node Camera FX / Lock Input)
static std::map<std::string, float> g_vars; // variabel Visual Script saat Play (dikosongkan oleh SimStep saat Play dimulai)
static const char* kNodeNames[40] = {"On Start", "Every Frame", "On Key", "On Collision", "", "", "", "", "", "", "Move", "Rotate", "Set Position", "Log", "Play Sound", "Set Scale", "Set Rotation", "Set Variable", "Add Variable", "If", "Jump", "Open UI Screen", "Close UI Screen", "Show/Hide HUD", "Load Scene", "Save Game", "Load Game", "Wait", "Set Active", "Dialog", "Objective", "Glide To", "Look At", "Camera FX", "Lock Input", "", "", "", "", ""};
static const char* NodeName(int k) { return (k >= 0 && k < 40 && kNodeNames[k][0]) ? kNodeNames[k] : "(node tidak dikenal)"; }
static bool InputStr(const char* label, std::string& s);

static const char* kCompNames[CK_Count] = {"Spin", "Move", "Bounce", "Gravity", "Collider", "Rigidbody", "Terrain", "Grass", "Mouse Look", "Darkness", "Flashlight", "Sound Loop", "Sun Shadow", "Mesh Animation", "Skeleton Animation"};
static bool g_gameHov = false; // kursor di atas Game view (frame sebelumnya): mouse look/klik hanya dibaca di sana saat Play
static void AddComp(Obj& o, int k) {
    Comp nc{k, {0, 0, 0}, {0, 0, 0}};
    if (k == 0) nc.v[1] = 45.f;
    if (k == 1) nc.v[0] = 1.f;
    if (k == 2) { nc.v[0] = 1.f; nc.v[1] = 2.f; }
    if (k == 3) { nc.v[0] = 9.8f; nc.v[1] = -0.5f; }
    if (k == CK_Rigidbody) { nc.v[0] = 1.f; nc.v[1] = 0.3f; } // skala gravitasi, pantulan
    if (k == CK_Terrain) { nc.v[0] = 4.f; nc.v[1] = 1.f; nc.v[2] = 8.f; } // bukit, seed, pengulangan tekstur
    if (k == CK_MouseLook) { nc.v[0] = 0.15f; nc.v[2] = 1.f; } // sensitivitas, balik Y, mode (1 = tahan klik kanan; aman di editor)
    if (k == CK_Darkness) nc.v[0] = 0.05f;
    if (k == CK_SoundLoop) { nc.v[0] = 10.f; nc.v[1] = 1.f; }
    if (k == CK_Flashlight) { nc.v[0] = 12.f; nc.v[1] = 25.f; nc.v[2] = 1.2f; }
    if (k == CK_MeshAnim) { nc.v[0] = 4.f; nc.v[1] = 8.f; nc.v[2] = 1.f; } // frame, fps, berulang
    if (k == CK_SkelAnim) { nc.v[0] = 0.f; nc.v[1] = 1.f; nc.v[2] = 1.f; } // klip, kecepatan, berulang
    if (k == CK_Grass) { nc.v[0] = 800.f; nc.v[1] = 0.5f; nc.v[2] = 1.f; } // jumlah helai, tinggi, seed
    o.comps.push_back(nc);
}

// Editor node visual scripting: Event -> Action -> Action ...
static void NodeEditor(Obj& o, const fs::path& assetsDir) {
    static int capNode = -1; static const Obj* capOwner = nullptr; // node On Key yang sedang menunggu tombol
    static int linkFrom = -1, linkPin = 0; static bool dragLink = false; // linkPin: 0 = keluaran utama / "Ya", 1 = "Tidak" (node If)
    static ImVec2 pan(10, 10);
    ImGuiIO& io = ImGui::GetIO(); const float S = io.FontGlobalScale < 1.f ? 1.f : io.FontGlobalScale;
    ImGui::Text("Script: %s   (klik kanan / + Node = tambah, geser judul = pindah, tarik dari titik kanan ke titik kiri node lain = sambung, x = hapus)", o.name.c_str());
    if (!g_vars.empty()) { // nilai variabel saat Play
        std::string vs = "Variabel:"; for (auto& kv : g_vars) { char b[64]; snprintf(b, sizeof b, " %s=%g", kv.first.c_str(), kv.second); vs += b; }
        ImGui::TextUnformatted(vs.c_str());
    }
    ImGui::BeginChild("##canvas", ImVec2(0, 0), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    if (ImGui::SmallButton("+ Node")) ImGui::OpenPopup("##ctx"); // alternatif klik kanan (layar sentuh)
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 cp = ImGui::GetCursorScreenPos(), cs = ImGui::GetContentRegionAvail();
    if (cs.x < 1) cs.x = 1; if (cs.y < 1) cs.y = 1;
    dl->AddRectFilled(cp, ImVec2(cp.x + cs.x, cp.y + cs.y), IM_COL32(38, 38, 38, 255));
    float gx = fmodf(pan.x, 32.f), gy = fmodf(pan.y, 32.f);
    for (float x = gx; x < cs.x; x += 32.f) dl->AddLine(ImVec2(cp.x + x, cp.y), ImVec2(cp.x + x, cp.y + cs.y), IM_COL32(46, 46, 46, 255));
    for (float y = gy; y < cs.y; y += 32.f) dl->AddLine(ImVec2(cp.x, cp.y + y), ImVec2(cp.x + cs.x, cp.y + y), IM_COL32(46, 46, 46, 255));

    // Tombol latar seukuran kanvas dibuat PERTAMA; tanpa AllowOverlap ia merebut semua klik sehingga dropdown, kolom angka,
    // titik sambung, dan judul node di atasnya tidak bisa dipakai.
    ImGui::SetNextItemAllowOverlap();
    ImGui::InvisibleButton("##bg", cs, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) linkFrom = -1;
    if (ImGui::IsItemActive() && (ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0.f) || ImGui::IsMouseDragging(ImGuiMouseButton_Left, 4.f))) { pan.x += io.MouseDelta.x; pan.y += io.MouseDelta.y; }
    if (ImGui::BeginPopupContextItem("##ctx")) {
        ImVec2 mp = ImGui::GetMousePosOnOpeningCurrentPopup();
        float nx = (mp.x - cp.x - pan.x) / S, ny = (mp.y - cp.y - pan.y) / S;
        ImGui::TextDisabled("Event");
        int ek[4] = {0, 1, 2, NODE_ON_COLLISION};
        for (int k = 0; k < 4; k++) if (ImGui::MenuItem(kNodeNames[ek[k]])) o.nodes.push_back(VNode{ek[k], nx, ny, {0, 0, 0}, -1, 1});
        ImGui::Separator(); ImGui::TextDisabled("Aksi");
        int ak[25] = {10, 11, 12, NODE_JUMP, NODE_SET_ROTATION, NODE_SET_SCALE, 13, NODE_PLAY_SOUND, NODE_WAIT, NODE_SET_ACTIVE, NODE_SET_VAR, NODE_ADD_VAR, NODE_IF, NODE_UI_OPEN, NODE_UI_CLOSE, NODE_UI_HUD, NODE_LOAD_SCENE, NODE_SAVE_GAME, NODE_LOAD_GAME, NODE_DIALOG, NODE_OBJECTIVE, NODE_GLIDE, NODE_LOOK_AT, NODE_CAM_FX, NODE_LOCK_INPUT};
        for (int k = 0; k < 25; k++) if (ImGui::MenuItem(kNodeNames[ak[k]])) {
            VNode n{ak[k], nx, ny, {0, 0, 0}, -1, 0};
            if (ak[k] == 10) n.v[0] = 1.f;
            if (ak[k] == 11) n.v[1] = 45.f;
            if (ak[k] == NODE_SET_SCALE) n.v[0] = n.v[1] = n.v[2] = 1.f;
            if (ak[k] == NODE_SET_VAR || ak[k] == NODE_ADD_VAR) n.text = "skor";
            if (ak[k] == NODE_ADD_VAR) n.v[0] = 1.f;
            if (ak[k] == NODE_JUMP) n.v[0] = 6.f;
            if (ak[k] == NODE_WAIT) n.v[0] = 1.f;
            if (ak[k] == NODE_SET_ACTIVE) n.v[0] = 1.f;
            if (ak[k] == NODE_SAVE_GAME || ak[k] == NODE_LOAD_GAME) n.v[0] = 1.f;
            if (ak[k] == NODE_DIALOG) { n.text = "Siapa di sana?"; n.v[0] = 3.f; }
            if (ak[k] == NODE_GLIDE) { n.text = "Titik1"; n.v[0] = 3.f; }
            if (ak[k] == NODE_OBJECTIVE) n.text = "Cari kunci";
            if (ak[k] == NODE_LOOK_AT) { n.text = "Monster"; n.v[0] = 0.3f; n.v[2] = 1.f; }
            if (ak[k] == NODE_CAM_FX) { n.v[0] = 0.6f; n.v[1] = 1.f; }
            if (ak[k] == NODE_LOCK_INPUT) n.v[0] = 1.f;
            if (ak[k] == NODE_UI_OPEN) n.text = "gameover";
            if (ak[k] == NODE_UI_HUD) { n.text = "hud"; n.v[0] = 1.f; }
            if (ak[k] == NODE_IF) { n.text = "skor"; n.key = 4; }
            o.nodes.push_back(n);
        }
        ImGui::EndPopup();
    }

    const float W = 230.f * S;
    auto nodeH = [&](const VNode& n) { return S * (n.kind == 10 ? 108.f : (n.kind == 11 || n.kind == 11 || n.kind == 12 || n.kind == NODE_SET_SCALE || n.kind == NODE_SET_ROTATION) ? 86.f
                                           : (n.kind == 13 || n.kind == NODE_UI_OPEN || n.kind == NODE_UI_HUD || n.kind == NODE_LOAD_SCENE || n.kind == NODE_SAVE_GAME || n.kind == NODE_LOAD_GAME || n.kind == NODE_SET_VAR || n.kind == NODE_ADD_VAR || n.kind == NODE_WAIT || n.kind == NODE_SET_ACTIVE || n.kind == NODE_DIALOG || n.kind == NODE_OBJECTIVE || n.kind == NODE_GLIDE) ? 86.f
                                           : n.kind == NODE_PLAY_SOUND ? 124.f : n.kind == NODE_LOOK_AT ? 144.f : n.kind == NODE_CAM_FX ? 124.f : n.kind == NODE_LOCK_INPUT ? 86.f
                                           : n.kind == NODE_IF ? 112.f : n.kind == NODE_JUMP ? 96.f : 62.f); };
    auto pinOut = [&](const VNode& n) { return ImVec2(cp.x + pan.x + n.x*S + W, cp.y + pan.y + n.y*S + 11.f*S); };
    auto pinOut2 = [&](const VNode& n) { return ImVec2(cp.x + pan.x + n.x*S + W, cp.y + pan.y + n.y*S + nodeH(n) - 14.f*S); }; // cabang "Tidak" node If
    auto pinIn  = [&](const VNode& n) { return ImVec2(cp.x + pan.x + n.x*S, cp.y + pan.y + n.y*S + 11.f*S); };
    for (int i = 0; i < (int)o.nodes.size(); i++) {
        const VNode& n = o.nodes[i];
        if (n.next >= 0 && n.next < (int)o.nodes.size()) {
            ImVec2 a = pinOut(n), b = pinIn(o.nodes[n.next]);
            dl->AddBezierCubic(a, ImVec2(a.x + 60, a.y), ImVec2(b.x - 60, b.y), b, n.kind == NODE_IF ? IM_COL32(120, 220, 120, 255) : IM_COL32(210, 210, 210, 255), 2.f);
        }
        if (n.kind == NODE_IF && n.next2 >= 0 && n.next2 < (int)o.nodes.size()) {
            ImVec2 a = pinOut2(n), b = pinIn(o.nodes[n.next2]);
            dl->AddBezierCubic(a, ImVec2(a.x + 60, a.y), ImVec2(b.x - 60, b.y), b, IM_COL32(230, 120, 100, 255), 2.f);
        }
    }

    int delNode = -1;
    for (int i = 0; i < (int)o.nodes.size(); i++) {
        VNode& n = o.nodes[i];
        bool isEvent = n.kind < 10;
        ImVec2 tl(cp.x + pan.x + n.x*S, cp.y + pan.y + n.y*S), br(tl.x + W, tl.y + nodeH(n));
        dl->AddRectFilled(tl, br, IM_COL32(64, 64, 64, 255), 4.f);
        dl->AddRectFilled(tl, ImVec2(br.x, tl.y + 22.f*S), isEvent ? IM_COL32(150, 60, 60, 255) : IM_COL32(44, 93, 135, 255), 4.f, ImDrawFlags_RoundCornersTop);
        dl->AddRect(tl, br, IM_COL32(20, 20, 20, 255), 4.f);
        dl->AddText(ImVec2(tl.x + 12.f*S, tl.y + 2.f*S), IM_COL32(235, 235, 235, 255), NodeName(n.kind));
        ImGui::PushID(i);
        ImGui::SetCursorScreenPos(tl);
        ImGui::InvisibleButton("##title", ImVec2(W - 24.f*S, 22));
        if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.f)) { n.x += io.MouseDelta.x / S; n.y += io.MouseDelta.y / S; }
        if (ImGui::BeginPopupContextItem("##nctx")) {
            if (ImGui::MenuItem("Hapus node")) delNode = i;
            if (ImGui::MenuItem("Putuskan koneksi keluar")) { n.next = -1; n.next2 = -1; }
            ImGui::EndPopup();
        }
        ImGui::SetCursorScreenPos(ImVec2(br.x - 22.f*S, tl.y + 2.f*S));
        if (ImGui::SmallButton("x")) delNode = i;
        ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 28.f*S));
        ImGui::SetNextItemWidth(W - 16.f*S);
        const bool varNode = n.kind == NODE_SET_VAR || n.kind == NODE_ADD_VAR;
        const bool vec3 = n.kind == 10 || n.kind == 11 || n.kind == 12 || n.kind == NODE_SET_SCALE || n.kind == NODE_SET_ROTATION;
        if (n.kind == 2) {
            // Klik tombol ini lalu tekan tombol keyboard yang diinginkan (Esc = batal)
            if (n.key < 0 || n.key >= kKeyCount) n.key = 0;
            const bool waiting = capNode == i && capOwner == &o;
            std::string lab = waiting ? std::string("Tekan sebuah tombol... (Esc batal)") : std::string("Tombol: ") + KeyName(n.key) + "   (klik untuk ganti)";
            bool clicked = ImGui::Button((lab + "##key").c_str(), ImVec2(W - 16.f*S, 0));
            if (clicked && !waiting) { capNode = i; capOwner = &o; }
            else if (waiting) {
                if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) || (ImGui::IsMouseClicked(0) && !ImGui::IsItemHovered())) capNode = -1;
                else for (int kk = 0; kk < kKeyboardCount; kk++) if (ImGui::IsKeyPressed(EdKey(kk), false)) { n.key = kk; capNode = -1; break; }
            }
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 44.f*S));
            ImGui::TextDisabled("Mouse:"); ImGui::SameLine();
            if (ImGui::SmallButton("Kiri##mk")) n.key = 46; ImGui::SameLine(); if (ImGui::SmallButton("Kanan##mk")) n.key = 47; ImGui::SameLine(); if (ImGui::SmallButton("Tengah##mk")) n.key = 48;
        }
        else if (vec3) {
            ImGui::TextDisabled(n.kind == 10 ? "Geser (unit per detik)" : n.kind == 11 ? "Putar (derajat per detik)" : n.kind == 12 ? "Posisi tujuan (X, Y, Z)"
                                 : n.kind == NODE_SET_SCALE ? "Skala tujuan (X, Y, Z)" : "Rotasi tujuan (derajat X, Y, Z)");
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 46.f*S)); ImGui::SetNextItemWidth(W - 16.f*S);
            ImGui::InputFloat3("##v", n.v, "%.2f"); // klik lalu ketik angka; Tab pindah kolom
            for (float& f : n.v) if (!std::isfinite(f)) f = 0.f;
            if (n.kind == 10) { // arah gerak: dunia / relatif kamera / relatif objek
                ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 72.f*S)); ImGui::SetNextItemWidth(W - 16.f*S);
                int mv = std::clamp(n.key, 0, 2); ImGui::Combo("##mvm", &mv, "Arah dunia\0Relatif kamera (Z maju, X kanan)\0Relatif rotasi objek\0"); n.key = mv;
            }
        }
        else if (varNode) {
            if (InputStr("##vn", n.text) && n.text.size() > 40) n.text.resize(40);
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 56.f*S)); ImGui::SetNextItemWidth(W - 16.f*S);
            ImGui::InputFloat("##vv", &n.v[0], 0.f, 0.f, "%.2f"); // nama di atas, nilai di bawah
            if (!std::isfinite(n.v[0])) n.v[0] = 0.f;
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 72.f*S)); ImGui::TextDisabled(n.kind == NODE_SET_VAR ? "= nilai (nama di atas)" : "+= nilai (sekali per kejadian)");
        }
        else if (n.kind == NODE_JUMP) {
            ImGui::TextDisabled("Lompat (butuh Collider + Rigidbody)");
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 46.f*S)); ImGui::SetNextItemWidth(W - 16.f*S);
            ImGui::InputFloat("##jv", &n.v[0], 0.f, 0.f, "kecepatan %.1f"); // makin besar makin tinggi
            if (!std::isfinite(n.v[0])) n.v[0] = 0.f;
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 70.f*S));
            bool air = n.v[1] != 0.f; if (ImGui::Checkbox("Boleh lompat di udara", &air)) n.v[1] = air ? 1.f : 0.f;
        }
        else if (n.kind == NODE_IF) {
            static const char* srcNames[4] = {"Variabel", "Posisi X", "Posisi Y", "Posisi Z"};
            static const char* opNames[6] = {"==", "!=", "<", "<=", ">", ">="};
            int src = std::clamp((int)n.v[1], 0, 3); n.key = std::clamp(n.key, 0, 5);
            if (ImGui::Combo("##src", &src, srcNames, 4)) n.v[1] = (float)src;
            n.v[1] = (float)src;
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 52.f*S)); ImGui::SetNextItemWidth(W - 16.f*S);
            if (src == 0) { if (InputStr("##ifn", n.text) && n.text.size() > 40) n.text.resize(40); }
            else ImGui::TextDisabled("posisi objek ini");
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 78.f*S)); ImGui::SetNextItemWidth(62.f*S);
            ImGui::Combo("##op", &n.key, opNames, 6);
            ImGui::SameLine(); ImGui::SetNextItemWidth(W - 16.f*S - 70.f);
            ImGui::InputFloat("##ifv", &n.v[0], 0.f, 0.f, "%.2f");
            if (!std::isfinite(n.v[0])) n.v[0] = 0.f;
            dl->AddText(ImVec2(br.x - 34.f*S, tl.y + 4.f*S), IM_COL32(150, 255, 150, 255), "Ya");
            dl->AddText(ImVec2(br.x - 48.f*S, br.y - 28.f*S), IM_COL32(255, 160, 140, 255), "Tidak");
        }
        else if (n.kind == 13) {
            ImGui::TextDisabled("Pesan ({nama} = isi variabel)");
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 46.f*S)); ImGui::SetNextItemWidth(W - 16.f*S);
            if (InputStr("##txt", n.text) && n.text.size() > 120) n.text.resize(120);
        }
        else if (n.kind == NODE_DIALOG || n.kind == NODE_OBJECTIVE) {
            ImGui::TextDisabled(n.kind == NODE_DIALOG ? "Teks dialog, lama (detik)" : "Tujuan (kosong = hapus)");
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 46.f*S)); ImGui::SetNextItemWidth(n.kind == NODE_DIALOG ? W - 80.f*S : W - 16.f*S);
            if (InputStr("##dlg", n.text) && n.text.size() > 120) n.text.resize(120);
            if (n.kind == NODE_DIALOG) { ImGui::SameLine(); ImGui::SetNextItemWidth(56.f*S); ImGui::DragFloat("##dur", &n.v[0], 0.1f, 0.5f, 60.f, "%.1f"); }
        }
        else if (n.kind == NODE_GLIDE) {
            ImGui::TextDisabled("Nama objek tujuan, lama (detik)");
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 46.f*S)); ImGui::SetNextItemWidth(W - 80.f*S);
            if (InputStr("##gld", n.text) && n.text.size() > 64) n.text.resize(64);
            ImGui::SameLine(); ImGui::SetNextItemWidth(56.f*S); ImGui::DragFloat("##gdur", &n.v[0], 0.1f, 0.f, 60.f, "%.1f");
        }
        else if (n.kind == NODE_UI_OPEN) {
            ImGui::TextDisabled("Nama layar (UI Editor); game dijeda");
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 46.f*S)); ImGui::SetNextItemWidth(W - 16.f*S);
            if (InputStr("##uis", n.text) && n.text.size() > 40) n.text.resize(40);
        }
        else if (n.kind == NODE_UI_HUD) {
            ImGui::TextDisabled("Layar HUD (centang HUD di UI Editor)");
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 46.f*S)); ImGui::SetNextItemWidth(W - 110.f*S);
            if (InputStr("##hud", n.text) && n.text.size() > 40) n.text.resize(40);
            ImGui::SameLine(); bool vis = n.v[0] != 0.f; if (ImGui::Checkbox("Tampil##hv", &vis)) n.v[0] = vis ? 1.f : 0.f;
        }
        else if (n.kind == NODE_LOAD_SCENE) {
            ImGui::TextDisabled("Pindah scene (variabel terbawa)");
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 46.f*S)); ImGui::SetNextItemWidth(W - 16.f*S);
            if (ImGui::BeginCombo("##lsc", n.text.empty() ? "(pilih scene)" : n.text.c_str())) {
                for (const std::string& a : ListAssets(assetsDir, {".dsscene"})) { std::string full = "Assets/" + a; if (ImGui::Selectable(full.c_str(), full == n.text)) n.text = full; }
                ImGui::EndCombo();
            }
        }
        else if (n.kind == NODE_SAVE_GAME || n.kind == NODE_LOAD_GAME) {
            ImGui::TextDisabled(n.kind == NODE_SAVE_GAME ? "Simpan progres ke slot" : "Muat progres dari slot (tanpa On Start)");
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 46.f*S)); ImGui::SetNextItemWidth(W - 16.f*S);
            int sl = std::clamp((int)n.v[0], 1, kSaveSlots); ImGui::SliderInt("##slot", &sl, 1, kSaveSlots, "Slot %d"); n.v[0] = (float)sl;
        }
        else if (n.kind == NODE_WAIT) {
            ImGui::TextDisabled("Tunggu, lalu lanjut ke node berikutnya");
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 46.f*S)); ImGui::SetNextItemWidth(W - 16.f*S);
            ImGui::InputFloat("##wt", &n.v[0], 0.f, 0.f, "%.2f detik");
            if (!std::isfinite(n.v[0]) || n.v[0] < 0.f) n.v[0] = 0.f; else if (n.v[0] > 3600.f) n.v[0] = 3600.f;
        }
        else if (n.kind == NODE_SET_ACTIVE) {
            ImGui::TextDisabled("Nama objek (kosong = objek ini)");
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 46.f*S)); ImGui::SetNextItemWidth(W - 110.f*S);
            if (InputStr("##sao", n.text) && n.text.size() > 64) n.text.resize(64);
            ImGui::SameLine(); bool on = n.v[0] != 0.f; if (ImGui::Checkbox("Aktif##sav", &on)) n.v[0] = on ? 1.f : 0.f;
        }
        else if (n.kind == NODE_LOOK_AT) {
            ImGui::TextDisabled("Objek yang ditatap (kosong = lepas), lama menoleh");
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 46.f*S)); ImGui::SetNextItemWidth(W - 80.f*S);
            if (InputStr("##lat", n.text) && n.text.size() > 64) n.text.resize(64);
            ImGui::SameLine(); ImGui::SetNextItemWidth(56.f*S); ImGui::DragFloat("##ldur", &n.v[0], 0.05f, 0.f, 60.f, "%.2f");
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 72.f*S)); ImGui::SetNextItemWidth(W - 16.f*S);
            int hm = n.v[1] < 0.f ? 2 : n.v[1] > 0.f ? 1 : 0; // 0 berhenti, 1 kunci sekian detik, 2 kunci terus
            if (ImGui::Combo("##lhm", &hm, "Berhenti setelah menoleh\0Tetap menatap (detik)\0Tetap menatap sampai dilepas\0")) n.v[1] = hm == 0 ? 0.f : hm == 1 ? 3.f : -1.f;
            if (hm == 1) { ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 96.f*S)); ImGui::SetNextItemWidth(W - 16.f*S); ImGui::DragFloat("##lhd", &n.v[1], 0.1f, 0.1f, 600.f, "menatap %.1f detik"); }
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + (hm == 1 ? 120.f : 98.f)*S));
            { bool cm = n.v[2] != 0.f; if (ImGui::Checkbox("Putar Camera aktif##lcm", &cm)) n.v[2] = cm ? 1.f : 0.f; } // mati = memutar objek pemilik node
            if (!std::isfinite(n.v[0]) || n.v[0] < 0.f) n.v[0] = 0.f;
        }
        else if (n.kind == NODE_CAM_FX) {
            n.key = std::clamp(n.key, 0, 3);
            ImGui::Combo("##fxk", &n.key, "Goyang layar\0Kilat\0Fade keluar (gelap)\0Fade masuk (terang)\0");
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 52.f*S)); ImGui::SetNextItemWidth(W - 16.f*S);
            ImGui::DragFloat("##fxd", &n.v[0], 0.05f, 0.f, 60.f, "lama %.2f detik");
            if (!std::isfinite(n.v[0]) || n.v[0] < 0.f) n.v[0] = 0.f;
            if (n.key <= FX_FLASH) {
                ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 76.f*S)); ImGui::SetNextItemWidth(W - 16.f*S);
                ImGui::SliderFloat("##fxa", &n.v[1], 0.f, 1.f, "kekuatan %.2f");
            }
            if (n.key == FX_FLASH || n.key == FX_FADE_OUT) {
                ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 100.f*S)); ImGui::SetNextItemWidth(W - 16.f*S);
                int fc = std::clamp((int)n.v[2], 0, 2); ImGui::Combo("##fxc", &fc, "Warna putih\0Warna merah\0Warna hitam\0"); n.v[2] = (float)fc;
            }
        }
        else if (n.kind == NODE_LOCK_INPUT) {
            ImGui::TextDisabled("Kunci input pemain (tombol, mouse look, sentuh)");
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 46.f*S));
            bool lk = n.v[0] != 0.f; if (ImGui::Checkbox("Terkunci##lki", &lk)) n.v[0] = lk ? 1.f : 0.f;
        }
        else if (n.kind == NODE_UI_CLOSE) ImGui::TextDisabled("Tutup layar UI, game lanjut");
        else if (n.kind == NODE_PLAY_SOUND) {
            ImGui::TextDisabled("Suara (kosong = Sound milik objek)");
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 46.f*S)); ImGui::SetNextItemWidth(W - 16.f*S);
            if (ImGui::BeginCombo("##snd", n.text.empty() ? "(Sound objek)" : n.text.c_str())) {
                if (ImGui::Selectable("(Sound objek)", n.text.empty())) n.text.clear();
                for (const std::string& a : ListAssets(assetsDir, {".wav"})) if (ImGui::Selectable(a.c_str(), a == n.text)) n.text = a;
                ImGui::EndCombo();
            }
            // Suara 3D (hanya DSPlayer): jangkauan > 0 = dari posisi objek ini, berpanning kiri/kanan menurut arah Camera; 0 = suara biasa
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 72.f*S)); ImGui::SetNextItemWidth(W - 16.f*S);
            ImGui::DragFloat("##s3r", &n.v[0], 0.5f, 0.f, 500.f, n.v[0] > 0.f ? "3D: jangkauan %.1f unit" : "Suara biasa (seret = 3D)");
            if (!std::isfinite(n.v[0]) || n.v[0] < 0.f) n.v[0] = 0.f;
            ImGui::SetCursorScreenPos(ImVec2(tl.x + 8.f*S, tl.y + 96.f*S)); ImGui::SetNextItemWidth(W - 16.f*S);
            { float vol = n.v[1] > 0.f ? std::min(n.v[1], 1.f) : 1.f; if (ImGui::SliderFloat("##s3v", &vol, 0.05f, 1.f, "volume %.2f")) n.v[1] = vol; }
        }
        else ImGui::TextDisabled(n.kind == 0 ? "Sekali saat Play dimulai" : (n.kind == NODE_ON_COLLISION ? "Saat mulai bersentuhan/trigger" : "Setiap frame"));

        ImVec2 po = pinOut(n), pi = pinIn(n);
        ImGui::SetCursorScreenPos(ImVec2(po.x - 12.f*S, po.y - 12.f*S));
        if (ImGui::InvisibleButton("##out", ImVec2(24.f*S, 24.f*S))) linkFrom = i; // klik lalu klik titik masuk, atau tarik (di bawah)
        if (ImGui::IsItemActivated()) { linkFrom = i; linkPin = 0; dragLink = true; }
        dl->AddCircleFilled(po, 6.f*S, (linkFrom == i && linkPin == 0) ? IM_COL32(255, 230, 90, 255) : IM_COL32(200, 200, 200, 255));
        if (n.kind == NODE_IF) {
            ImVec2 p2 = pinOut2(n);
            ImGui::SetCursorScreenPos(ImVec2(p2.x - 12.f*S, p2.y - 12.f*S));
            if (ImGui::InvisibleButton("##out2", ImVec2(24.f*S, 24.f*S))) { linkFrom = i; linkPin = 1; }
            if (ImGui::IsItemActivated()) { linkFrom = i; linkPin = 1; dragLink = true; }
            dl->AddCircleFilled(p2, 6.f*S, (linkFrom == i && linkPin == 1) ? IM_COL32(255, 230, 90, 255) : IM_COL32(230, 120, 100, 255));
        }
        if (!isEvent) {
            ImGui::SetCursorScreenPos(ImVec2(pi.x - 12.f*S, pi.y - 12.f*S));
            if (ImGui::InvisibleButton("##in", ImVec2(24.f*S, 24.f*S)) && linkFrom >= 0 && linkFrom != i) { (linkPin == 1 ? o.nodes[linkFrom].next2 : o.nodes[linkFrom].next) = i; linkFrom = -1; }
            dl->AddCircleFilled(pi, 6.f*S, IM_COL32(200, 200, 200, 255));
        }
        ImGui::PopID();
    }
    if (linkFrom >= 0 && linkFrom < (int)o.nodes.size()) dl->AddLine(linkPin == 1 ? pinOut2(o.nodes[linkFrom]) : pinOut(o.nodes[linkFrom]), io.MousePos, IM_COL32(255, 230, 90, 255), 2.f);
    if (dragLink && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) { // lepas tarikan: sambungkan ke titik masuk terdekat (radius 18 px)
        dragLink = false;
        ImVec2 dd = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left, 0.f);
        if (dd.x * dd.x + dd.y * dd.y > 36.f && linkFrom >= 0 && linkFrom < (int)o.nodes.size()) {
            for (int j = 0; j < (int)o.nodes.size(); j++) {
                if (j == linkFrom || o.nodes[j].kind < 10) continue;
                ImVec2 pj = pinIn(o.nodes[j]); float ex = io.MousePos.x - pj.x, ey = io.MousePos.y - pj.y;
                if (ex * ex + ey * ey <= 28.f*S * 28.f*S) { (linkPin == 1 ? o.nodes[linkFrom].next2 : o.nodes[linkFrom].next) = j; break; }
            }
            linkFrom = -1;
        }
    }
    if (delNode >= 0) {
        o.nodes.erase(o.nodes.begin() + delNode);
        for (VNode& n : o.nodes) {
            if (n.next == delNode) n.next = -1; else if (n.next > delNode) n.next--;
            if (n.next2 == delNode) n.next2 = -1; else if (n.next2 > delNode) n.next2--;
        }
        linkFrom = -1;
    }
    ImGui::EndChild();
}


// ---- Export Zip: kemas proyek jadi .zip untuk di-upload ke GitHub (workflow Actions ikut di dalamnya) ----
static std::atomic<bool> g_exporting{false};

static uint32_t Crc32(const unsigned char* d, size_t n) {
    static uint32_t tbl[256]; static bool init = false;
    if (!init) {
        for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1; tbl[i] = c; }
        init = true;
    }
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) c = tbl[(c ^ d[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}
static void P16(std::string& s, uint32_t v) { s.push_back((char)(v & 0xFF)); s.push_back((char)((v >> 8) & 0xFF)); }
static void P32(std::string& s, uint32_t v) { P16(s, v & 0xFFFF); P16(s, v >> 16); }

struct ZipItem { std::string name, data; };
// Zip tanpa kompresi (method 0), nama UTF-8. Cukup untuk file proyek yang kecil.
static bool WriteZip(const fs::path& out, const std::vector<ZipItem>& items) {
    std::string body, central;
    for (const ZipItem& it : items) {
        uint32_t crc = Crc32((const unsigned char*)it.data.data(), it.data.size());
        uint32_t off = (uint32_t)body.size(), sz = (uint32_t)it.data.size();
        std::string h;
        P32(h, 0x04034b50); P16(h, 20); P16(h, 0x0800); P16(h, 0); P16(h, 0); P16(h, 0x5821);
        P32(h, crc); P32(h, sz); P32(h, sz); P16(h, (uint32_t)it.name.size()); P16(h, 0);
        body += h; body += it.name; body += it.data;
        P32(central, 0x02014b50); P16(central, 20); P16(central, 20); P16(central, 0x0800); P16(central, 0); P16(central, 0); P16(central, 0x5821);
        P32(central, crc); P32(central, sz); P32(central, sz); P16(central, (uint32_t)it.name.size());
        P16(central, 0); P16(central, 0); P16(central, 0); P16(central, 0); P32(central, 0); P32(central, off);
        central += it.name;
    }
    std::string end;
    P32(end, 0x06054b50); P16(end, 0); P16(end, 0); P16(end, (uint32_t)items.size()); P16(end, (uint32_t)items.size());
    P32(end, (uint32_t)central.size()); P32(end, (uint32_t)body.size()); P16(end, 0);
    std::ofstream f(out, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write(body.data(), (std::streamsize)body.size());
    f.write(central.data(), (std::streamsize)central.size());
    f.write(end.data(), (std::streamsize)end.size());
    return (bool)f;
}

#ifdef DS_NATIVE_MOBILE
// Salin aset bawaan dari paket app ke penyimpanan lokal saat pertama jalan.
// Daftar file ada di Assets/index.txt (dibuat oleh CI untuk Android dan CMake untuk iOS), satu path relatif per baris.
static void SeedBundledAssets(const fs::path& dest) {
    std::error_code ec;
    if (fs::exists(dest / "Assets", ec)) return;
    std::string base;
#ifndef __ANDROID__
    if (const char* bp = SDL_GetBasePath()) base = bp; // iOS: folder bundle; Android: baca langsung dari APK
#endif
    size_t sz = 0;
    char* idx = (char*)SDL_LoadFile((base + "Assets/index.txt").c_str(), &sz);
    if (!idx) return;
    std::string list(idx, sz); SDL_free(idx);
    size_t pos = 0;
    while (pos < list.size()) {
        size_t e = list.find('\n', pos); if (e == std::string::npos) e = list.size();
        std::string rel = list.substr(pos, e - pos); pos = e + 1;
        while (!rel.empty() && (rel.back() == '\r' || rel.back() == ' ')) rel.pop_back();
        if (rel.empty() || rel[0] == '/' || rel.find("..") != std::string::npos) continue;
        size_t fsz = 0; void* data = SDL_LoadFile((base + "Assets/" + rel).c_str(), &fsz);
        if (!data) continue;
        fs::path out = dest / "Assets" / rel;
        fs::create_directories(out.parent_path(), ec);
        std::ofstream f(out, std::ios::binary); f.write((const char*)data, (std::streamsize)fsz);
        SDL_free(data);
    }
}
#endif

static fs::path FindProjectRoot() {
#ifdef DS_NATIVE_MOBILE
    if (char* pp = SDL_GetPrefPath("dstech", "dsengine")) { fs::path r = pp; SDL_free(pp); SeedBundledAssets(r); return r; }
#endif
    std::error_code ec;
    fs::path cwd = fs::current_path(ec);
    if (fs::exists(cwd / "CMakeLists.txt", ec)) return cwd;
    if (cwd.has_parent_path() && fs::exists(cwd.parent_path() / "CMakeLists.txt", ec)) return cwd.parent_path();
    return cwd;
}

// ---- Proyek: pengaturan disimpan di project.dsproj (key=value) ----
static const char* kPlatIds[8] = {"all", "everything", "Linux", "Windows", "macOS", "Android", "iOS", "Web"};
struct Project {
    std::string name = "DS Project", company = "DefaultCompany", version = "0.1.0", startScene = "Assets/Scenes/SampleScene.dsscene";
    std::string package; // mis. id.namaperusahaan.namagame (kosong = dibuat otomatis)
    int winW = 1600, winH = 900, platform = 0, graphics = 1;
    int androidMinSdk = 24, androidTargetSdk = 35, androidAbis = 1; // androidAbis: bit0 arm64-v8a, bit1 armeabi-v7a, bit2 x86_64
    bool fullscreen = false, resizable = true, showTouch = true;
    std::vector<TouchCtl> touch;
};
static std::string AndroidAbiList(int mask) {
    static const char* n[3] = {"arm64-v8a", "armeabi-v7a", "x86_64"};
    std::string o;
    for (int i = 0; i < 3; i++) if (mask & (1 << i)) { if (!o.empty()) o += ","; o += n[i]; }
    return o.empty() ? "arm64-v8a" : o;
}
static void ClampAndroid(Project& p) {
    p.androidMinSdk = std::clamp(p.androidMinSdk, 21, 35);
    p.androidTargetSdk = std::clamp(p.androidTargetSdk, p.androidMinSdk, 35);
    p.androidAbis &= 7; if (!p.androidAbis) p.androidAbis = 1;
}
static std::string Slug(const std::string& s) {
    std::string o;
    for (unsigned char c : s) if (isalnum(c)) o.push_back((char)tolower(c));
    if (o.empty()) o = "app";
    if (isdigit((unsigned char)o[0])) o = "a" + o;
    return o;
}
static std::string MakePackage(const Project& p) { return "id." + Slug(p.company) + "." + Slug(p.name); }
// Minimal dua segmen dipisah titik; tiap segmen diawali huruf, isinya huruf/angka/underscore (aturan Android).
static bool ValidPackage(const std::string& s) {
    int segs = 0; size_t i = 0;
    while (i <= s.size()) {
        size_t e = s.find('.', i);
        if (e == std::string::npos) e = s.size();
        if (e == i || !isalpha((unsigned char)s[i])) return false;
        for (size_t k = i; k < e; k++) if (!isalnum((unsigned char)s[k]) && s[k] != '_') return false;
        segs++; i = e + 1;
        if (e == s.size()) break;
    }
    return segs >= 2;
}
static bool SaveProject(const fs::path& file, const Project& p) {
    std::ofstream f(file, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f << "name=" << p.name << "\ncompany=" << p.company << "\nversion=" << p.version << "\npackage=" << p.package << "\nstart_scene=" << p.startScene
      << "\nwindow_width=" << p.winW << "\nwindow_height=" << p.winH << "\nfullscreen=" << (p.fullscreen ? 1 : 0)
      << "\nresizable=" << (p.resizable ? 1 : 0) << "\nplatform=" << kPlatIds[std::clamp(p.platform, 0, 7)] << "\ngraphics=" << p.graphics
      << "\nshow_touch=" << (p.showTouch ? 1 : 0) << "\nandroid_min_sdk=" << p.androidMinSdk
      << "\nandroid_target_sdk=" << p.androidTargetSdk << "\nandroid_abis=" << AndroidAbiList(p.androidAbis) << "\n";
    for (const TouchCtl& t : p.touch) f << TouchLine(t) << "\n";
    return (bool)f;
}
static bool LoadProject(const fs::path& file, Project& p) {
    std::ifstream f(file, std::ios::binary);
    if (!f) return false;
    std::string l;
    while (std::getline(f, l)) {
        while (!l.empty() && (l.back() == '\r' || l.back() == '\n')) l.pop_back();
        size_t e = l.find('=');
        if (e == std::string::npos) continue;
        std::string k = l.substr(0, e), v = l.substr(e + 1);
        int n = (int)strtol(v.c_str(), nullptr, 10);
        if (k == "name") p.name = v; else if (k == "company") p.company = v; else if (k == "version") p.version = v;
        else if (k == "package") p.package = v;
        else if (k == "start_scene") p.startScene = v;
        else if (k == "window_width") p.winW = n; else if (k == "window_height") p.winH = n;
        else if (k == "fullscreen") p.fullscreen = n != 0; else if (k == "resizable") p.resizable = n != 0;
        else if (k == "platform") { for (int i = 0; i < 8; i++) if (v == kPlatIds[i]) p.platform = i; }
        else if (k == "graphics") p.graphics = n;
        else if (k == "show_touch") p.showTouch = n != 0;
        else if (k == "android_min_sdk") p.androidMinSdk = n; else if (k == "android_target_sdk") p.androidTargetSdk = n;
        else if (k == "android_abis") {
            p.androidAbis = 0;
            if (v.find("arm64-v8a") != std::string::npos) p.androidAbis |= 1;
            if (v.find("armeabi-v7a") != std::string::npos) p.androidAbis |= 2;
            if (v.find("x86_64") != std::string::npos) p.androidAbis |= 4;
        }
        else if (k == "touch") { TouchCtl t; if (ParseTouchLine(v, t)) p.touch.push_back(t); }
    }
    p.winW = std::clamp(p.winW, 320, 7680); p.winH = std::clamp(p.winH, 240, 4320);
    p.platform = std::clamp(p.platform, 0, 7); p.graphics = std::clamp(p.graphics, 0, 4);
    ClampAndroid(p);
    if (p.name.empty()) p.name = "DS Project";
    if (p.package.empty()) p.package = MakePackage(p);
    return true;
}
static std::mutex g_pendMu;
static std::string g_pendingProject, g_pendingNewProject;
static void SDLCALL OnProjectPicked(void*, const char* const* list, int) {
    if (list && *list) { std::lock_guard<std::mutex> lk(g_pendMu); g_pendingProject = *list; }
}
static void SDLCALL OnNewProjectPicked(void*, const char* const* list, int) {
    if (list && *list) { std::lock_guard<std::mutex> lk(g_pendMu); g_pendingNewProject = *list; }
}

#ifdef DS_NO_DESKTOP
static void StartExport(std::string, std::string, std::string, fs::path, fs::path) {
    Log("Export Zip hanya tersedia di desktop (Linux/Windows/macOS).");
}
#else
// Zip berisi file engine (engineRoot) + Assets & *.dsproj milik proyek (projRoot, bila folder-nya beda).
static void StartExport(std::string platform, std::string gfx, std::string extraCfg, fs::path engineRoot, fs::path projRoot) {
    if (g_exporting.exchange(true)) return;
    std::thread([platform, gfx, extraCfg, engineRoot, projRoot]() {
        Log("== Export Zip: " + platform + " / " + gfx + " ==");
        std::error_code ec;
        if (!fs::exists(engineRoot / "CMakeLists.txt", ec) || !fs::exists(engineRoot / "src" / "main.cpp", ec)) {
            Log("CMakeLists.txt / src/main.cpp tidak ditemukan di " + engineRoot.string() + ". Jalankan DS Engine dari folder source engine.");
            g_exporting = false; return;
        }
        std::map<std::string, std::string> files;
        auto collect = [&](const fs::path& base, bool projectOnly) {
            std::error_code e1;
            for (fs::recursive_directory_iterator it(base, fs::directory_options::skip_permission_denied, e1), end; !e1 && it != end; it.increment(e1)) {
                const fs::path& p = it->path();
                std::string fn = p.filename().string();
                std::error_code e2;
                if (it->is_directory(e2)) {
                    bool skip = fn == ".git" || fn == ".gradle" || fn == ".cxx" || fn == "node_modules" || fn.rfind("build", 0) == 0 || fn.rfind("cmake-build", 0) == 0;
                    if (projectOnly && it.depth() == 0 && fn != "Assets") skip = true;
                    if (skip) it.disable_recursion_pending();
                    continue;
                }
                if (!it->is_regular_file(e2)) continue;
                std::string ext = p.extension().string();
                if (fn == "imgui.ini" || fn == "build_config.txt" || fn == "editor_settings.txt" || ext == ".zip") continue;
                std::string rel = fs::relative(p, base, e2).generic_string();
                if (projectOnly && !(rel.rfind("Assets/", 0) == 0 || (rel.find('/') == std::string::npos && ext == ".dsproj"))) continue;
                std::ifstream in(p, std::ios::binary);
                if (!in) { Log("Lewati (tidak bisa dibaca): " + fn); continue; }
                files[rel].assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            }
        };
        collect(engineRoot, false);
        if (!fs::equivalent(engineRoot, projRoot, ec)) collect(projRoot, true);
        if (!files.count(".github/workflows/build.yml")) Log("Peringatan: .github/workflows/build.yml tidak ada, GitHub Actions tidak akan jalan.");
        files["build_config.txt"] = "platform=" + platform + "\ngfx=" + gfx + "\n" + extraCfg;
        std::vector<ZipItem> items;
        for (auto& kv : files) items.push_back({kv.first, std::move(kv.second)});
        fs::path out = engineRoot / "DSEngine-project.zip";
        if (!WriteZip(out, items)) { Log("Gagal menulis " + out.string()); g_exporting = false; return; }
        Log("Zip dibuat (" + std::to_string(items.size()) + " file): " + out.string());
        Log("Langkah: ekstrak zip, upload isinya ke repo GitHub (Add file > Upload files).");
        Log("Build jalan otomatis saat push ke main/master, atau manual di tab Actions > Build DS Engine > Run workflow.");
        g_exporting = false;
    }).detach();
}

#endif

// ---- Project panel: baca folder Assets sungguhan ----
struct PDir { fs::path path; int depth; };
struct PEntry { std::string name; bool dir; fs::path path; };
static void ScanDirs(const fs::path& p, int depth, std::vector<PDir>& out) {
    std::error_code ec; std::vector<fs::path> sub;
    for (fs::directory_iterator it(p, ec), end; !ec && it != end; it.increment(ec)) if (it->is_directory(ec)) sub.push_back(it->path());
    std::sort(sub.begin(), sub.end());
    for (const fs::path& s : sub) { out.push_back({s, depth + 1}); if (depth < 6) ScanDirs(s, depth + 1, out); }
}
static void ScanProject(const fs::path& assets, const fs::path& cur, std::vector<PDir>& dirs, std::vector<PEntry>& items) {
    dirs.clear(); items.clear();
    dirs.push_back({assets, 0});
    ScanDirs(assets, 0, dirs);
    std::error_code ec;
    for (fs::directory_iterator it(cur, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        items.push_back({it->path().filename().string(), it->is_directory(e2), it->path()});
    }
    std::sort(items.begin(), items.end(), [](const PEntry& a, const PEntry& b) { return a.dir != b.dir ? a.dir : a.name < b.name; });
}
static void CreateFolder(const fs::path& parent) {
    std::error_code ec;
    for (int i = 0; i < 1000; i++) {
        fs::path p = parent / (i ? "New Folder " + std::to_string(i) : std::string("New Folder"));
        if (!fs::exists(p, ec)) { fs::create_directories(p, ec); Log(ec ? "Gagal membuat folder" : "Folder dibuat: " + p.filename().string()); return; }
    }
}
static std::string g_importDest;
static void SDLCALL OnImportPicked(void*, const char* const* list, int) {
    if (!list) { Log("Import gagal: dialog file tidak tersedia"); return; }
    for (; *list; list++) {
        fs::path src = *list, dst = fs::path(g_importDest) / src.filename();
        std::error_code ec;
        fs::copy_file(src, dst, fs::copy_options::overwrite_existing, ec);
        Log(ec ? "Import gagal: " + src.filename().string() + " (" + ec.message() + ")" : "Diimpor: " + src.filename().string());
    }
}

static ImVec4 C(int r, int g, int b) { return ImVec4(r / 255.f, g / 255.f, b / 255.f, 1.f); }
static const ImVec4 kAccent = ImVec4(44 / 255.f, 93 / 255.f, 135 / 255.f, 1.f);

static void ApplyUnityStyle() {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = 0; s.ChildRounding = 0; s.FrameRounding = 2; s.TabRounding = 0;
    s.ScrollbarRounding = 0; s.GrabRounding = 2; s.PopupRounding = 0;
    s.WindowPadding = ImVec2(6, 6); s.FramePadding = ImVec2(6, 3); s.ItemSpacing = ImVec2(6, 4);
    s.WindowBorderSize = 1; s.FrameBorderSize = 0; s.TabBorderSize = 0; s.IndentSpacing = 14;
    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = C(200, 200, 200);
    c[ImGuiCol_TextDisabled] = C(120, 120, 120);
    c[ImGuiCol_WindowBg] = C(56, 56, 56);
    c[ImGuiCol_ChildBg] = C(56, 56, 56);
    c[ImGuiCol_PopupBg] = C(46, 46, 46);
    c[ImGuiCol_Border] = C(35, 35, 35);
    c[ImGuiCol_FrameBg] = C(42, 42, 42);
    c[ImGuiCol_FrameBgHovered] = C(52, 52, 52);
    c[ImGuiCol_FrameBgActive] = C(62, 62, 62);
    c[ImGuiCol_TitleBg] = C(35, 35, 35);
    c[ImGuiCol_TitleBgActive] = C(35, 35, 35);
    c[ImGuiCol_MenuBarBg] = C(40, 40, 40);
    c[ImGuiCol_Header] = kAccent;
    c[ImGuiCol_HeaderHovered] = C(60, 110, 150);
    c[ImGuiCol_HeaderActive] = C(70, 120, 160);
    c[ImGuiCol_Button] = C(88, 88, 88);
    c[ImGuiCol_ButtonHovered] = C(103, 103, 103);
    c[ImGuiCol_ButtonActive] = C(70, 70, 70);
    c[ImGuiCol_CheckMark] = C(220, 220, 220);
    c[ImGuiCol_SliderGrab] = C(150, 150, 150);
    c[ImGuiCol_Tab] = C(35, 35, 35);
    c[ImGuiCol_TabHovered] = C(70, 70, 70);
    c[ImGuiCol_TabSelected] = C(56, 56, 56);
    c[ImGuiCol_TabDimmed] = C(35, 35, 35);
    c[ImGuiCol_TabDimmedSelected] = C(48, 48, 48);
    c[ImGuiCol_Separator] = C(35, 35, 35);
    c[ImGuiCol_DockingEmptyBg] = C(40, 40, 40);
    c[ImGuiCol_DockingPreview] = kAccent;
}

static void BuildLayout(ImGuiID dock) {
    ImGui::DockBuilderRemoveNode(dock);
    ImGui::DockBuilderAddNode(dock, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dock, ImGui::GetMainViewport()->WorkSize);
    ImGuiID center = dock;
    ImGuiID bottom = ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.28f, nullptr, &center);
    ImGuiID left   = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.17f, nullptr, &center);
    ImGuiID right  = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.24f, nullptr, &center);
    ImGui::DockBuilderDockWindow("Hierarchy", left);
    ImGui::DockBuilderDockWindow("Inspector", right);
    ImGui::DockBuilderDockWindow("Project", bottom);
    ImGui::DockBuilderDockWindow("Console", bottom);
    ImGui::DockBuilderDockWindow("Visual Script", bottom);
    ImGui::DockBuilderDockWindow("Scene", center);
    ImGui::DockBuilderDockWindow("Game", center);
    ImGui::DockBuilderDockWindow("UI Editor", center);
    ImGui::DockBuilderFinish(dock);
}

static bool ToggleButton(const char* label, bool on, ImVec2 size = ImVec2(0, 0)) {
    if (on) ImGui::PushStyleColor(ImGuiCol_Button, kAccent);
    bool r = ImGui::Button(label, size);
    if (on) ImGui::PopStyleColor();
    return r;
}

static bool InputStr(const char* label, std::string& s) {
    char b[160]; snprintf(b, sizeof b, "%s", s.c_str());
    if (ImGui::InputText(label, b, sizeof b)) { s = b; return true; }
    return false;
}

// ---------- Aset runtime: texture sprite, mesh OBJ, suara WAV (di-cache; dikosongkan saat proyek berganti) ----------
static fs::path g_assetsRoot;
static std::map<std::string, SDL_Texture*> g_texCache;          // nullptr = gagal dimuat (jangan coba lagi tiap frame)
struct MeshEntry { Mesh mesh; bool ok = false; };
static std::map<std::string, MeshEntry> g_meshCache;
struct WavData { SDL_AudioSpec spec{}; std::vector<uint8_t> data; bool ok = false; };
static std::map<std::string, WavData> g_wavCache;
struct PlayingSound { SDL_AudioStream* stream; Uint64 idleSince; };
static std::vector<PlayingSound> g_playing;
static float g_edVolume = 1.f; // volume dari menu Pengaturan saat Play di editor
static bool g_audioOk = false;

static void ClearAssetCaches() {
    for (auto& kv : g_texCache) if (kv.second) SDL_DestroyTexture(kv.second);
    g_texCache.clear(); g_meshCache.clear(); g_wavCache.clear();
    for (auto& ps : g_playing) SDL_DestroyAudioStream(ps.stream);
    g_playing.clear();
}

static std::string LowerExt(const std::string& path) {
    std::string e = fs::path(path).extension().string();
    for (char& c : e) c = (char)tolower((unsigned char)c);
    return e;
}

static SDL_Texture* GetTexture(SDL_Renderer* ren, const std::string& rel) {
    auto it = g_texCache.find(rel);
    if (it != g_texCache.end()) return it->second;
    SDL_Texture* tex = nullptr;
    std::string abs = ResolveAsset(g_assetsRoot, rel);
    std::string ext = LowerExt(rel);
    if (abs.empty()) Log("Sprite: path tidak valid: " + rel);
    else if (ext == ".png") {
        Image img; std::string err;
        if (!LoadPNGFile(abs.c_str(), img, &err)) Log("Sprite gagal dimuat (" + rel + "): " + err);
        else {
            tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, img.w, img.h);
            if (tex) SDL_UpdateTexture(tex, nullptr, img.rgba.data(), img.w * 4);
        }
    } else if (ext == ".jpg" || ext == ".jpeg") {
        Image img; std::string err;
        if (!LoadJPEGFile(abs.c_str(), img, &err)) Log("Sprite gagal dimuat (" + rel + "): " + err);
        else {
            tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, img.w, img.h);
            if (tex) SDL_UpdateTexture(tex, nullptr, img.rgba.data(), img.w * 4);
        }
    } else if (ext == ".bmp") {
        SDL_Surface* s = SDL_LoadBMP(abs.c_str());
        if (!s) Log("Sprite gagal dimuat (" + rel + "): " + SDL_GetError());
        else { tex = SDL_CreateTextureFromSurface(ren, s); SDL_DestroySurface(s); }
    } else Log("Format gambar belum didukung (.png/.jpg/.bmp): " + rel);
    if (tex) SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    g_texCache[rel] = tex;
    return tex;
}

static const Mesh* GetMesh(const std::string& rel) {
    auto it = g_meshCache.find(rel);
    if (it != g_meshCache.end()) return it->second.ok ? &it->second.mesh : nullptr;
    MeshEntry me; std::string err;
    std::string abs = ResolveAsset(g_assetsRoot, rel);
    if (abs.empty()) Log("Mesh: path tidak valid: " + rel);
    else if (IsSkinnedPath(rel)) { if (!LoadSkinnedAsset(abs.c_str(), rel, me.mesh, &err)) Log("Model skeleton gagal dimuat (" + rel + "): " + err); else { me.ok = true; Log("Model skeleton dimuat: " + rel + " (" + std::to_string(me.mesh.triCount()) + " segitiga, " + std::to_string(FindSkinned(rel)->jointCount()) + " tulang, " + std::to_string(FindSkinned(rel)->clips.size()) + " klip)"); } }
    else if (!LoadOBJFile(abs.c_str(), me.mesh, &err)) Log("Mesh gagal dimuat (" + rel + "): " + err);
    else { NormalizeMesh(me.mesh); me.ok = true; Log("Mesh dimuat: " + rel + " (" + std::to_string(me.mesh.triCount()) + " segitiga)"); }
    auto& slot = g_meshCache[rel];
    slot = std::move(me);
    return slot.ok ? &slot.mesh : nullptr;
}

static void PlaySoundFile(const std::string& rel) {
    if (!g_audioOk || g_playing.size() >= 32) return;
    auto it = g_wavCache.find(rel);
    if (it == g_wavCache.end()) {
        WavData wd; std::string abs = ResolveAsset(g_assetsRoot, rel);
        Uint8* buf = nullptr; Uint32 len = 0;
        if (abs.empty()) Log("Sound: path tidak valid: " + rel);
        else if (LowerExt(rel) != ".wav") Log("Format suara belum didukung (hanya .wav): " + rel);
        else if (!SDL_LoadWAV(abs.c_str(), &wd.spec, &buf, &len)) Log("Sound gagal dimuat (" + rel + "): " + SDL_GetError());
        else { wd.data.assign(buf, buf + len); SDL_free(buf); wd.ok = true; }
        it = g_wavCache.emplace(rel, std::move(wd)).first;
    }
    const WavData& wd = it->second;
    if (!wd.ok || wd.data.empty()) return;
    SDL_AudioStream* st = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &wd.spec, nullptr, nullptr);
    if (!st) { Log(std::string("Audio tidak tersedia: ") + SDL_GetError()); return; }
    SDL_PutAudioStreamData(st, wd.data.data(), (int)wd.data.size());
    SDL_FlushAudioStream(st);
    SDL_ResumeAudioStreamDevice(st);
    SDL_SetAudioStreamGain(st, g_edVolume);
    g_playing.push_back({st, 0});
}

// Bersihkan stream yang sudah habis diputar (diberi jeda singkat agar ekor suara tidak terpotong)
static void PumpAudio() {
    Uint64 now = SDL_GetTicks();
    for (size_t i = 0; i < g_playing.size();) {
        PlayingSound& ps = g_playing[i];
        if (SDL_GetAudioStreamQueued(ps.stream) > 0) { ps.idleSince = 0; i++; continue; }
        if (ps.idleSince == 0) ps.idleSince = now;
        if (now - ps.idleSince > 300) { SDL_DestroyAudioStream(ps.stream); g_playing.erase(g_playing.begin() + (long)i); }
        else i++;
    }
}

// Pilihan renderer editor disimpan di editor_settings.txt (key=value) di folder engine; berlaku saat editor dibuka berikutnya.
static std::string LoadEditorRenderer(const fs::path& f) {
    std::ifstream in(f, std::ios::binary); std::string l;
    while (std::getline(in, l)) {
        while (!l.empty() && (l.back() == '\r' || l.back() == '\n')) l.pop_back();
        if (l.rfind("renderer=", 0) == 0) return l.substr(9);
    }
    return "";
}
static bool SaveEditorRenderer(const fs::path& f, const std::string& name) {
    std::ofstream out(f, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out << "renderer=" << name << "\n";
    return (bool)out;
}

int main(int argc, char** argv) {
    if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
    g_audioOk = SDL_InitSubSystem(SDL_INIT_AUDIO); // tanpa audio, engine tetap jalan (Play Sound dilewati)
    const fs::path engineRoot = FindProjectRoot();
    fs::path projRoot = engineRoot;
    fs::path projFile = projRoot / "project.dsproj";
    for (int i = 1; i < argc; i++) if (strncmp(argv[i], "--project=", 10) == 0) {
        fs::path pp = argv[i] + 10; std::error_code ec;
        projFile = fs::is_directory(pp, ec) ? pp / "project.dsproj" : pp;
        projFile = fs::absolute(projFile, ec); projRoot = projFile.parent_path();
    }
    Project proj;
    LoadProject(projFile, proj);
    if (proj.package.empty()) proj.package = MakePackage(proj);
    Uint64 wflags = (proj.resizable ? SDL_WINDOW_RESIZABLE : 0) | (proj.fullscreen ? SDL_WINDOW_FULLSCREEN : 0);
    SDL_Window* win = SDL_CreateWindow(("DS Engine - " + proj.name).c_str(), proj.winW, proj.winH, wflags);
    const char* gfx = nullptr;
#ifdef DS_DEFAULT_GFX
    gfx = DS_DEFAULT_GFX;
#endif
    // Prioritas: --gfx > pilihan di aplikasi (editor_settings.txt) > DS_DEFAULT_GFX > otomatis
    const fs::path editorCfg = engineRoot / "editor_settings.txt";
    std::string savedGfx = LoadEditorRenderer(editorCfg);
    if (!savedGfx.empty()) gfx = savedGfx.c_str();
    for (int i = 1; i < argc; i++) if (strncmp(argv[i], "--gfx=", 6) == 0) gfx = argv[i] + 6;
#ifdef __ANDROID__
    if (gfx && strcmp(gfx, "opengl") == 0) gfx = "opengles2"; // di Android renderer OpenGL bernama opengles2
#endif
    SDL_Renderer* ren = SDL_CreateRenderer(win, gfx);
    if (!ren && gfx) { Log(std::string("Renderer '") + gfx + "' tidak tersedia, memakai default"); ren = SDL_CreateRenderer(win, nullptr); }
    if (!win || !ren) return 1;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_NavEnableKeyboard;
    ApplyUnityStyle();
#ifdef DS_NATIVE_MOBILE
    { float sc = SDL_GetWindowDisplayScale(win); if (sc < 1.f) sc = 1.f; ImGui::GetStyle().ScaleAllSizes(sc); io.FontGlobalScale = sc; }
#endif
    ImGui_ImplSDL3_InitForSDLRenderer(win, ren);
    ImGui_ImplSDLRenderer3_Init(ren);

    std::vector<Obj> objs = {
        {"Main Camera",       {0, 1, -10}, {0, 0, 0},  {1, 1, 1}, true, 6},
        {"Directional Light", {0, 3, 0},   {50, -30, 0}, {1, 1, 1}, true, 5},
        {"Player",            {0, 0, 0},   {0, 0, 0},  {1, 1, 1}, true, 2, {}, {{2, 20, 20, {0, 0, 0}, 1, 1}, {10, 270, 20, {-4, 0, 0}, -1, 0}, {2, 20, 100, {0, 0, 0}, 3, 2}, {10, 270, 100, {4, 0, 0}, -1, 0}, {2, 20, 180, {0, 0, 0}, 5, 3}, {10, 270, 180, {0, 0, 4}, -1, 0}, {2, 20, 260, {0, 0, 0}, 7, 4}, {10, 270, 260, {0, 0, -4}, -1, 0}}},
        {"Ground",            {0, -1, 0},  {0, 0, 0},  {10, 1, 10}, true, 4},
    };
    int selected = 2, tool = 1, platform = 0, graphics = 1;
    bool is2D = false, playing = false, paused = false, showBuild = false, showAbout = false, firstFrame = true, projDirty = true;
    const char* platforms[] = {"Semua desktop (Linux+Windows+macOS)", "Semua platform (+Android, iOS, Web)", "Linux", "Windows", "macOS", "Android (APK)", "iOS (IPA tanpa tanda tangan)", "Web (WASM)"};
    const char* const* platIds = kPlatIds;
    const char* apis[] = {"Vulkan", "OpenGL", "Direct3D 12", "Metal", "Software"};
    const char* apiIds[] = {"vulkan", "opengl", "direct3d12", "metal", "software"};
    const char* tools[] = {"Hand", "Move", "Rotate", "Scale"};

    static const char* winNames[7] = {"Hierarchy", "Scene", "Game", "Inspector", "Project", "Console", "Visual Script"};
    bool showWin[7] = {true, true, true, true, true, true, true};
    int selTouch = -1;
    UIEditorState uiEd; bool showUIEd = false; // panel UI Editor (Window > UI Editor)
    UITexFn uiTex = [&](const std::string& rel) -> ImTextureID { SDL_Texture* t = GetTexture(ren, rel); return t ? (ImTextureID)(intptr_t)t : (ImTextureID)0; }; // gambar elemen UI
    UIMenu playMenu; bool menuRestart = false, menuQuit = false; // menu pause saat Play di editor (Esc di Game view)

    fs::path assetsDir = projRoot / "Assets";
    fs::path scenePath = assetsDir / "Scenes" / "SampleScene.dsscene";
    fs::path curDir = assetsDir;
    { // font UI: muat semua .ttf/.otf di Assets/Fonts ke atlas ImGui sebelum frame pertama. Font bawaan ditambahkan dulu supaya tetap jadi font utama editor.
        io.Fonts->AddFontDefault();
        static const ImWchar fontRange[] = {0x20, 0xFF, 0}; // Latin dasar + Latin-1 (sama dengan renderer TTF DSPlayer)
        for (const std::string& rel : ListFonts(assetsDir)) {
            const std::string full = ResolveAsset(assetsDir, rel); if (full.empty()) continue;
            ImFontConfig fc; fc.OversampleH = 1; fc.OversampleV = 1; fc.PixelSnapH = true;
            if (ImFont* f = io.Fonts->AddFontFromFileTTF(full.c_str(), 36.f, &fc, fontRange)) UIFonts()[rel] = f;
        }
    }

    // Undo/Redo: snapshot scene dibandingkan teksnya; dicatat saat tidak ada drag/edit aktif
    std::vector<Obj> committed = objs;
    std::string committedText = SceneText(objs);
    std::vector<std::vector<Obj>> undoSt, redoSt;

    // Terapkan proyek aktif (root, Assets, scene awal, pengaturan build); dipakai saat start dan saat Open/New Project
    auto applyProject = [&](bool resetIfMissing) {
        std::error_code ec;
        assetsDir = projRoot / "Assets";
        g_assetsRoot = assetsDir; ClearAssetCaches();
        for (const char* d : {"Scenes", "Scripts", "Sprites", "Models", "Audio", "Materials", "Prefabs", "UI"}) fs::create_directories(assetsDir / d, ec);
        curDir = assetsDir;
        scenePath = assetsDir / "Scenes" / "SampleScene.dsscene";
        fs::path sp = proj.startScene.empty() ? fs::path() : projRoot / fs::path(proj.startScene);
        std::vector<Obj> tmp;
        if (!sp.empty() && fs::exists(sp, ec) && LoadScene(sp.string().c_str(), tmp)) { objs = tmp; scenePath = sp; selected = objs.empty() ? -1 : 0; }
        else if (resetIfMissing) {
            objs.clear();
            objs.push_back({"Main Camera", {0, 1, -10}, {0, 0, 0}, {1, 1, 1}, true, 6});
            objs.push_back({"Directional Light", {0, 3, 0}, {50, -30, 0}, {1, 1, 1}, true, 5});
            selected = 0;
        }
        undoSt.clear(); redoSt.clear(); committed = objs; committedText = SceneText(objs);
        platform = std::clamp(proj.platform, 0, 7); graphics = std::clamp(proj.graphics, 0, 4);
        SDL_SetWindowTitle(win, ("DS Engine - " + proj.name).c_str());
        projDirty = true;
        { UIMenu fresh; std::vector<UIScreen> v; if (LoadScreens((assetsDir / "UI" / "screens.dsui").string().c_str(), v)) fresh.Merge(v); // layar UI milik proyek
          fresh.settings = uiEd.menu.settings; uiEd.menu = fresh; uiEd.screen = 0; uiEd.elem = -1; uiEd.dirty = false; uiEd.status.clear(); }
    };
    applyProject(false);

    auto addObj = [&](const char* base, float y, int type) {
        int n = 0;
        for (auto& o : objs) if (o.name.rfind(base, 0) == 0) n++;
        std::string nm = n ? std::string(base) + " (" + std::to_string(n) + ")" : std::string(base);
        objs.push_back({nm, {0, y, 0}, {0, 0, 0}, {1, 1, 1}, true, type});
        selected = (int)objs.size() - 1;
    };
    auto createMenu = [&]() {
        if (ImGui::MenuItem("Create Empty")) addObj("GameObject", 0, 0);
        if (ImGui::BeginMenu("2D Object")) { if (ImGui::MenuItem("Sprite")) addObj("Sprite", 0, 1); ImGui::EndMenu(); }
        if (ImGui::BeginMenu("3D Object")) {
            if (ImGui::MenuItem("Cube")) addObj("Cube", 0, 2);
            if (ImGui::MenuItem("Sphere")) addObj("Sphere", 0, 3);
            if (ImGui::MenuItem("Plane")) addObj("Plane", 0, 4);
            if (ImGui::MenuItem("Mesh (OBJ)")) addObj("Mesh", 0, OT_MESH);
            if (ImGui::MenuItem("Terrain")) { addObj("Terrain", 0, OT_TERRAIN); Obj& t = objs.back(); t.scl[0] = 30.f; t.scl[1] = 3.f; t.scl[2] = 30.f; AddComp(t, CK_Terrain); }
            if (ImGui::MenuItem("Terrain + Rumput")) { addObj("Terrain", 0, OT_TERRAIN); Obj& t = objs.back(); t.scl[0] = 30.f; t.scl[1] = 3.f; t.scl[2] = 30.f; AddComp(t, CK_Terrain); AddComp(t, CK_Grass); }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Light")) {
            if (ImGui::MenuItem("Directional Light")) addObj("Directional Light", 3, 5);
            if (ImGui::MenuItem("Point Light")) addObj("Point Light", 3, 5);
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem("Camera")) addObj("Camera", 1, 6);
    };

    bool running = true;
    auto frame = [&]() {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            ImGui_ImplSDL3_ProcessEvent(&e);
            if (e.type == SDL_EVENT_QUIT) running = false;
            if (e.type == SDL_EVENT_FINGER_DOWN || e.type == SDL_EVENT_FINGER_MOTION) {
                bool found = false;
                for (TFinger& tf : g_fingers) if (tf.id == e.tfinger.fingerID) { tf.x = e.tfinger.x; tf.y = e.tfinger.y; found = true; }
                if (!found) g_fingers.push_back({e.tfinger.fingerID, e.tfinger.x, e.tfinger.y});
            } else if (e.type == SDL_EVENT_FINGER_UP || e.type == SDL_EVENT_FINGER_CANCELED) {
                g_fingers.erase(std::remove_if(g_fingers.begin(), g_fingers.end(), [&](const TFinger& tf) { return tf.id == e.tfinger.fingerID; }), g_fingers.end());
            }
        }
        // Saat Play, panah/Space/Enter dipakai game: matikan navigasi keyboard ImGui supaya tidak memindah fokus atau menekan tombol di UI editor.
        // Tetap aktif bila sedang mengetik di kolom teks. Keadaan "playing" dari frame sebelumnya.
        if (playing && !io.WantTextInput) { io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableKeyboard; }
        else io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        bool doSave = false, doOpen = false, doNew = false, doUndo = false, doRedo = false, stepOnce = false, doSaveProj = false;
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S, false)) { if (io.KeyShift) doSaveProj = true; else doSave = true; }
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_O, false)) doOpen = true;
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_N, false)) doNew = true;
        if (io.KeyCtrl && io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_B, false)) showBuild = true;
        if (io.KeyCtrl && !io.WantTextInput) {
            if (ImGui::IsKeyPressed(ImGuiKey_Z, false)) { if (io.KeyShift) doRedo = true; else doUndo = true; }
            if (ImGui::IsKeyPressed(ImGuiKey_Y, false)) doRedo = true;
        }
        // Menu bar
        if (ImGui::BeginMainMenuBar()) {
            if (ImGui::BeginMenu("File")) {
                if (ImGui::MenuItem("New Project...")) SDL_ShowOpenFolderDialog(OnNewProjectPicked, nullptr, win, nullptr, false);
                if (ImGui::MenuItem("Open Project...")) {
                    static const SDL_DialogFileFilter pf[] = {{"Proyek DS Engine", "dsproj"}};
                    SDL_ShowOpenFileDialog(OnProjectPicked, nullptr, win, pf, 1, nullptr, false);
                }
                if (ImGui::MenuItem("Save Project", "Ctrl+Shift+S")) doSaveProj = true;
                ImGui::Separator();
                if (ImGui::MenuItem("New Scene", "Ctrl+N")) doNew = true;
                if (ImGui::MenuItem("Open Scene", "Ctrl+O")) doOpen = true;
                if (ImGui::MenuItem("Save Scene", "Ctrl+S")) doSave = true;
                ImGui::Separator();
                if (ImGui::MenuItem("Build Settings...", "Ctrl+Shift+B")) showBuild = true;
                ImGui::Separator();
                if (ImGui::MenuItem("Exit")) running = false;
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Edit")) {
                if (ImGui::MenuItem("Undo", "Ctrl+Z", false, !undoSt.empty() && !playing)) doUndo = true;
                if (ImGui::MenuItem("Redo", "Ctrl+Y", false, !redoSt.empty() && !playing)) doRedo = true;
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Assets")) {
                if (ImGui::BeginMenu("Create")) {
                    if (ImGui::MenuItem("Folder")) { CreateFolder(curDir); projDirty = true; }
                    ImGui::EndMenu();
                }
                if (ImGui::MenuItem("Import New Asset...")) {
                    g_importDest = curDir.string();
                    SDL_ShowOpenFileDialog(OnImportPicked, nullptr, win, nullptr, 0, nullptr, true);
                    projDirty = true;
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("GameObject")) { createMenu(); ImGui::EndMenu(); }
            if (ImGui::BeginMenu("Component")) {
                bool has = selected >= 0 && selected < (int)objs.size();
                for (int k = 0; k < CK_Count; k++) if (ImGui::MenuItem(kCompNames[k], nullptr, false, has && !playing)) AddComp(objs[selected], k);
                ImGui::Separator();
                if (ImGui::MenuItem("Visual Script")) { showWin[6] = true; ImGui::SetWindowFocus("Visual Script"); }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Window")) {
                for (int i = 0; i < 7; i++) ImGui::MenuItem(winNames[i], nullptr, &showWin[i]);
                ImGui::MenuItem("UI Editor", nullptr, &showUIEd);
                ImGui::Separator();
                if (ImGui::MenuItem("Reset Layout")) { for (bool& b : showWin) b = true; firstFrame = true; }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Help"))      { if (ImGui::MenuItem("About DS Engine")) showAbout = true; ImGui::EndMenu(); }
            ImGui::EndMainMenuBar();
        }

        {
            std::string pend, pendNew;
            { std::lock_guard<std::mutex> lk(g_pendMu); pend.swap(g_pendingProject); pendNew.swap(g_pendingNewProject); }
            if (!pend.empty() || !pendNew.empty()) {
                if (playing) Log("Hentikan Play dulu sebelum membuka/membuat proyek");
                else {
                    if (!pendNew.empty()) {
                        fs::path d = pendNew; std::error_code ec;
                        if (d.filename().empty()) d = d.parent_path();
                        fs::create_directories(d / "Assets", ec);
                        Project np; np.name = d.filename().string(); np.package = MakePackage(np);
                        pend = (d / "project.dsproj").string();
                        if (!SaveProject(pend, np)) { Log("Gagal membuat proyek di " + d.string()); pend.clear(); }
                    }
                    if (!pend.empty()) {
                        fs::path f = pend; Project np;
                        if (!LoadProject(f, np)) Log("Gagal membuka proyek: " + f.string());
                        else { proj = np; projFile = f; projRoot = f.parent_path(); applyProject(true); Log("Proyek dibuka: " + proj.name); }
                    }
                }
            }
            if (doSaveProj) {
                if (playing) Log("Hentikan Play dulu sebelum menyimpan proyek");
                else {
                    std::error_code ec; fs::create_directories(scenePath.parent_path(), ec);
                    bool okS = SaveScene(scenePath.string().c_str(), objs);
                    proj.platform = platform; proj.graphics = graphics;
                    bool okP = SaveProject(projFile, proj);
                    SDL_SetWindowTitle(win, ("DS Engine - " + proj.name).c_str());
                    Log(okS && okP ? "Proyek disimpan: " + projFile.filename().string() : std::string("Gagal menyimpan proyek"));
                    projDirty = true;
                }
            }
        }
        auto loadSceneFrom = [&](const fs::path& fp) {
            std::vector<Obj> tmp;
            if (LoadScene(fp.string().c_str(), tmp)) { objs = tmp; selected = objs.empty() ? -1 : 0; Log("Scene dibuka: " + fp.filename().string()); }
            else Log(fp.filename().string() + " belum ada (simpan dulu dengan Ctrl+S)");
        };
        if (!playing) {
            if (doSave) {
                std::error_code ec; fs::create_directories(scenePath.parent_path(), ec);
                Log(SaveScene(scenePath.string().c_str(), objs) ? "Scene disimpan: " + scenePath.filename().string() : std::string("Gagal menyimpan scene"));
                projDirty = true;
            }
            if (doOpen) loadSceneFrom(scenePath);
            if (doNew) {
                objs.clear();
                objs.push_back({"Main Camera", {0, 1, -10}, {0, 0, 0}, {1, 1, 1}, true, 6});
                objs.push_back({"Directional Light", {0, 3, 0}, {50, -30, 0}, {1, 1, 1}, true, 5});
                selected = 0; Log("Scene baru dibuat");
            }
            if (doUndo && !undoSt.empty()) {
                redoSt.push_back(objs); objs = undoSt.back(); undoSt.pop_back();
                committed = objs; committedText = SceneText(objs);
                if (selected >= (int)objs.size()) selected = (int)objs.size() - 1;
            }
            if (doRedo && !redoSt.empty()) {
                undoSt.push_back(objs); objs = redoSt.back(); redoSt.pop_back();
                committed = objs; committedText = SceneText(objs);
                if (selected >= (int)objs.size()) selected = (int)objs.size() - 1;
            }
        } else if (doSave || doOpen || doNew) Log("Hentikan Play dulu sebelum menyimpan/membuka scene");

        // Toolbar (tools kiri, Play/Pause/Step tengah)
        ImGuiWindowFlags tf = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse;
        if (ImGui::BeginViewportSideBar("##toolbar", ImGui::GetMainViewport(), ImGuiDir_Up, ImGui::GetFrameHeight() + 10.f * io.FontGlobalScale, tf)) {
            for (int i = 0; i < 4; i++) { if (i) ImGui::SameLine(); if (ToggleButton(tools[i], tool == i)) tool = i; }
            float w = 3 * 62 * io.FontGlobalScale + 2 * ImGui::GetStyle().ItemSpacing.x;
            ImGui::SameLine(ImGui::GetWindowWidth() * 0.5f - w * 0.5f);
            if (ToggleButton(playing ? "Stop" : "Play", playing, ImVec2(62 * io.FontGlobalScale, 0))) { playing = !playing; paused = false; }
            ImGui::SameLine(); if (ToggleButton("Pause", paused, ImVec2(62 * io.FontGlobalScale, 0))) paused = !paused;
            ImGui::SameLine(); if (ImGui::Button("Step", ImVec2(62 * io.FontGlobalScale, 0))) stepOnce = true;
        }
        ImGui::End();

        {
            static bool wasPlaying = false;
            static std::vector<Obj> snapshot;
            static Physics g_phys;
            static std::vector<char> g_hit; // objek yang mulai bersentuhan pada langkah fisika sebelumnya
            static std::vector<Obj> curSnap; // keadaan awal scene yang sedang dimainkan (untuk Mulai Ulang)
            static bool g_carryStart = false; // scene baru dimuat: jalankan On Start di langkah berikutnya tanpa mengosongkan variabel
            if (menuQuit) { playing = false; menuQuit = false; }
            if (stepOnce && !playing) { playing = true; paused = true; }
            bool justStarted = playing && !wasPlaying;
            if (justStarted) { g_pendingScene.clear(); g_pendSave = g_pendLoad = 0; { std::error_code rec; g_playScene = fs::relative(scenePath, projRoot, rec).generic_string(); } g_carryStart = false; curSnap = objs; snapshot = objs; playMenu = UIMenu(); playMenu.Merge(uiEd.menu.screens); playMenu.settings = uiEd.menu.settings; playMenu.vars = &g_vars; menuRestart = false; g_phys.Reset(); g_hit.assign(objs.size(), 0); Log("Play dimulai"); }
            if (menuRestart && playing) { playMenu.ShowAllHud(); objs = curSnap; g_phys.Reset(); g_hit.assign(objs.size(), 0); justStarted = true; menuRestart = false; g_pendingScene.clear(); }
            g_gfx = playing ? GfxOptions{playMenu.settings.light, playMenu.settings.grass, playMenu.settings.brightness} : GfxOptions{};
            if (playing && g_edVolume != playMenu.settings.volume) { g_edVolume = playMenu.settings.volume; for (auto& ps : g_playing) SDL_SetAudioStreamGain(ps.stream, g_edVolume); }
            if (!playing && wasPlaying) { playMenu.Close(); g_fx = CamFx{}; objs = snapshot; if (selected >= (int)objs.size()) selected = (int)objs.size() - 1; }
            wasPlaying = playing;
            if (g_pendSave) { // Save Game
                int sl = g_pendSave; g_pendSave = 0;
                if (playing) { SaveData sd; CaptureSave(objs, g_vars, g_playScene, sd); playMenu.Export(sd.ui.dialog, sd.ui.dialogLeft, sd.ui.objective, sd.ui.hiddenHud); Log(WriteSave(SaveSlotPath(projRoot, sl), sd) ? "Progres disimpan: slot " + std::to_string(sl) : "Gagal menyimpan slot " + std::to_string(sl)); }
            }
            if (g_pendLoad) { // Load Game: muat scene tersimpan, terapkan keadaan, TANPA On Start
                int sl = g_pendLoad; g_pendLoad = 0;
                if (playing) {
                    SaveData sd; std::vector<Obj> nx; std::string abs;
                    if (!ReadSave(SaveSlotPath(projRoot, sl), sd)) Log("Slot " + std::to_string(sl) + " kosong atau rusak");
                    else if ((abs = ResolveAsset(projRoot, sd.scene)).empty() || fs::path(abs).extension() != ".dsscene" || !LoadScene(abs.c_str(), nx)) Log("Scene tersimpan tidak ditemukan: " + sd.scene);
                    else {
                        curSnap = nx; ApplySave(sd, nx, g_vars); objs = std::move(nx); g_playScene = sd.scene; g_carryStart = false;
                        g_phys.Reset(); g_hit.assign(objs.size(), 0); playMenu.Close(); playMenu.ShowAllHud(); g_fx = CamFx{};
                        playMenu.Import(sd.ui.dialog, sd.ui.dialogLeft, sd.ui.objective, sd.ui.hiddenHud); // dialog, tujuan, HUD tersembunyi
                        if (selected >= (int)objs.size()) selected = (int)objs.size() - 1;
                        Log("Progres dimuat: slot " + std::to_string(sl));
                    }
                }
            }
            if (!g_pendingScene.empty()) { // pindah scene saat Play (dari node Load Scene atau tombol UI)
                std::string rel = g_pendingScene; g_pendingScene.clear();
                std::string abs = playing ? ResolveAsset(projRoot, rel) : std::string(); std::vector<Obj> nx;
                if (playing) {
                    if (!abs.empty() && fs::path(abs).extension() == ".dsscene" && LoadScene(abs.c_str(), nx)) {
                        objs = std::move(nx); curSnap = objs; g_phys.Reset(); g_hit.assign(objs.size(), 0);
                        playMenu.Close(); playMenu.ShowAllHud(); g_playScene = rel; g_carryStart = true; if (selected >= (int)objs.size()) selected = (int)objs.size() - 1; Log("Pindah scene: " + rel);
                    } else Log("Load Scene gagal (scene tidak ditemukan): " + rel);
                }
            }
            if (playing && (!paused || stepOnce) && !playMenu.Active()) { // menu pause terbuka = simulasi berhenti
                float dt = paused ? 1.f / 60.f : io.DeltaTime; if (dt > 0.1f) dt = 0.1f;
                ScriptInput scriptIn;
                scriptIn.playSound = [](const std::string& s) { PlaySoundFile(s); };
                scriptIn.vars = &g_vars; scriptIn.fx = &g_fx;
                if (g_gameHov && !io.WantTextInput) { scriptIn.mouseDX = io.MouseDelta.x; scriptIn.mouseDY = io.MouseDelta.y; } // Mouse Look di editor: kursor tidak dikunci (kunci hanya di game build)
                const bool fromSwitch = g_carryStart && !justStarted; scriptIn.keepVars = fromSwitch;
                scriptIn.loadScene = [&](const std::string& s) { if (g_pendingScene.empty()) g_pendingScene = s; };
                scriptIn.saveGame = [&](int s) { if (!g_pendSave) g_pendSave = s; };
                scriptIn.loadGame = [&](int s) { if (!g_pendLoad) g_pendLoad = s; };
                scriptIn.openUI = [&](const std::string& n) { playMenu.Open(n); };
                scriptIn.closeUI = [&]() { playMenu.Close(); };
                scriptIn.setHud = [&](const std::string& n, bool v) { playMenu.SetHud(n, v); };
                scriptIn.dialog = [&](const std::string& t, float s) { playMenu.Say(t, s); };
                scriptIn.objective = [&](const std::string& t) { playMenu.SetObjective(t); };
                if (!playMenu.Active() && !paused) playMenu.Tick(io.DeltaTime);
                for (int k = 0; k < kKeyCount; k++) {
                    bool dn, pr; // tidak memicu saat mengetik di kolom teks
                    if (k >= kKeyboardCount) { int mbn = k - kKeyboardCount; dn = g_gameHov && !io.WantTextInput && ImGui::IsMouseDown(mbn); pr = g_gameHov && !io.WantTextInput && ImGui::IsMouseClicked(mbn, false); } // 46/47/48 -> kiri/kanan/tengah
                    else { dn = !io.WantTextInput && ImGui::IsKeyDown(EdKey(k)); pr = !io.WantTextInput && ImGui::IsKeyPressed(EdKey(k), false); }
                    if (k < 5) { dn = dn || g_vkDown[k]; pr = pr || g_vkPressed[k]; }
                    scriptIn.down[k] = dn; scriptIn.pressed[k] = pr;
                }
                SimStep(objs, g_phys, g_hit, dt, justStarted || g_carryStart, scriptIn); g_carryStart = false; // Script + komponen + fisika (core/sim.cpp)
            }
        }
        PumpAudio();
        for (bool& b : g_vkPressed) b = false;
        ImGuiID dock = ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport());
        if (firstFrame) { BuildLayout(dock); firstFrame = false; }

        // Hierarchy (klik kanan untuk menambah objek)
        if (showWin[0]) { ImGui::Begin("Hierarchy", &showWin[0]);
        {
            if (ImGui::Button("+")) ImGui::OpenPopup("##hier_plus");
            if (ImGui::BeginPopup("##hier_plus")) { createMenu(); ImGui::EndPopup(); }
            ImGui::SameLine();
            if (ImGui::SmallButton("Dup") && selected >= 0 && selected < (int)objs.size()) { Obj c = objs[selected]; c.name += " (copy)"; objs.push_back(c); selected = (int)objs.size() - 1; }
            ImGui::SameLine();
            if (ImGui::SmallButton("Del") && selected >= 0 && selected < (int)objs.size()) { objs.erase(objs.begin() + selected); if (selected >= (int)objs.size()) selected = (int)objs.size() - 1; }
            ImGui::Separator();

            int delIdx = -1, dupIdx = -1;
            if (ImGui::IsWindowFocused() && ImGui::IsKeyPressed(ImGuiKey_Delete) && selected >= 0) delIdx = selected;
            bool sceneOpen = ImGui::TreeNodeEx("SampleScene", ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanAvailWidth);
            if (ImGui::BeginDragDropTarget()) {
                if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("DS_OBJ")) { int c = *(const int*)pl->Data; if (!playing && c >= 0 && c < (int)objs.size()) objs[c].follow.clear(); }
                ImGui::EndDragDropTarget();
            }
            if (sceneOpen) {
                // Pohon parent-child: anak = objek yang "follow"-nya menunjuk ke induk. Seret objek ke induk untuk menjadikannya anak,
                // seret ke "SampleScene" (baris paling atas) untuk melepas.
                auto isDesc = [&](int anc, int x) { // apakah x turunan anc (cegah siklus)
                    for (int g = 0; g < 64 && x >= 0; g++) {
                        if (x == anc) return true;
                        int p = -1; for (int j = 0; j < (int)objs.size(); j++) if (!objs[x].follow.empty() && objs[j].name == objs[x].follow) { p = j; break; }
                        x = p;
                    }
                    return false;
                };
                std::function<void(int)> drawNode = [&](int i) {
                    bool hasKids = false;
                    for (int j = 0; j < (int)objs.size(); j++) if (j != i && !objs[j].follow.empty() && objs[j].follow == objs[i].name) { hasKids = true; break; }
                    ImGui::PushID(i);
                    ImGuiTreeNodeFlags fl = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_FramePadding;
                    if (!hasKids) fl |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
                    if (selected == i) fl |= ImGuiTreeNodeFlags_Selected;
                    bool open = ImGui::TreeNodeEx(objs[i].name.c_str(), fl);
                    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) selected = i;
                    if (ImGui::BeginDragDropSource()) { ImGui::SetDragDropPayload("DS_OBJ", &i, sizeof i); ImGui::TextUnformatted(objs[i].name.c_str()); ImGui::EndDragDropSource(); }
                    if (ImGui::BeginDragDropTarget()) {
                        if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("DS_OBJ")) {
                            int c = *(const int*)pl->Data;
                            if (!playing && c != i && !isDesc(c, i)) {
                                objs[c].follow = objs[i].name;
                                for (int k = 0; k < 3; k++) objs[c].followOff[k] = objs[c].pos[k] - objs[i].pos[k];
                            }
                        }
                        ImGui::EndDragDropTarget();
                    }
                    if (ImGui::BeginPopupContextItem()) {
                        selected = i;
                        if (ImGui::MenuItem("Duplicate")) dupIdx = i;
                        if (ImGui::MenuItem("Delete", "Del")) delIdx = i;
                        if (!objs[i].follow.empty() && ImGui::MenuItem("Lepas dari induk")) objs[i].follow.clear();
                        ImGui::EndPopup();
                    }
                    if (hasKids && open) {
                        for (int j = 0; j < (int)objs.size(); j++) if (j != i && !objs[j].follow.empty() && objs[j].follow == objs[i].name) drawNode(j);
                        ImGui::TreePop();
                    }
                    ImGui::PopID();
                };
                for (int i = 0; i < (int)objs.size(); i++) {
                    bool parentExists = false;
                    if (!objs[i].follow.empty()) for (int j = 0; j < (int)objs.size(); j++) if (j != i && objs[j].name == objs[i].follow) { parentExists = true; break; }
                    if (!parentExists) drawNode(i);
                }
                ImGui::TreePop();
            }
            if (ImGui::BeginPopupContextWindow("##hier_ctx", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)) {
                createMenu();
                ImGui::EndPopup();
            }
            if (delIdx >= 0 && delIdx < (int)objs.size()) {
                objs.erase(objs.begin() + delIdx);
                if (selected >= (int)objs.size()) selected = (int)objs.size() - 1;
            }
            if (dupIdx >= 0) {
                Obj c = objs[dupIdx]; c.name += " (copy)";
                objs.push_back(c); selected = (int)objs.size() - 1;
            }
        }
        ImGui::End(); }

        // Scene: viewport wireframe (orbit/pan/zoom, grid, objek, pilih dengan klik)
        if (showWin[1]) { ImGui::Begin("Scene", &showWin[1]);
        for (int i = 0; i < 4; i++) { if (i) ImGui::SameLine(); if (ToggleButton(tools[i], tool == i)) tool = i; }
        static bool shaded = true; ImGui::SameLine(); ImGui::Checkbox("2D", &is2D); ImGui::SameLine(); ImGui::Checkbox("Shaded", &shaded);
        {
            static float yaw = 0.6f, pitch = 0.4f, dist = 10.f;
            static V3 tgt3{0, 0, 0}, tgt2{0, 0, 0};
            ImVec2 p0 = ImGui::GetCursorScreenPos(), sz = ImGui::GetContentRegionAvail();
            if (sz.x < 1) sz.x = 1; if (sz.y < 1) sz.y = 1;
            ImGui::InvisibleButton("viewport", sz, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
            bool hov = ImGui::IsItemHovered(), act = ImGui::IsItemActive(), clicked = ImGui::IsItemClicked(ImGuiMouseButton_Left);
            ImGuiIO& vio = ImGui::GetIO();

            V3 eye{0, 0, 0}, f{0, 0, -1}, r{1, 0, 0}, u{0, 1, 0};
            auto calcBasis = [&]() {
                float cp = cosf(pitch), sp = sinf(pitch);
                V3 e{cp * sinf(yaw), sp, cp * cosf(yaw)};
                eye = tgt3 + e * dist;
                f = norm(e * -1.f);
                r = norm(cross(f, V3{0, 1, 0}));
                u = cross(r, f);
            };
            calcBasis();
            V3& tg = is2D ? tgt2 : tgt3;
            if (act && (vio.MouseDown[1] || vio.MouseDown[2])) {
                if (is2D) {
                    float upp = dist * 1.2f / sz.y;
                    tg.x -= vio.MouseDelta.x * upp; tg.y += vio.MouseDelta.y * upp;
                } else if (vio.MouseDown[2]) {
                    float k = dist * 0.0015f;
                    tg = tg - r * (vio.MouseDelta.x * k) + u * (vio.MouseDelta.y * k);
                } else {
                    yaw -= vio.MouseDelta.x * 0.01f; pitch += vio.MouseDelta.y * 0.01f;
                    if (pitch > 1.5f) pitch = 1.5f; if (pitch < -1.5f) pitch = -1.5f;
                }
            }
            if (hov && vio.MouseWheel != 0.f) {
                dist *= (1.f - vio.MouseWheel * 0.1f);
                if (dist < 1.5f) dist = 1.5f; if (dist > 100.f) dist = 100.f;
            }
            calcBasis();

            float cx = p0.x + sz.x * 0.5f, cy = p0.y + sz.y * 0.5f, foc = sz.y * 0.9f, sc = sz.y / (dist * 1.2f);
            V3 t2 = tgt2;
            auto proj = [&](V3 p, ImVec2& out) -> bool {
                if (is2D) { out = ImVec2(cx + (p.x - t2.x) * sc, cy - (p.y - t2.y) * sc); return true; }
                V3 d = p - eye; float x = dot3(d, r), y = dot3(d, u), z = dot3(d, f);
                if (z < 0.05f) return false;
                out = ImVec2(cx + x / z * foc, cy - y / z * foc); return true;
            };
            ImDrawList* dl = ImGui::GetWindowDrawList();
            auto line = [&](V3 a, V3 b, ImU32 col, float th) {
                ImVec2 pa, pb;
                if (is2D) { proj(a, pa); proj(b, pb); }
                else {
                    V3 da = a - eye, db = b - eye;
                    V3 ca{dot3(da, r), dot3(da, u), dot3(da, f)}, cb{dot3(db, r), dot3(db, u), dot3(db, f)};
                    const float nz = 0.05f;
                    if (ca.z < nz && cb.z < nz) return;
                    if (ca.z < nz) { float t = (nz - ca.z) / (cb.z - ca.z); ca = ca + (cb - ca) * t; ca.z = nz; }
                    else if (cb.z < nz) { float t = (nz - cb.z) / (ca.z - cb.z); cb = cb + (ca - cb) * t; cb.z = nz; }
                    pa = ImVec2(cx + ca.x / ca.z * foc, cy - ca.y / ca.z * foc);
                    pb = ImVec2(cx + cb.x / cb.z * foc, cy - cb.y / cb.z * foc);
                }
                dl->AddLine(pa, pb, col, th);
            };

            static int dragAxis = -1;
            auto axisDir = [](int a) { return V3{a == 0 ? 1.f : 0.f, a == 1 ? 1.f : 0.f, a == 2 ? 1.f : 0.f}; };
            bool haveSel = tool >= 1 && selected >= 0 && selected < (int)objs.size();
            V3 sp0{0, 0, 0};
            if (haveSel) sp0 = V3{objs[selected].pos[0], objs[selected].pos[1], objs[selected].pos[2]};
            int hoverAxis = -1;
            if (haveSel && dragAxis < 0 && hov) {
                float bestD = 9.f;
                for (int a = 0; a < (is2D ? 2 : 3); a++) {
                    ImVec2 s0, s1;
                    if (proj(sp0, s0) && proj(sp0 + axisDir(a) * 1.5f, s1)) {
                        float vx = s1.x - s0.x, vy = s1.y - s0.y, wx = vio.MousePos.x - s0.x, wy = vio.MousePos.y - s0.y;
                        float t = (vx * wx + vy * wy) / (vx * vx + vy * vy + 1e-6f);
                        if (t < 0.f) t = 0.f; if (t > 1.f) t = 1.f;
                        float ex = wx - vx * t, ey = wy - vy * t, d = sqrtf(ex * ex + ey * ey);
                        if (d < bestD) { bestD = d; hoverAxis = a; }
                    }
                }
            }
            if (clicked && hoverAxis >= 0) dragAxis = hoverAxis;
            else if (clicked) {
                float best = 40.f; int bi = -1;
                for (int i = 0; i < (int)objs.size(); i++) {
                    ImVec2 sp;
                    if (proj(V3{objs[i].pos[0], objs[i].pos[1], objs[i].pos[2]}, sp)) {
                        float dx = sp.x - vio.MousePos.x, dy = sp.y - vio.MousePos.y, d = sqrtf(dx * dx + dy * dy);
                        if (d < best) { best = d; bi = i; }
                    }
                }
                if (bi >= 0) selected = bi;
            }
            if (dragAxis >= 0) {
                if (vio.MouseDown[0] && haveSel) {
                    ImVec2 s0, s1;
                    if (proj(sp0, s0) && proj(sp0 + axisDir(dragAxis), s1)) {
                        float sx = s1.x - s0.x, sy = s1.y - s0.y, den = sx * sx + sy * sy;
                        if (den > 1e-3f) {
                            float along = vio.MouseDelta.x * sx + vio.MouseDelta.y * sy;
                            Obj& so = objs[selected];
                            if (tool == 1) so.pos[dragAxis] += along / den;
                            else if (tool == 2) so.rot[dragAxis] += along / sqrtf(den) * 0.5f;
                            else if (tool == 3) so.scl[dragAxis] += along / den;
                        }
                    }
                } else dragAxis = -1;
            }

            // ---- render solid (segitiga berwarna + lighting) ke texture lewat renderer SDL (GPU) ----
            static SDL_Texture* sceneTex = nullptr;
            static int texW = 0, texH = 0;
            bool haveTex = false;
            if (shaded && sz.x >= 8 && sz.y >= 8) {
                int w = (int)sz.x, h = (int)sz.y;
                if (!sceneTex || w != texW || h != texH) {
                    if (sceneTex) SDL_DestroyTexture(sceneTex);
                    sceneTex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w, h);
                    texW = w; texH = h;
                }
                if (sceneTex) {
                    struct STri { SDL_FPoint p[3]; SDL_FColor c; float z; SDL_Texture* tex; SDL_FPoint uv[3]; };
                    std::vector<STri> tris;
                    V3 ldir = norm(V3{-0.4f, -1.f, -0.6f});
                    for (const Obj& lo : objs) if (lo.active && lo.type == 5) { ldir = norm(rotXYZ(V3{0, 0, 1}, lo.rot)); break; }
                    for (int i = 0; i < (int)objs.size(); i++) {
                        const Obj& o = objs[i];
                        if (!o.active || (!(o.type >= 1 && o.type <= 4) && o.type != OT_MESH && o.type != OT_TERRAIN)) continue;
                        V3 base = o.type == OT_TERRAIN ? V3{.34f, .52f, .27f} : o.type == 2 ? V3{.62f, .66f, .80f} : o.type == 3 ? V3{.80f, .58f, .50f} : o.type == 4 ? V3{.45f, .55f, .45f} : o.type == OT_MESH ? V3{.72f, .72f, .76f} : V3{.9f, .9f, .9f};
                        float boost = (i == selected) ? 0.12f : 0.f;
                        auto toWs = [&](V3 l) {
                            V3 wv = rotXYZ(V3{l.x * o.scl[0], l.y * o.scl[1], l.z * o.scl[2]}, o.rot);
                            return V3{o.pos[0] + wv.x, o.pos[1] + wv.y, o.pos[2] + wv.z};
                        };
                        SDL_Texture* curTex = ((o.type == 1 || (o.type >= 2 && o.type <= 4) || o.type == OT_MESH || o.type == OT_TERRAIN) && !o.sprite.empty()) ? GetTexture(ren, o.sprite) : nullptr;
                        auto addT = [&](V3 a, V3 b, V3 c, V3 n, bool two, const SDL_FPoint* uv = nullptr) {
                            V3 wa = toWs(a), wb = toWs(b), wc = toWs(c);
                            V3 wn = norm(rotXYZ(n, o.rot));
                            V3 cen = (wa + wb + wc) * (1.f / 3.f);
                            float facing = is2D ? wn.z : dot3(wn, eye - cen);
                            if (facing < 0.f) { if (!two) return; wn = wn * -1.f; }
                            ImVec2 s0, s1, s2;
                            if (!proj(wa, s0) || !proj(wb, s1) || !proj(wc, s2)) return;
                            float lam = dot3(wn, ldir * -1.f); if (lam < 0.f) lam = 0.f;
                            float k = 0.3f + 0.7f * lam + boost;
                            float cr = base.x * k, cg = base.y * k, cb = base.z * k;
                            if (curTex && uv && o.type == 1) { cr = cg = cb = std::min(1.f, 0.9f + boost); } // sprite bertekstur: tanpa shading
                            else if (curTex && uv) { cr = cg = cb = k; }                                    // mesh bertekstur: tetap diberi shading
                            if (cr > 1.f) cr = 1.f; if (cg > 1.f) cg = 1.f; if (cb > 1.f) cb = 1.f;
                            STri t;
                            t.tex = (curTex && uv) ? curTex : nullptr;
                            for (int k = 0; k < 3; k++) t.uv[k] = uv ? uv[k] : SDL_FPoint{0.f, 0.f};
                            t.p[0] = SDL_FPoint{s0.x - p0.x, s0.y - p0.y};
                            t.p[1] = SDL_FPoint{s1.x - p0.x, s1.y - p0.y};
                            t.p[2] = SDL_FPoint{s2.x - p0.x, s2.y - p0.y};
                            t.c = SDL_FColor{cr, cg, cb, 1.f};
                            t.z = is2D ? -cen.z : dot3(cen - eye, f);
                            tris.push_back(t);
                        };
                        auto quad = [&](V3 a, V3 b, V3 c, V3 d, V3 n, bool two, const float* q = nullptr) { // q = UV 4 sudut (v tekstur ke bawah)
                            if (curTex && q) { SDL_FPoint t1[3] = {{q[0], q[1]}, {q[2], q[3]}, {q[4], q[5]}}, t2[3] = {{q[0], q[1]}, {q[4], q[5]}, {q[6], q[7]}}; addT(a, b, c, n, two, t1); addT(a, c, d, n, two, t2); }
                            else { addT(a, b, c, n, two); addT(a, c, d, n, two); } };
                        static const float kQ[8] = {0, 1, 1, 1, 1, 0, 0, 0};
                        switch (o.type) {
                            case 2: {
                                V3 c[8] = {{-.5f, -.5f, -.5f}, {.5f, -.5f, -.5f}, {.5f, -.5f, .5f}, {-.5f, -.5f, .5f},
                                           {-.5f, .5f, -.5f}, {.5f, .5f, -.5f}, {.5f, .5f, .5f}, {-.5f, .5f, .5f}};
                                quad(c[0], c[1], c[2], c[3], V3{0, -1, 0}, false, kQ);
                                quad(c[4], c[5], c[6], c[7], V3{0, 1, 0}, false, kQ);
                                quad(c[0], c[1], c[5], c[4], V3{0, 0, -1}, false, kQ);
                                quad(c[3], c[2], c[6], c[7], V3{0, 0, 1}, false, kQ);
                                quad(c[0], c[3], c[7], c[4], V3{-1, 0, 0}, false, kQ);
                                quad(c[1], c[2], c[6], c[5], V3{1, 0, 0}, false, kQ);
                                break;
                            }
                            case 3: {
                                const int SG = 16, RG = 10; const float PI = 3.14159265f;
                                auto pt = [&](int rr, int ss) {
                                    float ph = PI * rr / RG, th = 2.f * PI * ss / SG;
                                    return V3{.5f * sinf(ph) * cosf(th), .5f * cosf(ph), .5f * sinf(ph) * sinf(th)};
                                };
                                for (int r2 = 0; r2 < RG; r2++) for (int s2 = 0; s2 < SG; s2++) {
                                    V3 a = pt(r2, s2), b = pt(r2, s2 + 1), c = pt(r2 + 1, s2 + 1), d = pt(r2 + 1, s2);
                                    float u0 = (float)s2 / SG, u1 = (float)(s2 + 1) / SG, v0 = (float)r2 / RG, v1 = (float)(r2 + 1) / RG; float sq[8] = {u0, v0, u1, v0, u1, v1, u0, v1};
                                    quad(a, b, c, d, norm((a + b + c + d) * 0.25f), false, sq);
                                }
                                break;
                            }
                            case 4: quad(V3{-.5f, 0, -.5f}, V3{.5f, 0, -.5f}, V3{.5f, 0, .5f}, V3{-.5f, 0, .5f}, V3{0, 1, 0}, true, kQ); break;
                            case OT_TERRAIN: {
                                const Mesh& tm = TerrainMesh(o);
                                for (size_t k = 0; k + 2 < tm.idx.size(); k += 3) {
                                    V3 a = tm.verts[tm.idx[k]], b = tm.verts[tm.idx[k + 1]], c = tm.verts[tm.idx[k + 2]];
                                    SDL_FPoint tuv[3]; if (curTex) for (int q = 0; q < 3; q++) { int u = tm.uvIdx[k + (size_t)q]; tuv[q] = SDL_FPoint{tm.uv[(size_t)u * 2], 1.f - tm.uv[(size_t)u * 2 + 1]}; }
                                    addT(a, b, c, norm(cross(b - a, c - a)), true, curTex ? tuv : nullptr);
                                }
                                const GrassData& gr = TerrainGrass(o);
                                const V3 keep = base;
                                for (size_t k = 0; k + 2 < gr.pts.size(); k += 3) { float sh = gr.shade[k / 3]; base = V3{.18f + .14f * sh, .45f + .30f * sh, .12f + .08f * sh}; addT(gr.pts[k], gr.pts[k + 1], gr.pts[k + 2], V3{0, 1, 0}, true); }
                                base = keep;
                                break;
                            }
                            case OT_MESH: {
                                const Mesh* mp = o.mesh.empty() ? nullptr : GetMesh(o.mesh);
                                if (!mp) { // belum ada mesh: oktahedron sebagai penanda
                                    V3 px{.5f, 0, 0}, nx{-.5f, 0, 0}, py{0, .5f, 0}, ny{0, -.5f, 0}, pz{0, 0, .5f}, nz{0, 0, -.5f};
                                    V3 ph[8][3] = {{px, py, pz}, {py, nx, pz}, {nx, ny, pz}, {ny, px, pz}, {py, px, nz}, {nx, py, nz}, {ny, nx, nz}, {px, ny, nz}};
                                    for (auto& tr : ph) addT(tr[0], tr[1], tr[2], norm(cross(tr[1] - tr[0], tr[2] - tr[0])), true);
                                    break;
                                }
                                for (size_t k = 0; k + 2 < mp->idx.size(); k += 3) {
                                    V3 a = mp->verts[mp->idx[k]], b = mp->verts[mp->idx[k + 1]], c = mp->verts[mp->idx[k + 2]];
                                    SDL_FPoint tuv[3]; bool withUV = curTex && mp->hasUV(k);
                                    if (withUV) for (int q = 0; q < 3; q++) { int u = mp->uvIdx[k + (size_t)q]; tuv[q] = SDL_FPoint{mp->uv[(size_t)u * 2], 1.f - mp->uv[(size_t)u * 2 + 1]}; }
                                    addT(a, b, c, norm(cross(b - a, c - a)), true, withUV ? tuv : nullptr);
                                }
                                break;
                            }
                            default: { // sprite (quad; UV dibalik di sumbu y karena y dunia ke atas)
                                V3 a{-.5f, -.5f, 0}, b{.5f, -.5f, 0}, c{.5f, .5f, 0}, d{-.5f, .5f, 0}, n{0, 0, -1};
                                const SDL_FPoint t1[3] = {{0, 1}, {1, 1}, {1, 0}}, t2[3] = {{0, 1}, {1, 0}, {0, 0}};
                                addT(a, b, c, n, true, t1); addT(a, c, d, n, true, t2);
                                break;
                            }
                        }
                    }
                    std::sort(tris.begin(), tris.end(), [](const STri& a, const STri& b) { return a.z > b.z; });
                    SDL_SetRenderTarget(ren, sceneTex);
                    SDL_SetRenderDrawColor(ren, 71, 71, 71, 255);
                    SDL_RenderClear(ren);
                    // gambar berurutan (jauh -> dekat); segitiga berurutan dengan texture sama digabung satu batch
                    std::vector<SDL_Vertex> verts;
                    verts.reserve(tris.size() * 3);
                    SDL_Texture* batchTex = nullptr;
                    auto flush = [&]() {
                        if (!verts.empty()) SDL_RenderGeometry(ren, batchTex, verts.data(), (int)verts.size(), nullptr, 0);
                        verts.clear();
                    };
                    for (const STri& t : tris) {
                        if (t.tex != batchTex) { flush(); batchTex = t.tex; }
                        for (int k = 0; k < 3; k++) {
                            SDL_Vertex v; v.position = t.p[k]; v.color = t.c; v.tex_coord = t.tex ? t.uv[k] : SDL_FPoint{0.f, 0.f};
                            verts.push_back(v);
                        }
                    }
                    flush();
                    SDL_SetRenderTarget(ren, nullptr);
                    haveTex = true;
                }
            }

            dl->PushClipRect(p0, ImVec2(p0.x + sz.x, p0.y + sz.y), true);
            if (haveTex) dl->AddImage((ImTextureID)(intptr_t)sceneTex, p0, ImVec2(p0.x + texW, p0.y + texH));
            else dl->AddRectFilled(p0, ImVec2(p0.x + sz.x, p0.y + sz.y), IM_COL32(71, 71, 71, 255));

            // grid
            ImU32 gc = IM_COL32(88, 88, 88, 255), rx = IM_COL32(190, 80, 80, 255), gy = IM_COL32(90, 175, 90, 255), bz = IM_COL32(80, 110, 200, 255);
            for (int i = -10; i <= 10; i++) {
                float fi = (float)i;
                if (is2D) {
                    line(V3{fi, -10, 0}, V3{fi, 10, 0}, i == 0 ? gy : gc, 1.f);
                    line(V3{-10, fi, 0}, V3{10, fi, 0}, i == 0 ? rx : gc, 1.f);
                } else {
                    line(V3{fi, 0, -10}, V3{fi, 0, 10}, i == 0 ? bz : gc, 1.f);
                    line(V3{-10, 0, fi}, V3{10, 0, fi}, i == 0 ? rx : gc, 1.f);
                }
            }

            // objek
            for (int i = 0; i < (int)objs.size(); i++) {
                const Obj& o = objs[i];
                if (!o.active) continue;
                if (haveTex && ((o.type >= 1 && o.type <= 4) || o.type == OT_MESH || o.type == OT_TERRAIN) && i != selected) continue;
                ImU32 col = (i == selected) ? IM_COL32(255, 160, 40, 255) : IM_COL32(195, 195, 195, 255);
                float th = (i == selected) ? 2.f : 1.f;
                auto toW = [&](V3 l) {
                    V3 w = rotXYZ(V3{l.x * o.scl[0], l.y * o.scl[1], l.z * o.scl[2]}, o.rot);
                    return V3{o.pos[0] + w.x, o.pos[1] + w.y, o.pos[2] + w.z};
                };
                auto L = [&](V3 a, V3 b) { line(toW(a), toW(b), col, th); };
                switch (o.type) {
                    case OT_MESH: // bounding box mesh (kotak satuan karena mesh dinormalisasi)
                    case 2: { // cube
                        V3 c[8] = {{-.5f, -.5f, -.5f}, {.5f, -.5f, -.5f}, {.5f, -.5f, .5f}, {-.5f, -.5f, .5f},
                                   {-.5f, .5f, -.5f}, {.5f, .5f, -.5f}, {.5f, .5f, .5f}, {-.5f, .5f, .5f}};
                        for (int k = 0; k < 4; k++) { L(c[k], c[(k + 1) % 4]); L(c[4 + k], c[4 + (k + 1) % 4]); L(c[k], c[4 + k]); }
                        break;
                    }
                    case 3: { // sphere
                        for (int k = 0; k < 24; k++) {
                            float a = k * 0.261799f, b = (k + 1) * 0.261799f;
                            L(V3{.5f * cosf(a), .5f * sinf(a), 0}, V3{.5f * cosf(b), .5f * sinf(b), 0});
                            L(V3{0, .5f * cosf(a), .5f * sinf(a)}, V3{0, .5f * cosf(b), .5f * sinf(b)});
                            L(V3{.5f * cosf(a), 0, .5f * sinf(a)}, V3{.5f * cosf(b), 0, .5f * sinf(b)});
                        }
                        break;
                    }
                    case OT_TERRAIN: { // garis tepi tapak terrain
                        V3 q[4] = {{-.5f, 0, -.5f}, {.5f, 0, -.5f}, {.5f, 0, .5f}, {-.5f, 0, .5f}};
                        for (int k = 0; k < 4; k++) L(q[k], q[(k + 1) % 4]);
                        break;
                    }
                    case 4: { // plane
                        for (int k = 0; k <= 4; k++) {
                            float t = -.5f + k * .25f;
                            L(V3{t, 0, -.5f}, V3{t, 0, .5f}); L(V3{-.5f, 0, t}, V3{.5f, 0, t});
                        }
                        break;
                    }
                    case 1: { // sprite
                        V3 q[4] = {{-.5f, -.5f, 0}, {.5f, -.5f, 0}, {.5f, .5f, 0}, {-.5f, .5f, 0}};
                        for (int k = 0; k < 4; k++) L(q[k], q[(k + 1) % 4]);
                        break;
                    }
                    case 6: { // kamera: frustum
                        V3 q[4] = {{-.6f, -.4f, 1.2f}, {.6f, -.4f, 1.2f}, {.6f, .4f, 1.2f}, {-.6f, .4f, 1.2f}};
                        for (int k = 0; k < 4; k++) { L(q[k], q[(k + 1) % 4]); L(V3{0, 0, 0}, q[k]); }
                        break;
                    }
                    case 5: { // lampu
                        L(V3{-.3f, 0, 0}, V3{.3f, 0, 0}); L(V3{0, -.3f, 0}, V3{0, .3f, 0}); L(V3{0, 0, -.3f}, V3{0, 0, .3f});
                        L(V3{0, 0, 0}, V3{0, 0, 1.5f});
                        break;
                    }
                    default: { // empty
                        L(V3{-.25f, 0, 0}, V3{.25f, 0, 0}); L(V3{0, -.25f, 0}, V3{0, .25f, 0}); L(V3{0, 0, -.25f}, V3{0, 0, .25f});
                    }
                }
            }

            // gizmo objek terpilih: Move (posisi), Rotate (rotasi), Scale (skala) - drag panah
            if (haveSel && selected >= 0 && selected < (int)objs.size()) {
                const Obj& o = objs[selected];
                V3 p{o.pos[0], o.pos[1], o.pos[2]};
                ImU32 cols[3] = {IM_COL32(230, 70, 70, 255), IM_COL32(90, 200, 90, 255), IM_COL32(70, 110, 230, 255)};
                for (int a = 0; a < (is2D ? 2 : 3); a++)
                    line(p, p + axisDir(a) * 1.5f, (a == hoverAxis || a == dragAxis) ? IM_COL32(255, 230, 90, 255) : cols[a], 2.5f);
            }

            dl->AddText(ImVec2(p0.x + sz.x - 50, p0.y + 6), IM_COL32(200, 200, 200, 255), is2D ? "2D" : "Persp");
            dl->AddText(ImVec2(p0.x + 8, p0.y + sz.y - 20), IM_COL32(150, 150, 150, 255), is2D ? "Klik kanan/tengah: geser | Scroll: zoom" : "Klik kanan: putar | Tengah: geser | Scroll: zoom");
            dl->PopClipRect();
        }
        ImGui::End(); }

        // Game
        if (showWin[2]) { ImGui::Begin("Game", &showWin[2]);
        {
            ImVec2 g0 = ImGui::GetCursorScreenPos(), gs = ImGui::GetContentRegionAvail();
            ImGui::GetWindowDrawList()->AddRectFilled(g0, ImVec2(g0.x + gs.x, g0.y + gs.y), playing ? IM_COL32(30, 30, 60, 255) : IM_COL32(20, 20, 20, 255));
            {   // Render scene dari Camera aktif (segitiga dihitung di core/render.cpp, di sini hanya digambar)
                static std::vector<ScreenTri> gtris;
                ImDrawList* gd = ImGui::GetWindowDrawList();
                bool hasCam = RenderFromCamera(objs, gs.x, gs.y, is2D, [](const std::string& m) { return GetMesh(m); }, gtris);
                if (playing) { float sox = 0.f, soy = 0.f; FxShakeOffset(g_fx, gs.x, gs.y, sox, soy); ShiftTris(gtris, sox, soy); } // goyang layar
                gd->PushClipRect(g0, ImVec2(g0.x + gs.x, g0.y + gs.y), true);
                const int sky = (int)(71.f * SceneAmbient(objs));
                if (hasCam) gd->AddRectFilled(g0, ImVec2(g0.x + gs.x, g0.y + gs.y), IM_COL32(sky, sky, sky, 255));
                for (const ScreenTri& t : gtris) {
                    ImVec2 q0(g0.x + t.x[0], g0.y + t.y[0]), q1(g0.x + t.x[1], g0.y + t.y[1]), q2(g0.x + t.x[2], g0.y + t.y[2]);
                    SDL_Texture* tx = (t.spr && t.obj >= 0 && t.obj < (int)objs.size() && !objs[t.obj].sprite.empty()) ? GetTexture(ren, objs[t.obj].sprite) : nullptr;
                    if (!tx) { gd->AddTriangleFilled(q0, q1, q2, IM_COL32(t.r, t.g, t.b, 255)); continue; }
                    gd->PushTextureID((ImTextureID)(intptr_t)tx); // sprite bertekstur: tanpa shading, seperti Scene view
                    gd->PrimReserve(3, 3);
                    const ImU32 tc = t.shaded ? IM_COL32(t.r, t.g, t.b, 255) : IM_COL32(230, 230, 230, 255);
                    gd->PrimVtx(q0, ImVec2(t.u[0], t.v[0]), tc); gd->PrimVtx(q1, ImVec2(t.u[1], t.v[1]), tc); gd->PrimVtx(q2, ImVec2(t.u[2], t.v[2]), tc);
                    gd->PopTextureID();
                }
                if (playing) { // kilat lalu fade di atas scene
                    FxLayer L; const ImVec2 g1(g0.x + gs.x, g0.y + gs.y);
                    if (FxFlashLayer(g_fx, L)) gd->AddRectFilled(g0, g1, IM_COL32(L.r, L.g, L.b, L.a));
                    if (FxFadeLayer(g_fx, L)) gd->AddRectFilled(g0, g1, IM_COL32(L.r, L.g, L.b, L.a));
                }
                gd->PopClipRect();
                const char* msg = !hasCam ? "Tidak ada Camera aktif (GameObject > Camera)" : playing ? "Playing..." : nullptr;
                if (msg) gd->AddText(ImVec2(g0.x + 10, g0.y + 8), IM_COL32(200, 200, 200, 255), msg);
            }
            ImGui::InvisibleButton("gameview", ImVec2(gs.x < 1 ? 1 : gs.x, gs.y < 1 ? 1 : gs.y));
            bool gameHov = ImGui::IsItemHovered(); g_gameHov = gameHov && playing;
            {
                // Kontrol layar sentuh: digambar di Game view. Saat Play = bisa ditekan (multi-touch); saat tidak Play = bisa digeser.
                ImDrawList* gdl = ImGui::GetWindowDrawList();
                gdl->PushClipRect(g0, ImVec2(g0.x + gs.x, g0.y + gs.y), true);
                float mn = gs.x < gs.y ? gs.x : gs.y;
                std::vector<ImVec2> ptrs;
                if (playing) {
                    for (const TFinger& tf : g_fingers) ptrs.push_back(ImVec2(tf.x * io.DisplaySize.x, tf.y * io.DisplaySize.y));
                    if (gameHov && io.MouseDown[0] && io.MouseSource != ImGuiMouseSource_TouchScreen) ptrs.push_back(io.MousePos);
                }
                bool nd[5] = {false, false, false, false, false};
                for (int ti = 0; proj.showTouch && ti < (int)proj.touch.size(); ti++) {
                    const TouchCtl& t = proj.touch[ti];
                    ImVec2 c(g0.x + t.x * gs.x, g0.y + t.y * gs.y);
                    float r = t.size * mn; if (r < 8.f) r = 8.f;
                    float act = t.kind == 0 ? r : (t.kind == 2 ? r * 2.f : r * 1.2f);
                    bool has = false; ImVec2 hit(c.x, c.y);
                    for (const ImVec2& pt : ptrs) { float dx = pt.x - c.x, dy = pt.y - c.y; if (dx * dx + dy * dy <= act * act) { has = true; hit = pt; } }
                    int dirs[4] = {0, 0, 0, 0}; // kiri, kanan, atas, bawah
                    if (has) {
                        if (t.kind == 0) nd[std::clamp(t.key, 0, 4)] = true;
                        else {
                            float dx = (hit.x - c.x) / r, dy = (hit.y - c.y) / r;
                            if (dx < -0.35f) { nd[1] = true; dirs[0] = 1; }
                            if (dx > 0.35f) { nd[2] = true; dirs[1] = 1; }
                            if (dy < -0.35f) { nd[3] = true; dirs[2] = 1; }
                            if (dy > 0.35f) { nd[4] = true; dirs[3] = 1; }
                        }
                    }
                    ImU32 fill = IM_COL32(255, 255, 255, has ? 120 : 55), edge = IM_COL32(255, 255, 255, 170);
                    if (t.kind == 0) {
                        gdl->AddCircleFilled(c, r, fill, 32); gdl->AddCircle(c, r, edge, 32, 2.f);
                        ImVec2 ts = ImGui::CalcTextSize(t.label.c_str());
                        gdl->AddText(ImVec2(c.x - ts.x * 0.5f, c.y - ts.y * 0.5f), IM_COL32(255, 255, 255, 230), t.label.c_str());
                    } else if (t.kind == 1) {
                        float a = r * 0.36f;
                        gdl->AddRectFilled(ImVec2(c.x - r, c.y - a), ImVec2(c.x + r, c.y + a), fill, 6.f);
                        gdl->AddRectFilled(ImVec2(c.x - a, c.y - r), ImVec2(c.x + a, c.y + r), fill, 6.f);
                        ImU32 on = IM_COL32(255, 230, 90, 200);
                        if (dirs[0]) gdl->AddRectFilled(ImVec2(c.x - r, c.y - a), ImVec2(c.x - a, c.y + a), on, 6.f);
                        if (dirs[1]) gdl->AddRectFilled(ImVec2(c.x + a, c.y - a), ImVec2(c.x + r, c.y + a), on, 6.f);
                        if (dirs[2]) gdl->AddRectFilled(ImVec2(c.x - a, c.y - r), ImVec2(c.x + a, c.y - a), on, 6.f);
                        if (dirs[3]) gdl->AddRectFilled(ImVec2(c.x - a, c.y + a), ImVec2(c.x + a, c.y + r), on, 6.f);
                    } else {
                        gdl->AddCircleFilled(c, r, IM_COL32(255, 255, 255, 40), 32); gdl->AddCircle(c, r, edge, 32, 2.f);
                        ImVec2 kn = c;
                        if (has) {
                            float dx = hit.x - c.x, dy = hit.y - c.y, d = sqrtf(dx * dx + dy * dy), lim = r * 0.9f;
                            if (d > lim && d > 1e-3f) { dx *= lim / d; dy *= lim / d; }
                            kn = ImVec2(c.x + dx, c.y + dy);
                        }
                        gdl->AddCircleFilled(kn, r * 0.4f, IM_COL32(255, 255, 255, has ? 190 : 110), 24);
                    }
                    if (!playing && ti == selTouch) gdl->AddCircle(c, (t.kind == 0 ? r : r * 1.2f) + 4.f, IM_COL32(255, 160, 40, 255), 32, 2.f);
                }
                if (playing) {
                    for (int k = 0; k < 5; k++) { g_vkPressed[k] = nd[k] && !g_vkDown[k]; g_vkDown[k] = nd[k]; }
                } else {
                    for (int k = 0; k < 5; k++) { g_vkDown[k] = false; g_vkPressed[k] = false; }
                    static int dragCtl = -1;
                    if (proj.showTouch && gs.x > 1.f && gs.y > 1.f) {
                        if (gameHov && ImGui::IsMouseClicked(0)) {
                            dragCtl = -1;
                            for (int ti = (int)proj.touch.size() - 1; ti >= 0; ti--) {
                                const TouchCtl& t = proj.touch[ti];
                                float cx = g0.x + t.x * gs.x, cy = g0.y + t.y * gs.y, r = t.size * mn * (t.kind == 0 ? 1.f : 1.2f);
                                float dx = io.MousePos.x - cx, dy = io.MousePos.y - cy;
                                if (dx * dx + dy * dy <= r * r) { dragCtl = ti; selTouch = ti; break; }
                            }
                        }
                        if (dragCtl >= 0 && dragCtl < (int)proj.touch.size() && ImGui::IsMouseDown(0)) {
                            TouchCtl& t = proj.touch[dragCtl];
                            t.x = std::clamp(t.x + io.MouseDelta.x / gs.x, 0.f, 1.f);
                            t.y = std::clamp(t.y + io.MouseDelta.y / gs.y, 0.f, 1.f);
                        } else dragCtl = -1;
                    }
                }
                gdl->PopClipRect();
            }
            if (playing && gs.x > 1.f && gs.y > 1.f) { // HUD: layar bertanda hud, selalu tampil saat Play
                std::vector<UIDraw> hds; playMenu.LayoutHud(gs.x, gs.y, hds);
                if (hds.size() > 1) { ImDrawList* hdl = ImGui::GetWindowDrawList(); hdl->PushClipRect(g0, ImVec2(g0.x + gs.x, g0.y + gs.y), true); UIDrawImGui(hdl, g0, hds, -1, false, uiTex); hdl->PopClipRect(); }
            }
            if (playing) { // menu pause/pengaturan/layar UI game (Esc, atau dibuka node Open UI Screen)
                UIEvents uev;
                if ((gameHov || ImGui::IsWindowFocused()) && !io.WantTextInput && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) playMenu.Toggle(uev);
                if (playMenu.Active() && gs.x > 1.f && gs.y > 1.f) {
                    playMenu.Pointer(io.MousePos.x - g0.x, io.MousePos.y - g0.y, gameHov && io.MouseDown[0], gs.x, gs.y, uev);
                    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) playMenu.Nav(-1);
                    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) playMenu.Nav(1);
                    if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) playMenu.Adjust(-1, uev);
                    if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) playMenu.Adjust(1, uev);
                    if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_Space, false)) playMenu.Confirm(uev);
                    std::vector<UIDraw> pds; playMenu.Layout(gs.x, gs.y, pds);
                    ImDrawList* pdl = ImGui::GetWindowDrawList(); pdl->PushClipRect(g0, ImVec2(g0.x + gs.x, g0.y + gs.y), true);
                    UIDrawImGui(pdl, g0, pds, -1, true, uiTex); pdl->PopClipRect();
                }
                if (uev.restart) menuRestart = true;
                if (!uev.loadScene.empty()) g_pendingScene = uev.loadScene;
                if (uev.saveSlot) g_pendSave = uev.saveSlot;
                if (uev.loadSlot) g_pendLoad = uev.loadSlot;
                if (uev.quit) menuQuit = true; // di editor, "Keluar" = Stop
            }
        }
        ImGui::End(); }

        // Inspector
        if (showWin[3]) { ImGui::Begin("Inspector", &showWin[3]);
        if (selected >= 0 && selected < (int)objs.size()) {
            Obj& o = objs[selected];
            ImGui::Checkbox("##active", &o.active); ImGui::SameLine();
            {
                char nb[128]; snprintf(nb, sizeof nb, "%s", o.name.c_str());
                ImGui::SetNextItemWidth(-1);
                if (ImGui::InputText("##name", nb, sizeof nb)) { for (char* q = nb; *q; q++) if (*q == '|') *q = '_'; o.name = nb; }
            }
            ImGui::Separator();
            if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::DragFloat3("Position", o.pos, 0.1f);
                ImGui::DragFloat3("Rotation", o.rot, 0.5f);
                ImGui::DragFloat3("Scale", o.scl, 0.1f);
            }
            ImGui::Spacing();
            {
                // Pemilih aset: daftar file di folder Assets menurut ekstensi
                auto picker = [&](const char* label, std::string& ref, std::initializer_list<const char*> exts, const char* hint) {
                    ImGui::PushID(label);
                    ImGui::TextUnformatted(label); ImGui::SameLine(80.f * ImGui::GetIO().FontGlobalScale);
                    if (ImGui::Button(ref.empty() ? hint : ref.c_str(), ImVec2(-1, 0))) ImGui::OpenPopup("##pick");
                    if (ImGui::BeginPopup("##pick")) {
                        if (ImGui::Selectable("(kosong)", ref.empty())) ref.clear();
                        for (const std::string& a : ListAssets(assetsDir, exts)) if (ImGui::Selectable(a.c_str(), a == ref)) ref = a;
                        ImGui::EndPopup();
                    }
                    ImGui::PopID();
                };
                ImGui::BeginDisabled(playing);
                if (o.type == 1) picker("Sprite", o.sprite, {".png", ".jpg", ".jpeg", ".bmp"}, "(pilih .png/.jpg/.bmp)");
                if (o.type == OT_MESH) { picker("Mesh", o.mesh, {".obj", ".glb", ".gltf"}, "(pilih .obj, atau .glb/.gltf berskeleton)"); picker("Texture", o.sprite, {".png", ".jpg", ".jpeg", ".bmp"}, "(opsional, butuh UV di OBJ)"); }
                if ((o.type >= 2 && o.type <= 4) || o.type == OT_TERRAIN) picker("Texture", o.sprite, {".png", ".jpg", ".jpeg", ".bmp"}, "(pilih .png/.jpg/.bmp)");
                picker("Sound", o.sound, {".wav"}, "(pilih .wav)");
                ImGui::EndDisabled();
                // Follow: objek ini (mis. Camera) ikut bergerak bersama objek target (mis. Player) saat Play
                ImGui::PushID("follow");
                ImGui::TextUnformatted("Follow"); ImGui::SameLine(80.f * ImGui::GetIO().FontGlobalScale);
                ImGui::SetNextItemWidth(-1.f);
                if (ImGui::BeginCombo("##ft", o.follow.empty() ? "(tidak ikut siapa pun)" : o.follow.c_str())) {
                    if (ImGui::Selectable("(tidak ikut siapa pun)", o.follow.empty())) o.follow.clear();
                    for (int fi = 0; fi < (int)objs.size(); fi++) {
                        if (fi == selected) continue;
                        if (ImGui::Selectable((objs[fi].name + "##f" + std::to_string(fi)).c_str(), objs[fi].name == o.follow)) {
                            o.follow = objs[fi].name;
                            for (int k = 0; k < 3; k++) o.followOff[k] = o.pos[k] - objs[fi].pos[k]; // posisi sekarang jadi offset awal
                        }
                    }
                    ImGui::EndCombo();
                }
                if (!o.follow.empty()) ImGui::DragFloat3("Offset", o.followOff, 0.1f);
                ImGui::PopID();
            }
            int rmC = -1;
            for (int ci = 0; ci < (int)o.comps.size(); ci++) {
                Comp& cp = o.comps[ci];
                ImGui::PushID(ci);
                if (ImGui::CollapsingHeader(kCompNames[cp.kind], ImGuiTreeNodeFlags_DefaultOpen)) {
                    if (cp.kind == 0) ImGui::DragFloat3("Derajat/detik", cp.v, 1.f);
                    else if (cp.kind == 1) ImGui::DragFloat3("Unit/detik", cp.v, 0.05f);
                    else if (cp.kind == 2) { ImGui::DragFloat("Tinggi", &cp.v[0], 0.05f); ImGui::DragFloat("Kecepatan", &cp.v[1], 0.05f); }
                    else if (cp.kind == CK_Gravity) { ImGui::DragFloat("Gravitasi", &cp.v[0], 0.05f); ImGui::DragFloat("Lantai Y", &cp.v[1], 0.05f); }
                    else if (cp.kind == CK_Collider) {
                        int sh = cp.v[0] >= 0.5f ? 1 : 0; ImGui::Combo("Bentuk", &sh, "Box\0Sphere / Lingkaran\0"); cp.v[0] = (float)sh;
                        bool tr = cp.v[1] >= 0.5f; if (ImGui::Checkbox("Trigger (tanpa tumbukan)", &tr)) cp.v[1] = tr ? 1.f : 0.f;
                        ImGui::TextDisabled("Ukuran mengikuti Scale. Rotasi diabaikan.");
                    } else if (cp.kind == CK_Terrain) {
                        ImGui::DragFloat("Jumlah bukit", &cp.v[0], 0.1f, 0.5f, 64.f); ImGui::DragFloat("Seed", &cp.v[1], 0.2f);
                        ImGui::DragFloat("Ulang tekstur", &cp.v[2], 0.2f, 1.f, 20.f);
                        ImGui::TextDisabled("Ukuran = Scale X/Z, tinggi bukit = Scale Y. Pilih Texture di atas.");
                    } else if (cp.kind == CK_MouseLook) {
                        ImGui::DragFloat("Sensitivitas", &cp.v[0], 0.005f, 0.01f, 2.f);
                        bool iv = cp.v[1] >= 0.5f; if (ImGui::Checkbox("Balik sumbu Y", &iv)) cp.v[1] = iv ? 1.f : 0.f;
                        int md = cp.v[2] >= 0.5f ? 1 : 0; if (ImGui::Combo("Mode", &md, "Selalu (kursor ditangkap di game build)\0Tahan klik kanan\0")) cp.v[2] = (float)md;
                        ImGui::TextDisabled("Pasang di Camera. Di editor kursor tidak dikunci; mode Selalu bekerja saat kursor di Game view.");
                    } else if (cp.kind == CK_SoundLoop) {
                        ImGui::DragFloat("Radius (0 = global)", &cp.v[0], 0.1f, 0.f, 200.f);
                        ImGui::SliderFloat("Volume", &cp.v[1], 0.f, 1.f);
                    } else if (cp.kind == CK_Darkness) {
                        ImGui::SliderFloat("Cahaya sekitar", &cp.v[0], 0.f, 1.f);
                        ImGui::SliderFloat("Cahaya akhir", &cp.v[1], 0.f, 1.f);
                        ImGui::DragFloat("Lama berubah (detik, 0 = tetap)", &cp.v[2], 1.f, 0.f, 3600.f);
                    } else if (cp.kind == CK_Flashlight) {
                        ImGui::DragFloat("Jangkauan", &cp.v[0], 0.1f, 0.f, 100.f);
                        ImGui::SliderFloat("Sudut", &cp.v[1], 5.f, 60.f);
                        ImGui::SliderFloat("Intensitas", &cp.v[2], 0.f, 3.f);
                    } else if (cp.kind == CK_MeshAnim) {
                        ImGui::DragFloat("Jumlah frame", &cp.v[0], 0.2f, 2.f, 256.f, "%.0f"); ImGui::DragFloat("Frame per detik", &cp.v[1], 0.1f, 0.5f, 60.f);
                        bool lp = cp.v[2] >= 0.5f; if (ImGui::Checkbox("Berulang", &lp)) cp.v[2] = lp ? 1.f : 0.f;
                        ImGui::TextDisabled("Pasang di objek Mesh. Mesh = frame 0 (mis. monster_0.obj); frame lain monster_1.obj, monster_2.obj, ...");
                    } else if (cp.kind == CK_SkelAnim) {
                        const SkinnedModel* skm = FindSkinned(o.mesh); const int nclip = skm ? (int)skm->clips.size() : 0;
                        int ci = (int)cp.v[0]; if (ImGui::DragInt("Klip", &ci, 0.2f, 0, std::max(0, nclip - 1))) cp.v[0] = (float)std::max(0, ci);
                        if (skm && ci >= 0 && ci < nclip) ImGui::TextDisabled("%s (%.2f dtk)", skm->clips[(size_t)ci].name.c_str(), skm->clips[(size_t)ci].duration);
                        ImGui::DragFloat("Kecepatan", &cp.v[1], 0.02f, 0.f, 8.f);
                        bool lp = cp.v[2] >= 0.5f; if (ImGui::Checkbox("Berulang", &lp)) cp.v[2] = lp ? 1.f : 0.f;
                        ImGui::TextDisabled("Pasang di objek Mesh berisi .glb/.gltf berskeleton (maks %d tulang). Tekstur lewat kolom Texture.", kMaxSkinJoints);
                    } else if (cp.kind == CK_Grass) {
                        ImGui::DragFloat("Jumlah helai", &cp.v[0], 5.f, 0.f, 4000.f); ImGui::DragFloat("Tinggi helai", &cp.v[1], 0.02f, 0.05f, 5.f); ImGui::DragFloat("Seed rumput", &cp.v[2], 0.2f);
                        ImGui::TextDisabled("Taruh pada objek Terrain; rumput tumbuh di permukaannya.");
                    } else if (cp.kind == CK_Rigidbody) {
                        ImGui::DragFloat("Skala gravitasi", &cp.v[0], 0.05f);
                        ImGui::SliderFloat("Pantulan", &cp.v[1], 0.f, 1.f);
                        bool kin = cp.v[2] >= 0.5f; if (ImGui::Checkbox("Kinematic (tidak digerakkan fisika)", &kin)) cp.v[2] = kin ? 1.f : 0.f;
                        ImGui::TextDisabled("Butuh Collider agar bisa menabrak.");
                    }
                    if (ImGui::SmallButton("Remove")) rmC = ci;
                }
                ImGui::PopID();
            }
            if (rmC >= 0) o.comps.erase(o.comps.begin() + rmC);
            ImGui::Spacing();
            if (ImGui::Button("Add Component", ImVec2(-1, 0))) ImGui::OpenPopup("##addcomp");
            if (ImGui::BeginPopup("##addcomp")) {
                for (int k = 0; k < CK_Count; k++) if (ImGui::MenuItem(kCompNames[k])) AddComp(o, k);
                ImGui::EndPopup();
            }
        }
        ImGui::End(); }

        // Project (folder Assets sungguhan: pohon kiri + grid kanan, ala Unity)
        if (showWin[4]) { ImGui::Begin("Project", &showWin[4]);
        {
            static std::vector<PDir> pdirs; static std::vector<PEntry> pitems;
            static fs::path scanned; static uint64_t lastScan = 0;
            static int selItem = -1; static float iconSize = 64.f;
            std::error_code pec;
            if (!fs::exists(curDir, pec)) curDir = assetsDir;
            uint64_t now = SDL_GetTicks();
            if (projDirty || scanned != curDir || now - lastScan > 1000) {
                ScanProject(assetsDir, curDir, pdirs, pitems);
                scanned = curDir; lastScan = now; projDirty = false;
            }
            fs::path nextDir;

            ImGui::BeginChild("##tree", ImVec2(180 * io.FontGlobalScale, 0), ImGuiChildFlags_Borders);
            for (int i = 0; i < (int)pdirs.size(); i++) {
                ImGui::PushID(i);
                std::string lbl = std::string(pdirs[i].depth * 2, ' ') + (i == 0 ? std::string("Assets") : pdirs[i].path.filename().string());
                if (ImGui::Selectable(lbl.c_str(), curDir == pdirs[i].path)) { nextDir = pdirs[i].path; selItem = -1; }
                ImGui::PopID();
            }
            ImGui::EndChild();
            ImGui::SameLine();

            ImGui::BeginChild("##grid", ImVec2(0, 0), ImGuiChildFlags_Borders);
            if (curDir != assetsDir && ImGui::SmallButton("..")) { nextDir = curDir.parent_path(); selItem = -1; }
            if (curDir != assetsDir) ImGui::SameLine();
            ImGui::TextDisabled("%s", fs::relative(curDir, assetsDir.parent_path(), pec).generic_string().c_str());
            ImGui::SameLine(ImGui::GetContentRegionAvail().x - 110);
            ImGui::SetNextItemWidth(120);
            ImGui::SliderFloat("##iconsize", &iconSize, 40.f, 96.f, "");
            ImGui::Separator();

            float cell = iconSize * io.FontGlobalScale + 24.f;
            int cols = (int)(ImGui::GetContentRegionAvail().x / cell);
            if (cols < 1) cols = 1;
            ImDrawList* dl = ImGui::GetWindowDrawList();
            for (int i = 0; i < (int)pitems.size(); i++) {
                const PEntry& en = pitems[i];
                ImGui::PushID(i);
                ImVec2 p = ImGui::GetCursorScreenPos();
                ImVec2 tile(cell, iconSize + 30.f);
                if (ImGui::Selectable("##tile", selItem == i, ImGuiSelectableFlags_AllowDoubleClick, tile)) {
                    selItem = i;
                    if (ImGui::IsMouseDoubleClicked(0)) {
                        if (en.dir) { nextDir = en.path; selItem = -1; }
                        else if (en.path.extension() == ".dsscene") {
                            if (!playing) { std::vector<Obj> tmp; if (LoadScene(en.path.string().c_str(), tmp)) { objs = tmp; selected = objs.empty() ? -1 : 0; scenePath = en.path; Log("Scene dibuka: " + en.name); } else Log("Gagal membuka " + en.name); }
                            else Log("Hentikan Play dulu sebelum membuka scene");
                        }
                    }
                }
                float x0 = p.x + (cell - iconSize) * 0.5f, y0 = p.y + 4.f;
                if (en.dir) {
                    dl->AddRectFilled(ImVec2(x0, y0 + 6), ImVec2(x0 + iconSize * 0.4f, y0 + 16), IM_COL32(120, 140, 165, 255), 2.f);
                    dl->AddRectFilled(ImVec2(x0, y0 + 12), ImVec2(x0 + iconSize, y0 + iconSize * 0.85f), IM_COL32(150, 170, 195, 255), 3.f);
                } else {
                    bool isScene = en.path.extension() == ".dsscene";
                    dl->AddRectFilled(ImVec2(x0 + iconSize * 0.15f, y0), ImVec2(x0 + iconSize * 0.85f, y0 + iconSize), IM_COL32(205, 205, 205, 255), 2.f);
                    dl->AddRectFilled(ImVec2(x0 + iconSize * 0.15f, y0 + iconSize * 0.7f), ImVec2(x0 + iconSize * 0.85f, y0 + iconSize), isScene ? IM_COL32(170, 90, 60, 255) : IM_COL32(60, 110, 150, 255), 2.f);
                }
                dl->PushClipRect(p, ImVec2(p.x + tile.x, p.y + tile.y), true);
                ImVec2 ts = ImGui::CalcTextSize(en.name.c_str());
                float tx = ts.x < cell ? p.x + (cell - ts.x) * 0.5f : p.x + 2.f;
                dl->AddText(ImVec2(tx, y0 + iconSize + 6), IM_COL32(200, 200, 200, 255), en.name.c_str());
                dl->PopClipRect();
                ImGui::PopID();
                if ((i + 1) % cols != 0 && i + 1 < (int)pitems.size()) ImGui::SameLine(0, 0);
            }
            if (ImGui::BeginPopupContextWindow("##proj_ctx", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)) {
                if (ImGui::MenuItem("Create Folder")) { CreateFolder(curDir); projDirty = true; }
                if (ImGui::MenuItem("Import New Asset...")) {
                    g_importDest = curDir.string();
                    SDL_ShowOpenFileDialog(OnImportPicked, nullptr, win, nullptr, 0, nullptr, true);
                    projDirty = true;
                }
                ImGui::EndPopup();
            }
            ImGui::EndChild();
            if (!nextDir.empty()) curDir = nextDir;
        }
        ImGui::End(); }

        // Console
        if (showWin[5]) { ImGui::Begin("Console", &showWin[5]);
        if (ImGui::Button("Clear")) LogClear();
        ImGui::Separator();
        ImGui::TextDisabled("DS Engine siap.");
        { std::vector<std::string> lg = LogSnapshot(); for (const std::string& m : lg) ImGui::TextUnformatted(m.c_str()); }
        ImGui::End(); }

        // Visual Script
        if (showWin[6]) { ImGui::Begin("Visual Script", &showWin[6]);
        if (selected >= 0 && selected < (int)objs.size()) NodeEditor(objs[selected], assetsDir);
        else ImGui::TextDisabled("Pilih objek di Hierarchy untuk mengedit script-nya.");
        ImGui::End(); }

        // UI Editor (menu pause/pengaturan dan layar UI game)
        if (showUIEd && UIEditorPanel(&showUIEd, uiEd, (assetsDir / "UI" / "screens.dsui").string(), uiTex,
                                      [&]() { return ListAssets(assetsDir, {".png", ".jpg", ".jpeg", ".bmp"}); })) projDirty = true;

        // Build Settings
        if (showBuild) {
            ImGui::SetNextWindowSize(ImVec2(480, 560), ImGuiCond_FirstUseEver);
            ImGui::Begin("Build Settings", &showBuild);
            if (ImGui::CollapsingHeader("Project Settings", ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::TextDisabled("%s", projFile.string().c_str());
                InputStr("Product Name", proj.name);
                InputStr("Company", proj.company);
                InputStr("Version", proj.version);
                InputStr("Package Name", proj.package);
                ImGui::SameLine(); if (ImGui::SmallButton("Auto")) proj.package = MakePackage(proj);
                if (!ValidPackage(proj.package)) ImGui::TextColored(ImVec4(1.f, 0.7f, 0.3f, 1.f), "Format: minimal 2 segmen, diawali huruf, contoh id.perusahaan.game");
                static std::vector<std::string> scs; static uint64_t lastSc = 0; static bool scInit = false;
                uint64_t nowT = SDL_GetTicks();
                if (!scInit || nowT - lastSc > 1000) {
                    scs.clear(); std::error_code ec;
                    for (fs::recursive_directory_iterator it(assetsDir, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec))
                        if (it->path().extension() == ".dsscene") scs.push_back(fs::relative(it->path(), projRoot, ec).generic_string());
                    std::sort(scs.begin(), scs.end()); lastSc = nowT; scInit = true;
                }
                if (ImGui::BeginCombo("Start Scene", proj.startScene.c_str())) {
                    for (const std::string& sc : scs) if (ImGui::Selectable(sc.c_str(), sc == proj.startScene)) proj.startScene = sc;
                    ImGui::EndCombo();
                }
                if (ImGui::SmallButton("Pakai scene yang sedang dibuka")) { std::error_code ec; proj.startScene = fs::relative(scenePath, projRoot, ec).generic_string(); }
                ImGui::InputInt("Window Width", &proj.winW);
                ImGui::InputInt("Window Height", &proj.winH);
                proj.winW = std::clamp(proj.winW, 320, 7680); proj.winH = std::clamp(proj.winH, 240, 4320);
                ImGui::Checkbox("Fullscreen", &proj.fullscreen); ImGui::SameLine(); ImGui::Checkbox("Resizable", &proj.resizable);
                if (ImGui::Button("Terapkan ke jendela editor")) {
                    SDL_SetWindowFullscreen(win, proj.fullscreen);
                    if (!proj.fullscreen) SDL_SetWindowSize(win, proj.winW, proj.winH);
                    SDL_SetWindowResizable(win, proj.resizable);
                    SDL_SetWindowTitle(win, ("DS Engine - " + proj.name).c_str());
                }
                ImGui::TextDisabled("Ukuran/fullscreen/judul dibaca dari project.dsproj saat aplikasi dibuka.");
                if (ImGui::Button("Simpan Project Settings", ImVec2(-1, 0))) { proj.platform = platform; proj.graphics = graphics; Log(SaveProject(projFile, proj) ? "Project settings disimpan" : "Gagal menyimpan project settings"); }
            }
            if (ImGui::CollapsingHeader("Renderer Editor")) {
                // Renderer yang dipakai jendela editor ini (terpisah dari "Graphics API" untuk game hasil export).
                ImGui::Text("Aktif: %s", SDL_GetRendererName(ren) ? SDL_GetRendererName(ren) : "?");
                const char* curSel = savedGfx.empty() ? "(Otomatis)" : savedGfx.c_str();
                if (ImGui::BeginCombo("Renderer", curSel)) {
                    if (ImGui::Selectable("(Otomatis)", savedGfx.empty())) {
                        savedGfx.clear(); Log(SaveEditorRenderer(editorCfg, "") ? "Renderer editor: otomatis (berlaku setelah editor dibuka ulang)" : "Gagal menyimpan editor_settings.txt");
                    }
                    for (int di = 0; di < SDL_GetNumRenderDrivers(); di++) {
                        const char* dn = SDL_GetRenderDriver(di);
                        if (dn && ImGui::Selectable(dn, savedGfx == dn)) {
                            savedGfx = dn; Log(SaveEditorRenderer(editorCfg, savedGfx) ? "Renderer editor: " + savedGfx + " (berlaku setelah editor dibuka ulang)" : "Gagal menyimpan editor_settings.txt");
                        }
                    }
                    ImGui::EndCombo();
                }
                ImGui::TextDisabled("Berlaku setelah editor dibuka ulang. Opsi --gfx=... di command line tetap menang.");
                ImGui::TextDisabled("Bila renderer pilihan gagal dibuka, editor memakai renderer default.");
            }
            if (ImGui::CollapsingHeader("Touch Controls")) {
                static const char* tk[3] = {"Button", "D-Pad", "Joystick"};
                ImGui::Checkbox("Tampilkan kontrol di Game view", &proj.showTouch);
                auto addT = [&](int kind, float x, float y, float sz, int key, const char* lab) {
                    TouchCtl t; t.kind = kind; t.x = x; t.y = y; t.size = sz; t.key = key; t.label = lab;
                    proj.touch.push_back(t); selTouch = (int)proj.touch.size() - 1;
                };
                if (ImGui::Button("+ Button")) addT(0, 0.85f, 0.8f, 0.08f, 0, "A");
                ImGui::SameLine(); if (ImGui::Button("+ D-Pad")) addT(1, 0.15f, 0.78f, 0.12f, 0, "");
                ImGui::SameLine(); if (ImGui::Button("+ Joystick")) addT(2, 0.15f, 0.75f, 0.1f, 0, "");
                ImGui::SameLine(); if (ImGui::Button("Preset Gamepad")) { proj.touch.clear(); addT(2, 0.15f, 0.75f, 0.1f, 0, ""); addT(0, 0.87f, 0.78f, 0.08f, 0, "A"); }
                for (int ti = 0; ti < (int)proj.touch.size(); ti++) {
                    ImGui::PushID(ti);
                    std::string nm = std::string(tk[proj.touch[ti].kind]) + " " + proj.touch[ti].label;
                    if (ImGui::Selectable(nm.c_str(), selTouch == ti)) selTouch = ti;
                    ImGui::PopID();
                }
                if (selTouch >= 0 && selTouch < (int)proj.touch.size()) {
                    TouchCtl& t = proj.touch[selTouch];
                    if (InputStr("Label", t.label)) { for (char& ch : t.label) if (ch == '|') ch = '_'; if (t.label.size() > 12) t.label.resize(12); }
                    if (t.kind == 0) ImGui::Combo("Tombol", &t.key, kKeyNames, 5);
                    else ImGui::TextDisabled("Mengirim Left/Right/Up/Down ke node On Key");
                    ImGui::SliderFloat("X", &t.x, 0.f, 1.f); ImGui::SliderFloat("Y", &t.y, 0.f, 1.f);
                    ImGui::SliderFloat("Ukuran", &t.size, 0.03f, 0.3f);
                    if (ImGui::Button("Hapus kontrol")) { proj.touch.erase(proj.touch.begin() + selTouch); selTouch = -1; }
                }
                ImGui::TextWrapped("Geser kontrol langsung di Game view (saat tidak Play). Saat Play, sentuh/klik untuk menekan; multi-touch didukung. Simpan dengan Save Project.");
            }
            if (ImGui::CollapsingHeader("Build", ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::Combo("Platform", &platform, platforms, 8);
                if (GfxApplies(platform)) {
                    // hanya API yang didukung platform terpilih; pilihan lama yang tidak valid diganti otomatis
                    int pick = GfxPick(platform, graphics); if (pick >= 0) graphics = pick;
                    if (ImGui::BeginCombo("Graphics API", apis[graphics])) {
                        for (int a = 0; a < 5; a++) {
                            if (!GfxSupported(platform, a)) continue;
                            if (ImGui::Selectable(apis[a], a == graphics)) graphics = a;
                        }
                        ImGui::EndCombo();
                    }
                    if (platform == 5) ImGui::TextDisabled("Android: OpenGL = OpenGL ES. Vulkan butuh perangkat yang mendukung; jika tidak ada, otomatis memakai renderer lain.");
                } else ImGui::TextDisabled("Graphics API: iOS memakai Metal, Web memakai WebGL (bawaan SDL)");
                ImGui::TextDisabled("Renderer editor sekarang: %s", SDL_GetRendererName(ren));
                bool supported = true;
                if (platform == 1 || platform == 5) {
                    ImGui::TextDisabled("Android");
                    ImGui::InputInt("Min SDK", &proj.androidMinSdk); ImGui::InputInt("Target SDK", &proj.androidTargetSdk);
                    ClampAndroid(proj);
                    bool a0 = proj.androidAbis & 1, a1 = proj.androidAbis & 2, a2 = proj.androidAbis & 4;
                    ImGui::Checkbox("arm64-v8a", &a0); ImGui::SameLine(); ImGui::Checkbox("armeabi-v7a", &a1); ImGui::SameLine(); ImGui::Checkbox("x86_64", &a2);
                    proj.androidAbis = (a0 ? 1 : 0) | (a1 ? 2 : 0) | (a2 ? 4 : 0); ClampAndroid(proj);
                    ImGui::TextDisabled("Min 21-35, Target maks 35. x86_64 untuk emulator PC, armeabi-v7a untuk HP 32-bit lama.");
                }
                if (platform == 1 || platform >= 5) ImGui::TextWrapped("Android: APK debug (ABI sesuai pilihan di atas). iOS: .ipa tanpa tanda tangan (tanda tangani sendiri). Web: index.html + wasm. API grafis berlaku untuk desktop dan Android.");
                ImGui::Spacing();
                bool busy = g_exporting.load();
                if (!supported || busy) ImGui::BeginDisabled();
                if (ImGui::Button(busy ? "Mengekspor..." : "Export Zip untuk GitHub Actions", ImVec2(-1, 0))) {
                    proj.platform = platform; proj.graphics = graphics;
                    if (!playing) { std::error_code ec; fs::create_directories(scenePath.parent_path(), ec); SaveScene(scenePath.string().c_str(), objs); }
                    SaveProject(projFile, proj);
                    std::string extra = "product=" + proj.name + "\ncompany=" + proj.company + "\nversion=" + proj.version + "\npackage=" + proj.package + "\nengine_package=" + DS_ENGINE_PACKAGE + "\nandroid_min_sdk=" + std::to_string(proj.androidMinSdk) + "\nandroid_target_sdk=" + std::to_string(proj.androidTargetSdk) + "\nandroid_abis=" + AndroidAbiList(proj.androidAbis) + "\n";
                    StartExport(platIds[platform], apiIds[graphics], extra, engineRoot, projRoot);
                }
                if (!supported || busy) ImGui::EndDisabled();
                ImGui::TextDisabled("Scene dan project settings disimpan dulu. Hasil: DSEngine-project.zip di folder engine.");
            }
            ImGui::End();
        }

        if (showAbout) {
            ImGui::SetNextWindowSize(ImVec2(360, 140), ImGuiCond_FirstUseEver);
            ImGui::Begin("About DS Engine", &showAbout);
            ImGui::Text("DS Engine");
            ImGui::TextDisabled("Game engine no-code 2D & 3D");
            ImGui::TextDisabled("Package: %s", DS_ENGINE_PACKAGE);
            ImGui::TextDisabled("C++20, SDL3, Dear ImGui. Renderer: %s", SDL_GetRendererName(ren));
            ImGui::End();
        }

        if (!playing && !ImGui::IsAnyItemActive() && !ImGui::IsMouseDown(0) && !doUndo && !doRedo) {
            std::string cur = SceneText(objs);
            if (cur != committedText) {
                undoSt.push_back(committed);
                if (undoSt.size() > 100) undoSt.erase(undoSt.begin());
                redoSt.clear();
                committed = objs; committedText = cur;
            }
        }

        ImGui::Render();
        SDL_SetRenderDrawColor(ren, 40, 40, 40, 255);
        SDL_RenderClear(ren);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), ren);
        SDL_RenderPresent(ren);
    };
#ifdef __EMSCRIPTEN__
    std::function<void()> frameFn = frame;
    emscripten_set_main_loop_arg([](void* a) { (*(std::function<void()>*)a)(); }, &frameFn, 0, 1);
#else
    while (running) frame();
#endif
    ImGui_ImplSDLRenderer3_Shutdown(); ImGui_ImplSDL3_Shutdown(); ImGui::DestroyContext();
    SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); SDL_Quit();
    return 0;
}
