// Daftar font proyek: file .ttf/.otf di Assets/Fonts. Murni logika (tanpa SDL/ImGui), bisa di-test.
// Elemen UI menyimpan path relatif terhadap Assets (mis. "Fonts/Outfit-Bold.ttf"); kosong = font bawaan.
#pragma once
#include <filesystem>
#include <string>
#include <vector>

// Path relatif (terhadap assetsRoot, pemisah '/') semua .ttf/.otf di bawah Fonts/, terurut.
std::vector<std::string> ListFonts(const std::filesystem::path& assetsRoot);
// Nama tampil dari path: "Fonts/JetBrainsMono-Bold.ttf" -> "JetBrains Mono Bold".
std::string FontLabel(const std::string& rel);
// Teks UTF-8 -> kode karakter yang bisa digambar renderer TTF player (rentang 32..255, yaitu Latin dasar + Latin-1).
// Karakter di luar rentang jadi '?', karakter kontrol (<32, termasuk baris baru) dilewati, byte UTF-8 rusak jadi '?'.
std::vector<int> DecodeGlyphs(const std::string& utf8);
