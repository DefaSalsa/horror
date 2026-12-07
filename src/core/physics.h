// Fisika sederhana: Collider (AABB / bola) + Rigidbody (gravitasi, pantulan). Tanpa dependensi SDL/ImGui.
// Catatan: rotasi objek diabaikan (kotak selalu sejajar sumbu). Collider tanpa Rigidbody = benda statis.
#pragma once
#include "types.h"
#include <set>
#include <utility>
#include <vector>

struct Shape { V3 c; int type; V3 half; float r; bool trigger; }; // type 0 box, 1 sphere
bool ShapeOf(const Obj& o, Shape& out);                    // false jika objek tidak punya Collider
bool Overlap(const Shape& a, const Shape& b, V3& mtv);     // mtv = geser yang mendorong a keluar dari b

class Physics {
public:
    void Reset() { prev_.clear(); }
    // Maju sebesar dt (dipecah jadi substep). Hasil: enter[i] != 0 bila objek i mulai bersentuhan/trigger pada langkah ini.
    void Step(std::vector<Obj>& objs, float dt, std::vector<char>& enter);
private:
    std::set<std::pair<int, int>> prev_;
};
