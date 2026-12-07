// Eksekusi Visual Script per objek. Input diberikan dari luar (keyboard/touch) supaya modul ini bebas ImGui.
#pragma once
#include "types.h"
#include "keys.h"
#include "fx.h"
#include <functional>
#include <map>
#include <string>

struct ScriptInput {
    bool down[kKeyCount] = {};    // indeks tombol: lihat keys.h (0..4 = Space, Left, Right, Up, Down)
    bool pressed[kKeyCount] = {}; // true hanya pada frame tombol mulai ditekan
    std::map<std::string, float>* vars = nullptr; // variabel global Visual Script (milik pemanggil; dikosongkan SimStep saat Play dimulai); null = variabel dinonaktifkan
    std::function<void(const std::string&)> openUI; // node Open UI Screen (nama layar)
    std::function<void()> closeUI;
    std::function<void(const std::string&, float)> dialog; // node Dialog
    std::function<void(const std::string&)> objective;     // node Objective
    std::function<void(const std::string&, bool)> setHud; // node Show/Hide HUD (nama layar, tampil?)                    // node Close UI Screen
    std::function<void(const std::string&)> loadScene; // node Load Scene (path scene); pemanggil menukar scene SETELAH langkah simulasi selesai
    float mouseDX = 0.f, mouseDY = 0.f; // gerakan mouse (piksel) sejak langkah sebelumnya, dipakai komponen MouseLook
    bool lookTouch = false; // true = ada jari yang sedang menggeser untuk memutar kamera (layar sentuh); MouseLook mode "klik kanan" ikut berputar tanpa tombol kanan
    std::function<void(int)> saveGame, loadGame; // node Save Game / Load Game (nomor slot); pemanggil memprosesnya SETELAH langkah simulasi
    float camYaw = 0.f; // yaw (derajat) Camera aktif; diisi SimStep untuk Move relatif kamera
    bool keepVars = false; // true = SimStep tidak mengosongkan variabel walau justStarted (pindah scene)
    std::function<void(const std::string&, bool)> setActive; // node Set Active untuk objek lain (nama, nyalakan?); diisi SimStep
    std::function<void(const std::string&)> playSound; // dipanggil node Play Sound dengan path aset Obj.sound
    std::function<void(const std::string&, float, float)> lookCamera; // node Look At untuk Camera aktif (target, lama, tahan); diisi SimStep
    std::function<void(const std::string&, V3, float, float)> playSoundAt; // Play Sound 3D (path, posisi objek, jangkauan, volume); null = jatuh ke playSound biasa
    CamFx* fx = nullptr; // efek kamera + kunci input (milik pemanggil, lihat fx.h); null = node Camera FX/Lock Input tidak berbuat apa-apa
};

// collided = objek ini baru mulai bersentuhan (Collider/Trigger) pada langkah fisika sebelumnya -> memicu event On Collision.
void RunScript(Obj& o, float dt, bool justStarted, const ScriptInput& in, bool collided = false);
