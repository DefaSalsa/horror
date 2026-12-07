// Kontrol layar sentuh (Button / D-Pad / Joystick) yang dipakai editor dan DSPlayer. Tanpa dependensi SDL/ImGui.
// Posisi dan ukuran relatif terhadap area tampilan: x,y = 0..1, size = fraksi sisi terpendek layar.
#pragma once
#include <string>
#include <vector>

struct TouchCtl { int kind = 0; float x = 0.85f, y = 0.8f, size = 0.08f; int key = 0; std::string label = "A"; }; // kind: 0 Button, 1 D-Pad, 2 Joystick
struct TouchPoint { float x, y; }; // piksel dalam area tampilan (0,0 = kiri atas)

// Satu baris "touch=" di project.dsproj (nilai setelah tanda '='): kind|x|y|size|key|label. false bila tidak valid.
bool ParseTouchLine(const std::string& value, TouchCtl& out);
std::string TouchLine(const TouchCtl& t);
// Susunan bawaan: joystick di kiri bawah + tombol A (Space) di kanan bawah.
std::vector<TouchCtl> DefaultTouchPreset();

struct TouchState { float cx = 0, cy = 0, r = 0; bool active = false; float hx = 0, hy = 0; bool dir[4] = {}; }; // dir: kiri, kanan, atas, bawah
// Hitung tombol yang tertekan (down[0..4] = Space, Left, Right, Up, Down) dari titik sentuh. states (opsional) berisi data gambar per kontrol.
void EvalTouch(const std::vector<TouchCtl>& ctls, float w, float h, const std::vector<TouchPoint>& pts, bool down[5], std::vector<TouchState>* states = nullptr);
