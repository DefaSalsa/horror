#include "fonts.h"
#include "assets.h"
#include <cctype>

std::vector<std::string> ListFonts(const std::filesystem::path& assetsRoot) {
    std::vector<std::string> out;
    for (const std::string& a : ListAssets(assetsRoot, {".ttf", ".otf"})) if (a.rfind("Fonts/", 0) == 0) out.push_back(a);
    return out;
}

std::string FontLabel(const std::string& rel) {
    std::string n = rel; size_t sl = n.find_last_of('/'); if (sl != std::string::npos) n = n.substr(sl + 1);
    size_t dot = n.find_last_of('.'); if (dot != std::string::npos) n = n.substr(0, dot);
    std::string o;
    for (size_t i = 0; i < n.size(); i++) {
        char c = n[i];
        if (c == '-' || c == '_') { if (!o.empty() && o.back() != ' ') o += ' '; continue; }
        // spasi di batas huruf kecil -> besar ("DMMono" tetap, "WorkSans" -> "Work Sans")
        if (i > 0 && std::isupper((unsigned char)c) && std::islower((unsigned char)n[i - 1]) && o.back() != ' ') o += ' ';
        o += c;
    }
    return o;
}

std::vector<int> DecodeGlyphs(const std::string& t) {
    std::vector<int> out; size_t i = 0, n = t.size();
    while (i < n) {
        unsigned char c = (unsigned char)t[i]; int cp = 63; size_t len = 1;
        if (c < 0x80) cp = c;
        else if ((c & 0xE0) == 0xC0 && i + 1 < n && ((unsigned char)t[i + 1] & 0xC0) == 0x80) { cp = ((c & 0x1F) << 6) | ((unsigned char)t[i + 1] & 0x3F); len = 2; }
        else if ((c & 0xF0) == 0xE0 && i + 2 < n && ((unsigned char)t[i + 1] & 0xC0) == 0x80 && ((unsigned char)t[i + 2] & 0xC0) == 0x80) len = 3;
        else if ((c & 0xF8) == 0xF0 && i + 3 < n && ((unsigned char)t[i + 1] & 0xC0) == 0x80 && ((unsigned char)t[i + 2] & 0xC0) == 0x80 && ((unsigned char)t[i + 3] & 0xC0) == 0x80) len = 4;
        i += len;
        if (cp < 32) continue;
        out.push_back(cp <= 255 && cp != 127 ? cp : 63);
    }
    return out;
}
