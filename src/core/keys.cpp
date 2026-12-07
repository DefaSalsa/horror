#include "keys.h"

const char* KeyName(int k) {
    static const char* n[kKeyCount] = {"Space", "Left", "Right", "Up", "Down",
        "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
        "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "Enter", "Tab", "Shift", "Ctrl", "Backspace", "Mouse Kiri", "Mouse Kanan", "Mouse Tengah"};
    return (k >= 0 && k < kKeyCount) ? n[k] : "?";
}
