// UI game: layar berisi elemen (Panel/Label/Button/Slider/Toggle), menu Pause + Pengaturan bawaan, dan pengaturan pemain.
// Murni logika (tanpa SDL/ImGui): player/editor tinggal menggambar daftar UIDraw dan mengirim pointer/keyboard.
// Tata letak: koordinat acuan 1280x720, diskalakan seragam (min(w/1280, h/720)); elemen berpivot di tengah,
// posisi = anchor (ax,ay = 0..1 dari ukuran layar) + offset (ox,oy dalam satuan acuan).
#pragma once
#include <map>
#include <string>
#include <utility>
#include <vector>

enum UIKind { UI_Panel = 0, UI_Label = 1, UI_Button = 2, UI_Slider = 3, UI_Toggle = 4 };

// action (Button): "resume", "restart", "quit", "back", "open:<nama layar>", "tab:<nama layar>" (ganti layar sekarang, untuk tab), "scene:<path scene>" (pindah scene, mis. menu utama -> game), "save:<slot>" / "load:<slot>" (progres, slot 1..9).
// bind (Slider/Toggle): "api" (API grafis renderer: Bawaan proyek atau salah satu driver SDL yang tersedia; berlaku setelah game dibuka ulang), "volume" (0..1), "fullscreen" (0/1), "touch" (0/1), "light" (kualitas senter), "grass" (rumput: Mati/Sedikit/Penuh), "brightness" (0..1), "vsync" (0/1), "mode" (Jendela/Borderless/Eksklusif), "resolution".
// image = path aset relatif terhadap Assets (.png/.jpg/.bmp), digambar menggantikan warna polos; kosong = warna bawaan.
// font = path aset relatif terhadap Assets (.ttf/.otf, mis. Fonts/Outfit-Bold.ttf); kosong = font bawaan.
struct UIElem { int kind = UI_Label; std::string text, action, bind, image, font; float ax = 0.5f, ay = 0.5f, ox = 0, oy = 0, w = 320, h = 56; };
// dim = gelap latar (0..1). hud = layar selalu tampil saat game berjalan (skor, nyawa, dll): tidak menjeda dan tidak bisa disentuh.
// Teks elemen boleh memuat {nama} = isi variabel Visual Script (mis. "Skor: {skor}"); variabel tak ada = 0.
struct UIScreen { std::string name; float dim = 0.6f; std::vector<UIElem> elems; bool hud = false; };

struct GameSettings { float volume = 1.f; bool fullscreen = false, showTouch = true; float light = 0.5f, grass = 1.f, brightness = 0.5f; bool vsync = true; bool exclusive = false; int resW = 0, resH = 0; std::string api; }; // exclusive berlaku bila fullscreen; resW 0 = bawaan proyek
// api = nama driver renderer SDL (mis. "opengl", "opengles2", "vulkan", "software"); kosong = ikuti pilihan Build Settings proyek (hanya nama huruf kecil/angka/_ yang diterima).
std::string SettingsText(const GameSettings& s);          // baris "kunci=nilai"
GameSettings ParseSettings(const std::string& text);      // nilai tak valid -> bawaan, volume di-clamp 0..1
bool SaveSettings(const char* path, const GameSettings& s);
bool LoadSettings(const char* path, GameSettings& out);   // false bila file tidak ada

// Layar buatan sendiri disimpan di Assets/UI/screens.dsui (teks, header "DSUI|3"; "DSUI|2" tanpa font dan "DSUI|1" tanpa gambar tetap terbaca):
//   screen|nama|dim|hud   (hud boleh tidak ada = 0)   lalu baris   elem|kind|ax|ay|ox|oy|w|h|action|bind|gambar|font|teks   milik layar di atasnya (v2: tanpa kolom font; v1: tanpa gambar dan font).
std::string ScreensText(const std::vector<UIScreen>& v);
bool ParseScreens(const std::string& text, std::vector<UIScreen>& out); // false bila header tidak dikenal; nilai di-clamp
bool SaveScreens(const char* path, const std::vector<UIScreen>& v);
bool LoadScreens(const char* path, std::vector<UIScreen>& out);

// Satu item gambar hasil layout (urut dari belakang ke depan).
struct UIDraw { int kind; float x, y, w, h; std::string text; float value; bool hot, down, focus; std::string image = {}, font = {}; }; // x,y = pojok kiri atas (piksel)
struct UIEvents { bool resume = false, restart = false, quit = false, changed = false; std::string loadScene; int saveSlot = 0, loadSlot = 0; }; // loadScene = path scene dari tombol "scene:<path>"          // changed = GameSettings berubah

class UIMenu {
public:
    UIMenu();                       // memuat layar bawaan "pause" dan "settings"
    GameSettings settings;
    const std::map<std::string, float>* vars = nullptr; // variabel untuk {nama} di teks (milik pemanggil)
    std::vector<std::pair<int, int>> resolutions = {{1280, 720}, {1600, 900}, {1920, 1080}}; // player menggantinya dengan daftar monitor
    std::vector<std::string> apis = {""}; // pilihan API grafis: indeks 0 = "" (Bawaan proyek), sisanya driver renderer yang tersedia (diisi player)
    std::string activeApi, defaultApi;    // driver yang sedang dipakai, dan driver bawaan proyek (untuk tanda "*" = menunggu dibuka ulang)
    static std::string ApiName(const std::string& driver); // nama tampilan, mis. "opengles2" -> "OpenGL ES"
    std::vector<UIScreen> screens;  // boleh ditambah/diganti (layar buatan sendiri)

    void Merge(const std::vector<UIScreen>& v); // ganti layar bernama sama, tambah yang baru; "pause"/"settings" bawaan tetap ada bila tidak diganti
    bool Open(const std::string& screen); // false bila nama tidak ada; menumpuk di atas layar yang terbuka
    void Close();                         // tutup semua
    bool Active() const { return !stack_.empty(); } // true = game harus dijeda
    const UIScreen* Current() const;

    void Toggle(UIEvents& ev);      // Esc/Back: tertutup -> buka "pause"; terbuka -> kembali satu layar (dari layar pertama = Lanjutkan)
    void Back(UIEvents& ev);
    void Pointer(float px, float py, bool down, float w, float h, UIEvents& ev); // panggil tiap frame (mouse/sentuh)
    void Nav(int dy);               // keyboard/gamepad: pindah fokus (-1 atas, +1 bawah)
    void Adjust(int dx, UIEvents& ev); // kiri/kanan: ubah slider/toggle yang difokus
    void Confirm(UIEvents& ev);     // Enter/Space: aktifkan elemen yang difokus

    void Layout(float w, float h, std::vector<UIDraw>& out) const;
    void SetHud(const std::string& name, bool visible); // tampil/sembunyi layar hud (runtime, tidak disimpan)
    bool HudVisible(const std::string& name) const;
    void ShowAllHud() { hidden_.clear(); dialog_.clear(); objective_.clear(); dialogLeft_ = 0; }
    // Untuk save/load: salin dialog aktif (+ sisa detik), tujuan, dan layar HUD yang disembunyikan; Import mengganti semuanya.
    void Export(std::string& dialog, float& dialogLeft, std::string& objective, std::vector<std::string>& hiddenHud) const { dialog = dialog_; dialogLeft = dialogLeft_; objective = objective_; hiddenHud = hidden_; }
    void Import(const std::string& dialog, float dialogLeft, const std::string& objective, const std::vector<std::string>& hiddenHud) { dialog_ = dialog; dialogLeft_ = dialog.empty() ? 0.f : (dialogLeft > 0.f ? dialogLeft : 3.f); objective_ = objective; hidden_ = hiddenHud; }
    void Say(const std::string& t, float seconds) { dialog_ = t; dialogLeft_ = seconds > 0 ? seconds : 3.f; }
    void SetObjective(const std::string& t) { objective_ = t; }
    void Tick(float dt) { if (dialogLeft_ > 0 && (dialogLeft_ -= dt) <= 0) dialog_.clear(); }
    void LayoutHud(float w, float h, std::vector<UIDraw>& out) const; // semua layar hud; out[0] = entri "dim" bernilai 0 (indeks sama dengan Layout)

private:
    std::string dialog_, objective_; float dialogLeft_ = 0;
    std::vector<std::string> hidden_; // layar hud yang sedang disembunyikan
    std::vector<int> stack_;
    int focus_ = 0, hover_ = -1, pressed_ = -1; bool prevDown_ = false;
    struct R { float x, y, w, h; };
    static void RectsOf(const UIScreen& s, float w, float h, std::vector<R>& r);
    void Rects(float w, float h, std::vector<R>& r) const;
    std::string Text(const std::string& t) const;
    std::vector<int> Interactive() const;
    float GetBind(const std::string& b) const;
    void SetBind(const std::string& b, float v, UIEvents& ev);
    void Activate(int i, UIEvents& ev);
    void DoAction(const std::string& a, UIEvents& ev);
    std::string Label(const UIElem& e) const;
};
