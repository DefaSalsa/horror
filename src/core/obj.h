// Parser model Wavefront OBJ: geometri (v, f) dan koordinat tekstur (vt). Normal/material diabaikan, shading flat.
#pragma once
#include "types.h"
#include <string>
#include <vector>

struct Mesh {
    std::vector<V3> verts;
    std::vector<int> idx; // 3 indeks per segitiga
    std::vector<float> uv;      // pasangan (u, v) dari baris 'vt' (v bergaya OBJ: 0 = bawah)
    std::vector<int> uvIdx;     // sejajar dengan idx: indeks pasangan uv, atau -1 bila segitiga tanpa UV
    bool hasUV(size_t k) const { return k + 2 < uvIdx.size() && uvIdx[k] >= 0 && uvIdx[k + 1] >= 0 && uvIdx[k + 2] >= 0; }
    int triCount() const { return (int)idx.size() / 3; }
};

// Poligon difan-triangulasi; indeks negatif (relatif) didukung. Face dengan indeks di luar jangkauan dilewati.
bool ParseOBJ(const std::string& text, Mesh& out, std::string* err = nullptr);
bool LoadOBJFile(const char* path, Mesh& out, std::string* err = nullptr);
// Pusatkan di titik asal dan skala agar sisi terpanjang = 1 unit (supaya Scale objek konsisten dengan Cube).
void NormalizeMesh(Mesh& m);

// Animasi urutan OBJ: path frame ke-n dari path frame 0. "monster_0.obj" -> "monster_3.obj"; tanpa akhiran _angka ("monster.obj") -> "monster_3.obj" (frame 0 tetap path aslinya).
std::string AnimFramePath(const std::string& base, int frame);
// Indeks frame untuk waktu t (detik): n frame, fps, loop (berulang) atau berhenti di frame terakhir. Selalu dalam 0..n-1.
int AnimFrameAt(float t, int n, float fps, bool loop);
