// Satu langkah simulasi game (dipakai bersama oleh editor saat Play dan oleh player): Visual Script, komponen
// Spin/Move/Bounce/Gravity, lalu fisika (Collider + Rigidbody). Tanpa dependensi SDL/ImGui.
#pragma once
#include "types.h"
#include "script.h"
#include "physics.h"
#include <vector>

// true bila ada objek aktif dengan MouseLook mode 0 (game build menangkap kursor).
bool WantsMouseCapture(const std::vector<Obj>& objs);

// hit = objek yang mulai bersentuhan pada langkah sebelumnya (memicu On Collision); diperbarui oleh langkah fisika ini.
void SimStep(std::vector<Obj>& objs, Physics& phys, std::vector<char>& hit, float dt, bool justStarted, const ScriptInput& in);

// Sudut kamera (derajat) agar objek di `from` menghadap `to`, sesuai urutan rotasi engine: rot X = pitch (positif = melihat ke bawah, dibatasi +-89), rot Y = yaw.
// false bila kedua titik berhimpit (sudut tidak berubah).
bool LookAngles(V3 from, V3 to, float& pitch, float& yaw);
