#include "obj.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>

bool ParseOBJ(const std::string& text, Mesh& out, std::string* err) {
    Mesh m;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        size_t s = line.find_first_not_of(" \t");
        if (s == std::string::npos || line[s] == '#') continue;
        std::istringstream ls(line.substr(s));
        std::string tag; ls >> tag;
        if (tag == "v") {
            V3 v{};
            if (!(ls >> v.x >> v.y >> v.z) || !std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z)) {
                if (err) *err = "baris 'v' tidak valid";
                return false;
            }
            m.verts.push_back(v);
        } else if (tag == "vt") {
            float u = 0, v = 0;
            if (!(ls >> u)) continue;
            ls >> v; // v opsional
            if (!std::isfinite(u) || !std::isfinite(v)) { u = 0; v = 0; }
            m.uv.push_back(u); m.uv.push_back(v);
        } else if (tag == "f") {
            std::vector<int> face, fuv;
            std::string tok; bool bad = false;
            while (ls >> tok) {
                long i = strtol(tok.c_str(), nullptr, 10); // bagian sebelum '/' saja
                int n = (int)m.verts.size();
                long ix = i > 0 ? i - 1 : (i < 0 ? n + i : -1);
                if (ix < 0 || ix >= n) { bad = true; break; }
                face.push_back((int)ix);
                int ui = -1; size_t sl = tok.find('/');
                if (sl != std::string::npos && sl + 1 < tok.size() && tok[sl + 1] != '/') {
                    long t = strtol(tok.c_str() + sl + 1, nullptr, 10); long nt = (long)(m.uv.size() / 2);
                    long tx = t > 0 ? t - 1 : (t < 0 ? nt + t : -1);
                    if (tx >= 0 && tx < nt) ui = (int)tx;
                }
                fuv.push_back(ui);
            }
            if (bad || face.size() < 3) continue;
            for (size_t k = 1; k + 1 < face.size(); k++) {
                m.idx.push_back(face[0]); m.idx.push_back(face[k]); m.idx.push_back(face[k + 1]);
                m.uvIdx.push_back(fuv[0]); m.uvIdx.push_back(fuv[k]); m.uvIdx.push_back(fuv[k + 1]);
            }
        }
    }
    if (m.verts.empty() || m.idx.empty()) { if (err) *err = "OBJ tidak berisi segitiga"; return false; }
    out = std::move(m);
    return true;
}

bool LoadOBJFile(const char* path, Mesh& out, std::string* err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { if (err) *err = "file tidak bisa dibuka"; return false; }
    std::stringstream ss; ss << f.rdbuf();
    return ParseOBJ(ss.str(), out, err);
}

void NormalizeMesh(Mesh& m) {
    if (m.verts.empty()) return;
    V3 lo = m.verts[0], hi = m.verts[0];
    for (const V3& v : m.verts) {
        lo = V3{std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z)};
        hi = V3{std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z)};
    }
    V3 c = (lo + hi) * 0.5f, e = hi - lo;
    float ext = std::max(e.x, std::max(e.y, e.z));
    float k = ext > 1e-9f ? 1.f / ext : 1.f;
    for (V3& v : m.verts) v = (v - c) * k;
}

std::string AnimFramePath(const std::string& base, int frame) {
    if (frame < 0) frame = 0;
    size_t dot = base.rfind('.'), slash = base.find_last_of("/\\");
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) dot = base.size();
    size_t us = base.rfind('_', dot == 0 ? 0 : dot - 1);
    bool digits = us != std::string::npos && us + 1 < dot && (slash == std::string::npos || us > slash);
    for (size_t i = us + 1; digits && i < dot; i++) if (base[i] < '0' || base[i] > '9') digits = false;
    if (frame == 0 && !digits) return base;
    const std::string stem = digits ? base.substr(0, us) : base.substr(0, dot);
    return stem + "_" + std::to_string(frame) + base.substr(dot);
}

int AnimFrameAt(float t, int n, float fps, bool loop) {
    if (n <= 1 || !(fps > 0.f) || !(t > 0.f)) return 0;
    long f = (long)(t * fps);
    if (loop) return (int)(f % n);
    return (int)std::min<long>(f, n - 1);
}
