#include "ttf_text.h"
#include "core/assets.h"
#include "core/fonts.h"
#include "core/log.h"
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "imstb_truetype.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <map>
#include <vector>

namespace {
struct Face { std::vector<unsigned char> data; bool ok = false; };
struct Atlas { SDL_Texture* tex = nullptr; int size = 0; std::vector<stbtt_bakedchar> cd; float asc = 0.f, desc = 0.f; bool ok = false; };
std::map<std::string, Face> g_faces;
std::map<std::string, Atlas> g_atlas; // kunci: path + "@" + ukuran bakar

Face& GetFace(const std::filesystem::path& root, const std::string& rel) {
    auto it = g_faces.find(rel); if (it != g_faces.end()) return it->second;
    Face& f = g_faces[rel];
    std::string abs = ResolveAsset(root, rel);
    if (abs.empty()) { Log("Font: path tidak valid: " + rel); return f; }
    std::ifstream in(abs, std::ios::binary);
    if (!in) { Log("Font tidak ditemukan: " + rel); return f; }
    f.data.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    stbtt_fontinfo info;
    if (f.data.size() < 12 || !stbtt_InitFont(&info, f.data.data(), 0)) { Log("Font gagal dibaca (.ttf/.otf): " + rel); f.data.clear(); return f; }
    f.ok = true; return f;
}

Atlas& GetAtlas(SDL_Renderer* ren, Face& face, const std::string& rel, int pxq) {
    const std::string key = rel + "@" + std::to_string(pxq);
    auto it = g_atlas.find(key); if (it != g_atlas.end()) return it->second;
    Atlas& a = g_atlas[key];
    stbtt_fontinfo info; if (!stbtt_InitFont(&info, face.data.data(), 0)) return a;
    int asc = 0, desc = 0, gap = 0; stbtt_GetFontVMetrics(&info, &asc, &desc, &gap);
    const float sc = stbtt_ScaleForPixelHeight(&info, (float)pxq);
    a.asc = (float)asc * sc; a.desc = (float)desc * sc;
    a.cd.assign(224, stbtt_bakedchar{});
    std::vector<unsigned char> bm;
    for (int W : {512, 1024, 2048}) {
        bm.assign((size_t)W * (size_t)W, 0);
        if (stbtt_BakeFontBitmap(face.data.data(), 0, (float)pxq, bm.data(), W, W, 32, 224, a.cd.data()) > 0) { a.size = W; break; }
    }
    if (!a.size) { Log("Font tidak muat di atlas: " + key); return a; }
    std::vector<unsigned char> rgba(bm.size() * 4);
    for (size_t i = 0; i < bm.size(); i++) { rgba[i * 4] = rgba[i * 4 + 1] = rgba[i * 4 + 2] = 255; rgba[i * 4 + 3] = bm[i]; }
    SDL_Surface* sf = SDL_CreateSurfaceFrom(a.size, a.size, SDL_PIXELFORMAT_RGBA32, rgba.data(), a.size * 4);
    if (sf) { a.tex = SDL_CreateTextureFromSurface(ren, sf); SDL_DestroySurface(sf); }
    if (!a.tex) { Log(std::string("Atlas font gagal dibuat: ") + SDL_GetError()); return a; }
    SDL_SetTextureBlendMode(a.tex, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(a.tex, SDL_SCALEMODE_LINEAR);
    a.ok = true; return a;
}
}

bool TtfDrawCentered(SDL_Renderer* ren, const std::filesystem::path& root, const std::string& rel, float px,
                     float cx, float cy, const std::string& text, Uint8 r, Uint8 g, Uint8 b) {
    if (rel.empty() || !(px > 0.f)) return false;
    Face& face = GetFace(root, rel); if (!face.ok) return false;
    const int pxq = std::clamp((int)std::lround(px / 4.f) * 4, 8, 128); // ukuran bakar dibulatkan; selisihnya diskalakan saat menggambar
    Atlas& a = GetAtlas(ren, face, rel, pxq); if (!a.ok) return false;
    const std::vector<int> gl = DecodeGlyphs(text); if (gl.empty()) return true;
    const float k = px / (float)pxq; float total = 0.f;
    for (int c : gl) total += a.cd[(size_t)(c - 32)].xadvance;
    const float x0 = cx - total * k * 0.5f, base = cy + (a.asc + a.desc) * 0.5f * k, W = (float)a.size;
    SDL_SetTextureColorMod(a.tex, r, g, b);
    float xx = 0.f;
    for (int c : gl) {
        float yy = 0.f; stbtt_aligned_quad q; stbtt_GetBakedQuad(a.cd.data(), a.size, a.size, c - 32, &xx, &yy, &q, 1);
        SDL_FRect src{q.s0 * W, q.t0 * W, (q.s1 - q.s0) * W, (q.t1 - q.t0) * W};
        SDL_FRect dst{x0 + q.x0 * k, base + q.y0 * k, (q.x1 - q.x0) * k, (q.y1 - q.y0) * k};
        if (src.w > 0.f && src.h > 0.f) SDL_RenderTexture(ren, a.tex, &src, &dst);
    }
    return true;
}
