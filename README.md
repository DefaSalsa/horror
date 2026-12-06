# Horror School Gang

Game horor 3D Android (Godot 4.4) — package: `id.dstech.horrorschoolgang`

## Cerita
Raka kembali ke SMA Nusa Bakti pukul 23.47 untuk mencari Dina yang hilang. Satu tahun lalu, "Geng Sekolah" mengunci Arif di lab IPA sebagai lelucon. Kumpulkan 3 catatan Arif (Kelas 9A, Perpustakaan, Lab IPA), hindari hantunya (sorot dengan senter untuk memperlambatnya), lalu kabur lewat pintu atap. Ada cutscene intro, cutscene tiap catatan, kemunculan hantu, pintu atap, dan ending.

## Kontrol
- Geser kiri: jalan | Geser kanan: lihat | AKSI: ambil/buka | SENTER | LARI | II: jeda
- Di PC (testing): WASD, Shift, E, F, Esc, drag mouse kanan layar untuk melihat

## Pengaturan (menu Pengaturan di menu utama & menu jeda)
- Preset: Rendah / Sedang / Tinggi / Ultra
- Upscaler: Mati, Bilinear, **FSR 1.0** + skala resolusi + ketajaman
- Anti-aliasing: Mati, FXAA, MSAA 2x/4x/8x, MSAA4x+FXAA
- Renderer: OpenGL (default) / Vulkan Mobile
- Bayangan, Glow, kecerahan, batas FPS, VSync, tampilkan FPS
- Kontrol (sensitivitas, ukuran/transparansi tombol, getar) dan volume

Catatan renderer: default-nya **OpenGL (Compatibility)** supaya jalan di semua HP. Di Pengaturan > Grafis ada pilihan **Vulkan (Mobile)**; pilihan ini disimpan di `user://renderer_override.cfg` dan baru berlaku setelah game ditutup lalu dibuka lagi (Godot tidak bisa ganti renderer saat berjalan). FSR hanya tersedia di Vulkan; di OpenGL baris upscaler disembunyikan. FSR 2.2, TAA, SSAO, dan kabut volumetrik sudah dihapus karena hanya ada di Forward+.

## Build lewat GitHub
1. Buat repo GitHub, upload seluruh isi folder ini (termasuk folder `.github`).
2. Push ke branch `main` -> tab **Actions** -> workflow **Build Android APK** jalan otomatis (atau jalankan manual lewat *Run workflow*).
3. Unduh APK dari bagian **Artifacts** (`horrorschoolgang-apk`).

Versi Godot diatur di `.github/workflows/build-android.yml` (`4.4.1`, image `barichello/godot-ci`). APK debug memakai keystore debug yang dibuat otomatis.

### APK release bertanda tangan (opsional)
Tambahkan secrets repo: `ANDROID_KEYSTORE_BASE64` (keystore dalam base64), `ANDROID_KEY_ALIAS`, `ANDROID_KEYSTORE_PASSWORD`.

## Membuka di Godot
Buka `project.godot` dengan Godot 4.4+. Level dan hantu dibangun dari kode (kotak/silinder). Suara dan tekstur dimuat dari file:
- `assets/audio/*.wav`: drone, heartbeat, whisper, scare, pickup, creak, door, step, click
- `assets/textures/`: `grime_albedo.png`, `grime_normal.png` (dinding/lantai, file `.import`-nya mengaktifkan kompresi VRAM + mipmap), `vignette.png`

File-file itu dibuat oleh `tools/generate_assets.py` (butuh numpy, scipy, Pillow). Jalankan ulang hanya kalau ingin mengubah suara atau teksturnya.
