// Teks TrueType untuk DSPlayer (hanya SDL3 + stb_truetype milik ImGui; bukan bagian inti, karena butuh SDL).
// Glyph Latin dasar + Latin-1 (32..255) dibakar ke satu atlas tekstur per (font, ukuran) lalu dicache.
#pragma once
#include <SDL3/SDL.h>
#include <filesystem>
#include <string>

// Menggambar teks rata tengah di (cx, cy) dengan tinggi baris px piksel. rel = path font relatif terhadap assetsRoot (mis. Fonts/Outfit-Bold.ttf).
// Mengembalikan false bila font tidak bisa dimuat/dibakar (pemanggil memakai font debug SDL); teks kosong = true tanpa menggambar.
bool TtfDrawCentered(SDL_Renderer* ren, const std::filesystem::path& assetsRoot, const std::string& rel, float px,
                     float cx, float cy, const std::string& text, Uint8 r, Uint8 g, Uint8 b);
