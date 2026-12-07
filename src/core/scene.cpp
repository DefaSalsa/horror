#include "scene.h"
#include "keys.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

static const int kSceneVersion = 2;

static std::string EscName(const std::string& s) {
    std::string r;
    for (char c : s) {
        if (c == '%') r += "%25";
        else if (c == '|') r += "%7C";
        else if (c == '\n') r += "%0A";
        else if (c == '\r') r += "%0D";
        else r.push_back(c);
    }
    return r;
}
static std::string UnescName(const std::string& s) {
    std::string r;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '%' && i + 2 < s.size()) {
            std::string h = s.substr(i + 1, 2);
            if (h == "25") { r.push_back('%'); i += 2; continue; }
            if (h == "7C") { r.push_back('|'); i += 2; continue; }
            if (h == "0A") { r.push_back('\n'); i += 2; continue; }
            if (h == "0D") { r.push_back('\r'); i += 2; continue; }
        }
        r.push_back(s[i]);
    }
    return r;
}

static float Fin(float v) { return std::isfinite(v) ? v : 0.f; }

std::string SceneText(const std::vector<Obj>& objs) {
    std::string s = "DSSCENE|" + std::to_string(kSceneVersion) + "\n";
    char b[1024];
    for (const Obj& o : objs) {
        s += "O|" + EscName(o.name);
        snprintf(b, sizeof b, "|%d|%d|%g|%g|%g|%g|%g|%g|%g|%g|%g\n", o.type, o.active ? 1 : 0,
                 o.pos[0], o.pos[1], o.pos[2], o.rot[0], o.rot[1], o.rot[2], o.scl[0], o.scl[1], o.scl[2]);
        s += b;
        if (!o.sprite.empty()) s += "P|sprite|" + EscName(o.sprite) + "\n";
        if (!o.mesh.empty()) s += "P|mesh|" + EscName(o.mesh) + "\n";
        if (!o.sound.empty()) s += "P|sound|" + EscName(o.sound) + "\n";
        if (!o.follow.empty()) { snprintf(b, sizeof b, "P|foff|%g %g %g\n", o.followOff[0], o.followOff[1], o.followOff[2]); s += "P|follow|" + EscName(o.follow) + "\n" + b; }
        for (const Comp& c : o.comps) { snprintf(b, sizeof b, "C|%d|%g|%g|%g\n", c.kind, c.v[0], c.v[1], c.v[2]); s += b; }
        for (const VNode& n : o.nodes) {
            snprintf(b, sizeof b, "N|%d|%g|%g|%g|%g|%g|%d|%d\n", n.kind, n.x, n.y, n.v[0], n.v[1], n.v[2], n.next, n.key); s += b;
            if (!n.text.empty()) s += "T|" + EscName(n.text) + "\n"; // teks node (pesan Log / path suara / nama variabel), mengikuti baris N-nya
            if (n.next2 >= 0) s += "E|" + std::to_string(n.next2) + "\n"; // cabang "salah" node If
        }
    }
    return s;
}

bool SaveScene(const char* path, const std::vector<Obj>& objs) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    std::string s = SceneText(objs);
    f.write(s.data(), (std::streamsize)s.size());
    return (bool)f;
}

bool ParseScene(const std::string& text, std::vector<Obj>& out) {
    std::istringstream in(text);
    std::string line;
    std::vector<Obj> res;
    int version = 1;
    bool first = true;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (first) {
            first = false;
            if (line.rfind("DSSCENE|", 0) == 0) {
                version = atoi(line.c_str() + 8);
                if (version < 2 || version > kSceneVersion) return false; // versi masa depan/rusak
                continue;
            }
        }
        if (line.size() < 2 || line[1] != '|') continue;
        const char* p = line.c_str() + 2;
        if (line[0] == 'O') {
            const char* e = strchr(p, '|');
            if (!e) continue;
            Obj o{};
            o.name = std::string(p, e - p);
            if (version >= 2) o.name = UnescName(o.name);
            int act = 1;
            if (sscanf(e + 1, "%d|%d|%f|%f|%f|%f|%f|%f|%f|%f|%f", &o.type, &act, &o.pos[0], &o.pos[1], &o.pos[2],
                       &o.rot[0], &o.rot[1], &o.rot[2], &o.scl[0], &o.scl[1], &o.scl[2]) == 11) {
                o.active = act != 0;
                for (int k = 0; k < 3; k++) { o.pos[k] = Fin(o.pos[k]); o.rot[k] = Fin(o.rot[k]); o.scl[k] = Fin(o.scl[k]); }
                res.push_back(o);
            }
        } else if (line[0] == 'P' && !res.empty()) {
            const char* e = strchr(p, '|');
            if (!e) continue;
            std::string key(p, e - p), val = UnescName(e + 1);
            if (key == "sprite") res.back().sprite = val;
            else if (key == "mesh") res.back().mesh = val;
            else if (key == "sound") res.back().sound = val;
            else if (key == "follow") res.back().follow = val;
            else if (key == "foff") { float a = 0, b2 = 0, c2 = 0; if (sscanf(val.c_str(), "%f %f %f", &a, &b2, &c2) == 3) { res.back().followOff[0] = Fin(a); res.back().followOff[1] = Fin(b2); res.back().followOff[2] = Fin(c2); } }
        } else if (line[0] == 'C' && !res.empty()) {
            Comp c{};
            if (sscanf(p, "%d|%f|%f|%f", &c.kind, &c.v[0], &c.v[1], &c.v[2]) == 4) {
                for (float& v : c.v) v = Fin(v);
                res.back().comps.push_back(c);
            }
        } else if (line[0] == 'E' && !res.empty() && !res.back().nodes.empty()) {
            res.back().nodes.back().next2 = atoi(p);
        } else if (line[0] == 'T' && !res.empty() && !res.back().nodes.empty()) {
            res.back().nodes.back().text = UnescName(p);
        } else if (line[0] == 'N' && !res.empty()) {
            VNode n{};
            if (sscanf(p, "%d|%f|%f|%f|%f|%f|%d|%d", &n.kind, &n.x, &n.y, &n.v[0], &n.v[1], &n.v[2], &n.next, &n.key) == 8) {
                n.x = Fin(n.x); n.y = Fin(n.y);
                for (float& v : n.v) v = Fin(v);
                if (n.key < 0 || n.key >= kKeyCount) n.key = 0;
                res.back().nodes.push_back(n);
            }
        }
    }
    // Validasi koneksi node: indeks di luar jangkauan diputus
    for (Obj& o : res)
        for (VNode& n : o.nodes)
            { if (n.next < -1 || n.next >= (int)o.nodes.size()) n.next = -1; if (n.next2 < -1 || n.next2 >= (int)o.nodes.size()) n.next2 = -1; }
    out = res;
    return true;
}

bool LoadScene(const char* path, std::vector<Obj>& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    return ParseScene(ss.str(), out);
}
