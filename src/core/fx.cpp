#include "fx.h"
#include <algorithm>
#include <cmath>

namespace {
float Clamp01(float v) { return std::isfinite(v) ? std::min(1.f, std::max(0.f, v)) : 0.f; }
void SetCol(unsigned char* c, int color) {
    if (color == FXC_RED) { c[0] = 200; c[1] = 0; c[2] = 0; }
    else if (color == FXC_BLACK) { c[0] = c[1] = c[2] = 0; }
    else { c[0] = c[1] = c[2] = 255; }
}
} // namespace

void FxStart(CamFx& fx, int kind, float dur, float amount, int color) {
    dur = std::isfinite(dur) ? std::min(60.f, std::max(0.f, dur)) : 0.f;
    amount = Clamp01(amount);
    if (kind == FX_SHAKE) { if (dur <= 0.f) return; fx.shakeLeft = fx.shakeDur = dur; fx.shakeAmp = amount; }
    else if (kind == FX_FLASH) { if (dur <= 0.f) return; fx.flashLeft = fx.flashDur = dur; fx.flashAmp = amount; SetCol(fx.flashCol, color); }
    else if (kind == FX_FADE_OUT || kind == FX_FADE_IN) {
        if (kind == FX_FADE_OUT) SetCol(fx.fadeCol, color);
        fx.fadeFrom = fx.fade; fx.fadeTo = kind == FX_FADE_OUT ? 1.f : 0.f; fx.fadeT = 0.f; fx.fadeDur = dur;
        if (dur <= 0.f) fx.fade = fx.fadeTo;
    }
}

void FxTick(CamFx& fx, float dt) {
    if (!(dt > 0.f)) return;
    fx.clock += dt;
    if (fx.shakeLeft > 0.f) fx.shakeLeft = std::max(0.f, fx.shakeLeft - dt);
    if (fx.flashLeft > 0.f) fx.flashLeft = std::max(0.f, fx.flashLeft - dt);
    if (fx.fadeDur > 0.f && fx.fadeT < fx.fadeDur) {
        fx.fadeT = std::min(fx.fadeDur, fx.fadeT + dt);
        const float f = fx.fadeT / fx.fadeDur;
        fx.fade = fx.fadeFrom + (fx.fadeTo - fx.fadeFrom) * f;
    }
}

void FxShakeOffset(const CamFx& fx, float w, float h, float& ox, float& oy) {
    ox = oy = 0.f;
    if (fx.shakeLeft <= 0.f || fx.shakeDur <= 0.f) return;
    const float k = fx.shakeLeft / fx.shakeDur;                       // meredam linear ke nol
    const float a = fx.shakeAmp * k * 0.04f * std::min(w, h);          // kekuatan penuh = 4% sisi pendek layar
    const float t = fx.clock;
    ox = a * (0.7f * sinf(t * 47.f) + 0.3f * sinf(t * 113.f + 1.7f));
    oy = a * (0.7f * cosf(t * 53.f + 0.6f) + 0.3f * sinf(t * 97.f + 4.1f));
}

bool FxFlashLayer(const CamFx& fx, FxLayer& out) {
    if (fx.flashLeft <= 0.f || fx.flashDur <= 0.f) return false;
    const float k = fx.flashLeft / fx.flashDur;
    const float a = Clamp01(fx.flashAmp * k * k);                      // memudar cepat di awal
    if (a <= 0.f) return false;
    out = {fx.flashCol[0], fx.flashCol[1], fx.flashCol[2], (unsigned char)(a * 255.f + 0.5f)};
    return true;
}

bool FxFadeLayer(const CamFx& fx, FxLayer& out) {
    const float a = Clamp01(fx.fade);
    if (a <= 0.f) return false;
    out = {fx.fadeCol[0], fx.fadeCol[1], fx.fadeCol[2], (unsigned char)(a * 255.f + 0.5f)};
    return true;
}

void ShiftTris(std::vector<ScreenTri>& tris, float ox, float oy) {
    if (ox == 0.f && oy == 0.f) return;
    for (ScreenTri& t : tris) for (int k = 0; k < 3; k++) { t.x[k] += ox; t.y[k] += oy; }
}
