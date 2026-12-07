// Render Game view dari sudut pandang Camera. Murni perhitungan (tanpa SDL/ImGui): hasilnya daftar segitiga layar
// yang sudah diurut jauh -> dekat (painter's algorithm), tinggal digambar oleh editor/player.
#pragma once
#include "types.h"
#include "obj.h"
#include <functional>
#include <string>
#include <vector>

// spr = segitiga milik quad sprite; u/v = koordinat tekstur (0..1) untuk segitiga itu.
// shaded = segitiga bertekstur yang tetap diberi shading (mesh); sprite bertekstur digambar tanpa shading.
struct ScreenTri { float x[3], y[3]; float z; unsigned char r, g, b; int obj; bool spr = false; bool shaded = false; float u[3] = {0, 0, 0}, v[3] = {0, 0, 0}; };
using MeshLookup = std::function<const Mesh*(const std::string&)>;

// Titik layar (0,0 = kiri atas area w x h) dari titik dunia untuk Camera cam. ortho = proyeksi 2D (ukuran vertikal 10 unit).
bool CameraProject(const Obj& cam, V3 p, float w, float h, bool ortho, float& sx, float& sy, float& depth);
// Cahaya sekitar 0..1 dari komponen Darkness aktif (1 bila tidak ada); dipakai juga untuk warna latar.
float SceneAmbient(const std::vector<Obj>& objs);
// Pengaturan grafis pemain (0..1). Nilai 0.5 = bawaan.
struct GfxOptions { float light = 0.5f, grass = 1.f, brightness = 0.5f; };
inline GfxOptions g_gfx;
// Volume 0..1 sebuah SoundLoop menurut jarak ke pendengar.
float LoopGain(const Obj& src, const Comp& c, const float* listener);
// Pakai Camera aktif pertama. false bila tidak ada Camera aktif (out dikosongkan).
bool RenderFromCamera(const std::vector<Obj>& objs, float w, float h, bool ortho, const MeshLookup& meshOf, std::vector<ScreenTri>& out);
