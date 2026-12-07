// Daftar tombol keyboard yang bisa dipakai Visual Script (node On Key). Indeks 0..4 = Space, Left, Right, Up, Down (kompatibel dengan scene lama).
#pragma once
constexpr int kKeyboardCount = 46; // indeks 0..45 = keyboard
constexpr int kKeyCount = 49;      // 46 Mouse Kiri, 47 Mouse Kanan, 48 Mouse Tengah (bisa dipakai node On Key)
// 0 Space, 1 Left, 2 Right, 3 Up, 4 Down, 5..30 A..Z, 31..39 1..9, 40 0, 41 Enter, 42 Tab, 43 Shift, 44 Ctrl, 45 Backspace
const char* KeyName(int k);
