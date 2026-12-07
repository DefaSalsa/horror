// Suara 3D: redaman jarak + panning kiri/kanan menurut arah sumber terhadap pendengar (Camera aktif).
// Murni perhitungan (tanpa SDL): DSPlayer memakainya saat mengisi aliran audio stereo.
#pragma once
#include "types.h"
#include <vector>

struct Pan { float l, r; float lp = 0.f, wet = 0.f; }; // lp = redaman nada tinggi 0..1 (teredam), wet = tingkat gema 0..1 // gain kanal kiri/kanan (sudah termasuk volume dan redaman jarak)

// Sumber di belakang pendengar: sedikit lebih pelan dan teredam (lp). Sumber jauh: gema (wet) lebih besar.
// listenerRot = rotasi Camera (derajat, urutan engine). radius <= 0 = bukan suara 3D: kedua kanal = volume.
// Redaman sama dengan LoopGain: (1 - jarak/radius)^2, nol di luar radius. Panning memakai hukum daya-konstan
// (tengah = -3 dB per kanal, geser penuh = satu kanal) dan mengecil menuju tengah bila sumber lebih dekat dari 1 unit.
Pan Spatialize(const float listenerPos[3], const float listenerRot[3], const float srcPos[3], float radius, float volume);

// Kalikan frame stereo interleaved dengan gain yang naik/turun linear dari `from` ke `to` sepanjang blok (hindari bunyi klik saat gain berubah).
void ApplyGainRamp(float* interleavedStereo, int frames, Pan from, Pan to);

// Oklusi: dinding (Cube aktif) yang dilewati garis pendengar -> sumber. gain = pengali volume, muffle = redaman nada tinggi 0..1.
struct Occl { float gain = 1.f, muffle = 0.f; int walls = 0; };
Occl AudioOcclusion(const std::vector<Obj>& objs, const float listener[3], const float src[3]);
// Bentuk data-oriented (POD, tanpa trigonometri per kueri): sumbu dunia tiap kotak dihitung SEKALI per frame lewat BuildOccluders,
// lalu dipakai untuk semua suara. Susunannya sama dengan yang dibutuhkan compute shader (SSBO of OccBox, float[15] per kotak).
struct OccBox { float c[3]; float ax[9]; float h[3]; }; // pusat, 3 sumbu dunia (baris per sumbu), setengah ukuran
void BuildOccluders(const std::vector<Obj>& objs, std::vector<OccBox>& out);
Occl AudioOcclusion(const std::vector<OccBox>& boxes, const float listener[3], const float src[3]);
// Banyak sumber sekaligus ke satu pendengar: out[i] untuk src[i*3..]. Hasil identik dengan memanggil AudioOcclusion per sumber.
void AudioOcclusionBatch(const std::vector<OccBox>& boxes, const float listener[3], const float* srcXYZ, int count, Occl* out);
Pan ApplyOcclusion(Pan p, const Occl& o);

// Efek per suara: low-pass satu kutub (lp) + gema umpan balik (wet). Satu VoiceFx per voice; Process mengubah buffer stereo interleaved di tempat.
struct VoiceFx { float y[2] = {0.f, 0.f}; std::vector<float> echo; int pos = 0; };
void ApplyVoiceFx(VoiceFx& fx, float* interleavedStereo, int frames, int sampleRate, const Pan& to);
