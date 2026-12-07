// Save/Load progres: scene yang sedang dimainkan, variabel Visual Script, dan keadaan objek (posisi/rotasi/skala/aktif).
// Format teks "DSSAVE|2" ("DSSAVE|1" lama tetap terbaca); satu slot = satu file saves/slot<N>.dssave di folder proyek. Tanpa dependensi SDL/ImGui.
#pragma once
#include "types.h"
#include <filesystem>
#include <map>
#include <string>
#include <vector>

// dark* = progres komponen Darkness (siang -> malam bertahap) pada objek ini: cahaya sekarang, detik berjalan, cahaya awal transisi. hasDark false bila objek tidak punya Darkness.
struct SaveObj { std::string name; bool active = true; float pos[3] = {0, 0, 0}, rot[3] = {0, 0, 0}, scl[3] = {1, 1, 1}; bool hasDark = false; float darkNow = 0, darkElapsed = 0, darkStart = 0; };
// Keadaan layar: dialog yang sedang tampil (+ sisa detik), tujuan (Objective), dan layar HUD yang sedang disembunyikan. Diisi pemanggil dari UIMenu::Export dan dikembalikan lewat UIMenu::Import.
struct SaveUi { std::string dialog; float dialogLeft = 0; std::string objective; std::vector<std::string> hiddenHud; };
struct SaveData { std::string scene; std::map<std::string, float> vars; std::vector<SaveObj> objs; SaveUi ui; }; // scene = path relatif terhadap folder proyek

constexpr int kSaveSlots = 9;
// root / "saves" / "slot<N>.dssave"; N di-clamp ke 1..9.
std::filesystem::path SaveSlotPath(const std::filesystem::path& root, int slot);

void CaptureSave(const std::vector<Obj>& objs, const std::map<std::string, float>& vars, const std::string& scene, SaveData& out);
// Terapkan ke scene yang SUDAH dimuat: objek dicocokkan menurut nama (urutan kemunculan untuk nama kembar); objek yang tidak ada diabaikan.
// vars diganti seluruhnya dengan isi save.
void ApplySave(const SaveData& s, std::vector<Obj>& objs, std::map<std::string, float>& vars);

std::string SaveText(const SaveData& s);
bool ParseSave(const std::string& text, SaveData& out); // false bila header tidak dikenal; baris rusak dilewati
bool WriteSave(const std::filesystem::path& file, const SaveData& s); // tulis ke file sementara lalu rename (tidak merusak save lama bila gagal)
bool ReadSave(const std::filesystem::path& file, SaveData& out);      // false bila file tidak ada/rusak
