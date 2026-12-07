// Utilitas aset proyek: daftar file per ekstensi dan resolusi path relatif yang aman.
#pragma once
#include <filesystem>
#include <initializer_list>
#include <string>
#include <vector>

// Path relatif (pemisah '/') semua file di bawah root dengan ekstensi cocok (tanpa membedakan huruf besar/kecil), terurut.
std::vector<std::string> ListAssets(const std::filesystem::path& root, std::initializer_list<const char*> exts);
// root / rel; string kosong bila rel kosong, absolut, atau mencoba keluar dari root (".." atau ".").
std::string ResolveAsset(const std::filesystem::path& root, const std::string& rel);
