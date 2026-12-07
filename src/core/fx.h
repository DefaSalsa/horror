// Efek kamera untuk jumpscare/cutscene: goyang layar, kilat, fade, dan kunci input pemain.
// Murni logika (tanpa SDL/ImGui): player/editor memegang satu CamFx, SimStep memajukannya (ikut berhenti saat game dijeda),
// lalu penggambar tinggal menambahkan offset goyang ke segitiga dan menggambar lapisan kilat/fade di atas scene.
#pragma once
#include "render.h"
#include <vector>

enum { FX_SHAKE = 0, FX_FLASH = 1, FX_FADE_OUT = 2, FX_FADE_IN = 3 };
enum { FXC_WHITE = 0, FXC_RED = 1, FXC_BLACK = 2 };

struct CamFx {
    bool locked = false;                          // input pemain dikunci (Lock Input)
    float clock = 0.f;                            // waktu efek, sumber noise goyang
    float shakeLeft = 0.f, shakeDur = 0.f, shakeAmp = 0.f;
    float flashLeft = 0.f, flashDur = 0.f, flashAmp = 0.f; unsigned char flashCol[3] = {255, 255, 255};
    float fade = 0.f, fadeFrom = 0.f, fadeTo = 0.f, fadeT = 0.f, fadeDur = 0.f; unsigned char fadeCol[3] = {0, 0, 0}; // fade = kegelapan layar 0..1
};
struct FxLayer { unsigned char r, g, b, a; };

// kind: FX_*; dur detik; amount 0..1 (kekuatan goyang/kilat; diabaikan fade); color: FXC_* (fade masuk memakai warna fade terakhir).
void FxStart(CamFx& fx, int kind, float dur, float amount, int color);
void FxTick(CamFx& fx, float dt);
// Offset goyang dalam piksel untuk area w x h (0 bila tidak bergoyang).
void FxShakeOffset(const CamFx& fx, float w, float h, float& ox, float& oy);
// Lapisan layar penuh: kilat dan fade. false bila tidak terlihat (a == 0).
bool FxFlashLayer(const CamFx& fx, FxLayer& out);
bool FxFadeLayer(const CamFx& fx, FxLayer& out);
void ShiftTris(std::vector<ScreenTri>& tris, float ox, float oy);
