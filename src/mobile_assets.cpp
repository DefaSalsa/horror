#include "mobile_assets.h"
#include <SDL3/SDL.h>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <string>
namespace fs = std::filesystem;

namespace {
std::string LoadAll(const std::string& path) { // baca file dari paket app (APK assets di Android); kosong bila tidak ada
    size_t sz = 0; void* d = SDL_LoadFile(path.c_str(), &sz);
    if (!d) return {};
    std::string s((const char*)d, sz); SDL_free(d); return s;
}
uint64_t Fnv(const std::string& s, uint64_t h = 1469598103934665603ull) { for (unsigned char c : s) { h ^= c; h *= 1099511628211ull; } return h; }
bool SafeRel(const std::string& r) { return !r.empty() && r[0] != '/' && r[0] != '\\' && r.find("..") == std::string::npos && r.find(':') == std::string::npos; }
bool WriteBin(const fs::path& out, const std::string& data) {
    std::error_code ec; fs::create_directories(out.parent_path(), ec);
    std::ofstream f(out, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write(data.data(), (std::streamsize)data.size());
    return (bool)f;
}
} // namespace

fs::path PrepareMobileProjectRoot() {
    char* pp = SDL_GetPrefPath("dstech", "dsplayer");
    if (!pp) return {};
    fs::path dest = pp; SDL_free(pp);
    std::string base; // Android: path relatif dibaca langsung dari APK; iOS: folder bundle
#ifndef __ANDROID__
    if (const char* bp = SDL_GetBasePath()) base = bp;
#endif
    const std::string index = LoadAll(base + "Assets/index.txt"), proj = LoadAll(base + "project.dsproj");
    char stamp[64]; snprintf(stamp, sizeof stamp, "%016llx", (unsigned long long)Fnv(proj, Fnv(index)));
    std::error_code ec;
    {   // sudah disalin untuk isi paket yang sama?
        std::ifstream f(dest / ".seed_stamp"); std::string old; std::getline(f, old);
        if (old == stamp && fs::exists(dest / "Assets", ec) && (proj.empty() || fs::exists(dest / "project.dsproj", ec))) return dest;
    }
    if (index.empty() && proj.empty()) return fs::exists(dest / "project.dsproj", ec) ? dest : fs::path{}; // paket tanpa data: pakai salinan lama bila ada
    fs::remove_all(dest / "Assets", ec); // Assets hanya berasal dari paket; save/pengaturan ada di luar folder ini
    if (!proj.empty() && !WriteBin(dest / "project.dsproj", proj)) return {};
    size_t pos = 0;
    while (pos < index.size()) {
        size_t e = index.find('\n', pos); if (e == std::string::npos) e = index.size();
        std::string rel = index.substr(pos, e - pos); pos = e + 1;
        while (!rel.empty() && (rel.back() == '\r' || rel.back() == ' ')) rel.pop_back();
        if (!SafeRel(rel)) continue;
        size_t fsz = 0; void* data = SDL_LoadFile((base + "Assets/" + rel).c_str(), &fsz);
        if (!data) continue;
        const bool ok = WriteBin(dest / "Assets" / rel, std::string((const char*)data, fsz));
        SDL_free(data);
        if (!ok) return {};
    }
    std::ofstream(dest / ".seed_stamp", std::ios::trunc) << stamp << "\n";
    return dest;
}
