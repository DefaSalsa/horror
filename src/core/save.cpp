#include "save.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
namespace fs = std::filesystem;

namespace {
std::string Esc(const std::string& s) {
    std::string r;
    for (char c : s) {
        if (c == '%') r += "%25"; else if (c == '|') r += "%7C"; else if (c == '\n') r += "%0A"; else if (c == '\r') r += "%0D"; else r.push_back(c);
    }
    return r;
}
std::string Unesc(const std::string& s) {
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
float Fin(float v) { return std::isfinite(v) ? v : 0.f; }
std::vector<std::string> Split(const std::string& s) {
    std::vector<std::string> r; size_t a = 0;
    for (;;) { size_t b = s.find('|', a); if (b == std::string::npos) { r.push_back(s.substr(a)); break; } r.push_back(s.substr(a, b - a)); a = b + 1; }
    return r;
}
} // namespace

fs::path SaveSlotPath(const fs::path& root, int slot) {
    slot = std::clamp(slot, 1, kSaveSlots);
    return root / "saves" / ("slot" + std::to_string(slot) + ".dssave");
}

void CaptureSave(const std::vector<Obj>& objs, const std::map<std::string, float>& vars, const std::string& scene, SaveData& out) {
    out = SaveData{}; out.scene = scene; out.vars = vars;
    for (const Obj& o : objs) {
        SaveObj so; so.name = o.name; so.active = o.active;
        for (int k = 0; k < 3; k++) { so.pos[k] = o.pos[k]; so.rot[k] = o.rot[k]; so.scl[k] = o.scl[k]; }
        for (const Comp& c : o.comps) if (c.kind == CK_Darkness) { so.hasDark = true; so.darkNow = c.v[0]; so.darkElapsed = c.st[0]; so.darkStart = c.st[1]; break; }
        out.objs.push_back(so);
    }
}

void ApplySave(const SaveData& s, std::vector<Obj>& objs, std::map<std::string, float>& vars) {
    std::map<std::string, int> seen; // berapa kali nama ini sudah muncul di save
    for (const SaveObj& so : s.objs) {
        int want = seen[so.name]++, n = 0;
        for (Obj& o : objs) {
            if (o.name != so.name) continue;
            if (n++ != want) continue;
            o.active = so.active;
            for (int k = 0; k < 3; k++) { o.pos[k] = so.pos[k]; o.rot[k] = so.rot[k]; o.scl[k] = so.scl[k]; }
            if (so.hasDark) for (Comp& c : o.comps) if (c.kind == CK_Darkness) { c.v[0] = so.darkNow; c.st[0] = so.darkElapsed; c.st[1] = so.darkStart; break; } // lanjutkan transisi dari titik tersimpan
            break;
        }
    }
    vars = s.vars;
}

std::string SaveText(const SaveData& s) {
    std::string t = "DSSAVE|2\nS|" + Esc(s.scene) + "\n";
    char b[512];
    if (!s.ui.dialog.empty()) { snprintf(b, sizeof b, "|%g\n", s.ui.dialogLeft); t += "D|" + Esc(s.ui.dialog) + b; }
    if (!s.ui.objective.empty()) t += "J|" + Esc(s.ui.objective) + "\n";
    for (const std::string& h : s.ui.hiddenHud) t += "H|" + Esc(h) + "\n";
    for (const auto& kv : s.vars) { snprintf(b, sizeof b, "|%g\n", kv.second); t += "V|" + Esc(kv.first) + b; }
    for (const SaveObj& o : s.objs) {
        snprintf(b, sizeof b, "|%d|%g|%g|%g|%g|%g|%g|%g|%g|%g\n", o.active ? 1 : 0, o.pos[0], o.pos[1], o.pos[2], o.rot[0], o.rot[1], o.rot[2], o.scl[0], o.scl[1], o.scl[2]);
        t += "O|" + Esc(o.name) + b;
        if (o.hasDark) { snprintf(b, sizeof b, "G|%g|%g|%g\n", o.darkNow, o.darkElapsed, o.darkStart); t += b; } // mengikuti baris O-nya
    }
    return t;
}

bool ParseSave(const std::string& text, SaveData& out) {
    std::istringstream in(text); std::string line; SaveData r; bool first = true;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (first) { first = false; if (line != "DSSAVE|1" && line != "DSSAVE|2") return false; continue; }
        if (line.size() < 2 || line[1] != '|') continue;
        std::vector<std::string> f = Split(line.substr(2));
        if (line[0] == 'S' && f.size() >= 1) r.scene = Unesc(f[0]);
        else if (line[0] == 'D' && f.size() == 2) { r.ui.dialog = Unesc(f[0]); r.ui.dialogLeft = std::max(0.f, Fin((float)atof(f[1].c_str()))); }
        else if (line[0] == 'J' && f.size() >= 1) r.ui.objective = Unesc(f[0]);
        else if (line[0] == 'H' && f.size() >= 1 && !f[0].empty()) r.ui.hiddenHud.push_back(Unesc(f[0]));
        else if (line[0] == 'G' && f.size() == 3 && !r.objs.empty()) { SaveObj& o = r.objs.back(); o.hasDark = true; o.darkNow = Fin((float)atof(f[0].c_str())); o.darkElapsed = std::max(0.f, Fin((float)atof(f[1].c_str()))); o.darkStart = Fin((float)atof(f[2].c_str())); }
        else if (line[0] == 'V' && f.size() == 2 && !f[0].empty()) r.vars[Unesc(f[0])] = Fin((float)atof(f[1].c_str()));
        else if (line[0] == 'O' && f.size() == 11) {
            SaveObj o; o.name = Unesc(f[0]); o.active = atoi(f[1].c_str()) != 0;
            for (int k = 0; k < 3; k++) { o.pos[k] = Fin((float)atof(f[2 + k].c_str())); o.rot[k] = Fin((float)atof(f[5 + k].c_str())); o.scl[k] = Fin((float)atof(f[8 + k].c_str())); }
            r.objs.push_back(o);
        }
    }
    if (first) return false; // file kosong
    out = r; return true;
}

bool WriteSave(const fs::path& file, const SaveData& s) {
    std::error_code ec; fs::create_directories(file.parent_path(), ec);
    fs::path tmp = file; tmp += ".tmp";
    { std::ofstream f(tmp, std::ios::binary | std::ios::trunc); if (!f) return false; std::string t = SaveText(s); f.write(t.data(), (std::streamsize)t.size()); if (!f) return false; }
    fs::rename(tmp, file, ec);
    if (ec) { fs::remove(tmp, ec); return false; }
    return true;
}

bool ReadSave(const fs::path& file, SaveData& out) {
    std::ifstream f(file, std::ios::binary); if (!f) return false;
    std::stringstream ss; ss << f.rdbuf();
    return ParseSave(ss.str(), out);
}
