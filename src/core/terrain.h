// Terrain (tanah berbukit) + rumput. Tanpa dependensi SDL/ImGui.
// Objek bertipe OT_TERRAIN: Scale X/Z = ukuran (unit), Scale Y = tinggi maksimum bukit. Mesh dibuat di ruang lokal ([-.5,.5] x [0,1] x [-.5,.5]).
// Komponen CK_Terrain: v[0] = jumlah bukit di sepanjang sisi, v[1] = seed, v[2] = pengulangan tekstur.
// Komponen CK_Grass:   v[0] = jumlah helai, v[1] = tinggi helai (unit dunia), v[2] = seed.
#pragma once
#include "types.h"
#include "obj.h"
#include <vector>

// Tinggi 0..1 di titik lokal (lx, lz dalam -0.5..0.5). Tanpa komponen CK_Terrain dipakai nilai bawaan.
float TerrainHeight01(const Obj& o, float lx, float lz);
// Tinggi permukaan dunia di (wx, wz); false bila di luar terrain (rotasi diabaikan).
bool TerrainWorldY(const Obj& o, float wx, float wz, float& y);
// Mesh terrain (di-cache; referensi berlaku sampai pemanggilan berikutnya yang mengganti isi cache).
const Mesh& TerrainMesh(const Obj& o);
// Segitiga rumput di ruang lokal terrain: 3 titik per segitiga; shade[i] = 0..1 variasi warna per segitiga. Kosong bila tanpa CK_Grass.
struct GrassData { std::vector<V3> pts; std::vector<float> shade; };
const GrassData& TerrainGrass(const Obj& o);
