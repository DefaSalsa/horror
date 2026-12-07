// Tipe data inti engine (tanpa dependensi SDL/ImGui supaya bisa di-test).
#pragma once
#include <cmath>
#include <string>
#include <vector>

struct V3 { float x, y, z; };
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline V3 norm(V3 a) { float l = sqrtf(dot3(a, a)); return l > 1e-6f ? a * (1.f / l) : V3{0, 0, 1}; }
inline V3 rotXYZ(V3 v, const float r[3]) { // derajat; urutan Z, X, Y (seperti Unity)
    float rx = r[0] * 0.0174533f, ry = r[1] * 0.0174533f, rz = r[2] * 0.0174533f, c, s;
    c = cosf(rz); s = sinf(rz); v = {v.x * c - v.y * s, v.x * s + v.y * c, v.z};
    c = cosf(rx); s = sinf(rx); v = {v.x, v.y * c - v.z * s, v.y * s + v.z * c};
    c = cosf(ry); s = sinf(ry); v = {v.x * c + v.z * s, v.y, -v.x * s + v.z * c};
    return v;
}

// Jenis komponen (Comp.kind). v[] = parameter yang disimpan di scene, st[] = state runtime (tidak disimpan).
enum CompKind { CK_Spin = 0, CK_Move = 1, CK_Bounce = 2, CK_Gravity = 3, CK_Collider = 4, CK_Rigidbody = 5, CK_Terrain = 6, CK_Grass = 7, CK_MouseLook = 8, CK_Darkness = 9, CK_Flashlight = 10, CK_SoundLoop = 11, CK_SunShadow = 12, CK_MeshAnim = 13, CK_SkelAnim = 14, CK_Count = 15 };
// MeshAnim (objek Mesh): animasi urutan model OBJ (monster berjalan). Obj.mesh = frame 0, mis. Models/monster_0.obj; frame lain monster_1.obj, monster_2.obj, ... (lihat AnimFramePath). v[0] jumlah frame, v[1] frame per detik, v[2] 1 = berulang, 0 = berhenti di frame terakhir. st[0] = waktu berjalan.
// SkelAnim (objek Mesh dengan model .glb/.gltf berskeleton; lihat core/skeleton.h): v[0] nomor klip animasi (0 = pertama), v[1] kecepatan (1 = normal, 0 = jeda), v[2] 1 = berulang, 0 = berhenti di akhir. st[0] = waktu klip. Skinning dihitung dari palet tulang; data vertex/palet sudah berbentuk siap-GPU.
// SoundLoop: ulangi Obj.sound; v[0] radius (0 = terdengar di mana saja), v[1] volume. SunShadow: Cube menghalangi cahaya Light.
// Darkness: v[0] cahaya sekitar (0 gelap total, 1 siang). Flashlight (dari Camera): v[0] jangkauan, v[1] setengah sudut (derajat), v[2] intensitas.
// MouseLook (pasang di Camera): v[0] sensitivitas (derajat per piksel), v[1] balik sumbu Y (0/1), v[2] mode: 0 selalu aktif (kursor ditangkap di game build), 1 hanya saat tombol mouse kanan ditahan. Memutar rot Y (yaw) dan rot X (pitch, dibatasi +-89).
// Collider:  v[0] bentuk (0 Box, 1 Sphere/Lingkaran), v[1] isTrigger (0/1). Ukuran = Scale objek (1 unit = 1 skala).
// Rigidbody: v[0] skala gravitasi, v[1] pantulan 0..1, v[2] kinematic (1 = tidak digerakkan fisika). st[0..2] = kecepatan.
// Event Visual Script (VNode.kind): 0 On Start, 1 Every Frame, 2 On Key, 3 On Collision. Aksi: 10 Move, 11 Rotate, 12 Set Position, 13 Log, 14 Play Sound.
enum { NODE_ON_COLLISION = 3, NODE_PLAY_SOUND = 14, NODE_SET_SCALE = 15, NODE_SET_ROTATION = 16, NODE_SET_VAR = 17, NODE_ADD_VAR = 18, NODE_IF = 19, NODE_JUMP = 20, NODE_UI_OPEN = 21, NODE_UI_CLOSE = 22, NODE_UI_HUD = 23, NODE_LOAD_SCENE = 24, NODE_SAVE_GAME = 25, NODE_LOAD_GAME = 26, NODE_WAIT = 27, NODE_SET_ACTIVE = 28, NODE_DIALOG = 29, NODE_OBJECTIVE = 30, NODE_GLIDE = 31 };
// 31 Glide To: pindah mulus ke posisi+rotasi objek bernama text selama v[0] detik.
// 29 Dialog: tampilkan text selama v[0] detik. 30 Objective: tampilkan text sebagai tujuan (kosong = hapus).
// 27 Wait: tunggu v[0] detik (waktu game; berhenti saat game dijeda/layar UI terbuka), lalu lanjut ke node berikutnya sebagai kejadian baru. Mulai menunggu saat rantai pertama kali sampai di sini; selama menunggu, kejadian yang sampai lagi diabaikan. Di bawah Every Frame ia jadi pengulang berkala. v[0] <= 0 = langsung lanjut. Timer direset saat Play/scene dimulai (VNode.st).
// 28 Set Active: text = nama objek (semua objek bernama itu; kosong = objek ini sendiri), v[0] != 0 nyalakan, 0 matikan. Objek mati tidak digambar, tidak bertabrakan, dan skripnya berhenti; objek yang dinyalakan tidak menjalankan On Start lagi. Mematikan diri sendiri menghentikan sisa rantai.
// 25 Save Game / 26 Load Game: simpan/muat progres ke slot v[0] (1..9; lihat core/save.h). Hanya sekali per kejadian (seperti Open UI). Load Game memuat scene tersimpan, mengembalikan variabel + posisi/rotasi/skala/aktif objek, TANPA menjalankan On Start.
// Move (10): VNode.key = arah: 0 dunia (bawaan), 1 relatif arah hadap (yaw) Camera aktif, 2 relatif rotasi Y objek itu sendiri. Z = maju, X = kanan.
// 24 Load Scene: pindah ke scene lain (text = path relatif terhadap folder proyek, mis. "Assets/Scenes/Game.dsscene"). Variabel tetap terbawa; objek, fisika, dan event On Start dimulai ulang di scene baru. Boleh di Every Frame (hanya permintaan pertama yang dipakai).
// 23 Show/Hide HUD: text = nama layar HUD, v[0] != 0 tampilkan, 0 sembunyikan (berlaku sampai diubah lagi; Mulai Ulang menampilkan semuanya).
// 21 Open UI Screen: buka layar UI bernama text (mis. "gameover", "pause"); game dijeda selama layar terbuka. 22 Close UI Screen: tutup semua layar UI (game lanjut). Keduanya hanya sekali per kejadian.
// 20 Jump: beri kecepatan ke atas v[0] pada Rigidbody objek ini; hanya bila menapak (Rigidbody menyentuh sesuatu di bawahnya) kecuali v[1] != 0 (boleh di udara).
// Variabel (global, angka, awal 0, direset saat Play dimulai): 17 Set Variable (text = nama, v[0] = nilai), 18 Add Variable (tambah v[0]; hanya sekali per kejadian, tidak jalan di Every Frame).
// 19 If: bandingkan sumber dengan v[0]. Sumber v[1]: 0 variabel (text), 1/2/3 posisi X/Y/Z. Operator key: 0 ==, 1 !=, 2 <, 3 <=, 4 >, 5 >=.
// Benar -> lanjut ke next; salah -> next2 (-1 = berhenti). Pesan Log boleh memuat {nama} untuk menyisipkan nilai variabel.
// Play Sound (14): v[0] > 0 = suara 3D (jangkauan dalam unit; dari posisi objek pemilik node, berpanning kiri/kanan menurut arah Camera, hanya di DSPlayer), v[0] == 0 = suara biasa; v[1] = volume 0..1 (<= 0 dianggap 1).
// VNode.text: Log = pesan (kosong = pesan bawaan); Play Sound = path aset .wav (kosong = Sound milik objek). Aksi 15 Set Scale, 16 Set Rotation (absolut, v[]).
// Tipe objek (Obj.type): 0 Empty, 1 Sprite, 2 Cube, 3 Sphere, 4 Plane, 5 Light, 6 Camera, 7 Mesh (OBJ).
enum { NODE_LOOK_AT = 32, NODE_CAM_FX = 33, NODE_LOCK_INPUT = 34 };
// 32 Look At: v[2] != 0 = memutar Camera aktif (bisa dipasang di objek mana saja, mis. Director), v[2] == 0 = memutar objek pemilik node. Menoleh ke objek bernama text selama v[0] detik (halus). Setelah menoleh: v[1] = 0 berhenti, v[1] > 0 terus terkunci (mengikuti target bergerak) sebanyak v[1] detik,
//    v[1] < 0 terkunci sampai ada node Look At bernama kosong. Mengunci menimpa Mouse Look dan Glide To pada rotasi. Hanya sudut X (pitch, +-89) dan Y (yaw) yang diubah.
// 33 Camera FX (hanya jalan bila pemanggil mengisi ScriptInput::fx): key = jenis (0 Goyang, 1 Kilat, 2 Fade keluar (layar menggelap), 3 Fade masuk), v[0] = lama (detik), v[1] = kekuatan 0..1, v[2] = warna (0 putih, 1 merah, 2 hitam).
// 34 Lock Input: v[0] != 0 mengunci input pemain (tombol, mouse look, sentuh) sampai dibuka lagi (v[0] == 0); skrip tetap jalan (Wait, Set Active, dst).
enum { OT_MESH = 7, OT_TERRAIN = 8 };
// 8 Terrain: tanah berbukit prosedural (lihat core/terrain.h). Cube/Sphere/Plane/Mesh/Terrain boleh diberi tekstur lewat Obj.sprite.

struct Comp { int kind; float v[3]; float st[3]; float ground = 0.f; }; // ground (Rigidbody, runtime): 1 bila menapak pada langkah fisika terakhir // 0 Spin, 1 Move, 2 Bounce, 3 Gravity
struct VNode { int kind; float x, y; float v[3]; int next; int key; std::string text = {}; int next2 = -1; float st = -1.f; }; // st = state runtime node Wait (detik berjalan, -1 = tidak menunggu); tidak disimpan // 0 OnStart,1 EveryFrame,2 OnKey | 10 Move,11 Rotate,12 SetPos,13 Log
struct Obj { std::string name; float pos[3]; float rot[3]; float scl[3]; bool active; int type; std::vector<Comp> comps; std::vector<VNode> nodes;
            std::string sprite, mesh, sound;
            std::string follow; float followOff[3] = {0, 0, 0};
            std::string glideTo = {}; float glideT = 0, glideDur = 0, glideFrom[6] = {0, 0, 0, 0, 0, 0};
            std::string lookAt = {}; bool looking = false; float lookT = 0, lookDur = 0, lookHold = 0, lookFrom[2] = {0, 0}; }; // state runtime Glide To dan Look At (tidak disimpan) // follow = nama objek target; objek ini mengikuti target + followOff saat Play // path aset relatif terhadap folder Assets (kosong = tidak ada)
