// DS Player: menjalankan proyek DS Engine tanpa editor (hanya SDL3 + inti engine, tanpa ImGui).
// Pakai:  DSPlayer [--project=folder-atau-file.dsproj] [--gfx=opengl]
// Tanpa --project: mencari project.dsproj di folder program, lalu folder kerja.
// Catatan: 2D (ortografik) dipakai bila scene hanya berisi sprite; selain itu perspektif.
// Kontrol sentuh: tampil bila ada layar sentuh (atau --touch). Susunan dibaca dari baris "touch=" di project.dsproj; tanpa itu dipakai preset gamepad.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "core/types.h"
#include "core/log.h"
#include "core/scene.h"
#include "core/script.h"
#include "core/physics.h"
#include "core/image.h"
#include "core/obj.h"
#include "core/skeleton.h"
#include "core/assets.h"
#include "core/render.h"
#include "core/sim.h"
#include "core/fx.h"
#include "core/audio3d.h"
#include "core/touch.h"
#include "core/keys.h"
#include "core/ui.h"
#include "core/save.h"
#include "ttf_text.h"
#include <SDL3/SDL_platform_defines.h>
#if defined(__ANDROID__) || defined(SDL_PLATFORM_IOS)
#define DS_MOBILE 1 // Android/iOS: layar sentuh, layar penuh, aset disalin dari paket app
#endif
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif
#ifdef DS_MOBILE
#include "mobile_assets.h"
#endif
#include <algorithm>
#include <functional>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <vector>
namespace fs = std::filesystem;

namespace {
struct Settings { std::string name = "DS Game", startScene = "Assets/Scenes/SampleScene.dsscene", gfx; int w = 1280, h = 720; bool fullscreen = false, resizable = true, showTouch = true; std::vector<TouchCtl> touch; };

Settings ReadSettings(const fs::path& file) {
    static const char* kApis[5] = {"vulkan", "opengl", "direct3d12", "metal", "software"};
    Settings s; std::ifstream f(file, std::ios::binary); std::string l;
    while (std::getline(f, l)) {
        while (!l.empty() && (l.back() == '\r' || l.back() == '\n')) l.pop_back();
        size_t e = l.find('='); if (e == std::string::npos) continue;
        std::string k = l.substr(0, e), v = l.substr(e + 1); int n = (int)strtol(v.c_str(), nullptr, 10);
        if (k == "name") s.name = v; else if (k == "start_scene") s.startScene = v;
        else if (k == "window_width") s.w = n; else if (k == "window_height") s.h = n;
        else if (k == "fullscreen") s.fullscreen = n != 0; else if (k == "resizable") s.resizable = n != 0;
        else if (k == "graphics" && n >= 0 && n < 5) s.gfx = kApis[n];
        else if (k == "show_touch") s.showTouch = n != 0;
        else if (k == "touch") { TouchCtl t; if (ParseTouchLine(v, t)) s.touch.push_back(t); }
    }
    s.w = std::clamp(s.w, 320, 7680); s.h = std::clamp(s.h, 240, 4320);
    if (s.name.empty()) s.name = "DS Game";
    if (s.touch.empty()) s.touch = DefaultTouchPreset();
    return s;
}

// Geser satu jari di layar (di luar tombol kontrol) memutar kamera lewat jalur MouseLook. Satu geseran selebar layar ~ 1280 * sensitivitas MouseLook derajat.
constexpr float kTouchLookSens = 1.0f;
bool OnTouchControl(const std::vector<TouchCtl>& ctls, float px, float py, float w, float h) { // jari mendarat di dekat tombol/joystick?
    const float mn = std::min(w, h);
    for (const TouchCtl& t : ctls) {
        const float r = std::max(8.f, t.size * mn), act = (t.kind == 0 ? r : (t.kind == 2 ? r * 2.f : r * 1.2f)) * 1.15f;
        const float dx = px - t.x * w, dy = py - t.y * h;
        if (dx * dx + dy * dy <= act * act) return true;
    }
    return false;
}

fs::path g_assets;
std::map<std::string, SDL_Texture*> g_tex;
struct MeshEntry { Mesh mesh; bool ok = false; };
std::map<std::string, MeshEntry> g_mesh;
// Suara: semua .wav diubah sekali ke stereo float32 (interleaved), lalu tiap suara yang berbunyi = satu "voice" dengan aliran audio sendiri.
// Voice diisi potongan ~125 ms setiap frame dengan gain kiri/kanan terbaru (Spatialize), jadi panning dan jarak mengikuti gerak pemain/sumber.
struct Wav { SDL_AudioSpec spec{}; std::vector<float> pcm; int frames = 0; bool ok = false; };
std::map<std::string, Wav> g_wav;
struct Voice {
    SDL_AudioStream* st = nullptr; const Wav* wav = nullptr; std::string path;
    int pos = 0;                    // frame berikutnya yang akan dikirim
    bool loop = false, flushed = false;
    float vol = 1.f, radius = 0.f;  // radius 0 = bukan suara 3D
    V3 at{0.f, 0.f, 0.f};
    int obj = -1;                   // >= 0: Sound Loop milik objek ini (posisi mengikuti objek); -1: suara sekali (posisi tetap)
    VoiceFx fx;                     // low-pass (belakang/dinding) + gema
    Pan last{-1.f, -1.f};           // gain terakhir yang dikirim (< 0 = belum ada)
    Uint64 idleSince = 0;
};
std::vector<Voice> g_voices;
struct Listener { bool ok = false; float pos[3] = {0, 0, 0}, rot[3] = {0, 0, 0}; };
Listener g_listener;
std::vector<OccBox> g_occluders; // kotak penghalang suara, dibangun sekali per frame di UpdateVoices
bool g_haveScene = false;
bool g_audioOk = false;
float g_volume = 1.f; // volume master dari menu Pengaturan (0..1)

std::string LowerExt(const std::string& p) {
    std::string e = fs::path(p).extension().string();
    for (char& c : e) c = (char)tolower((unsigned char)c);
    return e;
}

SDL_Texture* GetTexture(SDL_Renderer* ren, const std::string& rel) {
    auto it = g_tex.find(rel); if (it != g_tex.end()) return it->second;
    SDL_Texture* tex = nullptr; std::string abs = ResolveAsset(g_assets, rel), ext = LowerExt(rel);
    if (abs.empty()) Log("Sprite: path tidak valid: " + rel);
    else if (ext == ".png") {
        Image img; std::string err;
        if (!LoadPNGFile(abs.c_str(), img, &err)) Log("Sprite gagal dimuat (" + rel + "): " + err);
        else { tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, img.w, img.h); if (tex) SDL_UpdateTexture(tex, nullptr, img.rgba.data(), img.w * 4); }
    } else if (ext == ".jpg" || ext == ".jpeg") {
        Image img; std::string err;
        if (!LoadJPEGFile(abs.c_str(), img, &err)) Log("Sprite gagal dimuat (" + rel + "): " + err);
        else { tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, img.w, img.h); if (tex) SDL_UpdateTexture(tex, nullptr, img.rgba.data(), img.w * 4); }
    } else if (ext == ".bmp") {
        SDL_Surface* s = SDL_LoadBMP(abs.c_str());
        if (!s) Log("Sprite gagal dimuat (" + rel + "): " + SDL_GetError());
        else { tex = SDL_CreateTextureFromSurface(ren, s); SDL_DestroySurface(s); }
    } else Log("Format gambar belum didukung (.png/.jpg/.bmp): " + rel);
    if (tex) SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    g_tex[rel] = tex; return tex;
}

const Mesh* GetMesh(const std::string& rel) {
    auto it = g_mesh.find(rel); if (it != g_mesh.end()) return it->second.ok ? &it->second.mesh : nullptr;
    MeshEntry me; std::string err, abs = ResolveAsset(g_assets, rel);
    if (abs.empty()) Log("Mesh: path tidak valid: " + rel);
    else if (IsSkinnedPath(rel)) { if (!LoadSkinnedAsset(abs.c_str(), rel, me.mesh, &err)) Log("Model skeleton gagal dimuat (" + rel + "): " + err); else me.ok = true; } // .glb/.gltf: sudah ternormalisasi
    else if (!LoadOBJFile(abs.c_str(), me.mesh, &err)) Log("Mesh gagal dimuat (" + rel + "): " + err);
    else { NormalizeMesh(me.mesh); me.ok = true; }
    MeshEntry& slot = g_mesh[rel]; slot = std::move(me);
    return slot.ok ? &slot.mesh : nullptr;
}

const Wav* GetWav(const std::string& rel) {
    auto it = g_wav.find(rel);
    if (it == g_wav.end()) {
        Wav w; std::string abs = ResolveAsset(g_assets, rel); Uint8* buf = nullptr; Uint32 len = 0; SDL_AudioSpec src{};
        if (abs.empty()) Log("Sound: path tidak valid: " + rel);
        else if (LowerExt(rel) != ".wav") Log("Format suara belum didukung (hanya .wav): " + rel);
        else if (!SDL_LoadWAV(abs.c_str(), &src, &buf, &len)) Log("Sound gagal dimuat (" + rel + "): " + SDL_GetError());
        else {
            SDL_AudioSpec dst; dst.format = SDL_AUDIO_F32; dst.channels = 2; dst.freq = src.freq;
            Uint8* out = nullptr; int outLen = 0;
            if (!SDL_ConvertAudioSamples(&src, buf, (int)len, &dst, &out, &outLen)) Log("Sound gagal dikonversi (" + rel + "): " + SDL_GetError());
            else { w.spec = dst; w.frames = outLen / 8; w.pcm.assign((const float*)out, (const float*)out + (size_t)w.frames * 2); SDL_free(out); w.ok = w.frames > 0; }
            SDL_free(buf);
        }
        it = g_wav.emplace(rel, std::move(w)).first;
    }
    return it->second.ok ? &it->second : nullptr;
}

// Kirim potongan berikutnya ke aliran voice dengan gain terbaru (naik/turun halus dari gain sebelumnya).
void FeedVoice(Voice& v) {
    Pan g = Spatialize(g_listener.pos, g_listener.rot, &v.at.x, g_listener.ok ? v.radius : 0.f, v.vol);
    if (g_listener.ok && v.radius > 0.f && g_haveScene) g = ApplyOcclusion(g, AudioOcclusion(g_occluders, g_listener.pos, &v.at.x));
    if (v.last.l < 0.f) v.last = g; // potongan pertama: tanpa ramp
    const int want = v.wav->spec.freq / 8 - SDL_GetAudioStreamQueued(v.st) / 8; // sisa frame agar antrean ~125 ms
    std::vector<float> tmp; int fed = 0;
    while (fed < want && (v.loop || v.pos < v.wav->frames)) {
        const int n = std::min(want - fed, v.wav->frames - v.pos);
        tmp.insert(tmp.end(), v.wav->pcm.begin() + (size_t)v.pos * 2, v.wav->pcm.begin() + (size_t)(v.pos + n) * 2);
        v.pos += n; fed += n;
        if (v.loop && v.pos >= v.wav->frames) v.pos = 0;
    }
    if (fed > 0) { ApplyGainRamp(tmp.data(), fed, v.last, g); ApplyVoiceFx(v.fx, tmp.data(), fed, v.wav->spec.freq, g); v.last = g; SDL_PutAudioStreamData(v.st, tmp.data(), fed * 8); }
    if (!v.loop && v.pos >= v.wav->frames && !v.flushed) { SDL_FlushAudioStream(v.st); v.flushed = true; }
}

void StartVoice(const std::string& rel, bool loop, V3 at, float radius, float vol, int obj) {
    if (!g_audioOk || g_voices.size() >= 48) return;
    const Wav* w = GetWav(rel); if (!w) return;
    SDL_AudioStream* st = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &w->spec, nullptr, nullptr);
    if (!st) { Log(std::string("Audio tidak tersedia: ") + SDL_GetError()); return; }
    Voice v; v.st = st; v.wav = w; v.path = rel; v.loop = loop; v.at = at; v.radius = radius; v.vol = std::min(1.f, std::max(0.f, vol)); v.obj = obj;
    SDL_SetAudioStreamGain(st, g_volume);
    FeedVoice(v); SDL_ResumeAudioStreamDevice(st); // isi dulu baru jalan, supaya tidak ada celah di awal
    g_voices.push_back(v);
}

void PlaySoundFile(const std::string& rel) { StartVoice(rel, false, V3{0.f, 0.f, 0.f}, 0.f, 1.f, -1); }
void PlaySoundAt(const std::string& rel, V3 at, float radius, float vol) { StartVoice(rel, false, at, radius, vol, -1); }

// Dipanggil tiap frame (juga saat menu terbuka): perbarui pendengar, kelola Sound Loop, isi aliran semua voice, buang yang sudah habis.
void UpdateVoices(const std::vector<Obj>& objs) {
    g_listener = Listener{}; g_haveScene = true; BuildOccluders(objs, g_occluders);
    for (const Obj& o : objs) if (o.active && o.type == 6) { g_listener.ok = true; for (int k = 0; k < 3; k++) { g_listener.pos[k] = o.pos[k]; g_listener.rot[k] = o.rot[k]; } break; }
    if (!g_audioOk) return;
    auto loopComp = [&](int i) -> const Comp* {
        if (i < 0 || i >= (int)objs.size()) return nullptr;
        const Obj& o = objs[(size_t)i]; if (!o.active || o.sound.empty()) return nullptr;
        for (const Comp& c : o.comps) if (c.kind == CK_SoundLoop) return &c;
        return nullptr;
    };
    std::vector<char> have(objs.size(), 0);
    for (size_t k = 0; k < g_voices.size();) { // Sound Loop: ikuti objek, hentikan bila objek/komponen/suara berubah
        Voice& v = g_voices[k];
        if (v.obj >= 0) {
            const Comp* c = loopComp(v.obj);
            if (!c || objs[(size_t)v.obj].sound != v.path) { SDL_DestroyAudioStream(v.st); g_voices.erase(g_voices.begin() + (long)k); continue; }
            const Obj& o = objs[(size_t)v.obj];
            v.at = V3{o.pos[0], o.pos[1], o.pos[2]}; v.radius = c->v[0]; v.vol = std::min(1.f, std::max(0.f, c->v[1])); have[(size_t)v.obj] = 1;
        }
        k++;
    }
    for (int i = 0; i < (int)objs.size(); i++) {
        const Comp* c = have[(size_t)i] ? nullptr : loopComp(i);
        if (c) { const Obj& o = objs[(size_t)i]; StartVoice(o.sound, true, V3{o.pos[0], o.pos[1], o.pos[2]}, c->v[0], c->v[1], i); }
    }
    const Uint64 now = SDL_GetTicks();
    for (size_t k = 0; k < g_voices.size();) {
        Voice& v = g_voices[k];
        FeedVoice(v);
        if (!v.loop && v.pos >= v.wav->frames) { // sudah habis dikirim: buang setelah antrean kosong
            if (SDL_GetAudioStreamQueued(v.st) > 0) v.idleSince = 0;
            else { if (v.idleSince == 0) v.idleSince = now; if (now - v.idleSince > 300) { SDL_DestroyAudioStream(v.st); g_voices.erase(g_voices.begin() + (long)k); continue; } }
        }
        k++;
    }
}

void ShutdownAudio() { for (Voice& v : g_voices) SDL_DestroyAudioStream(v.st); g_voices.clear(); }
void SetVolume(float v) { g_volume = v; for (Voice& p : g_voices) SDL_SetAudioStreamGain(p.st, v); }

// ---- Overlay kontrol sentuh (digambar dengan SDL_RenderGeometry; teks pakai font debug SDL) ----
void FillCircle(SDL_Renderer* ren, float cx, float cy, float r, SDL_FColor col) {
    const int N = 32; std::vector<SDL_Vertex> v; v.reserve(N * 3);
    for (int i = 0; i < N; i++) {
        float a0 = 6.2831853f * (float)i / N, a1 = 6.2831853f * (float)(i + 1) / N;
        SDL_Vertex c{SDL_FPoint{cx, cy}, col, SDL_FPoint{0, 0}}, p0{SDL_FPoint{cx + r * cosf(a0), cy + r * sinf(a0)}, col, SDL_FPoint{0, 0}}, p1{SDL_FPoint{cx + r * cosf(a1), cy + r * sinf(a1)}, col, SDL_FPoint{0, 0}};
        v.push_back(c); v.push_back(p0); v.push_back(p1);
    }
    SDL_RenderGeometry(ren, nullptr, v.data(), (int)v.size(), nullptr, 0);
}
void FillRect(SDL_Renderer* ren, float x0, float y0, float x1, float y1, Uint8 a) {
    SDL_SetRenderDrawColor(ren, 255, 255, 255, a); SDL_FRect r{x0, y0, x1 - x0, y1 - y0}; SDL_RenderFillRect(ren, &r);
}
void FillLayer(SDL_Renderer* ren, float w, float h, const FxLayer& L) { // kilat/fade: lapisan warna layar penuh
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(ren, L.r, L.g, L.b, L.a); SDL_FRect r{0.f, 0.f, w, h}; SDL_RenderFillRect(ren, &r);
}
void RingCircle(SDL_Renderer* ren, float cx, float cy, float r) {
    const int N = 40; SDL_FPoint pts[N + 1];
    for (int i = 0; i <= N; i++) { float a = 6.2831853f * (float)i / N; pts[i] = SDL_FPoint{cx + r * cosf(a), cy + r * sinf(a)}; }
    SDL_SetRenderDrawColor(ren, 255, 255, 255, 170); SDL_RenderLines(ren, pts, N + 1);
}
void DrawTouch(SDL_Renderer* ren, const std::vector<TouchCtl>& ctls, const std::vector<TouchState>& sts) {
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    for (size_t i = 0; i < ctls.size() && i < sts.size(); i++) {
        const TouchCtl& t = ctls[i]; const TouchState& s = sts[i];
        SDL_FColor fill{1, 1, 1, s.active ? 0.47f : 0.22f};
        if (t.kind == 0) {
            FillCircle(ren, s.cx, s.cy, s.r, fill); RingCircle(ren, s.cx, s.cy, s.r);
            if (!t.label.empty()) { SDL_SetRenderDrawColor(ren, 255, 255, 255, 230); SDL_RenderDebugText(ren, s.cx - 4.f * (float)t.label.size(), s.cy - 4.f, t.label.c_str()); }
        } else if (t.kind == 1) {
            float a = s.r * 0.36f;
            FillRect(ren, s.cx - s.r, s.cy - a, s.cx + s.r, s.cy + a, s.active ? 120 : 55);
            FillRect(ren, s.cx - a, s.cy - s.r, s.cx + a, s.cy + s.r, s.active ? 120 : 55);
            if (s.dir[0]) FillRect(ren, s.cx - s.r, s.cy - a, s.cx - a, s.cy + a, 200);
            if (s.dir[1]) FillRect(ren, s.cx + a, s.cy - a, s.cx + s.r, s.cy + a, 200);
            if (s.dir[2]) FillRect(ren, s.cx - a, s.cy - s.r, s.cx + a, s.cy - a, 200);
            if (s.dir[3]) FillRect(ren, s.cx - a, s.cy + a, s.cx + a, s.cy + s.r, 200);
        } else {
            FillCircle(ren, s.cx, s.cy, s.r, fill); RingCircle(ren, s.cx, s.cy, s.r);
            float dx = s.hx - s.cx, dy = s.hy - s.cy, d = sqrtf(dx * dx + dy * dy), lim = s.r * 0.9f;
            if (d > lim && d > 1e-3f) { dx *= lim / d; dy *= lim / d; }
            FillCircle(ren, s.cx + dx, s.cy + dy, s.r * 0.4f, SDL_FColor{1, 1, 1, s.active ? 0.75f : 0.43f});
        }
    }
}
// ---- Menu (Pause/Pengaturan): menggambar daftar UIDraw dari core/ui ----
void MenuText(SDL_Renderer* ren, float cx, float cy, const std::string& t, float sc) { // teks font debug SDL, rata tengah
    SDL_SetRenderScale(ren, sc, sc);
    SDL_RenderDebugText(ren, (cx - 4.f * sc * (float)t.size()) / sc, (cy - 4.f * sc) / sc, t.c_str());
    SDL_SetRenderScale(ren, 1.f, 1.f);
}
void MenuBox(SDL_Renderer* ren, float x, float y, float w, float h, Uint8 r, Uint8 g, Uint8 b, Uint8 a) {
    SDL_SetRenderDrawColor(ren, r, g, b, a); SDL_FRect f{x, y, w, h}; SDL_RenderFillRect(ren, &f);
}
void MenuFrame(SDL_Renderer* ren, float x, float y, float w, float h, Uint8 r, Uint8 g, Uint8 b, Uint8 a) {
    SDL_SetRenderDrawColor(ren, r, g, b, a); SDL_FRect f{x, y, w, h}; SDL_RenderRect(ren, &f);
}
// Teks elemen UI: font TTF bila elemen punya font (ukuran sama dengan pratinjau UI Editor), selain itu font debug SDL.
void MenuLabel(SDL_Renderer* ren, const UIDraw& d, float sc) {
    const float px = std::clamp(d.h * (d.kind == UI_Label ? 0.6f : 0.42f), 8.f, 200.f);
    if (!d.font.empty() && TtfDrawCentered(ren, g_assets, d.font, px, d.x + d.w / 2, d.y + d.h / 2, d.text, 255, 255, 255)) return;
    SDL_SetRenderDrawColor(ren, 255, 255, 255, 255); MenuText(ren, d.x + d.w / 2, d.y + d.h / 2, d.text, sc);
}
void DrawMenu(SDL_Renderer* ren, const std::vector<UIDraw>& ds) {
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    for (const UIDraw& d : ds) {
        float sc = std::max(1.f, std::round(d.h * (d.kind == UI_Label ? 0.07f : 0.05f) * 2.f) / 2.f);
        const bool isDim = d.kind == UI_Panel && d.text == "dim";
        SDL_Texture* tx = (!isDim && !d.image.empty()) ? GetTexture(ren, d.image) : nullptr; // gambar elemen (gagal dimuat = warna polos)
        if (tx) { // gambar menggantikan warna polos; efek hover/tekan lewat pewarnaan
            Uint8 c = d.down ? 150 : (d.hot || d.focus) ? 255 : 225; SDL_SetTextureColorMod(tx, c, c, c);
            SDL_FRect dst{d.x, d.y, d.w, d.h}; SDL_RenderTexture(ren, tx, nullptr, &dst);
            if (d.kind == UI_Slider) MenuBox(ren, d.x, d.y, d.w * std::clamp(d.value, 0.f, 1.f), d.h, 70, 110, 200, 110);
            if (d.kind == UI_Toggle && d.value >= 0.5f) MenuFrame(ren, d.x, d.y, d.w, d.h, 120, 255, 180, 255);
            if (d.focus && d.kind >= UI_Button) MenuFrame(ren, d.x, d.y, d.w, d.h, 255, 220, 80, 255);
            if (d.kind != UI_Panel && !d.text.empty()) MenuLabel(ren, d, sc);
            continue;
        }
        if (d.kind == UI_Panel) {
            if (isDim) MenuBox(ren, d.x, d.y, d.w, d.h, 0, 0, 0, (Uint8)(std::clamp(d.value, 0.f, 1.f) * 255.f));
            else { MenuBox(ren, d.x, d.y, d.w, d.h, 28, 30, 40, 240); MenuFrame(ren, d.x, d.y, d.w, d.h, 255, 255, 255, 90); }
            continue;
        }
        if (d.kind == UI_Label) { MenuLabel(ren, d, sc); continue; }
        Uint8 r = 50, g = 55, b = 75;
        if (d.kind == UI_Toggle && d.value >= 0.5f) { r = 45; g = 100; b = 75; }
        if (d.down) { r = 90; g = 120; b = 200; } else if (d.hot || d.focus) { r = (Uint8)(r + 25); g = (Uint8)(g + 30); b = (Uint8)(b + 55); }
        MenuBox(ren, d.x, d.y, d.w, d.h, r, g, b, 255);
        if (d.kind == UI_Slider) MenuBox(ren, d.x, d.y, d.w * std::clamp(d.value, 0.f, 1.f), d.h, 70, 110, 200, 255);
        if (d.focus) MenuFrame(ren, d.x, d.y, d.w, d.h, 255, 220, 80, 255); else MenuFrame(ren, d.x, d.y, d.w, d.h, 255, 255, 255, 110);
        MenuLabel(ren, d, sc);
    }
}
// Tombol jeda di pojok kanan atas untuk perangkat sentuh (tanpa tombol Esc).
SDL_FRect PauseBtn(float w, float h) { float k = std::max(0.01f, std::min(w / 1280.f, h / 720.f)), s = 56.f * k, m = 16.f * k; return SDL_FRect{w - s - m, m, s, s}; }
bool InRect(const SDL_FRect& r, float x, float y) { return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h; }
void DrawPauseBtn(SDL_Renderer* ren, float w, float h) {
    SDL_FRect b = PauseBtn(w, h); SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    MenuBox(ren, b.x, b.y, b.w, b.h, 0, 0, 0, 90); MenuFrame(ren, b.x, b.y, b.w, b.h, 255, 255, 255, 170);
    float bw = b.w * 0.14f; MenuBox(ren, b.x + b.w * 0.3f, b.y + b.h * 0.25f, bw, b.h * 0.5f, 255, 255, 255, 220); MenuBox(ren, b.x + b.w * 0.56f, b.y + b.h * 0.25f, bw, b.h * 0.5f, 255, 255, 255, 220);
}
// Indeks tombol (core/keys.h) -> scancode SDL
SDL_Scancode KeyScancode(int k) {
    static const SDL_Scancode first[5] = {SDL_SCANCODE_SPACE, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN};
    if (k >= 0 && k <= 4) return first[k];
    if (k <= 30) return (SDL_Scancode)(SDL_SCANCODE_A + (k - 5));
    if (k <= 39) return (SDL_Scancode)(SDL_SCANCODE_1 + (k - 31));
    if (k == 40) return SDL_SCANCODE_0;
    if (k == 41) return SDL_SCANCODE_RETURN;
    if (k == 42) return SDL_SCANCODE_TAB;
    if (k == 43) return SDL_SCANCODE_LSHIFT;
    if (k == 44) return SDL_SCANCODE_LCTRL;
    if (k >= kKeyboardCount) return SDL_SCANCODE_UNKNOWN; // tombol mouse: tidak lewat keyboard
    return SDL_SCANCODE_BACKSPACE;
}
} // namespace

int main(int argc, char** argv) {
    fs::path projFile; const char* gfxArg = nullptr; bool forceTouch = false; std::error_code ec;
    for (int i = 1; i < argc; i++) {
        if (strncmp(argv[i], "--project=", 10) == 0) { fs::path p = argv[i] + 10; projFile = fs::is_directory(p, ec) ? p / "project.dsproj" : p; }
        else if (strncmp(argv[i], "--gfx=", 6) == 0) gfxArg = argv[i] + 6;
        else if (strcmp(argv[i], "--touch") == 0) forceTouch = true;
    }
#ifdef DS_MOBILE
    forceTouch = true; // Android/iOS selalu memakai kontrol layar sentuh
    if (projFile.empty()) { // aset + project.dsproj disalin dari APK ke penyimpanan app (bisa ditulis: save, player_settings.txt)
        fs::path mr = PrepareMobileProjectRoot();
        if (!mr.empty()) projFile = mr / "project.dsproj"; else fprintf(stderr, "DSPlayer: gagal menyiapkan folder proyek\n");
    }
#endif
    if (projFile.empty()) {
        const char* bp = SDL_GetBasePath();
        if (bp && fs::exists(fs::path(bp) / "project.dsproj", ec)) projFile = fs::path(bp) / "project.dsproj";
        else projFile = fs::current_path(ec) / "project.dsproj";
    }
    projFile = fs::absolute(projFile, ec);
    fs::path root = projFile.parent_path();
    Settings st; // tanpa project.dsproj dipakai nilai bawaan
    if (fs::exists(projFile, ec)) st = ReadSettings(projFile); else st.touch = DefaultTouchPreset();
    g_assets = root / "Assets";
    std::string userApi; // pilihan API grafis pemain (Pengaturan > Grafis), dibaca sebelum renderer dibuat
    { GameSettings pre; if (LoadSettings((root / "player_settings.txt").string().c_str(), pre)) userApi = pre.api; }

    std::vector<Obj> objs;
    fs::path scenePath = root / fs::path(st.startScene);
    if (!LoadScene(scenePath.string().c_str(), objs)) {
        fprintf(stderr, "DSPlayer: scene tidak bisa dibuka: %s\n", scenePath.string().c_str());
        return 1;
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) { fprintf(stderr, "DSPlayer: SDL gagal: %s\n", SDL_GetError()); return 1; }
    g_audioOk = SDL_InitSubSystem(SDL_INIT_AUDIO); // tanpa audio, Play Sound dilewati
    Uint64 wf = (st.resizable ? SDL_WINDOW_RESIZABLE : 0) | (st.fullscreen ? SDL_WINDOW_FULLSCREEN : 0);
#ifdef DS_MOBILE
    wf |= SDL_WINDOW_FULLSCREEN;
#endif
    SDL_Window* win = SDL_CreateWindow(st.name.c_str(), st.w, st.h, wf);
    // Bawaan proyek = pilihan Build Settings (project.dsproj / DS_DEFAULT_GFX). Prioritas: --gfx > pilihan pemain (player_settings.txt) > bawaan proyek > otomatis.
    std::string defaultApi = st.gfx;
#ifdef DS_DEFAULT_GFX
    if (defaultApi.empty()) defaultApi = DS_DEFAULT_GFX;
#endif
    auto normApi = [](std::string a) { // di Android renderer OpenGL bernama opengles2
#ifdef __ANDROID__
        if (a == "opengl") a = "opengles2";
#endif
        return a;
    };
    defaultApi = normApi(defaultApi); userApi = normApi(userApi);
    const std::string useApi = gfxArg ? normApi(gfxArg) : (!userApi.empty() ? userApi : defaultApi);
    SDL_Renderer* ren = nullptr;
    if (win) {
        if (!useApi.empty()) ren = SDL_CreateRenderer(win, useApi.c_str());
        if (!ren && !useApi.empty()) {
            fprintf(stderr, "DSPlayer: renderer '%s' tidak tersedia\n", useApi.c_str());
            if (!defaultApi.empty() && defaultApi != useApi) ren = SDL_CreateRenderer(win, defaultApi.c_str()); // kembali ke bawaan proyek
        }
        if (!ren) ren = SDL_CreateRenderer(win, nullptr); // otomatis
    }
    std::string activeApi; { const char* rn = ren ? SDL_GetRendererName(ren) : nullptr; if (rn) activeApi = rn; }
    if (!win || !ren) { fprintf(stderr, "DSPlayer: gagal membuat jendela/renderer: %s\n", SDL_GetError()); return 1; }
    SDL_SetRenderVSync(ren, 1);

    // 2D bila ada sprite dan tidak ada objek 3D (kubus, bola, plane, mesh)
    bool ortho = false;
    auto detectMode = [&]() { // dihitung ulang tiap scene dimuat
        bool has3D = false, hasSprite = false;
        for (const Obj& o : objs) { if (o.type == 2 || o.type == 3 || o.type == 4 || o.type == OT_MESH || o.type == OT_TERRAIN) has3D = true; if (o.type == 1) hasSprite = true; }
        ortho = hasSprite && !has3D;
    };
    detectMode();
    fs::path curScenePath = scenePath; // scene yang sedang dimainkan (Mulai Ulang memuat ulang scene ini)
    bool mouseCaptured = false;
    int pendSave = 0, pendLoad = 0; // slot yang diminta node Save/Load Game atau tombol UI
    std::string pendingScene; bool carryStart = false; // pindah scene: On Start jalan lagi, variabel dipertahankan

    Physics phys; std::vector<char> hit(objs.size(), 0);
    std::map<std::string, float> vars;
    CamFx fx; // efek kamera (goyang/kilat/fade) + kunci input untuk jumpscare dan cutscene
    ScriptInput in; in.playSound = [](const std::string& s) { PlaySoundFile(s); }; in.playSoundAt = [](const std::string& s, V3 at, float r, float v) { PlaySoundAt(s, at, r, v); }; in.vars = &vars; in.fx = &fx;
    in.loadScene = [&](const std::string& s) { if (pendingScene.empty()) pendingScene = s; };
    in.saveGame = [&](int s) { if (!pendSave) pendSave = s; };
    in.loadGame = [&](int s) { if (!pendLoad) pendLoad = s; };
    bool prevDown[kKeyCount] = {};
    // Overlay sentuh: aktif bila ada layar sentuh (atau --touch) dan show_touch tidak dimatikan di proyek
    bool touchAvail = false;
    { int nd = 0; SDL_TouchID* ids = SDL_GetTouchDevices(&nd); if (ids) SDL_free(ids); touchAvail = st.showTouch && (forceTouch || nd > 0); }
    std::map<SDL_FingerID, TouchPoint> fingers; bool mouseDown = false; float mouseX = 0, mouseY = 0;
    bool haveLook = false; SDL_FingerID lookId = 0; // jari yang sedang memutar kamera
    bool first = true, running = true;
    // Menu Pause/Pengaturan: pengaturan pemain disimpan di player_settings.txt di folder proyek
    UIMenu menu; const std::string settingsPath = (root / "player_settings.txt").string(); bool settingsDirty = false, appliedFs = st.fullscreen, appliedEx = false, videoDirty = false; int appliedW = 0, appliedH = 0;
    { GameSettings gs; if (LoadSettings(settingsPath.c_str(), gs)) menu.settings = gs; else menu.settings.fullscreen = st.fullscreen; }
    {   // API grafis: daftar driver yang tersedia ("gpu" = renderer eksperimental SDL, tidak ditawarkan); tanda "*" di menu = menunggu dibuka ulang
        menu.activeApi = activeApi; menu.defaultApi = defaultApi;
        for (int i = 0, n = SDL_GetNumRenderDrivers(); i < n; i++) { const char* d = SDL_GetRenderDriver(i); if (d && strcmp(d, "gpu") != 0) menu.apis.push_back(d); }
        if (!gfxArg && !menu.settings.api.empty() && menu.settings.api != activeApi) menu.settings.api.clear(); // pilihan tersimpan gagal dipakai: kembali ke Bawaan
        if (std::find(menu.apis.begin(), menu.apis.end(), menu.settings.api) == menu.apis.end()) menu.settings.api.clear();
    }
    { std::vector<UIScreen> us; if (LoadScreens((g_assets / "UI" / "screens.dsui").string().c_str(), us)) menu.Merge(us); } // layar buatan di UI Editor
    menu.vars = &vars; // {variabel} di teks UI/HUD
    in.openUI = [&](const std::string& n) { menu.Open(n); }; // node Visual Script Open/Close UI Screen
    in.closeUI = [&]() { menu.Close(); };
    in.setHud = [&](const std::string& n, bool v) { menu.SetHud(n, v); };
    in.dialog = [&](const std::string& t, float s) { menu.Say(t, s); };
    in.objective = [&](const std::string& t) { menu.SetObjective(t); };
    auto applySettings = [&]() {
        SetVolume(menu.settings.volume);
        g_gfx.light = menu.settings.light; g_gfx.grass = menu.settings.grass; g_gfx.brightness = menu.settings.brightness;
        SDL_SetRenderVSync(ren, menu.settings.vsync ? 1 : 0);
        videoDirty = true; // diterapkan setelah tombol mouse dilepas
    };
    {   // daftar resolusi dari monitor tempat jendela berada
        int n = 0; SDL_DisplayMode** modes = SDL_GetFullscreenDisplayModes(SDL_GetDisplayForWindow(win), &n);
        std::vector<std::pair<int, int>> rs;
        for (int i = 0; modes && i < n; i++) if (modes[i]->w >= 640 && modes[i]->h >= 360) rs.push_back({modes[i]->w, modes[i]->h});
        SDL_free(modes);
        std::sort(rs.begin(), rs.end()); rs.erase(std::unique(rs.begin(), rs.end()), rs.end());
        if (!rs.empty()) menu.resolutions = rs;
    }
    auto applyVideo = [&]() {
        const GameSettings& g = menu.settings;
        if (!videoDirty || (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK)) return;
        videoDirty = false;
        if (g.fullscreen == appliedFs && g.exclusive == appliedEx && g.resW == appliedW && g.resH == appliedH) return;
        appliedFs = g.fullscreen; appliedEx = g.exclusive; appliedW = g.resW; appliedH = g.resH;
        if (g.fullscreen) {
            SDL_DisplayMode mode; const SDL_DisplayMode* use = nullptr;
            if (g.exclusive) {
                const SDL_DisplayID d = SDL_GetDisplayForWindow(win);
                const SDL_DisplayMode* desk = SDL_GetDesktopDisplayMode(d);
                const int w = g.resW > 0 ? g.resW : desk ? desk->w : 1280, h = g.resH > 0 ? g.resH : desk ? desk->h : 720;
                if (SDL_GetClosestFullscreenDisplayMode(d, w, h, 0.f, false, &mode)) use = &mode;
            }
            SDL_SetWindowFullscreenMode(win, use); // null = borderless
            SDL_SetWindowFullscreen(win, true);
        } else {
            SDL_SetWindowFullscreen(win, false);
            if (g.resW > 0 && g.resH > 0) SDL_SetWindowSize(win, g.resW, g.resH);
        }
    };
    applySettings();
    auto restartGame = [&]() { // muat ulang scene awal; variabel dikosongkan lewat justStarted
        std::vector<Obj> fresh;
        if (LoadScene(curScenePath.string().c_str(), fresh)) objs = std::move(fresh);
        detectMode(); pendingScene.clear(); carryStart = false;
        phys.Reset(); hit.assign(objs.size(), 0); first = true; fingers.clear(); menu.ShowAllHud(); fx = CamFx{};
    };
    Uint64 last = SDL_GetTicks();
    size_t logged = 0;
    std::vector<ScreenTri> tris; std::vector<SDL_Vertex> verts;

    auto frame = [&]() {
        UIEvents uev; int w = 0, h = 0, ww = 1, wh = 1; float mdx = 0.f, mdy = 0.f; // gerakan mouse frame ini
        SDL_GetCurrentRenderOutputSize(ren, &w, &h); SDL_GetWindowSize(win, &ww, &wh); ww = std::max(ww, 1); wh = std::max(wh, 1);
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (!menu.Active() && touchAvail && menu.settings.showTouch) { // ketuk tombol jeda
                float px = -1, py = -1; bool tap = false;
                if (e.type == SDL_EVENT_FINGER_DOWN) { px = e.tfinger.x * (float)w; py = e.tfinger.y * (float)h; tap = true; }
                else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT && e.button.which != SDL_TOUCH_MOUSEID) { px = e.button.x / (float)ww * (float)w; py = e.button.y / (float)wh * (float)h; tap = true; }
                if (tap && InRect(PauseBtn((float)w, (float)h), px, py)) { menu.Toggle(uev); continue; }
            }
            if (e.type == SDL_EVENT_QUIT) running = false;
            else if (e.type == SDL_EVENT_DID_ENTER_BACKGROUND) { if (!menu.Active()) menu.Toggle(uev); } // app ke latar (Android/iOS): jeda game
            else if (e.type == SDL_EVENT_KEY_DOWN) {
                SDL_Scancode sc = e.key.scancode;
                if (sc == SDL_SCANCODE_ESCAPE || sc == SDL_SCANCODE_AC_BACK) { if (!e.key.repeat) menu.Toggle(uev); }
                else if (menu.Active()) {
                    if (sc == SDL_SCANCODE_UP || sc == SDL_SCANCODE_W) menu.Nav(-1);
                    else if (sc == SDL_SCANCODE_DOWN || sc == SDL_SCANCODE_S) menu.Nav(1);
                    else if (sc == SDL_SCANCODE_LEFT || sc == SDL_SCANCODE_A) menu.Adjust(-1, uev);
                    else if (sc == SDL_SCANCODE_RIGHT || sc == SDL_SCANCODE_D) menu.Adjust(1, uev);
                    else if (!e.key.repeat && (sc == SDL_SCANCODE_RETURN || sc == SDL_SCANCODE_KP_ENTER || sc == SDL_SCANCODE_SPACE)) menu.Confirm(uev);
                }
            }
            else if (e.type == SDL_EVENT_FINGER_DOWN || e.type == SDL_EVENT_FINGER_MOTION) {
                fingers[e.tfinger.fingerID] = TouchPoint{e.tfinger.x, e.tfinger.y}; // 0..1
                if (haveLook && !fingers.count(lookId)) haveLook = false; // fingers dikosongkan (ganti scene/muat save)
                const bool canLook = touchAvail && menu.settings.showTouch && !menu.Active();
                if (e.type == SDL_EVENT_FINGER_DOWN) {
                    if (canLook && !haveLook && !OnTouchControl(st.touch, e.tfinger.x * (float)w, e.tfinger.y * (float)h, (float)w, (float)h)) { haveLook = true; lookId = e.tfinger.fingerID; }
                } else if (canLook && haveLook && e.tfinger.fingerID == lookId) { // dx/dy dinormalisasi 0..1 terhadap jendela
                    const float sc = 1280.f / (float)std::max(std::max(w, h), 1) * kTouchLookSens;
                    mdx += e.tfinger.dx * (float)w * sc; mdy += e.tfinger.dy * (float)h * sc;
                }
            }
            else if (e.type == SDL_EVENT_FINGER_UP || e.type == SDL_EVENT_FINGER_CANCELED) { fingers.erase(e.tfinger.fingerID); if (haveLook && e.tfinger.fingerID == lookId) haveLook = false; }
            else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT && e.button.which != SDL_TOUCH_MOUSEID) { mouseDown = true; mouseX = e.button.x; mouseY = e.button.y; }
            else if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == SDL_BUTTON_LEFT) mouseDown = false;
            else if (e.type == SDL_EVENT_MOUSE_MOTION && e.motion.which != SDL_TOUCH_MOUSEID) { mouseX = e.motion.x; mouseY = e.motion.y; mdx += e.motion.xrel; mdy += e.motion.yrel; }
        }
        Uint64 now = SDL_GetTicks();
        float dt = (float)(now - last) / 1000.f; last = now;
        if (dt > 0.1f) dt = 0.1f;
        const bool touchUI = touchAvail && menu.settings.showTouch;
        if (menu.Active()) { // pointer untuk menu: jari pertama bila ada, selain itu mouse
            float px = mouseX / (float)ww * (float)w, py = mouseY / (float)wh * (float)h; bool dn = mouseDown;
            if (!fingers.empty()) { px = fingers.begin()->second.x * (float)w; py = fingers.begin()->second.y * (float)h; dn = true; }
            menu.Pointer(px, py, dn, (float)w, (float)h, uev);
        }
        if (uev.changed) { applySettings(); settingsDirty = true; }
        applyVideo();
        UpdateVoices(objs);
        if (uev.restart) restartGame();
        if (uev.quit) running = false;
        if (!uev.loadScene.empty() && pendingScene.empty()) pendingScene = uev.loadScene;
        if (uev.saveSlot) pendSave = uev.saveSlot;
        if (uev.loadSlot) pendLoad = uev.loadSlot;
        if (pendSave) { // Save Game
            int sl = pendSave; pendSave = 0; SaveData sd; std::error_code rec;
            CaptureSave(objs, vars, fs::relative(curScenePath, root, rec).generic_string(), sd);
            menu.Export(sd.ui.dialog, sd.ui.dialogLeft, sd.ui.objective, sd.ui.hiddenHud); // dialog, tujuan, HUD tersembunyi
            if (!WriteSave(SaveSlotPath(root, sl), sd)) fprintf(stderr, "DSPlayer: gagal menyimpan slot %d\n", sl);
        }
        if (pendLoad) { // Load Game: muat scene tersimpan + keadaan, tanpa On Start
            int sl = pendLoad; pendLoad = 0; SaveData sd; std::vector<Obj> nx; std::string abs;
            if (!ReadSave(SaveSlotPath(root, sl), sd)) fprintf(stderr, "DSPlayer: slot %d kosong atau rusak\n", sl);
            else if ((abs = ResolveAsset(root, sd.scene)).empty() || fs::path(abs).extension() != ".dsscene" || !LoadScene(abs.c_str(), nx)) fprintf(stderr, "DSPlayer: scene tersimpan tidak ditemukan: %s\n", sd.scene.c_str());
            else {
                ApplySave(sd, nx, vars); objs = std::move(nx); curScenePath = abs; detectMode(); pendingScene.clear();
                phys.Reset(); hit.assign(objs.size(), 0); fingers.clear(); menu.Close(); menu.ShowAllHud(); first = false; carryStart = false; fx = CamFx{};
                menu.Import(sd.ui.dialog, sd.ui.dialogLeft, sd.ui.objective, sd.ui.hiddenHud);
            }
        }
        if (!pendingScene.empty()) { // node Load Scene / tombol UI "scene:"
            std::string rel = pendingScene; pendingScene.clear();
            std::string abs = ResolveAsset(root, rel); std::vector<Obj> nx;
            if (!abs.empty() && fs::path(abs).extension() == ".dsscene" && LoadScene(abs.c_str(), nx)) {
                objs = std::move(nx); curScenePath = abs; detectMode();
                phys.Reset(); hit.assign(objs.size(), 0); fingers.clear(); menu.Close(); menu.ShowAllHud(); first = true; carryStart = true;
            } else fprintf(stderr, "DSPlayer: Load Scene gagal, scene tidak ditemukan: %s\n", rel.c_str());
        }
        if (!menu.Active() && settingsDirty) { SaveSettings(settingsPath.c_str(), menu.settings); settingsDirty = false; }
        bool tdown[5] = {}; std::vector<TouchState> tstates;
        if (touchUI) {
            std::vector<TouchPoint> pts;
            for (auto& kv : fingers) { if (haveLook && kv.first == lookId) continue; pts.push_back(TouchPoint{kv.second.x * (float)w, kv.second.y * (float)h}); } // jari pemutar kamera tidak menekan tombol
            if (mouseDown) pts.push_back(TouchPoint{mouseX / (float)std::max(ww, 1) * (float)w, mouseY / (float)std::max(wh, 1) * (float)h});
            EvalTouch(st.touch, (float)w, (float)h, pts, tdown, &tstates);
        }
        const bool* ks = SDL_GetKeyboardState(nullptr);
        const SDL_MouseButtonFlags mb = SDL_GetMouseState(nullptr, nullptr);
#ifdef DS_MOBILE
        const bool capWant = false; // layar sentuh: tidak ada kursor untuk ditangkap
#else
        const bool capWant = !menu.Active() && WantsMouseCapture(objs); // MouseLook mode 0: tangkap kursor
#endif
        if (capWant != mouseCaptured) { SDL_SetWindowRelativeMouseMode(win, capWant); mouseCaptured = capWant; }
        if (haveLook && !fingers.count(lookId)) haveLook = false;
        in.lookTouch = haveLook && touchUI && !menu.Active(); // MouseLook mode "klik kanan" ikut berputar saat jari menggeser
        in.mouseDX = menu.Active() ? 0.f : std::max(-300.f, std::min(300.f, mdx)); in.mouseDY = menu.Active() ? 0.f : std::max(-300.f, std::min(300.f, mdy));
        for (int k = 0; k < kKeyCount; k++) {
            bool kd = k >= kKeyboardCount ? (mb & SDL_BUTTON_MASK(k == 46 ? SDL_BUTTON_LEFT : k == 47 ? SDL_BUTTON_RIGHT : SDL_BUTTON_MIDDLE)) != 0 : ks[KeyScancode(k)];
            in.down[k] = kd || (k < 5 && tdown[k]); in.pressed[k] = in.down[k] && !prevDown[k]; prevDown[k] = in.down[k]; }
        if (!menu.Active()) { menu.Tick(dt); in.keepVars = carryStart; SimStep(objs, phys, hit, dt, first, in); first = false; carryStart = false; } // menu terbuka = game dijeda

        RenderFromCamera(objs, (float)w, (float)h, ortho, [](const std::string& m) { return GetMesh(m); }, tris);
        { float sox = 0.f, soy = 0.f; FxShakeOffset(fx, (float)w, (float)h, sox, soy); ShiftTris(tris, sox, soy); } // goyang layar
        const Uint8 sky = (Uint8)(71.f * SceneAmbient(objs));
        SDL_SetRenderDrawColor(ren, sky, sky, sky, 255);
        SDL_RenderClear(ren);
        verts.clear(); SDL_Texture* batchTex = nullptr;
        auto flush = [&]() { if (!verts.empty()) SDL_RenderGeometry(ren, batchTex, verts.data(), (int)verts.size(), nullptr, 0); verts.clear(); };
        for (const ScreenTri& t : tris) {
            SDL_Texture* tx = (t.spr && t.obj >= 0 && t.obj < (int)objs.size() && !objs[t.obj].sprite.empty()) ? GetTexture(ren, objs[t.obj].sprite) : nullptr;
            if (tx != batchTex) { flush(); batchTex = tx; }
            for (int k = 0; k < 3; k++) {
                SDL_Vertex v;
                v.position = SDL_FPoint{t.x[k], t.y[k]};
                v.color = (tx && !t.shaded) ? SDL_FColor{0.9f, 0.9f, 0.9f, 1.f} : SDL_FColor{t.r / 255.f, t.g / 255.f, t.b / 255.f, 1.f};
                v.tex_coord = tx ? SDL_FPoint{t.u[k], t.v[k]} : SDL_FPoint{0.f, 0.f};
                verts.push_back(v);
            }
        }
        flush();
        if (touchUI) DrawTouch(ren, st.touch, tstates);
        { std::vector<UIDraw> hd; menu.LayoutHud((float)w, (float)h, hd); if (hd.size() > 1) DrawMenu(ren, hd); } // HUD (layar bertanda hud)
        { FxLayer L; if (FxFlashLayer(fx, L)) FillLayer(ren, (float)w, (float)h, L); if (FxFadeLayer(fx, L)) FillLayer(ren, (float)w, (float)h, L); } // kilat lalu fade, di atas HUD
        if (menu.Active()) { std::vector<UIDraw> ud; menu.Layout((float)w, (float)h, ud); DrawMenu(ren, ud); }
        else if (touchUI) DrawPauseBtn(ren, (float)w, (float)h);
        SDL_RenderPresent(ren);

        std::vector<std::string> lg = LogSnapshot(); // teruskan log engine (mis. node Log, gagal muat aset) ke stderr
        for (; logged < lg.size(); logged++) fprintf(stderr, "%s\n", lg[logged].c_str());
    };
#ifdef __EMSCRIPTEN__
    std::function<void()> frameFn = frame; // browser tidak boleh diblokir: satu frame per requestAnimationFrame
    emscripten_set_main_loop_arg([](void* a) { (*(std::function<void()>*)a)(); }, &frameFn, 0, 1);
#else
    while (running) frame();
#endif
    if (settingsDirty) SaveSettings(settingsPath.c_str(), menu.settings);
    ShutdownAudio();
    for (auto& kv : g_tex) if (kv.second) SDL_DestroyTexture(kv.second);
    SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); SDL_Quit();
    return 0;
}
