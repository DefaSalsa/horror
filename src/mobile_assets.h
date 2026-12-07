// Android/iOS: menyiapkan folder proyek yang bisa ditulis untuk DSPlayer (save, player_settings.txt) dengan menyalin
// Assets/ dan project.dsproj dari paket app. Daftar file ada di Assets/index.txt (dibuat CI untuk Android).
#pragma once
#include <filesystem>

// Mengembalikan folder proyek (berisi project.dsproj + Assets/), atau path kosong bila gagal.
// Penyalinan diulang otomatis bila isi paket berubah (stempel dari index.txt + project.dsproj), save dan pengaturan pemain tidak disentuh.
std::filesystem::path PrepareMobileProjectRoot();
