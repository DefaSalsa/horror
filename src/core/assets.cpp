#include "assets.h"
#include <algorithm>
#include <cctype>

namespace fs = std::filesystem;

static std::string Lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }

std::vector<std::string> ListAssets(const fs::path& root, std::initializer_list<const char*> exts) {
    std::vector<std::string> out;
    std::error_code ec;
    if (!fs::is_directory(root, ec)) return out;
    for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        if (!it->is_regular_file(e2)) continue;
        std::string ext = Lower(it->path().extension().string());
        bool ok = false;
        for (const char* x : exts) if (ext == x) { ok = true; break; }
        if (!ok) continue;
        out.push_back(fs::relative(it->path(), root, e2).generic_string());
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::string ResolveAsset(const fs::path& root, const std::string& rel) {
    if (rel.empty()) return "";
    fs::path p = fs::path(rel).lexically_normal();
    if (p.is_absolute() || p.has_root_name() || p.has_root_directory()) return "";
    for (const auto& part : p) if (part == "..") return "";
    if (p.empty() || p == ".") return "";
    return (root / p).string();
}
