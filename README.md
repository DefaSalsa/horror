# DS Engine
Game engine no-code (2D & 3D) dengan UI ala Unity. C++20, SDL3, Dear ImGui (docking), CMake.

Build lokal:  cmake -B build && cmake --build build -j && ./build/DSEngine
Di Build Settings, daftar Graphics API hanya menampilkan yang didukung platform terpilih (Linux: Vulkan/OpenGL/Software, Windows: + Direct3D 12, macOS: Metal/OpenGL/Software, Android: Vulkan/OpenGL ES/Software, "Semua desktop": OpenGL/Software; iOS memakai Metal dan Web memakai WebGL tanpa pilihan).
Pilih renderer editor: File > Build Settings > Renderer Editor (daftar diambil dari driver SDL yang tersedia di komputer Anda; berlaku setelah editor dibuka ulang,
disimpan di editor_settings.txt). Atau lewat command line (menang atas pengaturan di aplikasi): ./build/DSEngine --gfx=opengl   (vulkan | opengl | direct3d12 | metal | software)

Build lewat GitHub Actions (tanpa git/gh di komputer):
1. Jalankan DS Engine dari folder proyek, buka File > Build Settings, pilih platform + Graphics API.
2. Klik "Export Zip untuk GitHub Actions" -> terbentuk DSEngine-project.zip di folder proyek.
3. Ekstrak zip, upload isinya ke repo GitHub (Add file > Upload files, termasuk folder .github).
   Platform: Linux, Windows, macOS, Android (APK debug arm64), iOS (.ipa tanpa tanda tangan), Web (index.html + wasm).
   "Semua desktop" = Linux+Windows+macOS; "Semua platform" = ditambah Android, iOS, Web.
4. Build jalan otomatis saat push ke main/master (memakai pilihan di build_config.txt),
   atau manual: tab Actions > Build DS Engine > Run workflow. Hasil ada di Artifacts.

Proyek: File > New Project / Open Project / Save Project (Ctrl+Shift+S). Pengaturan proyek ada di project.dsproj
(nama, company, versi, package name seperti id.perusahaan.game, scene awal, ukuran jendela, fullscreen, platform, API grafis) dan diedit di File > Build Settings.
Buka proyek lain saat start: ./build/DSEngine --project=/path/ke/folder-atau-file.dsproj
Package ID engine: id.dstech.dsengine (ubah lewat -DDS_ENGINE_PACKAGE=...).
Scene: Ctrl+S / Ctrl+O (bawaan Assets/Scenes/SampleScene.dsscene). Undo/Redo: Ctrl+Z / Ctrl+Y.
Export Zip menyertakan file engine + Assets dan project.dsproj milik proyek aktif.

Touch Controls: File > Build Settings > Touch Controls. Tambah Button / D-Pad / Joystick, atur label, tombol
(Space/Left/Right/Up/Down), posisi dan ukuran, atau geser langsung di Game view. Saat Play, kontrol bisa disentuh
(multi-touch) dan mengirim tombol ke node "On Key" di Visual Script. Tersimpan di project.dsproj.

Struktur source:
- src/main.cpp        : editor (SDL3 + ImGui): panel, viewport, export, touch controls
- src/core/types.h    : V3, Comp, VNode, Obj
- src/core/scene.*    : simpan/muat scene (format v2 berheader "DSSCENE|2"; file lama v1 tetap terbaca)
- src/core/script.*   : eksekusi Visual Script (input diberikan lewat ScriptInput)
- src/core/physics.*  : fisika sederhana (Collider box/sphere, Rigidbody, trigger, event tumbukan)
- src/core/image.*    : decoder PNG (inflate sendiri) dan JPEG (baseline + progressive) mandiri
- src/core/touch.*    : kontrol sentuh (parse, hit-test, preset); dipakai editor dan DSPlayer
- src/core/render.*   : proyeksi Camera + daftar segitiga layar untuk Game view (bisa di-test)
- src/core/sim.*      : satu langkah simulasi (script + komponen + fisika), dipakai editor dan player
- src/player.cpp      : DSPlayer, runtime tanpa editor (SDL3 saja)
- src/core/obj.*      : parser model OBJ
- src/core/assets.*   : daftar aset & resolusi path aman
- src/core/save.*     : save/load progres (slot, format DSSAVE|1)
- src/core/log.*      : log thread-safe untuk Console
- tests/test_core.cpp : test unit inti (tanpa SDL/ImGui)

Fisika: tambah komponen Collider (Box/Sphere, opsi Trigger) dan Rigidbody (skala gravitasi, pantulan, Kinematic) lewat Inspector.
Ukuran collider = Scale objek (1 unit = skala 1); rotasi diabaikan. Collider tanpa Rigidbody = benda statis.
Visual Script (panel Visual Script, pilih objek dulu): klik kanan atau "+ Node" untuk menambah; geser judul node untuk memindah; tarik dari titik kanan sebuah node
ke titik kiri node aksi untuk menyambung (atau klik titik kanan lalu klik titik kiri); tombol x atau klik kanan > Hapus node untuk menghapus.
Angka Move/Rotate/Set Position/Set Scale/Set Rotation diketik langsung di node (Tab pindah kolom). Node Log punya kolom pesan sendiri; node Play Sound bisa memilih
file .wav sendiri (kosong = Sound milik objek). Move dan Rotate dihitung per detik; Set Position/Scale/Rotation bernilai absolut.
Variabel dan kondisi: node "Set Variable" (nama + nilai) dan "Add Variable" (tambah nilai, sekali per kejadian, tidak jalan di Every Frame) memakai variabel global
berupa angka (awal 0, dikosongkan tiap Play dimulai; nilainya tampil di atas panel saat Play). Node "If" membandingkan variabel atau posisi X/Y/Z objek dengan sebuah angka
(==, !=, <, <=, >, >=): titik kanan atas ("Ya") lanjut bila benar, titik kanan bawah ("Tidak") bila salah. Pesan node Log boleh memuat {nama} untuk menyisipkan isi variabel.
Lompat: beri objek Collider + Rigidbody, lalu buat On Key (mis. Space) -> node "Jump". Kecepatan lompat diatur di node (makin besar makin tinggi); secara bawaan
hanya bisa melompat saat menapak (Rigidbody menyentuh sesuatu di bawahnya), centang "Boleh lompat di udara" untuk lompat ganda. Scene contoh: Player melompat dengan Space.
Node On Key: klik tombol di dalam node lalu tekan tombol keyboard yang diinginkan (A-Z, 0-9, panah, Space, Enter, Tab, Shift, Ctrl, Backspace; Esc membatalkan).
Tombol layar sentuh (Build Settings > Touch Controls > Tombol) tetap memakai Space/Left/Right/Up/Down.
Follow: di Inspector, baris "Follow" membuat objek (mis. Main Camera) ikut bergerak bersama objek lain (mis. Player) saat Play, dengan "Offset" yang bisa diubah
(posisi sekarang jadi offset awal saat target dipilih). Ini mengikuti posisi saja, belum ada parent-child penuh (rotasi/skala tidak diwariskan).
Mouse look & input mouse: Add Component > "Mouse Look" pada Camera (sensitivitas derajat/piksel, balik sumbu Y, mode). Mode "Selalu" menangkap kursor di game build (DSPlayer) dan membuka
kursor lagi saat menu Pause terbuka; mode "Tahan klik kanan" memutar kamera hanya saat tombol kanan ditahan (bawaan, aman di editor). Di editor kursor tidak dikunci: mouse look bekerja saat kursor berada di Game view.
Pitch dibatasi +-89 derajat. Tombol mouse (Kiri/Kanan/Tengah) bisa dipilih di node On Key lewat tombol kecil "Mouse:" di dalam node (mis. klik kiri = tembak).
Gerak relatif kamera: node Move punya pilihan arah: "Arah dunia" (bawaan, perilaku lama), "Relatif kamera" (memutar vektor gerak mengikuti arah hadap/yaw Camera aktif: Z = maju, X = kanan; gerak tetap mendatar), atau "Relatif rotasi objek".
Contoh FPS: Camera diberi Mouse Look + Follow ke Player; Player diberi On Key W -> Move (0, 0, 4) Relatif kamera, S -> (0, 0, -4), D -> (4, 0, 0), A -> (-4, 0, 0).
Save/Load progres: node "Save Game" dan "Load Game" (pilih slot 1-9), atau tombol UI dengan Aksi "save:<slot>" / "load:<slot>" (menu Pause buatan sendiri bisa punya tombol Simpan/Muat). Tersimpan di folder saves/slot<N>.dssave di folder proyek
(teks, ditulis lewat file sementara + rename agar save lama aman bila gagal): scene yang sedang dimainkan, semua variabel, dan posisi/rotasi/skala/aktif tiap objek (dicocokkan menurut nama).
Load Game memuat scene tersimpan lalu menerapkan keadaannya tanpa menjalankan On Start. Yang TIDAK disimpan: kecepatan Rigidbody, status animasi komponen, dan objek yang ditambah/dihapus saat main. Save Game/Load Game hanya jalan sekali per kejadian (tekan tombol, tabrakan, On Start), bukan tiap frame.
Pindah scene (menu utama -> game -> Game Over): buat scene terpisah (mis. MainMenu, Game, GameOver, simpan di Assets/Scenes), lalu
- dari Visual Script: node "Load Scene" (pilih scene di dropdown; boleh dipasang setelah If, mis. nyawa <= 0 -> Load Scene GameOver). Variabel terbawa ke scene baru, objek/fisika/On Start dimulai ulang.
- dari tombol UI: di UI Editor pilih Aksi "scene:..." lalu isi path, mis. Assets/Scenes/Game.dsscene (layar UI otomatis tertutup). Cocok untuk tombol "Main" di layar menu utama.
Path relatif terhadap folder proyek dan harus berakhiran .dsscene; scene yang tidak ditemukan hanya dicatat di Console/stderr. "Mulai Ulang" memuat ulang scene yang sedang dimainkan.
Di Visual Script ada event baru "On Collision" (saat mulai bersentuhan atau masuk trigger). Berlaku sama untuk 2D dan 3D (2D = z sama).
Catatan: komponen Gravity lama (lantai Y) terpisah dari Rigidbody; jangan dipakai bersamaan pada objek yang sama.

Aset (Assets/Sprites, Models, Audio; contoh sudah disertakan: sample_sprite.png, pyramid.obj, beep.wav):
- Sprite: pilih objek Sprite, di Inspector klik "Sprite" dan pilih .png atau .bmp. Transparansi PNG didukung.
  PNG (termasuk interlaced Adam7), JPEG (baseline dan progressive, gray/YCbCr, subsampling apa pun) dan BMP didukung.
  Belum didukung: JPEG arithmetic/12-bit/CMYK, GIF, WebP.
- Mesh: GameObject > 3D Object > Mesh (OBJ), lalu pilih .obj di Inspector. Mesh otomatis dinormalisasi ke 1 unit
  (atur ukuran lewat Scale). Geometri (v/f) dan koordinat tekstur (vt) dibaca; normal dan material diabaikan, shading flat.
  Tekstur mesh: pilih gambar di kolom "Texture" Inspector (butuh `vt` di OBJ; segitiga tanpa UV tetap polos). Contoh: pyramid.obj.
- Suara: kolom "Sound" di Inspector (.wav), diputar oleh node Visual Script "Play Sound" (aksi, dipicu event
  seperti On Key / On Collision, hanya saat event baru terjadi, bukan tiap frame).
- Aset disimpan di scene sebagai path relatif terhadap folder Assets. Path yang keluar dari folder Assets ditolak.
- Rendering memakai painter's algorithm (urut kedalaman per segitiga): mesh sangat padat bisa lambat, dan objek yang saling
  memotong bisa tampak tumpang tindih.
- Game view merender scene dari Camera aktif pertama (perspektif, atau ortografik bila mode 2D dicentang; tinggi tampilan 2D = 10 unit).
  Shading flat seperti Scene view; sprite bertekstur ditampilkan tanpa shading (sprite tanpa tekstur berupa quad putih). Tanpa Camera aktif muncul pesan.

Test lokal:  g++ -std=c++20 -Isrc tests/test_core.cpp src/core/*.cpp -o ds_tests && ./ds_tests
Atau via CMake:  cmake -B build -DDS_BUILD_TESTS=ON && cmake --build build --target ds_tests && ctest --test-dir build
CI menjalankan test ini sebelum build semua platform.

Catatan platform non-desktop:
- Web: jalankan lewat server HTTP (mis. python3 -m http.server di folder hasil), bukan buka file langsung.
- Aset bawaan (folder Assets) ikut dibundel: desktop (disalin di samping binary), Web (--preload-file), Android (assets APK) dan iOS (app bundle).
  Di Android/iOS aset disalin ke penyimpanan lokal app saat pertama jalan lewat Assets/index.txt. Belum diuji di perangkat nyata.
- Android: APK debug (sudah ditandatangani kunci debug), minSdk 24 (Android 7.0), targetSdk/compileSdk 35. Min SDK (21-35), Target SDK (maks 35) dan ABI (arm64-v8a, armeabi-v7a, x86_64) diatur di File > Build Settings > Build saat platform Android/Semua platform, tersimpan di project.dsproj dan ikut build_config.txt. Input android_abis di Run workflow (selain "project") menimpa pilihan ABI proyek. applicationId/nama/versi diambil dari Package Name, Product Name, Version.
- iOS: .ipa belum ditandatangani; tanda tangani dengan sertifikat sendiri (mis. Sideloadly/AltStore/Xcode) sebelum dipasang.
- Di Android/iOS/Web, file proyek dan scene disimpan di penyimpanan lokal app; Export Zip hanya di desktop.
- Desktop menghasilkan dua program: DSEngine (editor) dan DSPlayer (runtime tanpa editor). DSPlayer membaca project.dsproj + Assets di samping program
  (atau --project=folder), membuka scene awal, lalu menjalankan script, fisika, suara, dan render dari Camera. Esc/tutup jendela untuk keluar.
  Mode 2D (ortografik) dipakai otomatis bila scene hanya berisi sprite. DSPlayer menampilkan kontrol sentuh (susunan dari baris `touch=` di project.dsproj, atau preset joystick + tombol A bila kosong)
  bila ada layar sentuh atau dijalankan dengan `--touch` (klik mouse juga bisa menekannya). Android/iOS/Web masih memakai editor.
- project.dsproj bersifat opsional: tanpa file itu editor dan DSPlayer memakai nilai bawaan (jendela 1280x720, scene awal Assets/Scenes/SampleScene.dsscene,
  preset sentuh). File dibuat otomatis saat File > Save Project.

Lisensi: MIT (lihat LICENSE).

Parent-child: seret objek di Hierarchy ke objek lain (mis. Main Camera ke Player). Anak mengikuti posisi induk saat Play. Seret ke "SampleScene" untuk melepas.
Terrain: GameObject > 3D Object > Terrain (atau "Terrain + Rumput"). Scale X/Z = ukuran, Scale Y = tinggi bukit. Komponen Terrain: jumlah bukit, seed, pengulangan tekstur.
Komponen Grass (di objek Terrain): jumlah helai, tinggi, seed. Benda ber-Rigidbody berdiri di atas permukaan terrain.
Tekstur: Cube, Sphere, Plane, Mesh, dan Terrain punya kolom Texture di Inspector (pilih .png/.jpg/.bmp dari Assets).
src/core/terrain.*: pembuat mesh terrain + rumput prosedural (bisa di-test tanpa SDL/ImGui).

Menu Pause & Pengaturan (DSPlayer): tekan Esc (atau tombol "||" di pojok kanan atas pada layar sentuh / Back di Android) untuk menjeda game.
Menu: Lanjutkan, Pengaturan, Mulai Ulang, Keluar. Pengaturan: Volume, Layar Penuh, Kontrol Sentuh; tersimpan di player_settings.txt (folder proyek).
Kontrol menu: mouse/sentuh, atau keyboard (panah/W/A/S/D untuk pindah dan ubah nilai, Enter/Space untuk memilih, Esc untuk kembali).
Logika menu ada di src/core/ui.* (bisa di-test tanpa SDL); layar buatan sendiri bisa ditambah lewat UIMenu::screens.

UI Editor: Window > UI Editor. Buat/edit layar UI game (Panel, Label, Button, Slider, Toggle) dengan pratinjau langsung (klik untuk memilih, seret untuk memindah).
Tersimpan di Assets/UI/screens.dsui dan dimuat DSPlayer. Layar bernama "pause" atau "settings" menggantikan menu bawaan; layar lain dibuka lewat tombol beraksi open:<nama>.
Aksi tombol: resume, restart, quit, back, open:<layar>. Slider/Toggle terhubung ke pengaturan: volume, fullscreen, touch.

Node UI di Visual Script (aksi): "Open UI Screen" (isi nama layar dari UI Editor, mis. gameover; game dijeda selama layar terbuka) dan "Close UI Screen".
Contoh: On Collision -> Open UI Screen "gameover" (buat layar gameover dengan tombol Mulai Ulang/Keluar di UI Editor).
Saat Play di editor, tekan Esc di Game view untuk membuka menu pause (hanya Volume yang berlaku di editor; Keluar = Stop).

HUD & teks dinamis: di UI Editor centang "HUD" pada sebuah layar agar selalu tampil saat game berjalan (tidak menjeda, tidak bisa disentuh), mis. skor/nyawa.
Teks Label/Button/Slider/Toggle boleh memuat {nama} = isi variabel Visual Script, mis. "Skor: {skor}" (variabel tak ada = 0). Ubah nilainya dengan node Set Variable / Add Variable.
Layar HUD tidak ikut dibuka lewat Esc; format file: baris "screen|nama|dim|hud" di Assets/UI/screens.dsui (file lama tetap terbaca).

Gambar elemen UI: di UI Editor, pilih "Gambar" (.png/.jpg/.bmp dari Assets) untuk Panel/Button/Label/Slider/Toggle. Gambar direntangkan memenuhi kotak elemen;
tombol menggelap saat ditekan dan sedikit terang saat disorot. Format file screens.dsui kini "DSUI|2" (kolom gambar); file "DSUI|1" lama tetap terbaca.

Node "Show/Hide HUD" (aksi): isi nama layar HUD + centang "Tampil" untuk menampilkan atau menyembunyikan layar HUD saat game berjalan (mis. sembunyikan HUD saat cutscene).
Berlaku sampai diubah lagi; Mulai Ulang menampilkan semua HUD. Untuk HUD yang tersembunyi sejak awal: On Start -> Show/Hide HUD (tidak dicentang).

Font: 62 font berlisensi OFL (SIL Open Font License 1.1) dibundel di Assets/Fonts (Anton, Archivo Black, Bricolage Grotesque, Fira Sans, JetBrains Mono, Lora, Outfit, Pixelify Sans, Silkscreen, Work Sans, dll.); teks lisensi tiap keluarga ada di Assets/Fonts/licenses.
Pakai: UI Editor > pilih elemen (bukan Panel) > dropdown "Font". Pilihan tersimpan per elemen di screens.dsui format "DSUI|3" (path relatif Assets, mis. Fonts/Outfit-Bold.ttf; kosong = font bawaan; file "DSUI|1"/"DSUI|2" lama tetap terbaca).
Letakkan .ttf/.otf sendiri di Assets/Fonts untuk menambah pilihan (editor memuat daftar font saat dibuka; buka ulang editor setelah menambah font).
Rendering: editor memuat font ke atlas ImGui (36 px); DSPlayer membakar glyph ke atlas tekstur lewat stb_truetype milik ImGui (src/ttf_text.*), per font + ukuran. Karakter yang didukung: Latin dasar + Latin-1 (32..255); karakter lain tampil sebagai "?". Font yang gagal dimuat = kembali ke font bawaan.
src/core/fonts.*: ListFonts, FontLabel, DecodeGlyphs (bisa di-test). Belum diuji build di sini: src/ttf_text.cpp, bagian font di src/main.cpp dan src/ui_editor.h (butuh SDL3/ImGui).

Wait & Set Active (Visual Script, untuk cutscene dan jumpscare berjadwal):
- Node "Wait": tunggu N detik (waktu game; ikut berhenti saat game dijeda atau layar UI terbuka), lalu lanjut ke node berikutnya. Contoh: On Start -> Wait 5 -> Play Sound -> Open UI Screen. Dirangkai berurutan (Wait 2 -> aksi -> Wait 3 -> aksi) jadi urutan adegan sederhana. Selama menunggu, kejadian yang sampai lagi di node itu diabaikan; di bawah "Every Frame" ia menjadi pengulang berkala (mis. suara tiap 20 detik). Timer direset saat Play atau pindah scene.
- Node "Set Active": nyalakan atau matikan objek menurut nama (semua objek bernama itu; nama kosong = objek ini sendiri). Objek mati tidak digambar, tidak bertabrakan, dan skripnya berhenti; objek yang dinyalakan tidak menjalankan On Start lagi, jadi taruh logikanya di Every Frame/On Collision atau gerakkan lewat objek lain. Mematikan diri sendiri menghentikan sisa rantai. Trik: buat objek kosong "Director" yang menyalakan monster atau pintu lewat Wait + Set Active, sementara monster dimatikan di Inspector sejak awal.
- Keduanya sudah punya test inti (tests/test_core.cpp: TestWaitAndActive). Tampilan node di editor (main.cpp) belum dikompilasi di sini.


Gelap & senter: Add Component "Darkness" (cahaya sekitar 0..1) dan "Flashlight" (jangkauan, sudut, intensitas) pada objek Empty. Senter selalu memancar dari Camera aktif.
Siang/malam: Set Active pada objek ber-Darkness. Segitiga yang melewati kamera kini dipotong (tidak lagi dibuang). Senter kini menghasilkan bayangan (lihat v40).
Pengaturan grafis (Pengaturan > Grafis, layar "graphics"): Kualitas Senter (Rendah/Sedang/Tinggi), Rumput (Mati/Sedikit/Penuh), Kecerahan, VSync. Layar "settings"/"graphics" buatan sendiri perlu menambah elemen berbind light/grass/brightness/vsync.
Tab: buat satu layar per tab dengan deretan tombol yang sama di atas, beraksi tab:<nama layar>.
Desktop (DSPlayer): Pengaturan > Grafis punya Mode Layar (Jendela/Borderless/Eksklusif) dan Resolusi dari daftar monitor (bind mode/resolution).
Sound Loop: isi kolom Sound objek (.wav), tambah komponen Sound Loop (radius, volume); hanya di DSPlayer. Suaranya 3D: makin jauh makin pelan dan berpanning kiri/kanan menurut arah sumber terhadap Camera (radius 0 = terdengar merata di mana saja).
Sun Shadow: tambah pada objek Light; Cube menghalangi cahaya Light (per segitiga, berat di scene besar). Terlihat saat siang.
Node "Dialog" (teks + detik) dan "Objective" (teks tujuan; kosong = hapus) tampil di layar. Keduanya hilang saat pindah/mulai ulang scene, tetapi IKUT tersimpan di save (dialog yang sedang tampil dilanjutkan dengan sisa waktunya).
Siang ke malam bertahap: di komponen Darkness isi Cahaya akhir dan Lama berubah (detik). Berjalan sekali; progresnya ikut tersimpan di save (transisi dilanjutkan dari titik yang sama setelah Load Game).
Cutscene kamera: letakkan objek Empty sebagai titik, lalu node "Glide To" di Camera (nama titik + detik). Rangkai dengan Wait. Jika Camera memakai Follow, ia kembali ke pemain setelah selesai. Pemain tidak otomatis dikunci.

Save (format DSSAVE|2; DSSAVE|1 lama tetap terbaca): selain scene, variabel, dan posisi/rotasi/skala/aktif objek, kini tersimpan juga Dialog yang sedang tampil (+ sisa detik), Objective, layar HUD yang disembunyikan (Show/Hide HUD), dan progres siang ke malam bertahap (komponen Darkness: cahaya sekarang dan waktu berjalan).
Yang masih TIDAK disimpan: kecepatan Rigidbody, status animasi komponen, objek yang ditambah/dihapus saat main, efek kamera (goyang/kilat/fade) dan kunci input.

Jumpscare & cutscene (tiga node baru, src/core/fx.*):
- "Look At": Camera aktif (bawaan; atau objek pemilik node bila "Putar Camera aktif" dimatikan) menoleh halus ke objek bernama X selama N detik. Mode setelah menoleh: berhenti, tetap menatap sekian detik (mengikuti target yang bergerak), atau tetap menatap sampai ada node Look At bernama kosong. Menimpa Mouse Look dan Glide To pada rotasi X/Y.
- "Camera FX": Goyang layar, Kilat (putih/merah/hitam), Fade keluar (layar menggelap, tetap gelap sampai Fade masuk), Fade masuk. Lama dan kekuatan diatur di node. Fade ikut terbawa saat pindah scene (fade keluar -> Load Scene -> fade masuk). Dibersihkan saat Play/Mulai Ulang.
- "Lock Input": kunci input pemain (tombol, mouse look, sentuh) selama cutscene/jumpscare; skrip tetap jalan. Buka lagi dengan node yang sama (tidak dicentang). Menu Pause (Esc) tetap bisa dibuka.
Contoh jumpscare (taruh di objek "Director", dipicu On Collision pada trigger): Lock Input (on) -> Set Active "Monster" -> Look At "Monster" (0.2 dtk, tetap menatap) -> Camera FX Goyang (0.8) -> Camera FX Kilat merah (0.3) -> Play Sound -> Wait 1.5 -> Camera FX Fade keluar (0.5) -> Load Scene GameOver. Look At cukup diletakkan di Director karena memutar Camera aktif.
Catatan: efek digambar oleh DSPlayer dan Game view editor. Look At dan goyang layar dihitung di inti engine dan sudah punya test (tests/test_core.cpp: TestLookAtFxAndLock, TestSaveUiAndDarkness); gambar overlay dan tampilan node di editor (main.cpp, player.cpp) belum dikompilasi di sini.

Suara 3D (src/core/audio3d.*, DSPlayer): node Play Sound punya kolom "jangkauan" (unit) dan volume. Jangkauan > 0 = suara 3D dari posisi objek pemilik node: pelan menurut jarak (sama dengan Sound Loop), dan berpanning kiri/kanan menurut arah sumber terhadap Camera aktif (hukum daya-konstan; sangat dekat = tengah). Jangkauan 0 = suara biasa seperti sebelumnya.
Panning mengikuti gerak: pemain menoleh/berjalan atau sumber bergerak, gain kiri/kanan diperbarui tiap frame (antrean audio ~125 ms, perubahan gain dihaluskan sehingga tanpa bunyi klik). Semua .wav (mono/stereo, format apa pun yang dikenal SDL) diubah sekali ke stereo float32 saat pertama dipakai; maksimal 48 suara bersamaan.
Tips horor: letakkan Play Sound 3D di objek monster (Every Frame -> Wait 0.6 -> Play Sound "langkah.wav", jangkauan 15) agar langkahnya terdengar mendekat dari arah yang benar; atau pasang Sound Loop pada radio/pintu. Pembedaan depan/belakang, gema, dan oklusi dinding ditambahkan di v40.
Di editor, Play Sound 3D diputar sebagai suara biasa (panning hanya di DSPlayer). Android/iOS/Web belum punya DSPlayer. Logika pan dan jarak ada test unit (TestSpatialAudio); pengiriman audio di player.cpp diperiksa dengan SDL tiruan, belum dengan perangkat audio sungguhan.

DSPlayer di Android + kontrol lihat sentuh (v38):
- APK Android kini berisi DSPlayer (game, tanpa editor) secara bawaan. Library yang dimuat dipilih di android/app/build.gradle lewat `-PmainLib=DSPlayer` (bawaan) atau `-PmainLib=DSEngine` (editor lama); `DSActivity` membacanya dari resource `ds_main_lib`.
- Aset + project.dsproj dibaca dari APK lalu disalin ke penyimpanan app oleh src/mobile_assets.* (diulang otomatis bila isi paket berubah). Save (saves/) dan player_settings.txt ditulis di folder yang sama dan tidak ikut terhapus.
- Android: layar penuh, orientasi landscape (sensorLandscape di manifest), kontrol sentuh selalu aktif, renderer "opengl" dipetakan ke opengles2, tombol Back/ke latar belakang membuka menu Pause.
- Lihat dengan sentuhan: satu jari yang mendarat di luar tombol/joystick/tombol jeda dan digeser memutar kamera lewat komponen Mouse Look (mode "Selalu" maupun "Tahan klik kanan"; Lock Input tetap mengunci). Sensitivitas = sensitivitas Mouse Look; pengali khusus sentuh ada di `kTouchLookSens` (src/player.cpp). Satu geseran selebar layar ~ 1280 x sensitivitas derajat.
- Inti engine: `ScriptInput::lookTouch` (src/core/script.h), test: TestMouseLook.
- Belum diuji: build DSPlayer Android (hanya sintaks diperiksa dengan SDL tiruan), jalan di perangkat nyata, performa renderer di HP. iOS/Web masih memakai editor.

API Grafis di pengaturan game (v39):
- Pengaturan > Grafis punya slider "API Grafis": Bawaan (pilihan Build Settings proyek) atau salah satu driver renderer SDL yang tersedia di perangkat itu (OpenGL, OpenGL ES, Vulkan, Direct3D 11/12, Metal, Software; renderer eksperimental "gpu" tidak ditawarkan). Tersimpan sebagai `api=<driver>` di player_settings.txt.
- Berlaku setelah game dibuka ulang (renderer dibuat sekali saat start). Tanda "*" di label berarti pilihan menunggu dibuka ulang.
- Prioritas saat start: `--gfx=` > pilihan pemain > Build Settings (project.dsproj / DS_DEFAULT_GFX) > otomatis. Bila driver pilihan pemain gagal dibuat, DSPlayer memakai bawaan proyek lalu otomatis, dan pilihan tersimpan dikembalikan ke "Bawaan".
- Layar "graphics" bawaan sudah memuat slider ini (jarak antarbaris dirapatkan agar muat di tinggi acuan 720). Layar "graphics" buatan sendiri di UI Editor perlu menambah Slider dengan pengaturan "api".
- Test: TestUI (pilihan bertahap, tanda "*", simpan/muat, nama tidak valid -> Bawaan).

v40 (kekurangan yang ditutup):
- Bayangan senter: sinar dari permukaan ke Camera yang terhalang Cube atau Sphere (objek aktif lain) tidak diterangi senter. Pengaturan grafis "Kualitas Senter" Rendah mematikan bayangan senter (lebih ringan). Sun Shadow kini juga dihalangi Sphere. Test: TestTorchShadow.
- Audio 3D (DSPlayer, src/core/audio3d.*): sumber di belakang pendengar lebih pelan dan teredam (low-pass); sumber jauh mendapat gema lebih banyak (~90 ms, meluruh); dinding (Cube aktif) di antara pendengar dan sumber meredam volume dan nada tinggi (tiap dinding x0.55 volume, maks 4). Cube yang berisi pendengar/sumber (mis. lantai atau ruangan besar) tidak dihitung dinding. Hanya Cube yang dianggap dinding, bukan Mesh. Test: TestAudioFx.
- Animasi model: komponen "Mesh Animation" pada objek Mesh. Siapkan urutan OBJ monster_0.obj, monster_1.obj, ... (Mesh = frame 0), isi jumlah frame, fps, berulang. Bukan rig/skeleton: tiap frame model terpisah, jadi file lebih besar. Tiap frame dinormalisasi ke 1 unit sendiri, jadi pastikan ukuran semua frame mirip. Test: TestMeshAnim.
- Animasi skeleton (rig + skinning): komponen "Skeleton Animation" pada objek Mesh yang berisi model `.glb` atau `.gltf` (glTF 2.0) dengan skin. Pilih klip (nomor), kecepatan, berulang. Tekstur lewat kolom Texture (material glTF diabaikan). Batas 128 tulang per model; hanya skin pertama yang dipakai; sparse accessor dan morph target belum didukung; `.gltf` boleh memakai buffer base64 atau file `.bin` di folder yang sama (path keluar folder ditolak). Model dicerminkan di sumbu X ke sistem koordinat engine dan dinormalisasi ke 1 unit seperti OBJ. Kode: core/skeleton.h/.cpp. Data sudah berbentuk siap-GPU (vertex pos/uv/joints[4]/weights[4], palet tulang = matriks 4x4 per tulang), tetapi skinning saat ini masih dihitung di CPU (`SkinPose`) karena renderer masih SDL_Renderer. Test: TestSkeleton.
- Oklusi suara: penghalang (Cube aktif) dibangun sekali per frame menjadi larik `OccBox` (sumbu dunia sudah dihitung), lalu dipakai semua suara; `AudioOcclusionBatch` memproses banyak sumber sekaligus. Hasilnya identik dengan algoritma lama (diuji pada 600 garis acak). Test: TestOcclusionBatch.

- DSPlayer untuk iOS dan Web: target DSPlayer kini juga dibangun untuk iOS (DSPlayer-iOS-unsigned.ipa) dan Web (artifact DSPlayer-Web: index.html + wasm + data). Editor tetap tersedia. Di Web, save dan pengaturan memakai penyimpanan sementara browser (hilang saat tab ditutup). Pada iOS dan Web, jalankan lewat build CI; belum diuji di perangkat nyata.
- Performa: objek di luar kerucut pandang dibuang sebelum diproses (bola pembatas; Terrain tidak). Renderer tetap CPU (painter's algorithm); scene besar dengan mesh padat masih bisa lambat. Test: TestFrustumCull.
Yang diperiksa di v40: seluruh test inti lulus dan main.cpp, player.cpp, ttf_text.cpp, mobile_assets.cpp lolos pemeriksaan sintaks terhadap header SDL3 3.2.10 + ImGui 1.91.9. Belum dijalankan penuh (link, audio, tampilan) dan belum diuji di perangkat nyata.
