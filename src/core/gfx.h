// Dukungan API grafis per platform build. Urutan sama dengan Build Settings:
// platform: 0 semua desktop, 1 semua platform, 2 Linux, 3 Windows, 4 macOS, 5 Android, 6 iOS, 7 Web
// api:      0 Vulkan, 1 OpenGL, 2 Direct3D 12, 3 Metal, 4 Software
#pragma once

// API grafis dipilih untuk desktop dan Android; iOS (Metal) dan Web (WebGL) memakai renderer bawaan SDL.
inline bool GfxApplies(int platform) { return platform >= 0 && platform <= 5; }

inline bool GfxSupported(int platform, int api) {
    // bit: 1 Vulkan, 2 OpenGL, 4 Direct3D 12, 8 Metal, 16 Software
    static const unsigned kMask[8] = {
        2 | 16,          // semua desktop: hanya yang ada di Linux, Windows dan macOS sekaligus
        2 | 16,          // semua platform: sama (mobile/web mengabaikan pilihan ini)
        1 | 2 | 16,      // Linux
        1 | 2 | 4 | 16, // Windows
        2 | 8 | 16,      // macOS
        1 | 2 | 16,      // Android: Vulkan (butuh API 24+ dan perangkat yang mendukung), OpenGL ES, Software
        0, 0};
    if (platform < 0 || platform > 7 || api < 0 || api > 4) return false;
    return (kMask[platform] >> api) & 1u;
}

// Pilihan awal yang valid: pertahankan preferred bila didukung, selain itu OpenGL, lalu yang pertama didukung. -1 bila tidak berlaku.
inline int GfxPick(int platform, int preferred) {
    if (!GfxApplies(platform)) return -1;
    if (GfxSupported(platform, preferred)) return preferred;
    if (GfxSupported(platform, 1)) return 1;
    for (int i = 0; i < 5; i++) if (GfxSupported(platform, i)) return i;
    return -1;
}
