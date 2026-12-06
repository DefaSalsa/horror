# Horror School Gang

Game horor 3D Android (Godot 4.4) — package: `id.dstech.horrorschoolgang`

## Cerita
Raka kembali ke SMA Nusa Bakti pukul 23.47 untuk mencari Dina yang hilang. Satu tahun lalu, "Geng Sekolah" mengunci Arif di lab IPA sebagai lelucon. Kumpulkan 3 catatan Arif (Kelas 9A, Perpustakaan, Lab IPA), hindari hantunya (sorot dengan senter untuk memperlambatnya), lalu kabur lewat pintu atap. Ada cutscene intro, cutscene tiap catatan, kemunculan hantu, pintu atap, dan ending.

## Kontrol
- Geser kiri: jalan | Geser kanan: lihat | AKSI: ambil/buka | SENTER | LARI | II: jeda
- Di PC (testing): WASD, Shift, E, F, Esc, drag mouse kanan layar untuk melihat

## Pengaturan (menu Pengaturan di menu utama & menu jeda)
- Preset: Rendah / Sedang / Tinggi / Ultra
- Upscaler: Mati, Bilinear, **FSR 1.0**, **FSR 2.2** (versi FSR terbaru yang ada di Godot) + skala resolusi + ketajaman
- Anti-aliasing: Mati, FXAA, **TAA**, MSAA 2x/4x/8x, TAA+FXAA, MSAA4x+FXAA
- Bayangan, SSAO, Glow, kabut volumetrik, kecerahan, batas FPS, VSync, tampilkan FPS
- Kontrol (sensitivitas, ukuran/transparansi tombol, getar) dan volume

Catatan: FSR 2.2 dan TAA hanya jalan di renderer Forward+ (GPU Vulkan). Jika perangkat tidak mendukung, game otomatis turun ke FSR 1.0/tanpa TAA. Saat FSR 2.2 aktif, pilihan AA lain diabaikan karena FSR 2.2 sudah memuat AA temporal.

## Build lewat GitHub
1. Buat repo GitHub, upload seluruh isi folder ini (termasuk folder `.github`).
2. Push ke branch `main` -> tab **Actions** -> workflow **Build Android APK** jalan otomatis (atau jalankan manual lewat *Run workflow*).
3. Unduh APK dari bagian **Artifacts** (`horrorschoolgang-apk`).

Versi Godot diatur di `.github/workflows/build-android.yml` (`4.4.1`, image `barichello/godot-ci`). APK debug memakai keystore debug yang dibuat otomatis.

### APK release bertanda tangan (opsional)
Tambahkan secrets repo: `ANDROID_KEYSTORE_BASE64` (keystore dalam base64), `ANDROID_KEY_ALIAS`, `ANDROID_KEYSTORE_PASSWORD`.

## Membuka di Godot
Buka `project.godot` dengan Godot 4.4+. Semua aset (level, hantu, suara) dibuat prosedural lewat kode, jadi tidak ada file model/audio tambahan.
