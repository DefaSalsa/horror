// Serialisasi scene (format teks). Format v2 diawali "DSSCENE|2"; nama objek di-escape.
// File lama (tanpa header, v1) tetap bisa dibuka.
#pragma once
#include "types.h"
#include <string>
#include <vector>

std::string SceneText(const std::vector<Obj>& objs);
bool SaveScene(const char* path, const std::vector<Obj>& objs);
bool ParseScene(const std::string& text, std::vector<Obj>& out); // false jika header versi tidak dikenal
bool LoadScene(const char* path, std::vector<Obj>& out);
