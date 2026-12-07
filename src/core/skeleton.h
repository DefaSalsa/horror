// Animasi skeleton (rig + skinning): pemuat glTF 2.0 (.glb / .gltf), pengambilan sampel klip animasi, dan palet tulang.
// Murni perhitungan (tanpa SDL/ImGui) supaya bisa di-test. Data disusun siap diunggah ke GPU:
//   - vertex: pos(3) uv(2) joints(4 x uint16) weights(4 x float), index 32-bit
//   - palet tulang: jointCount matriks 4x4 kolom-mayor (float[16]) per pose, sudah termasuk normalisasi ukuran model.
// Vertex shader cukup menghitung  pos' = sum_i weights[i] * palette[joints[i]] * pos.  SkinPose() di bawah adalah
// implementasi CPU dari rumus yang sama (jalur cadangan renderer CPU dan acuan test untuk shader GPU).
#pragma once
#include "obj.h"
#include "types.h"
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

struct Mat4 { float m[16]; }; // kolom-mayor: elemen (baris r, kolom c) = m[c * 4 + r]
Mat4 M4Identity();
Mat4 M4Mul(const Mat4& a, const Mat4& b); // a * b (b diterapkan lebih dulu)
Mat4 M4FromTRS(const float t[3], const float q[4], const float s[3]); // q = (x, y, z, w)
bool M4Inverse(const Mat4& a, Mat4& out); // false bila singular
V3 M4Point(const Mat4& a, V3 p);

constexpr int kMaxSkinJoints = 128; // batas tulang per model (palet muat di satu uniform buffer GPU, 128 x 64 B = 8 KB)

struct SkelNode { std::string name; int parent = -1; float t[3] = {0, 0, 0}, q[4] = {0, 0, 0, 1}, s[3] = {1, 1, 1}; };
// path: 0 translasi, 1 rotasi, 2 skala. vals = 3 (T/S) atau 4 (R) angka per kunci. step = tanpa interpolasi.
struct AnimChannel { int node = -1; int path = 0; bool step = false; std::vector<float> times, vals; };
struct AnimClip { std::string name; float duration = 0.f; std::vector<AnimChannel> ch; };

struct SkinnedModel {
    std::vector<V3> pos;              // pose bind, sudah dicerminkan ke sistem koordinat engine (x dibalik)
    std::vector<float> uv;            // 2 per vertex, v bergaya OBJ (0 = bawah) seperti Mesh
    std::vector<uint16_t> joints;     // 4 per vertex: indeks ke jointNode / palet
    std::vector<float> weights;       // 4 per vertex, jumlah 1
    std::vector<int> idx;             // 3 per segitiga
    std::vector<SkelNode> nodes;
    std::vector<int> jointNode;       // tulang -> indeks node
    std::vector<Mat4> invBind;        // sejajar dengan jointNode
    std::vector<AnimClip> clips;
    int meshNode = -1;                // node yang membawa mesh (transformnya dibatalkan, sesuai spesifikasi glTF)
    Mat4 norm = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}}; // pusatkan di titik asal + sisi terpanjang = 1 unit (seperti NormalizeMesh)
    int jointCount() const { return (int)jointNode.size(); }
    int vertCount() const { return (int)pos.size(); }
};

// Resolver untuk buffer eksternal (.gltf dengan "uri" file); data: URI (base64) ditangani sendiri.
using BufferResolver = std::function<bool(const std::string& uri, std::vector<uint8_t>& out)>;
// Membaca .glb atau .gltf dari memori. Hanya skin pertama yang dipakai; semua mesh yang memakainya digabung.
// Material/tekstur glTF diabaikan: pakai Obj.sprite. Tidak didukung: sparse accessor, morph target.
bool ParseGLTF(const uint8_t* data, size_t size, const BufferResolver& ext, SkinnedModel& out, std::string* err = nullptr);
bool LoadSkinnedFile(const char* path, SkinnedModel& out, std::string* err = nullptr);

// Palet tulang pada waktu t (detik) untuk klip `clip` (di luar jangkauan = pose istirahat node). loop: berulang atau berhenti di akhir.
void SkinPalette(const SkinnedModel& m, int clip, float t, bool loop, std::vector<Mat4>& out);
// Skinning CPU: hasilkan Mesh (verts/idx/uv/uvIdx) dari palet. Mesh keluaran memakai ulang kapasitas yang ada.
void SkinPose(const SkinnedModel& m, const std::vector<Mat4>& palette, Mesh& out);

// Registri model skeleton per path aset relatif (diisi oleh LoadSkinnedAsset, dibaca renderer).
const SkinnedModel* FindSkinned(const std::string& rel);
bool IsSkinnedPath(const std::string& rel); // berakhiran .glb / .gltf (tanpa membedakan huruf besar/kecil)
// Muat model, daftarkan di registri dengan kunci `rel`, dan keluarkan pose bind sebagai Mesh biasa (sudah ternormalisasi).
bool LoadSkinnedAsset(const char* absPath, const std::string& rel, Mesh& bindMesh, std::string* err = nullptr);
void ClearSkinned();
