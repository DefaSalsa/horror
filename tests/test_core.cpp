// Test unit inti engine (scene + script + log). Tanpa framework: keluar dengan kode != 0 bila ada yang gagal.
#include "core/scene.h"
#include "core/script.h"
#include "core/log.h"
#include "core/physics.h"
#include "core/image.h"
#include "core/obj.h"
#include "core/assets.h"
#include "core/fonts.h"
#include "core/render.h"
#include "core/gfx.h"
#include "core/sim.h"
#include "core/touch.h"
#include "core/keys.h"
#include "core/ui.h"
#include "core/save.h"
#include "core/audio3d.h"
#include "core/skeleton.h"
#include <filesystem>
#include <fstream>
#include <map>
#include <iterator>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("GAGAL %s:%d  %s\n", __FILE__, __LINE__, #c); g_fail++; } } while (0)
static bool Near(float a, float b) { return std::fabs(a - b) < 1e-4f; }

static Obj MakeObj(const char* name) {
    Obj o{}; o.name = name; o.active = true; o.type = 2;
    for (int k = 0; k < 3; k++) o.scl[k] = 1.f;
    return o;
}

static void TestRoundTrip() {
    std::vector<Obj> v;
    Obj a = MakeObj("Cube"); a.pos[0] = 1.5f; a.pos[1] = -2.f; a.rot[1] = 90.f;
    a.comps.push_back(Comp{0, {0, 45, 0}, {0, 0, 0}});
    a.nodes.push_back(VNode{2, 10, 20, {0, 0, 0}, 1, 3});
    a.nodes.push_back(VNode{10, 30, 40, {1, 2, 3}, -1, 0});
    v.push_back(a);
    std::vector<Obj> r;
    CHECK(ParseScene(SceneText(v), r));
    CHECK(r.size() == 1);
    CHECK(r[0].name == "Cube" && Near(r[0].pos[0], 1.5f) && Near(r[0].pos[1], -2.f) && Near(r[0].rot[1], 90.f));
    CHECK(r[0].comps.size() == 1 && r[0].comps[0].kind == 0 && Near(r[0].comps[0].v[1], 45.f));
    CHECK(r[0].nodes.size() == 2 && r[0].nodes[0].next == 1 && r[0].nodes[0].key == 3 && Near(r[0].nodes[1].v[2], 3.f));
}

static void TestNameEscaping() {
    std::vector<Obj> v{MakeObj("a|b%c|d%7Ce")};
    std::vector<Obj> r;
    CHECK(ParseScene(SceneText(v), r));
    CHECK(r.size() == 1 && r[0].name == "a|b%c|d%7Ce");
    // nama dengan baris baru tidak boleh merusak file
    std::vector<Obj> v2{MakeObj("x\ny"), MakeObj("Kedua")};
    std::vector<Obj> r2;
    CHECK(ParseScene(SceneText(v2), r2));
    CHECK(r2.size() == 2 && r2[0].name == "x\ny" && r2[1].name == "Kedua");
}

static void TestLegacyV1() {
    // File lama: tanpa header, nama apa adanya
    const char* t = "O|Player%1|2|1|1|2|3|0|0|0|1|1|1\nC|1|1|0|0\nN|2|0|0|0|0|0|-1|1\n";
    std::vector<Obj> r;
    CHECK(ParseScene(t, r));
    CHECK(r.size() == 1 && r[0].name == "Player%1" && r[0].comps.size() == 1 && r[0].nodes.size() == 1);
}

static void TestBadInput() {
    std::vector<Obj> r;
    CHECK(!ParseScene("DSSCENE|99\nO|X|0|1|0|0|0|0|0|0|1|1|1\n", r)); // versi masa depan ditolak
    CHECK(ParseScene("", r) && r.empty());
    CHECK(ParseScene("sampah\nC|1|1|1|1\nN|0|0|0|0|0|0|-1|0\n", r) && r.empty()); // C/N tanpa O diabaikan
    // NaN/inf dibersihkan, indeks next & key di luar jangkauan dikoreksi
    const char* t = "DSSCENE|2\nO|X|0|1|nan|inf|0|0|0|0|1|1|1\nN|0|0|0|0|0|0|57|99\nN|2|0|0|0|0|0|-5|-1\n";
    CHECK(ParseScene(t, r) && r.size() == 1);
    CHECK(std::isfinite(r[0].pos[0]) && std::isfinite(r[0].pos[1]));
    CHECK(r[0].nodes.size() == 2 && r[0].nodes[0].next == -1 && r[0].nodes[0].key == 0 && r[0].nodes[1].next == -1 && r[0].nodes[1].key == 0);
    // baris sangat panjang (dulu terpotong buffer 512) tetap terbaca
    std::string longName(2000, 'n');
    std::vector<Obj> v{MakeObj(longName.c_str())};
    CHECK(ParseScene(SceneText(v), r) && r.size() == 1 && r[0].name == longName);
}

static void TestFileIO() {
    std::vector<Obj> v{MakeObj("Disk")}; v[0].pos[2] = 7.f;
    const char* path = "ds_test_scene.dsscene";
    CHECK(SaveScene(path, v));
    std::vector<Obj> r;
    CHECK(LoadScene(path, r) && r.size() == 1 && r[0].name == "Disk" && Near(r[0].pos[2], 7.f));
    remove(path);
    CHECK(!LoadScene("tidak_ada/x.dsscene", r));
    CHECK(!SaveScene("tidak_ada/x.dsscene", v));
}

static void TestScript() {
    ScriptInput none;
    { // Every Frame -> Move
        Obj o = MakeObj("m");
        o.nodes = {VNode{1, 0, 0, {0, 0, 0}, 1, 0}, VNode{10, 0, 0, {2, 0, 0}, -1, 0}};
        RunScript(o, 0.5f, false, none);
        CHECK(Near(o.pos[0], 1.f));
    }
    { // On Start hanya saat justStarted
        Obj o = MakeObj("s");
        o.nodes = {VNode{0, 0, 0, {0, 0, 0}, 1, 0}, VNode{12, 0, 0, {5, 6, 7}, -1, 0}};
        RunScript(o, 0.1f, false, none);
        CHECK(Near(o.pos[0], 0.f));
        RunScript(o, 0.1f, true, none);
        CHECK(Near(o.pos[0], 5.f) && Near(o.pos[2], 7.f));
    }
    { // On Key memakai input yang diberikan
        Obj o = MakeObj("k");
        o.nodes = {VNode{2, 0, 0, {0, 0, 0}, 1, 2}, VNode{11, 0, 0, {0, 90, 0}, -1, 0}};
        RunScript(o, 1.f, false, none);
        CHECK(Near(o.rot[1], 0.f));
        ScriptInput in; in.down[1] = true; // tombol lain, tidak boleh memicu
        RunScript(o, 1.f, false, in);
        CHECK(Near(o.rot[1], 0.f));
        in.down[2] = true;
        RunScript(o, 1.f, false, in);
        CHECK(Near(o.rot[1], 90.f));
    }
    { // Log hanya saat "fresh" (tombol baru ditekan)
        LogClear();
        Obj o = MakeObj("L");
        o.nodes = {VNode{2, 0, 0, {0, 0, 0}, 1, 0}, VNode{13, 0, 0, {0, 0, 0}, -1, 0}};
        ScriptInput held; held.down[0] = true;
        RunScript(o, 0.1f, false, held);
        CHECK(LogSnapshot().empty());
        held.pressed[0] = true;
        RunScript(o, 0.1f, false, held);
        CHECK(LogSnapshot().size() == 1);
    }
    { // Siklus node tidak boleh hang (maks 32 langkah)
        Obj o = MakeObj("c");
        o.nodes = {VNode{1, 0, 0, {0, 0, 0}, 1, 0}, VNode{10, 0, 0, {1, 0, 0}, 1, 0}};
        RunScript(o, 1.f, false, none);
        CHECK(o.pos[0] > 0.f && o.pos[0] <= 33.f);
    }
}


static Obj Body(const char* name, float x, float y, int shape, bool dyn, bool trigger = false) {
    Obj o = MakeObj(name); o.pos[0] = x; o.pos[1] = y;
    o.comps.push_back(Comp{CK_Collider, {(float)shape, trigger ? 1.f : 0.f, 0}, {0, 0, 0}});
    if (dyn) o.comps.push_back(Comp{CK_Rigidbody, {1.f, 0.f, 0.f}, {0, 0, 0}});
    return o;
}
static Comp* Rb(Obj& o) { for (Comp& c : o.comps) if (c.kind == CK_Rigidbody) return &c; return nullptr; }

static void TestOverlap() {
    Shape a, b; V3 m;
    Obj o1 = Body("a", 0, 0, 0, false), o2 = Body("b", 0.8f, 0.5f, 0, false);
    CHECK(ShapeOf(o1, a) && ShapeOf(o2, b));
    CHECK(Overlap(a, b, m));
    CHECK(Near(m.x, -0.2f) && Near(m.y, 0.f)); // penetrasi x=0.2 < y=0.5 -> a didorong ke -x
    Obj o3 = Body("c", 3, 0, 0, false);
    ShapeOf(o3, b);
    CHECK(!Overlap(a, b, m));
    Obj s1 = Body("s1", 0, 0, 1, false), s2 = Body("s2", 0.8f, 0, 1, false);
    ShapeOf(s1, a); ShapeOf(s2, b);
    CHECK(Overlap(a, b, m) && Near(m.x, -0.2f)); // r=0.5 keduanya, jarak 0.8 -> penetrasi 0.2
    Obj bx = Body("bx", 0.9f, 0, 0, false), sp = Body("sp", 0, 0, 1, false);
    ShapeOf(sp, a); ShapeOf(bx, b);
    CHECK(Overlap(a, b, m) && Near(m.x, -0.1f));  // bola r=0.5, sisi kiri box di x=0.4 -> penetrasi 0.1
    Obj none = MakeObj("n");
    CHECK(!ShapeOf(none, a));
}

static void TestFallAndLand() {
    std::vector<Obj> w;
    w.push_back(Body("ground", 0, -1, 0, false)); w[0].scl[0] = 20.f;
    w.push_back(Body("ball", 0, 3, 0, true));
    Physics ph; std::vector<char> en;
    for (int i = 0; i < 240; i++) ph.Step(w, 1.f / 60.f, en);
    // bola bersandar di atas ground: ground atas y=-0.5, bola setengah tinggi 0.5 -> pusat y ~ 0
    CHECK(std::fabs(w[1].pos[1] - 0.f) < 0.02f);
    CHECK(Near(w[0].pos[1], -1.f)); // benda statis tidak bergerak
    CHECK(std::fabs(Rb(w[1])->st[1]) < 1.f); // sudah diam
}

static void TestBounce() {
    std::vector<Obj> w;
    w.push_back(Body("ground", 0, -1, 0, false)); w[0].scl[0] = 20.f;
    w.push_back(Body("ball", 0, 4, 0, true)); Rb(w[1])->v[1] = 0.8f;
    Physics ph; std::vector<char> en;
    float maxAfter = -100.f; bool hit = false;
    for (int i = 0; i < 300; i++) {
        ph.Step(w, 1.f / 60.f, en);
        if (en[1]) hit = true;
        if (hit && i > 60) maxAfter = std::max(maxAfter, w[1].pos[1]);
    }
    CHECK(hit);
    CHECK(maxAfter > 0.5f); // memantul lagi ke atas, tidak langsung diam
}

static void TestTriggerAndKinematic() {
    std::vector<Obj> w;
    w.push_back(Body("zone", 0, 0, 0, false, true));       // trigger statis
    w.push_back(Body("mover", 5, 0, 0, true));             // dinamis
    Rb(w[1])->v[0] = 0.f;                                  // tanpa gravitasi
    Rb(w[1])->st[0] = -4.f;                                // bergerak ke kiri 4 unit/detik
    Physics ph; std::vector<char> en;
    bool entered = false; float xMin = 99.f;
    for (int i = 0; i < 180; i++) {
        ph.Step(w, 1.f / 60.f, en);
        if (en[0] && en[1]) entered = true;
        xMin = std::min(xMin, w[1].pos[0]);
    }
    CHECK(entered);
    CHECK(xMin < -2.f); // trigger tidak menghalangi
    // kinematic tidak digerakkan fisika
    std::vector<Obj> k; k.push_back(Body("k", 0, 5, 0, true)); Rb(k[0])->v[2] = 1.f;
    for (int i = 0; i < 60; i++) ph.Step(k, 1.f / 60.f, en);
    CHECK(Near(k[0].pos[1], 5.f));
}

static void TestEnterOnce() {
    std::vector<Obj> w;
    w.push_back(Body("ground", 0, -1, 0, false)); w[0].scl[0] = 20.f;
    w.push_back(Body("ball", 0, 0.2f, 0, true));
    Physics ph; std::vector<char> en;
    int enters = 0;
    for (int i = 0; i < 120; i++) { ph.Step(w, 1.f / 60.f, en); enters += en[1]; }
    CHECK(enters == 1); // bersandar terus-menerus hanya dihitung sekali
    ph.Reset();
    ph.Step(w, 1.f / 60.f, en);
    CHECK(en[1] == 1);  // setelah Reset dihitung lagi
}

static void TestDynamicPair() {
    std::vector<Obj> w;
    w.push_back(Body("a", 0, 0, 0, true)); w.push_back(Body("b", 0.5f, 0, 0, true));
    for (Obj& o : w) Rb(o)->v[0] = 0.f;
    Physics ph; std::vector<char> en;
    for (int i = 0; i < 30; i++) ph.Step(w, 1.f / 60.f, en);
    CHECK(std::fabs(w[1].pos[0] - w[0].pos[0]) >= 0.99f); // terpisah minimal 1 unit (tidak menembus)
}

static void TestCollisionEvent() {
    Obj o = MakeObj("c");
    o.nodes = {VNode{NODE_ON_COLLISION, 0, 0, {0, 0, 0}, 1, 0}, VNode{12, 0, 0, {9, 9, 9}, -1, 0}};
    ScriptInput none;
    RunScript(o, 0.1f, false, none, false);
    CHECK(Near(o.pos[0], 0.f));
    RunScript(o, 0.1f, false, none, true);
    CHECK(Near(o.pos[0], 9.f));
    // scene round-trip menyimpan Collider/Rigidbody
    std::vector<Obj> v{Body("rb", 1, 2, 1, true, true)}, r;
    CHECK(ParseScene(SceneText(v), r) && r.size() == 1 && r[0].comps.size() == 2);
    CHECK(r[0].comps[0].kind == CK_Collider && Near(r[0].comps[0].v[0], 1.f) && Near(r[0].comps[0].v[1], 1.f));
    CHECK(r[0].comps[1].kind == CK_Rigidbody && Near(r[0].comps[1].v[0], 1.f));
}

#ifndef DS_TEST_DATA
#define DS_TEST_DATA "tests/data"
#endif
static std::vector<uint8_t> ReadAll(const std::string& p) {
    std::ifstream f(p, std::ios::binary);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

static void TestPNG() {
    const char* names[] = {"rgba_l0", "rgba_l1", "rgba_l9", "rgb_big", "gray8", "graya", "pal8_trns", "pal4", "bw1", "gray16",
                         "rgba_l9_i", "rgb_big_i", "gray8_i", "graya_i", "pal8_trns_i", "pal4_i", "bw1_i", "gray16_i"};
    for (const char* n : names) {
        std::string base = std::string(DS_TEST_DATA) + "/" + n;
        Image img; std::string err;
        bool ok = LoadPNGFile((base + ".png").c_str(), img, &err);
        if (!ok) printf("  %s: %s\n", n, err.c_str());
        CHECK(ok);
        std::vector<uint8_t> gold = ReadAll(base + ".rgba");
        CHECK(!gold.empty());
        CHECK(ok && img.w > 0 && img.h > 0 && img.rgba.size() == (size_t)img.w * img.h * 4);
        bool same = ok && img.rgba == gold;
        if (!same) printf("  %s: piksel berbeda dari Pillow\n", n);
        CHECK(same);
    }
    Image img; std::string err;
    CHECK(!LoadPNGFile((std::string(DS_TEST_DATA) + "/interlaced.png").c_str(), img, &err) && err.find("interlace") != std::string::npos);
    CHECK(!LoadPNGFile("tidak_ada.png", img, &err));
    // data rusak/terpotong tidak boleh crash
    std::vector<uint8_t> good = ReadAll(std::string(DS_TEST_DATA) + "/rgb_big.png");
    for (size_t cut : {(size_t)0, (size_t)7, (size_t)30, good.size() / 2, good.size() - 40})
        CHECK(!DecodePNG(good.data(), cut, img, &err));
    std::vector<uint8_t> bad = good;
    for (size_t i = 60; i < bad.size() && i < 400; i += 3) bad[i] ^= 0x5A; // rusakkan isi IDAT
    DecodePNG(bad.data(), bad.size(), img, &err); // hasil bebas, yang penting tidak crash (ASan/UBSan)
    std::vector<uint8_t> out;
    CHECK(!Inflate(good.data(), 3, out));
    // fuzz deterministik: mutasi acak tidak boleh crash/hang/akses di luar batas (dicek ASan/UBSan)
    uint32_t seed = 12345u;
    auto rnd = [&]() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; };
    for (const char* n : {"rgba_l1", "pal4", "gray16", "rgb_big"}) {
        std::vector<uint8_t> src = ReadAll(std::string(DS_TEST_DATA) + "/" + n + ".png");
        for (int it = 0; it < 150; it++) {
            std::vector<uint8_t> m = src;
            int edits = 1 + (int)(rnd() % 4);
            for (int e = 0; e < edits; e++) m[rnd() % m.size()] = (uint8_t)rnd();
            if (rnd() % 5 == 0) m.resize(rnd() % m.size());
            Image tmp; DecodePNG(m.data(), m.size(), tmp, nullptr);
        }
    }
}

static void TestOBJ() {
    Mesh m; std::string err;
    const char* quad = "# kotak\nv 0 0 0\nv 2 0 0\nv 2 4 0\nv 0 4 0\nf 1 2 3 4\n";
    CHECK(ParseOBJ(quad, m, &err) && m.verts.size() == 4 && m.triCount() == 2);
    CHECK(m.idx[0] == 0 && m.idx[1] == 1 && m.idx[2] == 2 && m.idx[3] == 0 && m.idx[4] == 2 && m.idx[5] == 3);
    NormalizeMesh(m);
    CHECK(Near(m.verts[0].x, -0.25f) && Near(m.verts[0].y, -0.5f) && Near(m.verts[2].y, 0.5f)); // sisi terpanjang (4) -> 1
    CHECK(ParseOBJ("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1/1/1 2//2 3/3\nf -3 -2 -1\n", m, &err) && m.triCount() == 2 && m.idx[3] == 0 && m.idx[5] == 2);
    CHECK(ParseOBJ("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\nf 1 2 9\nf 1 2\n", m, &err) && m.triCount() == 1); // face buruk dilewati
    CHECK(!ParseOBJ("v 0 0 0\nv 1 0 0\n", m, &err));        // tanpa face
    CHECK(!ParseOBJ("v 0 abc 0\nf 1 1 1\n", m, &err));      // koordinat rusak
    CHECK(!ParseOBJ("", m, &err));
    CHECK(!LoadOBJFile("tidak_ada.obj", m, &err));
}


static void TestJPEG() {
    // golden = hasil libjpeg (Pillow). Tanpa subsampling harus hampir identik; 4:2:0/4:2:2 sedikit berbeda karena filter upsampling.
    struct Case { const char* n; double maxMean; int maxDiff; };
    const Case cases[] = {{"jpg_444", 0.1, 3}, {"jpg_gray", 0.1, 2}, {"jpg_opt", 0.1, 3}, {"jpg_restart", 0.1, 3},
                          {"jpg_prog_444", 0.1, 3}, {"jpg_prog_gray", 0.1, 2}, {"jpg_noise_prog", 0.1, 3},
                          {"jpg_420", 0.6, 6}, {"jpg_422", 0.6, 6}, {"jpg_prog_420", 0.6, 6}};
    for (const Case& c : cases) {
        std::string base = std::string(DS_TEST_DATA) + "/" + c.n;
        Image img; std::string err;
        bool ok = LoadJPEGFile((base + ".jpg").c_str(), img, &err);
        if (!ok) printf("  %s: %s\n", c.n, err.c_str());
        CHECK(ok);
        std::vector<uint8_t> gold = ReadAll(base + ".jrgba");
        CHECK(ok && !gold.empty() && img.rgba.size() == gold.size());
        if (!ok || img.rgba.size() != gold.size()) continue;
        long sum = 0; int mx = 0;
        for (size_t k = 0; k < gold.size(); k++) { int d = std::abs((int)gold[k] - (int)img.rgba[k]); sum += d; if (d > mx) mx = d; }
        double mean = (double)sum / (double)gold.size();
        if (mean > c.maxMean || mx > c.maxDiff) printf("  %s: mean=%.3f max=%d\n", c.n, mean, mx);
        CHECK(mean <= c.maxMean && mx <= c.maxDiff);
    }
    Image img; std::string err;
    CHECK(!LoadJPEGFile("tidak_ada.jpg", img, &err));
    CHECK(!DecodeJPEG((const uint8_t*)"abcdef", 6, img, &err));
    // data terpotong/rusak tidak boleh crash (dicek ASan/UBSan); progressive dan baseline
    for (const char* n : {"jpg_420", "jpg_prog_420", "jpg_restart"}) {
        std::vector<uint8_t> good = ReadAll(std::string(DS_TEST_DATA) + "/" + n + ".jpg");
        for (size_t cut = 0; cut < good.size(); cut += good.size() / 37 + 1) DecodeJPEG(good.data(), cut, img, &err);
        unsigned seed = 12345;
        for (int it = 0; it < 150; it++) {
            std::vector<uint8_t> bad = good;
            for (int m = 0; m < 6; m++) { seed = seed * 1664525u + 1013904223u; bad[(seed >> 8) % bad.size()] ^= (uint8_t)(seed >> 3); }
            DecodeJPEG(bad.data(), bad.size(), img, &err);
        }
    }
}

static void TestOBJUV() {
    Mesh m; std::string err;
    const char* t = "v 0 0 0\nv 1 0 0\nv 0 1 0\nv 1 1 0\nvt 0 0\nvt 1 0\nvt 0 1\nvt 1 1\nf 1/1 2/2 3/3\nf 2//1 4 3\nf 2/2/1 4/4/1 3/3/1 1/1/1\nf -4/-4 -3/-3 -2/-2\n";
    CHECK(ParseOBJ(t, m, &err) && m.triCount() == 5 && m.uvIdx.size() == m.idx.size() && m.uv.size() == 8);
    CHECK(m.hasUV(0) && m.uvIdx[0] == 0 && m.uvIdx[1] == 1 && m.uvIdx[2] == 2);
    CHECK(!m.hasUV(3)); // face tanpa vt valid (2//1 dan 4)
    CHECK(m.hasUV(6) && m.hasUV(9)); // quad difan -> dua segitiga ber-UV; indeks vt negatif
    CHECK(ParseOBJ("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1/9 2/9 3/9\n", m, &err) && !m.hasUV(0)); // vt di luar jangkauan -> tanpa UV
}

static void TestMeshTexture() {
    Mesh m; std::string err;
    CHECK(ParseOBJ("v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 0 1\nf 1/1 2/2 3/3\n", m, &err));
    NormalizeMesh(m);
    Obj cam = MakeObj("Cam"); cam.type = 6; cam.pos[2] = -5.f;
    Obj mo = MakeObj("Mesh"); mo.type = OT_MESH; mo.mesh = "m.obj";
    std::vector<ScreenTri> tris;
    auto look = [&](const std::string&) { return &m; };
    CHECK(RenderFromCamera({cam, mo}, 320, 240, false, look, tris) && tris.size() == 1 && !tris[0].spr); // tanpa tekstur: warna polos
    mo.sprite = "t.png";
    CHECK(RenderFromCamera({cam, mo}, 320, 240, false, look, tris) && tris.size() == 1 && tris[0].spr && tris[0].shaded);
    CHECK(Near(tris[0].v[0], 1.f) && Near(tris[0].v[2], 0.f)); // v OBJ dibalik (1 - v)
    mo.mesh = "tanpa_uv.obj"; Mesh m2; CHECK(ParseOBJ("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n", m2, &err)); NormalizeMesh(m2);
    auto look2 = [&](const std::string&) { return &m2; };
    CHECK(RenderFromCamera({cam, mo}, 320, 240, false, look2, tris) && tris.size() == 1 && !tris[0].spr); // mesh tanpa UV tetap tergambar polos
}

static void TestTouch() {
    TouchCtl t;
    CHECK(ParseTouchLine("2|0.15|0.75|0.1|0|", t) && t.kind == 2 && Near(t.x, 0.15f) && t.label.empty());
    CHECK(ParseTouchLine("0|9|-3|5|7|Jump", t) && t.x == 1.f && t.y == 0.f && Near(t.size, 0.4f) && t.key == 4 && t.label == "Jump"); // di-clamp
    CHECK(!ParseTouchLine("sampah", t) && !ParseTouchLine("1|2|3", t));
    TouchCtl rt; CHECK(TouchLine(t).rfind("touch=", 0) == 0 && ParseTouchLine(TouchLine(t).substr(6), rt) && rt.label == "Jump" && rt.key == 4);
    std::vector<TouchCtl> pre = DefaultTouchPreset();
    CHECK(pre.size() == 2 && pre[0].kind == 2 && pre[1].kind == 0);
    bool down[5]; std::vector<TouchState> st;
    EvalTouch(pre, 1000, 500, {}, down, &st);
    CHECK(!down[0] && !down[1] && !down[2] && !down[3] && !down[4] && st.size() == 2 && !st[0].active);
    // Button A (kanan bawah) ditekan -> Space; titik jauh tidak menekan apa pun
    EvalTouch(pre, 1000, 500, {{870, 390}}, down, &st); CHECK(down[0] && !down[1] && st[1].active);
    EvalTouch(pre, 1000, 500, {{500, 100}}, down, &st); CHECK(!down[0] && !down[1] && !down[2]);
    // Joystick (pusat 150,375; r=50): geser ke kanan -> Right; kiri-atas -> Left+Up; tepat di tengah -> tidak ada
    EvalTouch(pre, 1000, 500, {{200, 375}}, down, &st); CHECK(down[2] && !down[1] && st[0].dir[1]);
    EvalTouch(pre, 1000, 500, {{120, 340}}, down, &st); CHECK(down[1] && down[3] && !down[2] && !down[4]);
    EvalTouch(pre, 1000, 500, {{150, 375}}, down, &st); CHECK(!down[1] && !down[2] && !down[3] && !down[4] && st[0].active);
    // multi-touch: joystick dan tombol bersamaan
    EvalTouch(pre, 1000, 500, {{200, 375}, {870, 390}}, down, &st); CHECK(down[0] && down[2]);
    // D-Pad
    TouchCtl dp; dp.kind = 1; dp.x = 0.5f; dp.y = 0.5f; dp.size = 0.1f; // r = 50 (sisi terpendek 500)
    EvalTouch({dp}, 1000, 500, {{500, 330}}, down, &st); CHECK(!down[3] && !st[0].active); // di luar area aktif (60)
    EvalTouch({dp}, 1000, 500, {{500, 210}}, down, &st); CHECK(down[3] && !down[4]);
    // ukuran minimum 8 px
    TouchCtl tiny; tiny.kind = 0; tiny.x = 0.5f; tiny.y = 0.5f; tiny.size = 0.02f; tiny.key = 3;
    EvalTouch({tiny}, 100, 100, {{54, 50}}, down, &st); CHECK(down[3] && Near(st[0].r, 8.f));
}


static void TestNodeText() {
    // teks node (pesan Log / path suara) ikut tersimpan, termasuk karakter khusus; node tanpa teks tidak menulis baris T
    std::vector<Obj> v; Obj o = MakeObj("N");
    VNode lg{13, 0, 0, {0, 0, 0}, -1, 0}; lg.text = "Halo | dunia\nbaris2 %";
    VNode snd{14, 0, 0, {0, 0, 0}, -1, 0}; snd.text = "Audio/beep.wav";
    VNode plain{10, 0, 0, {1, 0, 0}, -1, 0};
    o.nodes = {lg, snd, plain}; v.push_back(o);
    std::string txt = SceneText(v);
    std::vector<Obj> r; CHECK(ParseScene(txt, r) && r.size() == 1 && r[0].nodes.size() == 3);
    CHECK(r[0].nodes[0].text == "Halo | dunia\nbaris2 %" && r[0].nodes[1].text == "Audio/beep.wav" && r[0].nodes[2].text.empty());
    size_t tc = 0; for (size_t p = txt.find("\nT|"); p != std::string::npos; p = txt.find("\nT|", p + 1)) tc++;
    CHECK(tc == 2);
    // baris T tanpa node di depannya diabaikan
    CHECK(ParseScene("DSSCENE|2\nT|x\nO|A|2|1|0|0|0|0|0|0|1|1|1\nT|y\n", r) && r.size() == 1 && r[0].nodes.empty());
}

static void TestNewScriptNodes() {
    ScriptInput in; std::vector<std::string> played; in.playSound = [&](const std::string& s) { played.push_back(s); };
    LogClear();
    Obj o = MakeObj("Obj"); o.sound = "Audio/objek.wav";
    // On Start -> Log("halo") -> Play Sound (override) -> Set Scale -> Set Rotation
    VNode e{0, 0, 0, {0, 0, 0}, 1, 0}; VNode lg{13, 0, 0, {0, 0, 0}, 2, 0}; lg.text = "halo";
    VNode sn{14, 0, 0, {0, 0, 0}, 3, 0}; sn.text = "Audio/lain.wav";
    VNode sc{NODE_SET_SCALE, 0, 0, {2, 3, 4}, 4, 0}; VNode ro{NODE_SET_ROTATION, 0, 0, {10, 20, 30}, -1, 0};
    o.nodes = {e, lg, sn, sc, ro};
    RunScript(o, 0.016f, true, in);
    CHECK(played.size() == 1 && played[0] == "Audio/lain.wav");
    CHECK(Near(o.scl[0], 2.f) && Near(o.scl[1], 3.f) && Near(o.scl[2], 4.f) && Near(o.rot[0], 10.f) && Near(o.rot[2], 30.f));
    std::vector<std::string> lgs = LogSnapshot(); CHECK(lgs.size() == 1 && lgs[0] == "[Obj] halo");
    // teks Play Sound kosong -> pakai Sound objek
    played.clear(); o.nodes[2].text.clear(); RunScript(o, 0.016f, true, in);
    CHECK(played.size() == 1 && played[0] == "Audio/objek.wav");
    // Log tanpa teks -> pesan bawaan
    LogClear(); o.nodes[1].text.clear(); RunScript(o, 0.016f, true, in);
    lgs = LogSnapshot(); CHECK(lgs.size() == 1 && lgs[0] == "[Obj] node Log dijalankan");
}


static void TestVariablesAndIf() {
    std::map<std::string, float> vars; ScriptInput in; in.vars = &vars;
    LogClear();
    Obj o = MakeObj("P"); o.pos[0] = 0.f;
    // On Start: skor = 5; tambah 2; If skor >= 7 -> Log("skor {skor}") sebaliknya Set Position x=99
    VNode ev{0, 0, 0, {0, 0, 0}, 1, 0};
    VNode set{NODE_SET_VAR, 0, 0, {5, 0, 0}, 2, 0}; set.text = "skor";
    VNode add{NODE_ADD_VAR, 0, 0, {2, 0, 0}, 3, 0}; add.text = "skor";
    VNode iff{NODE_IF, 0, 0, {7, 0, 0}, 4, 5}; iff.text = "skor"; iff.next2 = 5; // v[1]=0 -> sumber variabel; key 5 = ">="
    VNode yes{13, 0, 0, {0, 0, 0}, -1, 0}; yes.text = "skor {skor} {tak_ada} {rusak";
    VNode no{12, 0, 0, {99, 0, 0}, -1, 0};
    o.nodes = {ev, set, add, iff, yes, no};
    RunScript(o, 0.016f, true, in);
    CHECK(Near(vars["skor"], 7.f) && Near(o.pos[0], 0.f));
    std::vector<std::string> lg = LogSnapshot(); CHECK(lg.size() == 1 && lg[0] == "[P] skor 7 0 {rusak");
    // cabang salah: ambang 8 -> Set Position
    o.nodes[3].v[0] = 8.f; RunScript(o, 0.016f, true, in); CHECK(Near(o.pos[0], 99.f));
    // Add tidak jalan di Every Frame (tidak fresh), Set jalan
    std::vector<Obj> w; Obj e = MakeObj("E"); VNode ef{1, 0, 0, {0, 0, 0}, 1, 0}; VNode ad{NODE_ADD_VAR, 0, 0, {1, 0, 0}, -1, 0}; ad.text = "n"; e.nodes = {ef, ad};
    w.push_back(e); Physics ph; std::vector<char> hit(1, 0); vars.clear();
    SimStep(w, ph, hit, 0.016f, true, in); SimStep(w, ph, hit, 0.016f, false, in); CHECK(vars.count("n") == 0 || Near(vars["n"], 0.f));
    // SimStep(justStarted) mengosongkan variabel lama
    vars["lama"] = 3.f; SimStep(w, ph, hit, 0.016f, true, in); CHECK(vars.count("lama") == 0);
    // sumber posisi + operator
    Obj q = MakeObj("Q"); q.pos[1] = 2.f; VNode ev2{0, 0, 0, {0, 0, 0}, 1, 0};
    VNode i2{NODE_IF, 0, 0, {1, 2, 0}, 2, 4}; /* Posisi Y > 1 */ i2.next2 = -1; VNode mv{12, 0, 0, {5, 2, 0}, -1, 0}; // Set Position mengisi semua sumbu: Y tetap 2
    q.nodes = {ev2, i2, mv}; RunScript(q, 0.016f, true, in); CHECK(Near(q.pos[0], 5.f));
    q.pos[0] = 0.f; q.nodes[1].key = 2; RunScript(q, 0.016f, true, in); CHECK(Near(q.pos[0], 0.f)); // Y < 1 salah, next2 = -1 berhenti
    // tanpa vars (null) tidak crash
    ScriptInput none; o.nodes[3].v[0] = 0.f; RunScript(o, 0.016f, true, none);
    // loop If -> If tidak hang (batas langkah)
    Obj lp = MakeObj("L"); VNode e3{0, 0, 0, {0, 0, 0}, 1, 0}; VNode a{NODE_IF, 0, 0, {0, 1, 0}, 1, 5}; a.next2 = 1; lp.nodes = {e3, a}; RunScript(lp, 0.016f, true, in);
}

static void TestIfScene() {
    Obj o = MakeObj("S"); VNode i{NODE_IF, 1, 2, {3, 0, 0}, 1, 4}; i.text = "skor"; i.next2 = 2;
    o.nodes = {VNode{0, 0, 0, {0, 0, 0}, 1, 0}, i, VNode{13, 0, 0, {0, 0, 0}, -1, 0}};
    std::vector<Obj> r; CHECK(ParseScene(SceneText({o}), r) && r[0].nodes.size() == 3);
    CHECK(r[0].nodes[1].kind == NODE_IF && r[0].nodes[1].next == 1 && r[0].nodes[1].next2 == 2 && r[0].nodes[1].text == "skor" && r[0].nodes[2].next2 == -1);
    // next2 di luar jangkauan diputus
    CHECK(ParseScene("DSSCENE|2\nO|A|2|1|0|0|0|0|0|0|1|1|1\nN|19|0|0|0|0|0|-1|0\nE|42\n", r) && r[0].nodes[0].next2 == -1);
}


static void TestKeysAndFollow() {
    CHECK(std::string(KeyName(0)) == "Space" && std::string(KeyName(5)) == "A" && std::string(KeyName(30)) == "Z" && std::string(KeyName(40)) == "0" && std::string(KeyName(kKeyboardCount - 1)) == "Backspace" && std::string(KeyName(-1)) == "?" && std::string(KeyName(kKeyCount)) == "?");
    // On Key dengan tombol baru (W = indeks 27) hanya aktif saat tombol itu ditekan
    Obj o = MakeObj("K"); o.nodes = {VNode{2, 0, 0, {0, 0, 0}, 1, 27}, VNode{12, 0, 0, {7, 0, 0}, -1, 0}};
    ScriptInput in; RunScript(o, 0.016f, false, in); CHECK(Near(o.pos[0], 0.f));
    in.down[0] = true; RunScript(o, 0.016f, false, in); CHECK(Near(o.pos[0], 0.f)); // Space bukan W
    in = ScriptInput(); in.down[27] = in.pressed[27] = true; RunScript(o, 0.016f, false, in); CHECK(Near(o.pos[0], 7.f));
    // key tersimpan utuh (termasuk operator If bernilai 5)
    std::vector<Obj> r; CHECK(ParseScene(SceneText({o}), r) && r[0].nodes[0].key == 27);
    VNode iff{NODE_IF, 0, 0, {1, 0, 0}, -1, 5}; Obj o2 = MakeObj("I"); o2.nodes = {iff};
    CHECK(ParseScene(SceneText({o2}), r) && r[0].nodes[0].key == 5);
    // Follow: Camera mengikuti Player + offset; ikut saat Player bergerak; target tak ada -> diam
    Obj cam = MakeObj("Cam"); cam.type = 6; cam.pos[0] = 1.f; cam.pos[2] = -10.f; cam.follow = "Player"; cam.followOff[1] = 2.f; cam.followOff[2] = -8.f;
    Obj pl = MakeObj("Player"); pl.pos[0] = 3.f; pl.comps.push_back(Comp{1, {5, 0, 0}, {0, 0, 0}}); // Move 5 unit/detik di X
    std::vector<Obj> w{cam, pl}; Physics ph; std::vector<char> hit(2, 0); ScriptInput none;
    SimStep(w, ph, hit, 1.f, true, none);
    CHECK(Near(w[1].pos[0], 8.f) && Near(w[0].pos[0], 8.f) && Near(w[0].pos[1], 2.f) && Near(w[0].pos[2], -8.f));
    w[0].follow = "Tidak Ada"; w[0].pos[0] = 100.f; SimStep(w, ph, hit, 1.f, false, none); CHECK(Near(w[0].pos[0], 100.f));
    w[0].follow = "Cam"; SimStep(w, ph, hit, 1.f, false, none); CHECK(Near(w[0].pos[0], 100.f)); // tidak mengikuti diri sendiri
    // tersimpan di scene
    CHECK(ParseScene(SceneText({cam}), r) && r[0].follow == "Player" && Near(r[0].followOff[1], 2.f) && Near(r[0].followOff[2], -8.f));
    CHECK(ParseScene(SceneText({pl}), r) && r[0].follow.empty());
}

static void TestJump() {
    Obj f = MakeObj("Floor"); f.type = 4; f.pos[1] = -1.f; f.scl[0] = 10; f.scl[2] = 10; f.comps.push_back({4, {0, 0, 0}, {0, 0, 0}});
    Obj b = MakeObj("Ball"); b.pos[1] = 0.6f; b.comps.push_back({4, {0, 0, 0}, {0, 0, 0}}); b.comps.push_back({5, {1, 0, 0}, {0, 0, 0}});
    b.nodes = {VNode{2, 0, 0, {0, 0, 0}, 1, 0}, VNode{NODE_JUMP, 0, 0, {6, 0, 0}, -1, 0}};
    std::vector<Obj> w{f, b}; Physics ph; std::vector<char> hit(2, 0); ScriptInput in;
    for (int i = 0; i < 120; i++) SimStep(w, ph, hit, 1.f / 60.f, i == 0, in); // mendarat dan diam
    CHECK(w[1].comps[1].ground > 0.f);
    float restY = w[1].pos[1];
    SimStep(w, ph, hit, 1.f / 60.f, false, in); CHECK(Near(w[1].pos[1], restY) || std::fabs(w[1].pos[1] - restY) < 0.01f); // tanpa tombol tidak lompat
    in.down[0] = in.pressed[0] = true; float maxY = restY;
    for (int i = 0; i < 90; i++) { SimStep(w, ph, hit, 1.f / 60.f, false, in); maxY = std::max(maxY, w[1].pos[1]); in = ScriptInput(); }
    CHECK(maxY > restY + 0.5f); // v=6, g=9.8 -> tinggi ~1.8
    // di udara tanpa izin: tidak melompat lagi
    w[1].pos[1] = 20.f; w[1].comps[1].st[1] = 0.f; w[1].comps[1].ground = 0.f;
    in.down[0] = in.pressed[0] = true; RunScript(w[1], 0.016f, false, in); CHECK(Near(w[1].comps[1].st[1], 0.f));
    w[1].nodes[1].v[1] = 1.f; RunScript(w[1], 0.016f, false, in); CHECK(Near(w[1].comps[1].st[1], 6.f)); // boleh di udara
    // tanpa Rigidbody tidak crash dan tidak berefek
    Obj nr = MakeObj("NR"); nr.nodes = b.nodes; RunScript(nr, 0.016f, false, in);
}

static void TestAssets() {
    namespace fs = std::filesystem;
    fs::path root = fs::temp_directory_path() / "ds_assets_test";
    fs::remove_all(root);
    fs::create_directories(root / "Sprites" / "sub"); fs::create_directories(root / "Audio");
    for (const char* f : {"Sprites/a.png", "Sprites/sub/B.PNG", "Sprites/c.txt", "Audio/boom.wav"}) std::ofstream(root / f) << "x";
    auto png = ListAssets(root, {".png"});
    CHECK(png.size() == 2 && png[0] == "Sprites/a.png" && png[1] == "Sprites/sub/B.PNG");
    CHECK(ListAssets(root, {".wav"}).size() == 1);
    CHECK(ListAssets(root / "tidak_ada", {".png"}).empty());
    CHECK(ResolveAsset(root, "Audio/boom.wav") == (root / "Audio/boom.wav").string());
    CHECK(ResolveAsset(root, "").empty());
    CHECK(ResolveAsset(root, "../luar.png").empty());
    CHECK(ResolveAsset(root, "Sprites/../../luar.png").empty());
    CHECK(ResolveAsset(root, "/etc/passwd").empty());
    CHECK(!ResolveAsset(root, "Sprites/../Audio/boom.wav").empty()); // masih di dalam root
    fs::remove_all(root);
}

static void TestAssetRefs() {
    std::vector<Obj> v{MakeObj("S")}, r;
    v[0].sprite = "Sprites/hero|1.png"; v[0].mesh = "Models/rock.obj"; v[0].sound = "Audio/jump%.wav";
    CHECK(ParseScene(SceneText(v), r) && r.size() == 1);
    CHECK(r[0].sprite == "Sprites/hero|1.png" && r[0].mesh == "Models/rock.obj" && r[0].sound == "Audio/jump%.wav");
    std::vector<Obj> e{MakeObj("kosong")};
    CHECK(SceneText(e).find("P|") == std::string::npos); // tanpa aset: tidak ada baris P
    // Play Sound memakai Obj.sound dan hanya saat 'fresh'
    Obj o = MakeObj("snd"); o.sound = "Audio/x.wav";
    o.nodes = {VNode{2, 0, 0, {0, 0, 0}, 1, 0}, VNode{NODE_PLAY_SOUND, 0, 0, {0, 0, 0}, -1, 0}};
    std::vector<std::string> played;
    ScriptInput in; in.playSound = [&](const std::string& s) { played.push_back(s); };
    in.down[0] = true;
    RunScript(o, 0.1f, false, in);
    CHECK(played.empty());                      // ditahan, belum 'pressed'
    in.pressed[0] = true;
    RunScript(o, 0.1f, false, in);
    CHECK(played.size() == 1 && played[0] == "Audio/x.wav");
    o.sound.clear();
    RunScript(o, 0.1f, false, in);
    CHECK(played.size() == 1);                  // tanpa suara: tidak memanggil
    ScriptInput none; // playSound kosong tidak boleh crash
    o.sound = "a.wav"; RunScript(o, 0.1f, true, none);
}

static void TestLog() {
    LogClear();
    for (int i = 0; i < 250; i++) Log("x" + std::to_string(i));
    auto s = LogSnapshot();
    CHECK(s.size() == 200 && s.back() == "x249" && s.front() == "x50");
    LogClear();
    CHECK(LogSnapshot().empty());
}

static void TestRender() {
    auto mk = [](const char* n, int type, float x, float y, float z) { Obj o{}; o.name = n; o.type = type; o.active = true;
        o.pos[0] = x; o.pos[1] = y; o.pos[2] = z; o.scl[0] = o.scl[1] = o.scl[2] = 1; return o; };
    std::vector<Obj> objs; std::vector<ScreenTri> tris;
    objs.push_back(mk("Cube", 2, 0, 0, 0));
    CHECK(!RenderFromCamera(objs, 400, 300, false, nullptr, tris) && tris.empty()); // tanpa Camera
    objs.push_back(mk("Main Camera", 6, 0, 0, -10));
    CHECK(RenderFromCamera(objs, 400, 300, false, nullptr, tris));
    CHECK(tris.size() == 2); // kubus tepat di depan Camera: hanya sisi depan (2 segitiga) yang terlihat
    float sx, sy, d;
    CHECK(CameraProject(objs[1], V3{0, 0, 0}, 400, 300, false, sx, sy, d) && std::fabs(sx - 200) < 1e-3f && std::fabs(sy - 150) < 1e-3f && std::fabs(d - 10) < 1e-3f);
    CHECK(CameraProject(objs[1], V3{1, 0, 0}, 400, 300, false, sx, sy, d) && sx > 200); // +x di kanan layar
    CHECK(CameraProject(objs[1], V3{0, 1, 0}, 400, 300, false, sx, sy, d) && sy < 150); // +y di atas
    CHECK(!CameraProject(objs[1], V3{0, 0, -20}, 400, 300, false, sx, sy, d)); // di belakang Camera
    // Camera dinonaktifkan atau diputar membelakangi -> tidak ada segitiga terlihat
    objs[1].rot[1] = 180;
    CHECK(RenderFromCamera(objs, 400, 300, false, nullptr, tris) && tris.empty());
    objs[1].rot[1] = 0; objs[1].active = false;
    CHECK(!RenderFromCamera(objs, 400, 300, false, nullptr, tris));
    objs[1].active = true;
    // urutan jauh -> dekat
    objs.push_back(mk("Ball", 3, 0, 0, -3));
    CHECK(RenderFromCamera(objs, 400, 300, false, nullptr, tris) && tris.size() > 2);
    for (size_t i = 1; i < tris.size(); i++) CHECK(tris[i - 1].z >= tris[i].z);
    // 2D (ortho): sprite di (1,0) muncul di kanan tengah
    std::vector<Obj> o2; o2.push_back(mk("Main Camera", 6, 0, 0, -10)); o2.push_back(mk("Spr", 1, 1, 0, 0));
    CHECK(RenderFromCamera(o2, 400, 300, true, nullptr, tris) && tris.size() == 2);
    float cx = 0; for (auto& t : tris) cx += (t.x[0] + t.x[1] + t.x[2]) / 6.f;
    CHECK(std::fabs(cx - (200 + 1 * 300.f / 10.f)) < 1.f);
    // sprite membawa UV (0..1); bentuk lain tidak
    for (auto& t : tris) { CHECK(t.spr); for (int k = 0; k < 3; k++) CHECK(t.u[k] >= 0 && t.u[k] <= 1 && t.v[k] >= 0 && t.v[k] <= 1); }
    CHECK(tris.size() == 2 && tris[0].u[0] == 0 && tris[0].v[0] == 1); // sudut kiri-bawah sprite = UV (0,1)
    { std::vector<ScreenTri> ct; RenderFromCamera(objs, 400, 300, false, nullptr, ct); for (auto& x : ct) CHECK(!x.spr); }
    // mesh dengan indeks rusak tidak crash
    Mesh m; m.verts = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}; m.idx = {0, 1, 2, 0, 1, 99, -1, 0, 1};
    std::vector<Obj> o3; o3.push_back(mk("Main Camera", 6, 0, 0, -10)); Obj mo = mk("M", OT_MESH, 0, 0, 0); mo.mesh = "x.obj"; o3.push_back(mo);
    CHECK(RenderFromCamera(o3, 400, 300, false, [&](const std::string&) { return &m; }, tris) && tris.size() <= 1);
}

static void TestGfx() {
    // Windows punya Direct3D 12, bukan Metal; macOS punya Metal, bukan Direct3D 12; Linux tidak punya keduanya
    CHECK(GfxSupported(3, 2) && !GfxSupported(3, 3));
    CHECK(GfxSupported(4, 3) && !GfxSupported(4, 2));
    CHECK(!GfxSupported(2, 2) && !GfxSupported(2, 3) && GfxSupported(2, 0));
    CHECK(!GfxSupported(4, 0)); // Vulkan tidak dibundel di macOS
    // multi-platform desktop: hanya irisan semua OS
    for (int p : {0, 1}) for (int a = 0; a < 5; a++) CHECK(GfxSupported(p, a) == (a == 1 || a == 4));
    // Android: Vulkan, OpenGL (ES), Software; tanpa D3D12/Metal
    CHECK(GfxApplies(5) && GfxSupported(5, 0) && GfxSupported(5, 1) && GfxSupported(5, 4) && !GfxSupported(5, 2) && !GfxSupported(5, 3));
    CHECK(GfxPick(5, 0) == 0 && GfxPick(5, 2) == 1);
    // iOS/web: tidak ada pilihan
    for (int p : {6, 7}) { CHECK(!GfxApplies(p) && GfxPick(p, 1) == -1); for (int a = 0; a < 5; a++) CHECK(!GfxSupported(p, a)); }
    // pilihan tersimpan yang tidak valid diganti OpenGL; yang valid dipertahankan
    CHECK(GfxPick(4, 2) == 1 && GfxPick(3, 2) == 2 && GfxPick(0, 3) == 1 && GfxPick(2, 4) == 4);
    CHECK(GfxPick(-1, 1) == -1 && GfxSupported(0, 9) == false);
    // setiap platform desktop selalu punya minimal satu pilihan valid
    for (int p = 0; p <= 4; p++) CHECK(GfxPick(p, 0) >= 0 && GfxSupported(p, GfxPick(p, 0)));
}

static void TestSim() {
    auto mk = [](const char* n, int type, float x, float y, float z) { Obj o{}; o.name = n; o.type = type; o.active = true;
        o.pos[0] = x; o.pos[1] = y; o.pos[2] = z; o.scl[0] = o.scl[1] = o.scl[2] = 1; return o; };
    Physics ph; std::vector<char> hit; ScriptInput in;
    // Spin + Move
    { std::vector<Obj> v; Obj o = mk("A", 2, 0, 0, 0); o.comps.push_back({0, {0, 90, 0}, {0, 0, 0}}); o.comps.push_back({1, {2, 0, 0}, {0, 0, 0}}); v.push_back(o);
      hit.assign(1, 0); for (int i = 0; i < 10; i++) SimStep(v, ph, hit, 0.1f, i == 0, in);
      CHECK(std::fabs(v[0].rot[1] - 90.f) < 1e-3f && std::fabs(v[0].pos[0] - 2.f) < 1e-3f); }
    // objek nonaktif tidak bergerak
    { std::vector<Obj> v; Obj o = mk("A", 2, 0, 0, 0); o.active = false; o.comps.push_back({1, {5, 0, 0}, {0, 0, 0}}); v.push_back(o);
      hit.assign(1, 0); SimStep(v, ph, hit, 0.5f, true, in); CHECK(v[0].pos[0] == 0.f); }
    // Gravity lama: jatuh lalu berhenti di lantai (v[1] = tinggi lantai)
    { std::vector<Obj> v; Obj o = mk("A", 2, 0, 5, 0); o.comps.push_back({3, {9.8f, 0, 0}, {0, 0, 0}}); v.push_back(o);
      hit.assign(1, 0); for (int i = 0; i < 400; i++) SimStep(v, ph, hit, 1.f / 60.f, i == 0, in);
      CHECK(v[0].pos[1] >= -1e-3f && v[0].pos[1] < 0.5f); }
    // Visual Script: On Key (Space) -> Move; hanya jalan saat tombol ditekan
    { std::vector<Obj> v; Obj o = mk("A", 2, 0, 0, 0);
      o.nodes.push_back({2, 0, 0, {0, 0, 0}, 1, 0}); o.nodes.push_back({10, 0, 0, {3, 0, 0}, -1, 0}); v.push_back(o);
      hit.assign(1, 0); SimStep(v, ph, hit, 1.f, true, in); CHECK(v[0].pos[0] == 0.f);
      in.down[0] = in.pressed[0] = true; SimStep(v, ph, hit, 1.f, false, in); CHECK(std::fabs(v[0].pos[0] - 3.f) < 1e-4f); in = ScriptInput(); }
    // Fisika: Rigidbody jatuh ke Collider statis dan memicu hit
    { std::vector<Obj> v; Obj f = mk("Floor", 4, 0, -1, 0); f.scl[0] = 10; f.scl[2] = 10; f.comps.push_back({4, {0, 0, 0}, {0, 0, 0}});
      Obj b = mk("Ball", 2, 0, 3, 0); b.comps.push_back({4, {0, 0, 0}, {0, 0, 0}}); b.comps.push_back({5, {1, 0, 0}, {0, 0, 0}});
      v.push_back(f); v.push_back(b); hit.assign(2, 0); bool sawHit = false;
      for (int i = 0; i < 300; i++) { SimStep(v, ph, hit, 1.f / 60.f, i == 0, in); sawHit = sawHit || hit[1]; }
      CHECK(sawHit && v[1].pos[1] > -0.5f); }
}

static void TestUI() {
    // pengaturan: round trip + clamp + input rusak
    GameSettings g; g.volume = 0.4f; g.fullscreen = true; g.showTouch = false;
    GameSettings p = ParseSettings(SettingsText(g));
    CHECK(Near(p.volume, 0.4f) && p.fullscreen && !p.showTouch);
    GameSettings bad = ParseSettings("volume=9\nfullscreen=abc\nsampah\ntouch=0\n");
    CHECK(Near(bad.volume, 1.f) && !bad.fullscreen && !bad.showTouch);
    CHECK(Near(ParseSettings("volume=-3").volume, 0.f));
    std::string path = (std::filesystem::temp_directory_path() / "ds_ui_settings.txt").string();
    CHECK(SaveSettings(path.c_str(), g)); GameSettings l; CHECK(LoadSettings(path.c_str(), l) && Near(l.volume, 0.4f));
    std::filesystem::remove(path); CHECK(!LoadSettings(path.c_str(), l));

    // buka/tutup lewat Esc
    UIMenu m; UIEvents ev; std::vector<UIDraw> d;
    CHECK(!m.Active()); m.Layout(1280, 720, d); CHECK(d.empty());
    m.Toggle(ev); CHECK(m.Active() && m.Current()->name == "pause");
    m.Toggle(ev); CHECK(!m.Active() && ev.resume);
    CHECK(!m.Open("tidak-ada"));

    // klik tombol "Pengaturan" (tengah elemen) lalu "Kembali"
    auto center = [&](const char* text, float& cx, float& cy) {
        m.Layout(1280, 720, d); for (auto& x : d) if (x.text == text) { cx = x.x + x.w / 2; cy = x.y + x.h / 2; return true; } return false; };
    float cx = 0, cy = 0; ev = UIEvents(); m.Toggle(ev);
    CHECK(center("Pengaturan", cx, cy));
    m.Pointer(cx, cy, true, 1280, 720, ev); CHECK(m.Current()->name == "pause"); // belum lepas
    m.Pointer(cx, cy, false, 1280, 720, ev); CHECK(m.Current()->name == "settings");
    // lepas di luar tombol = bukan klik
    CHECK(center("Kembali", cx, cy)); m.Pointer(cx, cy, true, 1280, 720, ev); m.Pointer(5, 5, false, 1280, 720, ev);
    CHECK(m.Current()->name == "settings");
    m.Pointer(cx, cy, true, 1280, 720, ev); m.Pointer(cx, cy, false, 1280, 720, ev); CHECK(m.Current()->name == "pause");

    // slider volume: tarik ke kiri/kanan area slider (juga di resolusi lain)
    m.Open("settings"); ev = UIEvents(); m.Layout(1920, 1080, d);
    for (auto& x : d) if (x.kind == UI_Slider && x.text.rfind("Volume", 0) == 0) {
        m.Pointer(x.x + x.w * 0.25f, x.y + x.h / 2, true, 1920, 1080, ev); CHECK(Near(m.settings.volume, 0.25f) && ev.changed);
        m.Pointer(x.x + x.w * 5.f, x.y + x.h / 2, true, 1920, 1080, ev); CHECK(Near(m.settings.volume, 1.f)); // diseret keluar, di-clamp
        m.Pointer(x.x, x.y, false, 1920, 1080, ev);
    }
    // mode layar dan resolusi: pilihan bertahap lewat keyboard
    m.Close(); m.Open("graphics"); ev = UIEvents();
    for (int i = 0; i < 4; i++) m.Nav(1);
    m.Adjust(1, ev); CHECK(m.settings.fullscreen && !m.settings.exclusive && ev.changed);
    m.Adjust(1, ev); CHECK(m.settings.exclusive); m.Adjust(-1, ev); m.Adjust(-1, ev); CHECK(!m.settings.fullscreen);
    m.Nav(1); m.Adjust(1, ev); CHECK(m.settings.resW == 1600 && m.settings.resH == 900);
    CHECK(ParseSettings(SettingsText(m.settings)).resW == 1600);
    // API grafis: pilihan bertahap dari daftar driver, tersimpan di pengaturan, tanda "*" bila beda dari yang sedang aktif (berlaku setelah dibuka ulang)
    { UIMenu am; am.apis = {"", "opengl", "vulkan", "software"}; am.activeApi = "opengl"; am.defaultApi = "opengl"; UIEvents ae; am.Open("graphics");
      for (int i = 0; i < 6; i++) am.Nav(1); // 6 slider/toggle sebelum "API Grafis"
      am.Adjust(1, ae); CHECK(am.settings.api == "opengl" && ae.changed);
      am.Adjust(1, ae); CHECK(am.settings.api == "vulkan");
      std::vector<UIDraw> ad; am.Layout(1280, 720, ad); std::string lbl, lbl2;
      for (auto& x : ad) if (x.text.rfind("API Grafis", 0) == 0) lbl = x.text;
      CHECK(lbl == "API Grafis: Vulkan *");
      CHECK(ParseSettings(SettingsText(am.settings)).api == "vulkan");
      am.Adjust(-1, ae); am.Adjust(-1, ae); CHECK(am.settings.api.empty());
      ad.clear(); am.Layout(1280, 720, ad); for (auto& x : ad) if (x.text.rfind("API Grafis", 0) == 0) lbl2 = x.text;
      CHECK(lbl2 == "API Grafis: Bawaan"); // bawaan proyek = driver aktif: tanpa tanda
      am.Adjust(-1, ae); CHECK(am.settings.api.empty()); // mentok di Bawaan
      // pilihan baru lewat pointer (geser slider ke ujung kanan = pilihan terakhir)
      GameSettings gs; gs.api = "software"; CHECK(ParseSettings(SettingsText(gs)).api == "software"); }
    CHECK(ParseSettings("api=Vulkan!\nvolume=0.5\n").api.empty() && Near(ParseSettings("api=vulkan\nvolume=0.5\n").volume, 0.5f)); // nama tak valid -> Bawaan, kunci lain tetap terbaca
    CHECK(ParseSettings("api=opengles2\n").api == "opengles2" && UIMenu::ApiName("opengles2") == "OpenGL ES" && UIMenu::ApiName("xyz") == "xyz" && ParseSettings("volume=0.3\n").api.empty());

    { UIMenu um; std::vector<UIDraw> hd; um.Say("halo", 1.f); um.SetObjective("kunci");
      um.LayoutHud(1280, 720, hd); CHECK(hd.size() == 3);
      um.Tick(2.f); um.LayoutHud(1280, 720, hd); CHECK(hd.size() == 2);
      Obj o = MakeObj("D"); o.nodes.push_back(VNode{0, 0, 0, {0, 0, 0}, 1, 0}); o.nodes.push_back(VNode{NODE_DIALOG, 0, 0, {2, 0, 0}, -1, 0, "hai"});
      std::string said; ScriptInput si; si.dialog = [&](const std::string& t, float) { said = t; }; RunScript(o, 0.016f, true, si); CHECK(said == "hai"); }
    { std::vector<Obj> v{MakeObj("Langit")}; v[0].comps.push_back({CK_Darkness, {1.f, 0.f, 2.f}, {}});
      Physics ph; std::vector<char> h(1, 0); ScriptInput si;
      SimStep(v, ph, h, 1.f, true, si); CHECK(Near(v[0].comps[0].v[0], 0.5f));
      SimStep(v, ph, h, 5.f, false, si); CHECK(Near(v[0].comps[0].v[0], 0.f)); }
    { std::vector<Obj> v{MakeObj("Kamera"), MakeObj("Titik1")}; v[1].pos[0] = 10.f; v[1].rot[1] = 90.f;
      v[0].nodes.push_back(VNode{0, 0, 0, {0, 0, 0}, 1, 0}); v[0].nodes.push_back(VNode{NODE_GLIDE, 0, 0, {2, 0, 0}, -1, 0, "Titik1"});
      Physics ph; std::vector<char> h(2, 0); ScriptInput si;
      SimStep(v, ph, h, 1.f, true, si); CHECK(Near(v[0].pos[0], 5.f) && Near(v[0].rot[1], 45.f));
      SimStep(v, ph, h, 2.f, false, si); CHECK(Near(v[0].pos[0], 10.f) && v[0].glideTo.empty()); }
    // keyboard: fokus berputar, panah mengubah slider, Enter menjalankan aksi
    m.Close(); ev = UIEvents(); m.Open("pause");
    m.Nav(1); m.Nav(1); m.Nav(1); m.Nav(1); // 4 tombol -> kembali ke awal ("Lanjutkan")
    m.Confirm(ev); CHECK(ev.resume && !m.Active());
    m.Open("pause"); m.Nav(-1); ev = UIEvents(); m.Confirm(ev); CHECK(ev.quit); // fokus mundur dari awal = "Keluar"
    m.Close(); m.Open("settings"); ev = UIEvents(); m.settings.volume = 0.5f; // fokus awal = slider
    m.Adjust(1, ev); CHECK(Near(m.settings.volume, 0.55f)); m.Adjust(-1, ev); m.Adjust(-1, ev); CHECK(Near(m.settings.volume, 0.45f));
    

    // Esc dari Pengaturan kembali ke Pause (bukan lanjut main); restart menutup menu
    m.Close(); ev = UIEvents(); m.Toggle(ev); m.Nav(1); m.Confirm(ev); CHECK(m.Current() && m.Current()->name == "settings");
    m.Toggle(ev); CHECK(m.Current() && m.Current()->name == "pause" && !ev.resume);
    m.Nav(1); m.Nav(1); m.Confirm(ev); CHECK(ev.restart && !m.Active());

    // node Visual Script: Open/Close UI Screen (sekali per kejadian, bukan tiap frame)
    { Obj o = MakeObj("Ui"); std::string opened; int nOpen = 0, nClose = 0;
      o.nodes.push_back(VNode{2, 0, 0, {0, 0, 0}, 1, 0});                                   // On Key (Space)
      o.nodes.push_back(VNode{NODE_UI_OPEN, 0, 0, {0, 0, 0}, 2, 0, "gameover"});
      o.nodes.push_back(VNode{NODE_UI_CLOSE, 0, 0, {0, 0, 0}, -1, 0});
      ScriptInput in; in.openUI = [&](const std::string& n) { opened = n; nOpen++; }; in.closeUI = [&]() { nClose++; };
      in.down[0] = true; in.pressed[0] = true; RunScript(o, 0.016f, false, in);
      CHECK(opened == "gameover" && nOpen == 1 && nClose == 1);
      in.pressed[0] = false; RunScript(o, 0.016f, false, in); CHECK(nOpen == 1 && nClose == 1); // tombol ditahan = tidak diulang
      o.nodes[1].text.clear(); in.pressed[0] = true; RunScript(o, 0.016f, false, in); CHECK(nOpen == 1 && nClose == 2); // nama kosong = tidak membuka
      ScriptInput none; none.down[0] = none.pressed[0] = true; RunScript(o, 0.016f, false, none); // tanpa callback tidak crash
      std::vector<Obj> so{o}; so[0].nodes[1].text = "a b"; std::vector<Obj> rt; CHECK(ParseScene(SceneText(so), rt) && rt[0].nodes[1].kind == NODE_UI_OPEN && rt[0].nodes[1].text == "a b"); }

    // simpan/muat layar: round trip, teks berisi '|', file rusak, merge
    { std::vector<UIScreen> sv = m.screens; UIScreen go; go.name = "gameover"; go.dim = 0.25f; UIElem ge; ge.kind = UI_Button; ge.text = "a|b"; ge.action = "restart"; go.elems.push_back(ge); sv.push_back(go);
      std::vector<UIScreen> back; CHECK(ParseScreens(ScreensText(sv), back) && back.size() == sv.size());
      CHECK(back.back().name == "gameover" && Near(back.back().dim, 0.25f) && back.back().elems.size() == 1 && back.back().elems[0].text == "a b" && back.back().elems[0].action == "restart");
      CHECK(back[0].elems.size() == sv[0].elems.size() && back[1].elems[2].bind == "volume" && back[0].elems[2].action == "resume");
      std::vector<UIScreen> junk; CHECK(!ParseScreens("bukan ui", junk) && !ParseScreens("", junk));
      CHECK(ParseScreens("DSUI|1\nelem|2|0|0|0|0|9|9|||x\nscreen|s|nan\nelem|9|5|-3|1e30|0|1|1|||\nelem|rusak\n", junk) && junk.size() == 1);
      CHECK(junk[0].elems.size() == 1 && junk[0].elems[0].kind == 4 && Near(junk[0].elems[0].ax, 1.f) && Near(junk[0].elems[0].ay, 0.f) && Near(junk[0].elems[0].w, 8.f) && Near(junk[0].elems[0].ox, 4000.f) && Near(junk[0].dim, 0.6f));
      std::string up = (std::filesystem::temp_directory_path() / "ds_ui_screens.dsui").string();
      CHECK(SaveScreens(up.c_str(), sv)); std::vector<UIScreen> fl; CHECK(LoadScreens(up.c_str(), fl) && fl.size() == sv.size()); std::filesystem::remove(up); CHECK(!LoadScreens(up.c_str(), fl));
      UIMenu m2; UIScreen ps; ps.name = "pause"; UIElem pb; pb.kind = UI_Button; pb.text = "Satu"; ps.elems.push_back(pb);
      m2.Merge({ps, back.back()}); CHECK(m2.screens.size() == 4 && m2.screens[0].elems.size() == 1 && m2.screens[1].name == "settings" && m2.screens[3].name == "gameover");
      UIMenu m3; m3.Merge({}); CHECK(m3.screens.size() == 3); }

    // HUD: teks {variabel}, layar hud selalu tampil, hud tersimpan, file lama tanpa field hud
    { UIMenu hm; UIScreen hs; hs.name = "hud"; hs.hud = true; UIElem hl; hl.kind = UI_Label; hl.text = "Skor: {skor}/{tak ada}/{x"; hl.ax = 0.1f; hl.ay = 0.05f; hs.elems.push_back(hl); hm.screens.push_back(hs);
      std::map<std::string, float> hv; hv["skor"] = 12.f; hm.vars = &hv; std::vector<UIDraw> hd;
      hm.LayoutHud(1280, 720, hd); CHECK(hd.size() == 2 && hd[0].text == "dim" && Near(hd[0].value, 0.f) && hd[1].text == "Skor: 12/0/{x" && Near(hd[1].x + hd[1].w / 2, 128.f));
      hv["skor"] = 7.5f; hm.LayoutHud(640, 360, hd); CHECK(hd[1].text == "Skor: 7.5/0/{x" && Near(hd[1].x + hd[1].w / 2, 64.f));
      hm.vars = nullptr; hm.LayoutHud(1280, 720, hd); CHECK(hd[1].text == "Skor: 0/0/{x"); // tanpa variabel = 0
      hm.Toggle(ev); hm.Layout(1280, 720, hd); bool leak = false; for (auto& x : hd) if (x.text.rfind("Skor", 0) == 0) leak = true; CHECK(!leak); // layar pause tidak memuat hud
      hm.vars = &hv; hm.screens[0].elems[0].kind = UI_Button; hm.Close(); hm.Open("pause"); // teks tombol pun disubstitusi
      UIScreen bs; bs.name = "b"; UIElem be; be.kind = UI_Button; be.text = "Nyawa {skor}"; bs.elems.push_back(be); hm.screens.push_back(bs); hm.Open("b"); hm.Layout(1280, 720, hd); CHECK(hd[1].text == "Nyawa 7.5");
      std::vector<UIScreen> rt; CHECK(ParseScreens(ScreensText(hm.screens), rt)); bool hudOk = false, nohud = true; for (auto& s2 : rt) { if (s2.name == "hud") hudOk = s2.hud; if (s2.name == "pause" && s2.hud) nohud = false; } CHECK(hudOk && nohud);
      std::vector<UIScreen> old; CHECK(ParseScreens("DSUI|1\nscreen|lama|0.5\nelem|1|0.5|0.5|0|0|100|40|||Hai\n", old) && old.size() == 1 && !old[0].hud && Near(old[0].dim, 0.5f) && old[0].elems[0].text == "Hai"); }

    // gambar elemen: round trip v2, file v1 lama, gambar ikut di hasil layout
    { UIMenu im; UIScreen is; is.name = "g"; UIElem ie; ie.kind = UI_Button; ie.text = "Main"; ie.action = "resume"; ie.image = "Sprites/btn|x.png"; is.elems.push_back(ie); im.screens.push_back(is);
      std::vector<UIScreen> rt; CHECK(ParseScreens(ScreensText(im.screens), rt) && rt.back().elems[0].image == "Sprites/btn x.png" && rt.back().elems[0].text == "Main" && rt.back().elems[0].action == "resume");
      CHECK(ScreensText(im.screens).rfind("DSUI|3\n", 0) == 0);
      std::vector<UIScreen> v1; CHECK(ParseScreens("DSUI|1\nscreen|a|0.5\nelem|2|0.5|0.5|0|0|100|40|resume||Halo\n", v1) && v1[0].elems[0].image.empty() && v1[0].elems[0].text == "Halo" && v1[0].elems[0].action == "resume");
      std::vector<UIScreen> bad; CHECK(ParseScreens("DSUI|2\nscreen|a|0.5\nelem|2|0.5|0.5|0|0|100|40|resume||Halo\n", bad) && bad[0].elems.empty()); // v2 wajib punya kolom gambar
      std::vector<UIDraw> idr; im.Open("g"); im.Layout(1280, 720, idr); CHECK(idr.size() == 2 && idr[1].image == "Sprites/btn|x.png" && idr[0].image.empty());
      im.LayoutHud(1280, 720, idr); CHECK(idr.size() == 1); }

    // Show/Hide HUD: sembunyi per layar, tampil lagi, ShowAllHud, node script
    { UIMenu hm; for (const char* nm : {"hudA", "hudB"}) { UIScreen s2; s2.name = nm; s2.hud = true; UIElem e2; e2.kind = UI_Label; e2.text = nm; s2.elems.push_back(e2); hm.screens.push_back(s2); }
      std::vector<UIDraw> hd; hm.LayoutHud(1280, 720, hd); CHECK(hd.size() == 3);
      hm.SetHud("hudA", false); hm.SetHud("hudA", false); hm.LayoutHud(1280, 720, hd); CHECK(hd.size() == 2 && hd[1].text == "hudB" && !hm.HudVisible("hudA") && hm.HudVisible("hudB"));
      hm.SetHud("hudA", true); hm.LayoutHud(1280, 720, hd); CHECK(hd.size() == 3);
      hm.SetHud("hudA", false); hm.SetHud("hudB", false); hm.LayoutHud(1280, 720, hd); CHECK(hd.size() == 1); hm.ShowAllHud(); hm.LayoutHud(1280, 720, hd); CHECK(hd.size() == 3);
      Obj o = MakeObj("H"); o.nodes.push_back(VNode{0, 0, 0, {0, 0, 0}, 1, 0}); o.nodes.push_back(VNode{NODE_UI_HUD, 0, 0, {0, 0, 0}, 2, 0, "hudA"}); o.nodes.push_back(VNode{NODE_UI_HUD, 0, 0, {1, 0, 0}, -1, 0, "hudB"});
      std::vector<std::pair<std::string, bool>> calls; ScriptInput in; in.setHud = [&](const std::string& n, bool v) { calls.push_back({n, v}); };
      RunScript(o, 0.016f, true, in); CHECK(calls.size() == 2 && calls[0].first == "hudA" && !calls[0].second && calls[1].first == "hudB" && calls[1].second);
      o.nodes[1].text.clear(); calls.clear(); RunScript(o, 0.016f, true, in); CHECK(calls.size() == 1); // nama kosong diabaikan
      ScriptInput none; RunScript(o, 0.016f, true, none); // tanpa callback tidak crash
      std::vector<Obj> so{o}, rt; so[0].nodes[2].text = "hud x"; CHECK(ParseScene(SceneText(so), rt) && rt[0].nodes[2].kind == NODE_UI_HUD && rt[0].nodes[2].text == "hud x" && rt[0].nodes[2].v[0] == 1.f); }

    // layar buatan sendiri + layout berskala
    UIScreen gs; gs.name = "gameover"; UIElem b; b.kind = UI_Button; b.text = "Coba lagi"; b.action = "restart"; b.ax = 0.5f; b.ay = 0.5f; gs.elems.push_back(b);
    m.screens.push_back(gs); CHECK(m.Open("gameover")); m.Layout(2560, 1440, d);
    CHECK(d.size() == 2 && Near(d[1].w, 640.f) && Near(d[1].x, 1280.f - 320.f)); // 320 acuan x skala 2
}

static void TestLoadScene() {
    // node Load Scene: memanggil callback dengan path, menghentikan node sesudahnya; jalan juga dari Every Frame
    Obj o{}; o.name = "Gate"; o.active = true; o.scl[0] = o.scl[1] = o.scl[2] = 1;
    o.nodes.push_back({1, 0, 0, {0, 0, 0}, 1, 0});                 // Every Frame -> 1
    VNode ls{NODE_LOAD_SCENE, 0, 0, {0, 0, 0}, 2, 0}; ls.text = "Assets/Scenes/Game.dsscene"; o.nodes.push_back(ls);
    o.nodes.push_back({10, 0, 0, {5, 0, 0}, -1, 0});               // Move: tidak boleh jalan setelah Load Scene
    std::string got; int calls = 0; ScriptInput in; in.loadScene = [&](const std::string& s) { got = s; calls++; };
    RunScript(o, 1.f, false, in); CHECK(got == "Assets/Scenes/Game.dsscene" && calls == 1 && o.pos[0] == 0.f);
    // tanpa callback / teks kosong: tidak crash dan tidak memanggil
    { ScriptInput none; RunScript(o, 1.f, false, none); }
    o.nodes[1].text.clear(); calls = 0; RunScript(o, 1.f, false, in); CHECK(calls == 0);
    // round trip scene
    std::vector<Obj> v{o}; v[0].nodes[1].text = "Assets/Scenes/Game Over.dsscene"; std::vector<Obj> back; CHECK(ParseScene(SceneText(v), back));
    CHECK(back.size() == 1 && back[0].nodes.size() == 3 && back[0].nodes[1].kind == NODE_LOAD_SCENE && back[0].nodes[1].text == "Assets/Scenes/Game Over.dsscene");
    // variabel: justStarted mengosongkan, kecuali keepVars (pindah scene)
    std::map<std::string, float> vars; vars["skor"] = 7.f; Physics ph; std::vector<char> hit; std::vector<Obj> none;
    ScriptInput a; a.vars = &vars; SimStep(none, ph, hit, 0.016f, true, a); CHECK(vars.empty());
    vars["skor"] = 7.f; ScriptInput b; b.vars = &vars; b.keepVars = true; SimStep(none, ph, hit, 0.016f, true, b); CHECK(vars["skor"] == 7.f);
    // tombol UI "scene:<path>" menutup layar dan mengisi UIEvents.loadScene
    UIScreen sc; sc.name = "mainmenu"; UIElem bt; bt.kind = UI_Button; bt.text = "Main"; bt.action = "scene:Assets/Scenes/Game.dsscene"; sc.elems.push_back(bt);
    UIMenu m; m.Merge({sc}); UIEvents ev; CHECK(m.Open("mainmenu")); m.Confirm(ev);
    CHECK(ev.loadScene == "Assets/Scenes/Game.dsscene" && !m.Active());
    // round trip layar UI membawa action scene:
    std::vector<UIScreen> us{sc}, us2; CHECK(ParseScreens(ScreensText(us), us2) && us2.size() == 1 && us2[0].elems[0].action == bt.action);
}

static void TestMouseLook() {
    auto mkCam = [](float mode, float inv) { Obj o{}; o.name = "Cam"; o.type = 6; o.active = true; o.scl[0] = o.scl[1] = o.scl[2] = 1;
        Comp c{}; c.kind = CK_MouseLook; c.v[0] = 0.5f; c.v[1] = inv; c.v[2] = mode; o.comps.push_back(c); return o; };
    Physics ph; std::vector<char> hit;
    // mode 0: gerak mouse memutar yaw/pitch (sens 0.5 derajat/piksel)
    { std::vector<Obj> v{mkCam(0, 0)}; hit.assign(1, 0); ScriptInput in; in.mouseDX = 20.f; in.mouseDY = 10.f;
      SimStep(v, ph, hit, 0.016f, true, in); CHECK(Near(v[0].rot[1], 10.f) && Near(v[0].rot[0], 5.f)); }
    // balik Y
    { std::vector<Obj> v{mkCam(0, 1)}; hit.assign(1, 0); ScriptInput in; in.mouseDY = 10.f; SimStep(v, ph, hit, 0.016f, true, in); CHECK(Near(v[0].rot[0], -5.f)); }
    // pitch dibatasi +-89
    { std::vector<Obj> v{mkCam(0, 0)}; hit.assign(1, 0); ScriptInput in; in.mouseDY = 100000.f; SimStep(v, ph, hit, 0.016f, true, in); CHECK(Near(v[0].rot[0], 89.f));
      in.mouseDY = -1e9f; SimStep(v, ph, hit, 0.016f, false, in); CHECK(Near(v[0].rot[0], -89.f)); }
    // mode 1: hanya saat Mouse Kanan (47) ditahan
    { std::vector<Obj> v{mkCam(1, 0)}; hit.assign(1, 0); ScriptInput in; in.mouseDX = 20.f; SimStep(v, ph, hit, 0.016f, true, in); CHECK(Near(v[0].rot[1], 0.f));
      in.down[47] = true; SimStep(v, ph, hit, 0.016f, false, in); CHECK(Near(v[0].rot[1], 10.f)); }
    // sentuh: jari yang menggeser (lookTouch) memutar kamera mode 1 tanpa Mouse Kanan, dan dikunci oleh Lock Input
    { std::vector<Obj> v{mkCam(1, 0)}; hit.assign(1, 0); ScriptInput in; in.mouseDX = 20.f; in.lookTouch = true; SimStep(v, ph, hit, 0.016f, true, in); CHECK(Near(v[0].rot[1], 10.f));
      CamFx lk; lk.locked = true; in.fx = &lk; SimStep(v, ph, hit, 0.016f, false, in); CHECK(Near(v[0].rot[1], 10.f)); }
    // tangkap kursor hanya untuk mode 0 pada objek aktif
    { std::vector<Obj> v{mkCam(0, 0)}; CHECK(WantsMouseCapture(v)); v[0].active = false; CHECK(!WantsMouseCapture(v)); v[0].active = true; v[0].comps[0].v[2] = 1.f; CHECK(!WantsMouseCapture(v)); }
    // tombol mouse = indeks 46..48, bernama, dan bisa dipakai node On Key
    CHECK(kKeyCount == 49 && std::string(KeyName(46)) == "Mouse Kiri" && std::string(KeyName(47)) == "Mouse Kanan" && std::string(KeyName(48)) == "Mouse Tengah");
    { Obj o{}; o.name = "A"; o.active = true; o.scl[0] = o.scl[1] = o.scl[2] = 1; o.nodes.push_back({2, 0, 0, {0, 0, 0}, 1, 46}); o.nodes.push_back({10, 0, 0, {4, 0, 0}, -1, 0});
      std::vector<Obj> back; CHECK(ParseScene(SceneText({o}), back) && back[0].nodes[0].key == 46); // key mouse lolos validasi scene
      std::vector<Obj> v{back[0]}; hit.assign(1, 0); ScriptInput in; SimStep(v, ph, hit, 1.f, true, in); CHECK(v[0].pos[0] == 0.f);
      in.down[46] = in.pressed[46] = true; SimStep(v, ph, hit, 1.f, false, in); CHECK(Near(v[0].pos[0], 4.f)); }
}

static void TestSaveLoad() {
    auto mk = [](const char* n, float x) { Obj o{}; o.name = n; o.active = true; o.pos[0] = x; o.scl[0] = o.scl[1] = o.scl[2] = 1; return o; };
    std::vector<Obj> v{mk("Player", 1.f), mk("Coin", 5.f), mk("Coin", 9.f), mk("Na|me%1", 0.f)};
    v[0].pos[1] = 2.5f; v[0].rot[1] = 90.f; v[2].active = false; v[3].scl[0] = 3.f;
    std::map<std::string, float> vars{{"skor", 12.f}, {"nyawa|x", 3.f}};
    SaveData sd; CaptureSave(v, vars, "Assets/Scenes/Level 2.dsscene", sd);
    SaveData back; CHECK(ParseSave(SaveText(sd), back));
    CHECK(back.scene == "Assets/Scenes/Level 2.dsscene" && back.vars.size() == 2 && back.vars["skor"] == 12.f && back.vars["nyawa|x"] == 3.f && back.objs.size() == 4);
    // terapkan ke scene baru: objek dicocokkan menurut nama (urutan untuk nama kembar), variabel diganti
    std::vector<Obj> fresh{mk("Player", 0.f), mk("Coin", 0.f), mk("Coin", 0.f), mk("Na|me%1", 0.f), mk("Baru", 7.f)};
    std::map<std::string, float> v2{{"lama", 1.f}}; ApplySave(back, fresh, v2);
    CHECK(Near(fresh[0].pos[0], 1.f) && Near(fresh[0].pos[1], 2.5f) && Near(fresh[0].rot[1], 90.f));
    CHECK(Near(fresh[1].pos[0], 5.f) && fresh[1].active && Near(fresh[2].pos[0], 9.f) && !fresh[2].active && Near(fresh[3].scl[0], 3.f) && Near(fresh[4].pos[0], 7.f));
    CHECK(v2.size() == 2 && v2["skor"] == 12.f && !v2.count("lama"));
    // input rusak: header salah ditolak, baris rusak dilewati, angka tak hingga jadi 0
    SaveData bad; CHECK(!ParseSave("DSSAVE|9\n", bad) && !ParseSave("", bad) && !ParseSave("sampah", bad));
    CHECK(ParseSave("DSSAVE|1\nV|a|nan\nV|b\nO|x|1|1|2\nzzz\nO|ok|1|inf|0|0|0|0|0|1|1|1\n", bad) && bad.vars.size() == 1 && bad.vars["a"] == 0.f && bad.objs.size() == 1 && bad.objs[0].pos[0] == 0.f);
    // slot + file
    namespace fs = std::filesystem; fs::path root = fs::temp_directory_path() / "ds_save_test"; fs::remove_all(root);
    CHECK(SaveSlotPath(root, 0).filename() == "slot1.dssave" && SaveSlotPath(root, 99).filename() == "slot9.dssave" && SaveSlotPath(root, 3).filename() == "slot3.dssave");
    CHECK(WriteSave(SaveSlotPath(root, 2), sd)); SaveData rd; CHECK(ReadSave(SaveSlotPath(root, 2), rd) && rd.vars["skor"] == 12.f && !fs::exists(SaveSlotPath(root, 2).string() + ".tmp"));
    CHECK(!ReadSave(SaveSlotPath(root, 5), rd)); fs::remove_all(root);
    // node Save/Load Game: hanya sekali per kejadian (pressed), Load Game menghentikan node sesudahnya
    Obj o = mk("G", 0.f); o.nodes.push_back({2, 0, 0, {0, 0, 0}, 1, 0});
    VNode sv{NODE_SAVE_GAME, 0, 0, {3, 0, 0}, 2, 0}; o.nodes.push_back(sv);
    VNode ld{NODE_LOAD_GAME, 0, 0, {4, 0, 0}, 3, 0}; o.nodes.push_back(ld); o.nodes.push_back({10, 0, 0, {9, 0, 0}, -1, 0});
    int saved = 0, loaded = 0; ScriptInput in; in.saveGame = [&](int s) { saved = s; }; in.loadGame = [&](int s) { loaded = s; };
    in.down[0] = true; RunScript(o, 1.f, false, in); CHECK(saved == 0 && loaded == 0); // ditahan tapi belum "pressed"
    o.pos[0] = 0.f; in.pressed[0] = true; RunScript(o, 1.f, false, in); CHECK(saved == 3 && loaded == 4 && o.pos[0] == 0.f);
    // tombol UI save:/load:
    UIScreen sc; sc.name = "m"; UIElem b1; b1.kind = UI_Button; b1.text = "S"; b1.action = "save:2"; UIElem b2 = b1; b2.action = "load:3"; sc.elems = {b1, b2};
    UIMenu m; m.Merge({sc}); UIEvents ev; m.Open("m"); m.Confirm(ev); CHECK(ev.saveSlot == 2 && m.Active()); // simpan: menu tetap terbuka
    ev = UIEvents(); m.Nav(1); m.Confirm(ev); CHECK(ev.loadSlot == 3 && !m.Active());
}

static void TestRelativeMove() {
    Physics ph; std::vector<char> hit; ScriptInput in;
    auto mk = [](const char* n, int type, float yaw) { Obj o{}; o.name = n; o.type = type; o.active = true; o.rot[1] = yaw; o.scl[0] = o.scl[1] = o.scl[2] = 1; return o; };
    Obj cam = mk("Cam", 6, 90.f), p = mk("P", 2, 0.f); p.nodes.push_back({1, 0, 0, {0, 0, 0}, 1, 0}); p.nodes.push_back({10, 0, 0, {0, 0, 2}, -1, 1}); // maju relatif kamera
    std::vector<Obj> v{cam, p}; hit.assign(2, 0); SimStep(v, ph, hit, 1.f, true, in);
    CHECK(Near(v[1].pos[0], 2.f) && std::fabs(v[1].pos[2]) < 1e-3f); // kamera menghadap +X -> maju = +X
    // key 0 = arah dunia (perilaku lama); key 2 = relatif rotasi objek sendiri
    std::vector<Obj> w{cam, p}; w[1].nodes[1].key = 0; hit.assign(2, 0); SimStep(w, ph, hit, 1.f, true, in); CHECK(Near(w[1].pos[2], 2.f) && Near(w[1].pos[0], 0.f));
    std::vector<Obj> z{cam, p}; z[1].nodes[1].key = 2; z[1].rot[1] = 180.f; hit.assign(2, 0); SimStep(z, ph, hit, 1.f, true, in); CHECK(Near(z[1].pos[2], -2.f));
    // tanpa Camera: yaw 0 -> sama dengan dunia
    std::vector<Obj> y{p}; hit.assign(1, 0); SimStep(y, ph, hit, 1.f, true, in); CHECK(Near(y[0].pos[2], 2.f));
}

static void TestFonts() {
    namespace fs = std::filesystem;
    fs::path root = fs::temp_directory_path() / "ds_fonts_test";
    fs::remove_all(root); fs::create_directories(root / "Fonts" / "licenses"); fs::create_directories(root / "Sprites");
    for (const char* f : {"Fonts/Outfit-Bold.ttf", "Fonts/Anton-Regular.TTF", "Fonts/Tektur.otf", "Fonts/licenses/Outfit.txt", "Sprites/x.ttf"}) std::ofstream(root / f) << "x";
    auto fl = ListFonts(root);
    CHECK(fl.size() == 3 && fl[0] == "Fonts/Anton-Regular.TTF" && fl[1] == "Fonts/Outfit-Bold.ttf" && fl[2] == "Fonts/Tektur.otf"); // hanya Fonts/, hanya .ttf/.otf
    CHECK(ListFonts(root / "tidak_ada").empty());
    CHECK(FontLabel("Fonts/Outfit-Bold.ttf") == "Outfit Bold" && FontLabel("Fonts/WorkSans-BoldItalic.ttf") == "Work Sans Bold Italic" && FontLabel("Fonts/DMMono-Regular.ttf") == "DMMono Regular");
    CHECK(FontLabel("x.ttf") == "x" && FontLabel("").empty());
    // kolom font: simpan/muat, nilai lama tanpa font, dan sampai ke UIDraw
    UIMenu m; UIScreen s; s.name = "g"; UIElem e; e.kind = UI_Label; e.text = "Judul"; e.font = "Fonts/Anton-Regular.ttf"; s.elems.push_back(e);
    UIElem e2; e2.kind = UI_Button; e2.text = "Main"; s.elems.push_back(e2);
    m.Merge({s});
    std::vector<UIScreen> rt; CHECK(ParseScreens(ScreensText(m.screens), rt) && rt.back().elems[0].font == "Fonts/Anton-Regular.ttf" && rt.back().elems[0].text == "Judul" && rt.back().elems[1].font.empty());
    std::vector<UIDraw> d; m.Open("g"); m.Layout(1280, 720, d); CHECK(d.size() == 3 && d[1].font == "Fonts/Anton-Regular.ttf" && d[2].font.empty());
    std::vector<UIScreen> v2; CHECK(ParseScreens("DSUI|2\nscreen|a|0.5\nelem|1|0.5|0.5|0|0|100|40|||img.png|Halo\n", v2) && v2[0].elems[0].image == "img.png" && v2[0].elems[0].font.empty() && v2[0].elems[0].text == "Halo");
    fs::remove_all(root);
    CHECK((DecodeGlyphs("Ab 1") == std::vector<int>{65, 98, 32, 49}));
    CHECK((DecodeGlyphs("caf\xC3\xA9") == std::vector<int>{99, 97, 102, 233})); // é = U+00E9
    CHECK((DecodeGlyphs("a\nb\tc") == std::vector<int>{97, 98, 99}));             // kontrol dilewati
    CHECK((DecodeGlyphs("\xE2\x82\xAC") == std::vector<int>{63}));                // € (U+20AC) di luar rentang
    CHECK((DecodeGlyphs("\xF0\x9F\x98\x80x") == std::vector<int>{63, 120}));      // emoji 4 byte -> satu '?'
    CHECK((DecodeGlyphs("\xC3") == std::vector<int>{63}) && (DecodeGlyphs("\x80") == std::vector<int>{63}) && DecodeGlyphs("").empty()); // byte rusak
}

static void TestWaitAndActive() {
    auto VarOf = [](std::map<std::string, float>& v, const char* k) { auto it = v.find(k); return it == v.end() ? 0.f : it->second; };
    { // On Start -> Wait 1 -> Add Variable x: baru jalan setelah >= 1 detik, hanya sekali
        Obj o = MakeObj("A"); std::map<std::string, float> vars; ScriptInput in; in.vars = &vars;
        VNode add{NODE_ADD_VAR, 0, 0, {1, 0, 0}, -1, 0}; add.text = "x";
        o.nodes = {VNode{0, 0, 0, {0, 0, 0}, 1, 0}, VNode{NODE_WAIT, 0, 0, {1.f, 0, 0}, 2, 0}, add};
        RunScript(o, 0.4f, true, in); CHECK(VarOf(vars, "x") == 0.f && o.nodes[1].st == 0.f); // menunggu
        RunScript(o, 0.4f, false, in); RunScript(o, 0.4f, false, in); CHECK(VarOf(vars, "x") == 0.f); // 0.8 detik
        RunScript(o, 0.4f, false, in); CHECK(VarOf(vars, "x") == 1.f && o.nodes[1].st < 0.f);        // 1.2 detik
        for (int i = 0; i < 20; i++) RunScript(o, 0.4f, false, in);
        CHECK(VarOf(vars, "x") == 1.f); // tidak berulang
    }
    { // Every Frame -> Wait 1 -> Add Variable n: berulang berkala
        Obj o = MakeObj("B"); std::map<std::string, float> vars; ScriptInput in; in.vars = &vars;
        VNode add{NODE_ADD_VAR, 0, 0, {1, 0, 0}, -1, 0}; add.text = "n";
        o.nodes = {VNode{1, 0, 0, {0, 0, 0}, 1, 0}, VNode{NODE_WAIT, 0, 0, {1.f, 0, 0}, 2, 0}, add};
        for (int i = 0; i < 6; i++) RunScript(o, 0.5f, i == 0, in);
        CHECK(VarOf(vars, "n") == 2.f); // arm, .5, 1.0 -> n=1; arm, .5, 1.0 -> n=2
    }
    { // Wait 0 = langsung lanjut; Wait di dalam If; justStarted mereset timer
        Obj o = MakeObj("C"); std::map<std::string, float> vars; ScriptInput in; in.vars = &vars;
        VNode sv{NODE_SET_VAR, 0, 0, {5, 0, 0}, -1, 0}; sv.text = "y";
        o.nodes = {VNode{0, 0, 0, {0, 0, 0}, 1, 0}, VNode{NODE_WAIT, 0, 0, {0, 0, 0}, 2, 0}, sv};
        RunScript(o, 0.f, true, in); CHECK(VarOf(vars, "y") == 5.f);
        o.nodes[1].v[0] = 3.f; vars.clear(); RunScript(o, 0.1f, true, in); CHECK(o.nodes[1].st == 0.f);
        RunScript(o, 1.f, false, in); CHECK(o.nodes[1].st > 0.9f);
        RunScript(o, 0.1f, true, in); CHECK(o.nodes[1].st == 0.f); // Play baru: reset lalu On Start memulai lagi
    }
    { // Wait tidak maju saat SimStep tidak dipanggil (game dijeda); dan tidak ikut tersimpan di file scene
        Obj o = MakeObj("D"); o.nodes = {VNode{0, 0, 0, {0, 0, 0}, 1, 0}, VNode{NODE_WAIT, 0, 0, {2.f, 0, 0}, -1, 0}};
        std::vector<Obj> v{o}; std::vector<Obj> back; CHECK(ParseScene(SceneText(v), back) && back[0].nodes.size() == 2 && back[0].nodes[1].kind == NODE_WAIT && back[0].nodes[1].v[0] == 2.f && back[0].nodes[1].st < 0.f);
    }
    { // Set Active: Director menyalakan/mematikan objek lain; Wait + Set Active (jumpscare berjadwal)
        Obj d = MakeObj("Director"); VNode sa{NODE_SET_ACTIVE, 0, 0, {1, 0, 0}, -1, 0}; sa.text = "Monster";
        d.nodes = {VNode{0, 0, 0, {0, 0, 0}, 1, 0}, VNode{NODE_WAIT, 0, 0, {1.f, 0, 0}, 2, 0}, sa};
        Obj m = MakeObj("Monster"); m.active = false;
        std::vector<Obj> w{d, m}; Physics ph; std::vector<char> hit(2, 0); ScriptInput in;
        SimStep(w, ph, hit, 0.5f, true, in); CHECK(!w[1].active);
        SimStep(w, ph, hit, 0.4f, false, in); CHECK(!w[1].active);      // 0.4 detik
        SimStep(w, ph, hit, 0.7f, false, in); CHECK(w[1].active);       // 1.1 detik
        w[0].nodes[2].v[0] = 0.f; w[0].nodes[1].v[0] = 0.f; SimStep(w, ph, hit, 0.1f, true, in); CHECK(!w[1].active); // matikan lagi
    }
    { // Set Active pada diri sendiri: mematikan dan menghentikan sisa rantai
        Obj o = MakeObj("Self"); std::map<std::string, float> vars; ScriptInput in; in.vars = &vars;
        VNode off{NODE_SET_ACTIVE, 0, 0, {0, 0, 0}, 2, 0}; VNode sv{NODE_SET_VAR, 0, 0, {9, 0, 0}, -1, 0}; sv.text = "z";
        o.nodes = {VNode{0, 0, 0, {0, 0, 0}, 1, 0}, off, sv};
        RunScript(o, 0.1f, true, in); CHECK(!o.active && VarOf(vars, "z") == 0.f);
        // nama tak ada = tidak berbuat apa-apa
        Obj d = MakeObj("D2"); VNode x{NODE_SET_ACTIVE, 0, 0, {0, 0, 0}, -1, 0}; x.text = "TidakAda"; d.nodes = {VNode{0, 0, 0, {0, 0, 0}, 1, 0}, x};
        std::vector<Obj> w{d}; Physics ph; std::vector<char> hit(1, 0); ScriptInput in2; SimStep(w, ph, hit, 0.1f, true, in2); CHECK(w[0].active);
    }
}

static V3 Fwd(const Obj& o) { return rotXYZ(V3{0, 0, 1}, o.rot); }

static void TestLookAtFxAndLock() {
    { // sudut: forward hasil rotasi harus mengarah ke target
        const V3 tg[5] = {{0, 0, 5}, {5, 0, 0}, {0, 0, -5}, {-3, 2, 4}, {2, -4, 1}};
        for (const V3& t : tg) {
            float p = 0, y = 0; CHECK(LookAngles(V3{0, 0, 0}, t, p, y));
            Obj c = MakeObj("C"); c.rot[0] = p; c.rot[1] = y;
            const V3 f = Fwd(c), d = norm(t); CHECK(dot3(f, d) > 0.9999f);
        }
        float p = 0, y = 0; CHECK(!LookAngles(V3{1, 1, 1}, V3{1, 1, 1}, p, y));
        CHECK(LookAngles(V3{0, 0, 0}, V3{0, 9, 0}, p, y) && Near(p, -89.f)); // lurus ke atas dibatasi +-89
    }
    { // node Look At: menoleh halus ke target, berhenti (hold 0); target bergerak tidak diikuti
        Obj cam = MakeObj("Cam"); cam.type = 6; cam.rot[1] = 90.f;
        VNode la{NODE_LOOK_AT, 0, 0, {1.f, 0, 0}, -1, 0}; la.text = "Monster";
        cam.nodes = {VNode{0, 0, 0, {0, 0, 0}, 1, 0}, la};
        Obj mon = MakeObj("Monster"); mon.pos[2] = 5.f;
        std::vector<Obj> w{cam, mon}; Physics ph; std::vector<char> hit(2, 0); ScriptInput in;
        SimStep(w, ph, hit, 0.5f, true, in);
        CHECK(w[0].rot[1] > 0.f && w[0].rot[1] < 90.f && w[0].looking);       // di tengah jalan, smoothstep(0.5) = 0.5 -> 45
        CHECK(Near(w[0].rot[1], 45.f));
        SimStep(w, ph, hit, 0.6f, false, in);
        CHECK(Near(w[0].rot[1], 0.f) && !w[0].looking && dot3(Fwd(w[0]), V3{0, 0, 1}) > 0.9999f);
        w[1].pos[0] = 5.f; w[1].pos[2] = 0.f; SimStep(w, ph, hit, 0.5f, false, in); CHECK(Near(w[0].rot[1], 0.f)); // sudah dilepas
    }
    { // hold < 0: mengikuti target bergerak sampai Look At kosong; menimpa Mouse Look; lewat arah terpendek
        Obj cam = MakeObj("Cam"); cam.type = 6; cam.rot[1] = 350.f; cam.comps.push_back(Comp{CK_MouseLook, {1.f, 0, 0}, {0, 0, 0}});
        VNode la{NODE_LOOK_AT, 0, 0, {0.f, -1.f, 0}, -1, 0}; la.text = "Monster";
        VNode un{NODE_LOOK_AT, 0, 0, {0, 0, 0}, -1, 0}; // text kosong = lepas
        cam.nodes = {VNode{0, 0, 0, {0, 0, 0}, 1, 0}, la, VNode{2, 0, 0, {0, 0, 0}, 3, 0}, un};
        Obj mon = MakeObj("Monster"); mon.pos[2] = 5.f;
        std::vector<Obj> w{cam, mon}; Physics ph; std::vector<char> hit(2, 0); ScriptInput in; in.mouseDX = 30.f;
        SimStep(w, ph, hit, 0.1f, true, in);
        CHECK(Near(w[0].rot[1], 0.f) && w[0].looking); // dur 0 -> langsung; 350 -> 0 lewat +10 (bukan -350), mouse 30 derajat ditimpa
        w[1].pos[0] = 5.f; w[1].pos[2] = 0.f; SimStep(w, ph, hit, 0.1f, false, in); CHECK(Near(w[0].rot[1], 90.f) && w[0].looking); // mengikuti
        w[1].active = false; SimStep(w, ph, hit, 0.1f, false, in); CHECK(!w[0].looking); // target mati: lepas
        w[1].active = true; w[0].looking = true; w[0].lookAt = "Monster"; w[0].lookDur = 0.001f; w[0].lookHold = -1.f; w[0].lookT = 0.f; w[0].lookFrom[1] = w[0].rot[1];
        in.down[0] = in.pressed[0] = true; SimStep(w, ph, hit, 0.1f, false, in); CHECK(!w[0].looking); // node Look At kosong (On Key Space) melepas
    }
    { // CamFx: goyang meredam, kilat memudar, fade keluar lalu masuk; node Camera FX lewat skrip
        CamFx fx; float ox, oy;
        FxStart(fx, FX_SHAKE, 1.f, 1.f, 0); FxTick(fx, 0.1f); FxShakeOffset(fx, 800, 600, ox, oy); CHECK(std::fabs(ox) + std::fabs(oy) > 0.01f && std::fabs(ox) <= 0.04f * 600.f + 1e-3f);
        FxTick(fx, 2.f); FxShakeOffset(fx, 800, 600, ox, oy); CHECK(ox == 0.f && oy == 0.f);
        FxLayer L{}; CHECK(!FxFlashLayer(fx, L));
        FxStart(fx, FX_FLASH, 1.f, 1.f, FXC_RED); CHECK(FxFlashLayer(fx, L) && L.a == 255 && L.r == 200 && L.g == 0);
        FxTick(fx, 0.5f); FxLayer L2{}; CHECK(FxFlashLayer(fx, L2) && L2.a < L.a && L2.a > 0); FxTick(fx, 0.6f); CHECK(!FxFlashLayer(fx, L2));
        FxStart(fx, FX_FADE_OUT, 2.f, 1.f, FXC_BLACK); CHECK(!FxFadeLayer(fx, L)); FxTick(fx, 1.f); CHECK(FxFadeLayer(fx, L) && Near(fx.fade, 0.5f) && L.a >= 127 && L.a <= 128);
        FxTick(fx, 5.f); CHECK(Near(fx.fade, 1.f) && FxFadeLayer(fx, L) && L.a == 255);
        FxStart(fx, FX_FADE_IN, 1.f, 1.f, 0); FxTick(fx, 0.5f); CHECK(Near(fx.fade, 0.5f)); FxTick(fx, 1.f); CHECK(Near(fx.fade, 0.f) && !FxFadeLayer(fx, L));
        FxStart(fx, FX_FADE_OUT, 0.f, 1.f, FXC_BLACK); CHECK(Near(fx.fade, 1.f)); // lama 0 = seketika
        std::vector<ScreenTri> tr(1); tr[0].x[0] = 1; tr[0].y[2] = 2; ShiftTris(tr, 3.f, -1.f); CHECK(Near(tr[0].x[0], 4.f) && Near(tr[0].y[2], 1.f));
        // lewat skrip: On Start -> Camera FX (kilat) -> Camera FX (goyang)
        Obj o = MakeObj("Dir"); CamFx f2; ScriptInput in; in.fx = &f2;
        o.nodes = {VNode{0, 0, 0, {0, 0, 0}, 1, 0}, VNode{NODE_CAM_FX, 0, 0, {0.5f, 1.f, 1.f}, 2, FX_FLASH}, VNode{NODE_CAM_FX, 0, 0, {1.f, 0.5f, 0}, -1, FX_SHAKE}};
        RunScript(o, 0.f, true, in); CHECK(f2.flashLeft > 0.f && f2.shakeLeft > 0.f && Near(f2.shakeAmp, 0.5f) && f2.flashCol[1] == 0);
        ScriptInput none; Obj o2 = o; RunScript(o2, 0.f, true, none); // tanpa fx: tidak crash, tidak berbuat apa-apa
    }
    { // Lock Input: tombol dan mouse look tidak sampai ke skrip; dibuka lagi lewat skrip; Play baru membersihkan, pindah scene membawa
        Obj p = MakeObj("Player"); p.nodes = {VNode{2, 0, 0, {0, 0, 0}, 1, 0}, VNode{10, 0, 0, {4.f, 0, 0}, -1, 0}};
        Obj cam = MakeObj("Cam"); cam.type = 6; cam.comps.push_back(Comp{CK_MouseLook, {1.f, 0, 0}, {0, 0, 0}});
        Obj dir = MakeObj("Dir"); dir.nodes = {VNode{1, 0, 0, {0, 0, 0}, 1, 0}, VNode{NODE_LOCK_INPUT, 0, 0, {1.f, 0, 0}, -1, 0}};
        std::vector<Obj> w{p, cam}; Physics ph; std::vector<char> hit(2, 0); CamFx fx; ScriptInput in; in.fx = &fx; in.mouseDX = 20.f;
        in.down[0] = in.pressed[0] = true;
        SimStep(w, ph, hit, 1.f, true, in); CHECK(Near(w[0].pos[0], 4.f) && Near(w[1].rot[1], 20.f)); // belum terkunci
        fx.locked = true; SimStep(w, ph, hit, 1.f, false, in); CHECK(Near(w[0].pos[0], 4.f) && Near(w[1].rot[1], 20.f)); // terkunci: tidak bergerak/menoleh
        fx.locked = false; SimStep(w, ph, hit, 1.f, false, in); CHECK(Near(w[0].pos[0], 8.f) && Near(w[1].rot[1], 40.f));
        std::vector<Obj> w2{dir}; std::vector<char> h2(1, 0); CamFx f2; ScriptInput in2; in2.fx = &f2;
        SimStep(w2, ph, h2, 0.1f, true, in2); CHECK(f2.locked);
        in2.keepVars = true; SimStep(w2, ph, h2, 0.1f, true, in2); CHECK(f2.locked); // pindah scene: tetap
        w2[0].nodes[1].v[0] = 0.f; in2.keepVars = false; SimStep(w2, ph, h2, 0.1f, true, in2); CHECK(!f2.locked); // Play baru: reset, lalu skrip membuka kunci
        f2.locked = true; f2.fade = 1.f; SimStep(w2, ph, h2, 0.1f, true, in2); CHECK(f2.fade == 0.f); // reset membersihkan fade
    }
    { // Look At dari objek lain (v[2] = 1): Director memutar Camera aktif
        Obj d = MakeObj("Director"); VNode la{NODE_LOOK_AT, 0, 0, {0.f, 0.f, 1.f}, -1, 0}; la.text = "Monster";
        d.nodes = {VNode{0, 0, 0, {0, 0, 0}, 1, 0}, la};
        Obj cam = MakeObj("Cam"); cam.type = 6; cam.rot[1] = 200.f; Obj mon = MakeObj("Monster"); mon.pos[0] = 4.f;
        std::vector<Obj> w{d, cam, mon}; Physics ph; std::vector<char> hit(3, 0); ScriptInput in;
        SimStep(w, ph, hit, 0.1f, true, in); CHECK(!w[0].looking && Near(w[1].rot[1], 90.f) && dot3(Fwd(w[1]), V3{1, 0, 0}) > 0.9999f && Near(w[0].rot[1], 0.f)); // kamera menoleh lewat 200 -> 90 (arah terpendek)
        w[0].nodes[1].text.clear(); w[1].looking = true; w[1].lookAt = "Monster"; w[1].lookHold = -1.f; w[1].lookDur = 0.001f; w[1].lookT = 0.f; w[1].lookFrom[1] = w[1].rot[1];
        SimStep(w, ph, hit, 0.1f, true, in); CHECK(!w[1].looking); // nama kosong + v[2] = 1: melepas kunci Camera
        ScriptInput none; Obj d2 = d; d2.nodes[1].text = "Monster"; RunScript(d2, 0.f, true, none); CHECK(d2.looking && d2.lookAt == "Monster"); // tanpa callback lookCamera: jatuh ke objek pemilik node
    }
    { // rantai jumpscare lengkap: kunci -> monster muncul -> menoleh -> goyang + kilat -> tunggu -> fade
        Obj d = MakeObj("Director"); CamFx fx;
        auto vn = [](int kind, int next, float a, float b, float c, int key, const char* txt = "") { VNode n{kind, 0, 0, {a, b, c}, next, key}; n.text = txt; return n; };
        d.nodes = {vn(0, 1, 0, 0, 0, 0), vn(NODE_LOCK_INPUT, 2, 1, 0, 0, 0), vn(NODE_SET_ACTIVE, 3, 1, 0, 0, 0, "Monster"), vn(NODE_CAM_FX, 4, 0.8f, 1, 0, FX_SHAKE), vn(NODE_CAM_FX, 5, 0.3f, 1, 0, FX_FLASH),
                   vn(NODE_WAIT, 6, 1.f, 0, 0, 0), vn(NODE_CAM_FX, -1, 0.5f, 1, FXC_BLACK, FX_FADE_OUT)};
        Obj cam = MakeObj("Cam"); cam.type = 6; cam.nodes = {VNode{0, 0, 0, {0, 0, 0}, 1, 0}, vn(NODE_LOOK_AT, -1, 0.2f, 1, 0, 0, "Monster")};
        Obj mon = MakeObj("Monster"); mon.active = false; mon.pos[0] = 3.f; mon.pos[2] = 3.f;
        std::vector<Obj> w{d, cam, mon}; Physics ph; std::vector<char> hit(3, 0); ScriptInput in; in.fx = &fx;
        SimStep(w, ph, hit, 0.1f, true, in);
        CHECK(fx.locked && w[2].active && fx.shakeLeft > 0.f && fx.flashLeft > 0.f && w[1].looking);
        for (int i = 0; i < 4; i++) SimStep(w, ph, hit, 0.1f, false, in);
        CHECK(Near(w[1].rot[1], 45.f) && dot3(Fwd(w[1]), norm(V3{3, 0, 3})) > 0.9999f); // kamera menatap monster
        CHECK(fx.fade == 0.f);
        for (int i = 0; i < 20; i++) SimStep(w, ph, hit, 0.1f, false, in);
        CHECK(Near(fx.fade, 1.f)); // fade keluar selesai setelah Wait
    }
}

static void TestSaveUiAndDarkness() {
    { // dialog, tujuan, dan HUD tersembunyi ikut tersimpan lewat UIMenu::Export/Import + file
        UIMenu m; m.Say("Siapa|di sana%?\nlantai 2", 4.f); m.SetObjective("Cari kunci | pintu"); m.SetHud("hud", false); m.SetHud("peta", false);
        SaveData sd; std::vector<Obj> v{MakeObj("A")}; CaptureSave(v, {}, "Assets/Scenes/X.dsscene", sd);
        m.Tick(1.f); m.Export(sd.ui.dialog, sd.ui.dialogLeft, sd.ui.objective, sd.ui.hiddenHud);
        CHECK(sd.ui.dialog == "Siapa|di sana%?\nlantai 2" && Near(sd.ui.dialogLeft, 3.f) && sd.ui.hiddenHud.size() == 2);
        SaveData back; CHECK(ParseSave(SaveText(sd), back));
        CHECK(back.ui.dialog == sd.ui.dialog && Near(back.ui.dialogLeft, 3.f) && back.ui.objective == "Cari kunci | pintu" && back.ui.hiddenHud.size() == 2 && back.ui.hiddenHud[1] == "peta");
        UIMenu n; n.Import(back.ui.dialog, back.ui.dialogLeft, back.ui.objective, back.ui.hiddenHud);
        CHECK(!n.HudVisible("hud") && !n.HudVisible("peta") && n.HudVisible("lain"));
        std::string d, o; float left = 0; std::vector<std::string> hh; n.Export(d, left, o, hh); CHECK(d == sd.ui.dialog && o == sd.ui.objective && Near(left, 3.f));
        n.Tick(3.5f); n.Export(d, left, o, hh); CHECK(d.empty()); // dialog yang dipulihkan tetap habis sesuai sisa waktu
        UIMenu e; e.Import("", 5.f, "", {}); e.Export(d, left, o, hh); CHECK(d.empty() && left == 0.f && o.empty() && hh.empty());
        // save tanpa dialog/tujuan tidak menulis baris D/J; "DSSAVE|1" lama tetap terbaca dengan UI kosong
        SaveData plain; CaptureSave(v, {}, "s", plain); std::string t = SaveText(plain); CHECK(t.rfind("DSSAVE|2", 0) == 0 && t.find("\nD|") == std::string::npos && t.find("\nJ|") == std::string::npos);
        SaveData old; CHECK(ParseSave("DSSAVE|1\nS|a\nO|x|1|1|2|3|0|0|0|1|1|1\n", old) && old.ui.dialog.empty() && old.ui.objective.empty() && !old.objs[0].hasDark);
        SaveData junk; CHECK(ParseSave("DSSAVE|2\nD|teks|nan\nG|1|2|3\nH|\nJ\n", junk) && junk.ui.dialogLeft == 0.f && junk.objs.empty() && junk.ui.hiddenHud.empty()); // baris rusak/yatim dilewati
    }
    { // progres siang -> malam bertahap: tersimpan di tengah transisi dan dilanjutkan dari titik yang sama
        auto mkScene = []() { Obj o = MakeObj("Matahari"); o.type = 0; o.comps.push_back(Comp{CK_Darkness, {1.f, 0.f, 10.f}, {0, 0, 0}}); return std::vector<Obj>{o}; };
        std::vector<Obj> w = mkScene(); Physics ph; std::vector<char> hit(1, 0); ScriptInput in;
        SimStep(w, ph, hit, 0.1f, true, in); for (int i = 0; i < 39; i++) SimStep(w, ph, hit, 0.1f, false, in); // ~4 detik dari 10
        const float now = w[0].comps[0].v[0]; CHECK(Near(now, 0.6f));
        SaveData sd; CaptureSave(w, {}, "s", sd); CHECK(sd.objs[0].hasDark && Near(sd.objs[0].darkNow, now));
        SaveData back; CHECK(ParseSave(SaveText(sd), back) && back.objs[0].hasDark && Near(back.objs[0].darkNow, now) && Near(back.objs[0].darkStart, 1.f) && back.objs[0].darkElapsed > 3.9f);
        std::vector<Obj> fresh = mkScene(); std::map<std::string, float> vars; ApplySave(back, fresh, vars);
        CHECK(Near(fresh[0].comps[0].v[0], now));
        std::vector<Obj> noSave = mkScene(); // tanpa pemulihan: mulai dari awal (cahaya 1.0 lagi), ini yang diperbaiki
        for (int i = 0; i < 10; i++) { SimStep(fresh, ph, hit, 0.1f, false, in); SimStep(noSave, ph, hit, 0.1f, i == 0, in); }
        CHECK(Near(fresh[0].comps[0].v[0], 0.5f) && noSave[0].comps[0].v[0] > 0.85f); // dilanjutkan: 5 detik berlalu total = 0.5
        for (int i = 0; i < 80; i++) SimStep(fresh, ph, hit, 0.1f, false, in);
        CHECK(Near(fresh[0].comps[0].v[0], 0.f)); // selesai di cahaya akhir
        // save setelah transisi selesai tidak memulai ulang transisi
        SaveData done; CaptureSave(fresh, {}, "s", done); std::vector<Obj> f3 = mkScene(); ApplySave(done, f3, vars); SimStep(f3, ph, hit, 0.1f, false, in); CHECK(Near(f3[0].comps[0].v[0], 0.f));
        // objek tanpa Darkness tidak menulis baris G
        std::vector<Obj> plain{MakeObj("P")}; SaveData ps; CaptureSave(plain, {}, "s", ps); CHECK(!ps.objs[0].hasDark && SaveText(ps).find("\nG|") == std::string::npos);
    }
}

static void TestSpatialAudio() {
    const float L[3] = {0, 0, 0}, R0[3] = {0, 0, 0};
    auto at = [](float x, float y, float z) { static float p[3]; p[0] = x; p[1] = y; p[2] = z; return p; };
    { Pan p = Spatialize(L, R0, at(4, 0, 0), 10.f, 1.f); CHECK(p.r > p.l * 5.f && p.r > 0.3f && p.l < 0.15f); }  // kanan
    { Pan p = Spatialize(L, R0, at(-4, 0, 0), 10.f, 1.f); CHECK(p.l > p.r * 5.f && p.l > 0.3f); }                // kiri
    { Pan p = Spatialize(L, R0, at(0, 0, 4), 10.f, 1.f); CHECK(Near(p.l, p.r) && p.l > 0.2f); }                  // depan: tengah
    { Pan p = Spatialize(L, R0, at(0, 0, -4), 10.f, 1.f); CHECK(Near(p.l, p.r)); }                               // belakang: tengah (tanpa membedakan depan/belakang)
    { Pan a = Spatialize(L, R0, at(0, 0, 2), 10.f, 1.f), b = Spatialize(L, R0, at(0, 0, 8), 10.f, 1.f); CHECK(a.l > b.l && b.l > 0.f); } // makin jauh makin pelan
    { Pan p = Spatialize(L, R0, at(10, 0, 0), 10.f, 1.f); CHECK(p.l == 0.f && p.r == 0.f); Pan q = Spatialize(L, R0, at(30, 0, 0), 10.f, 1.f); CHECK(q.l == 0.f && q.r == 0.f); } // di luar jangkauan
    { Pan p = Spatialize(L, R0, at(5, 0, 0), 0.f, 0.7f); CHECK(Near(p.l, 0.7f) && Near(p.r, 0.7f)); }              // radius 0 = bukan 3D
    { Pan p = Spatialize(L, R0, at(5, 0, 0), 10.f, 5.f), q = Spatialize(L, R0, at(5, 0, 0), 10.f, 1.f); CHECK(Near(p.l, q.l) && Near(p.r, q.r)); } // volume di-clamp 1
    { Pan p = Spatialize(L, R0, at(0.f, 0.f, 0.f), 10.f, 1.f); CHECK(Near(p.l, p.r) && p.l > 0.6f); }               // tepat di pendengar: tengah, penuh
    { Pan p = Spatialize(L, R0, at(0.2f, 0.f, 0.f), 10.f, 1.f); Pan q = Spatialize(L, R0, at(3.f, 0.f, 0.f), 10.f, 1.f); CHECK(p.r / (p.l + 1e-6f) < q.r / (q.l + 1e-6f)); } // sangat dekat: pan mengecil
    { float rot[3] = {0, 90.f, 0}; Pan p = Spatialize(L, rot, at(0, 0, -4), 10.f, 1.f); CHECK(p.r > p.l * 5.f);   // pendengar menghadap +X: -Z ada di kanannya
      Pan q = Spatialize(L, rot, at(0, 0, 4), 10.f, 1.f); CHECK(q.l > q.r * 5.f); }
    { // daya konstan: l^2 + r^2 sama di semua arah pada jarak yang sama
        const float xs[5] = {-3, -1, 0, 1, 3}; float e0 = -1.f;
        for (float x : xs) { float z = sqrtf(9.f - x * x); Pan p = Spatialize(L, R0, at(x, 0, z), 10.f, 1.f); float e = p.l * p.l + p.r * p.r; if (e0 < 0.f) e0 = e; CHECK(std::fabs(e - e0) < 1e-4f); }
    }
    { float b[8] = {1, 1, 1, 1, 1, 1, 1, 1}; ApplyGainRamp(b, 4, Pan{0.f, 1.f}, Pan{1.f, 0.f});
      CHECK(Near(b[6], 1.f) && Near(b[7], 0.f) && b[0] < b[2] && b[2] < b[4] && b[1] > b[3] && b[3] > b[5]); ApplyGainRamp(nullptr, 4, Pan{1, 1}, Pan{1, 1}); ApplyGainRamp(b, 0, Pan{1, 1}, Pan{1, 1}); }
    { // node Play Sound: 3D bila v[0] > 0 dan ada callback; selain itu suara biasa
        Obj o = MakeObj("Monster"); o.pos[0] = 3.f; o.pos[2] = -2.f; o.sound = "Audio/beep.wav";
        VNode ps{NODE_PLAY_SOUND, 0, 0, {12.f, 0.5f, 0}, -1, 0}; o.nodes = {VNode{0, 0, 0, {0, 0, 0}, 1, 0}, ps};
        int plain = 0, spat = 0; std::string lastPath; V3 lastAt{}; float lastR = 0, lastV = 0;
        ScriptInput in; in.playSound = [&](const std::string&) { plain++; };
        in.playSoundAt = [&](const std::string& p, V3 a, float r, float v) { spat++; lastPath = p; lastAt = a; lastR = r; lastV = v; };
        RunScript(o, 0.f, true, in); CHECK(spat == 1 && plain == 0 && lastPath == "Audio/beep.wav" && Near(lastAt.x, 3.f) && Near(lastAt.z, -2.f) && Near(lastR, 12.f) && Near(lastV, 0.5f));
        o.nodes[1].v[0] = 0.f; RunScript(o, 0.f, true, in); CHECK(plain == 1 && spat == 1);                       // v[0] = 0: perilaku lama
        o.nodes[1].v[0] = 12.f; o.nodes[1].v[1] = 0.f; RunScript(o, 0.f, true, in); CHECK(spat == 2 && Near(lastV, 1.f)); // volume 0 = 1
        ScriptInput only; int p2 = 0; only.playSound = [&](const std::string&) { p2++; }; RunScript(o, 0.f, true, only); CHECK(p2 == 1); // tanpa callback 3D (editor): jatuh ke suara biasa
        o.nodes[1].text = "Audio/lain.wav"; RunScript(o, 0.f, true, in); CHECK(lastPath == "Audio/lain.wav");
        std::vector<Obj> back; CHECK(ParseScene(SceneText({o}), back) && Near(back[0].nodes[1].v[0], 12.f) && back[0].nodes[1].text == "Audio/lain.wav"); // tersimpan di scene
    }
}


static void TestTorchShadow() {
    auto mk = [](const char* n, int type, float x, float y, float z, float sc) { Obj o{}; o.name = n; o.type = type; o.active = true;
        o.pos[0] = x; o.pos[1] = y; o.pos[2] = z; o.scl[0] = o.scl[1] = o.scl[2] = sc; return o; };
    auto wallLight = [&](bool blocker, float lightQ) {
        std::vector<Obj> v; v.push_back(mk("Main Camera", 6, 0, 0, -10, 1));
        Obj env = mk("Env", 0, 0, 0, 0, 1); env.comps.push_back(Comp{CK_Darkness, {0.f, 0.f, 0.f}, {}}); env.comps.push_back(Comp{CK_Flashlight, {30.f, 30.f, 1.5f}, {}}); v.push_back(env);
        v.push_back(mk("Wall", 4, 0, 0, 0, 8)); v.back().rot[0] = -90.f; // bidang menghadap kamera
        if (blocker) v.push_back(mk("Blok", 2, 0, 0, -5, 2.f));
        g_gfx.light = lightQ; std::vector<ScreenTri> tris; RenderFromCamera(v, 400, 300, false, nullptr, tris);
        long sum = 0; for (const ScreenTri& t : tris) if (t.obj == 2) sum += t.r; return sum; };
    long open = wallLight(false, 0.5f), shadow = wallLight(true, 0.5f), lowOpen = wallLight(false, 0.f), lowBlk = wallLight(true, 0.f);
    CHECK(open > 0);
    CHECK(shadow < open);              // benda di depan senter menjatuhkan bayangan ke dinding
    CHECK(lowBlk == lowOpen);        // kualitas senter Rendah: tanpa bayangan
    g_gfx.light = 0.5f;
}

static void TestAudioFx() {
    const float L[3] = {0, 0, 0}, R0[3] = {0, 0, 0}; auto at = [](float x, float y, float z) { static float b[3]; b[0] = x; b[1] = y; b[2] = z; return b; };
    Pan f = Spatialize(L, R0, at(0, 0, 4), 10.f, 1.f), bk = Spatialize(L, R0, at(0, 0, -4), 10.f, 1.f);
    CHECK(bk.l < f.l && bk.lp > f.lp && f.lp < 0.01f);               // belakang: lebih pelan dan teredam, depan jernih
    CHECK(Spatialize(L, R0, at(0, 0, 8), 10.f, 1.f).wet > f.wet);    // makin jauh makin banyak gema
    // oklusi: dinding di antara pendengar dan sumber
    std::vector<Obj> w; Obj wall = MakeObj("Dinding"); wall.pos[2] = 2.f; wall.scl[0] = 6.f; wall.scl[1] = 6.f; wall.scl[2] = 0.3f; w.push_back(wall);
    Occl o = AudioOcclusion(w, L, at(0, 0, 4)); CHECK(o.walls == 1 && o.gain < 0.6f && o.muffle >= 0.6f);
    CHECK(AudioOcclusion(w, L, at(0, 0, 1)).walls == 0);              // sumber sebelum dinding
    CHECK(AudioOcclusion(w, L, at(10, 0, 4)).walls == 0);             // garis lewat samping dinding
    w[0].active = false; CHECK(AudioOcclusion(w, L, at(0, 0, 4)).walls == 0);
    w[0].active = true; w[0].scl[2] = 20.f; CHECK(AudioOcclusion(w, L, at(0, 0, 4)).walls == 0); // pendengar di dalam kotak besar (ruangan) bukan dinding
    Pan occ = ApplyOcclusion(f, o); CHECK(occ.l < f.l && occ.lp > f.lp);
    // low-pass: sinyal bolak-balik cepat diredam; tanpa lp tidak berubah
    VoiceFx fx; std::vector<float> sig(400); for (size_t i = 0; i < sig.size(); i++) sig[i] = (i / 2) % 2 ? 1.f : -1.f;
    std::vector<float> dry = sig; Pan none{1.f, 1.f}; VoiceFx f0; ApplyVoiceFx(f0, dry.data(), 200, 48000, none); CHECK(dry == sig);
    Pan lo{1.f, 1.f}; lo.lp = 0.9f; ApplyVoiceFx(fx, sig.data(), 200, 48000, lo);
    float pk = 0; for (float v : sig) pk = std::max(pk, std::fabs(v)); CHECK(pk < 0.5f);
    // gema: impuls muncul lagi ~90 ms kemudian
    VoiceFx e; std::vector<float> imp(48000 / 5 * 2, 0.f); imp[0] = imp[1] = 1.f; Pan wet{1.f, 1.f}; wet.wet = 0.5f;
    ApplyVoiceFx(e, imp.data(), 48000 / 5, 48000, wet); int d = 48000 * 9 / 100; CHECK(imp[(size_t)d * 2] > 0.2f && imp[(size_t)d * 2] < 0.3f && imp[(size_t)(d / 2) * 2] == 0.f);
}

static void TestMeshAnim() {
    CHECK(AnimFramePath("Models/monster_0.obj", 3) == "Models/monster_3.obj");
    CHECK(AnimFramePath("Models/monster.obj", 2) == "Models/monster_2.obj" && AnimFramePath("Models/monster.obj", 0) == "Models/monster.obj");
    CHECK(AnimFramePath("Models/a_b/walk_12.obj", 5) == "Models/a_b/walk_5.obj");
    CHECK(AnimFramePath("a_b/walk", 1) == "a_b/walk_1" && AnimFramePath("x_y.obj", 1) == "x_y_1.obj");
    CHECK(AnimFrameAt(0.f, 4, 8.f, true) == 0 && AnimFrameAt(0.2f, 4, 8.f, true) == 1 && AnimFrameAt(0.55f, 4, 8.f, true) == 0 && AnimFrameAt(9.f, 4, 8.f, false) == 3);
    CHECK(AnimFrameAt(1.f, 1, 8.f, true) == 0 && AnimFrameAt(-1.f, 4, 8.f, true) == 0);
    // render memilih mesh frame sesuai waktu simulasi
    Obj cam{}; cam.name = "C"; cam.type = 6; cam.active = true; cam.pos[2] = -5; for (int k = 0; k < 3; k++) cam.scl[k] = 1;
    Obj m = MakeObj("Monster"); m.type = OT_MESH; m.mesh = "monster_0.obj"; m.comps.push_back(Comp{CK_MeshAnim, {4.f, 10.f, 1.f}, {0, 0, 0}});
    std::vector<Obj> w{cam, m}; std::vector<std::string> asked; std::vector<ScreenTri> tris;
    Mesh tri; tri.verts = {{-.5f, -.5f, 0}, {.5f, -.5f, 0}, {0, .5f, 0}}; tri.idx = {0, 1, 2};
    auto lookup = [&](const std::string& p) -> const Mesh* { asked.push_back(p); return &tri; };
    RenderFromCamera(w, 400, 300, false, lookup, tris); CHECK(asked.back() == "monster_0.obj");
    w[1].comps[0].st[0] = 0.25f; RenderFromCamera(w, 400, 300, false, lookup, tris); CHECK(asked.back() == "monster_2.obj");
    asked.clear(); w[1].comps[0].v[0] = 1.f; RenderFromCamera(w, 400, 300, false, lookup, tris); CHECK(asked.back() == "monster_0.obj"); // 1 frame = tanpa animasi
    // sim memajukan waktu
    w[1].comps[0].v[0] = 4.f; w[1].comps[0].st[0] = 0.f; Physics ph; std::vector<char> hit; ScriptInput in; SimStep(w, ph, hit, 0.5f, false, in); CHECK(Near(w[1].comps[0].st[0], 0.5f));
}

static void TestFrustumCull() {
    auto mk = [](const char* n, int type, float x, float y, float z) { Obj o{}; o.name = n; o.type = type; o.active = true;
        o.pos[0] = x; o.pos[1] = y; o.pos[2] = z; o.scl[0] = o.scl[1] = o.scl[2] = 1; return o; };
    std::vector<Obj> v{mk("Cam", 6, 0, 0, -10)}; std::vector<ScreenTri> tris;
    v.push_back(mk("Jauh kanan", 2, 200, 0, 0)); RenderFromCamera(v, 400, 300, false, nullptr, tris); CHECK(tris.empty());   // jauh di luar layar
    v[1].pos[0] = 0; v[1].pos[1] = 300.f; RenderFromCamera(v, 400, 300, false, nullptr, tris); CHECK(tris.empty());          // jauh di atas
    v[1].pos[1] = 0; v[1].pos[2] = -30.f; RenderFromCamera(v, 400, 300, false, nullptr, tris); CHECK(tris.empty());          // di belakang
    v[1].pos[2] = 0; RenderFromCamera(v, 400, 300, false, nullptr, tris); CHECK(!tris.empty());                              // di depan
    v[1].pos[0] = 6.4f; RenderFromCamera(v, 400, 300, false, nullptr, tris); CHECK(!tris.empty());                           // sebagian masuk dari tepi (tidak ikut terbuang)
    v[1].pos[0] = 4.f; size_t a = 0; RenderFromCamera(v, 400, 300, false, nullptr, tris); a = tris.size();
    for (float& s : v[1].scl) s = 4.f; v[1].pos[0] = 7.f; RenderFromCamera(v, 400, 300, false, nullptr, tris); CHECK(!tris.empty() && a > 0); // objek besar yang menjorok ke layar
}


// ---- Skeleton + oklusi batch ----
static std::string B64Enc(const std::vector<uint8_t>& d) {
    static const char* t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; std::string o;
    for (size_t i = 0; i < d.size(); i += 3) {
        uint32_t v = (uint32_t)d[i] << 16 | (i + 1 < d.size() ? (uint32_t)d[i + 1] << 8 : 0) | (i + 2 < d.size() ? d[i + 2] : 0);
        o += t[v >> 18 & 63]; o += t[v >> 12 & 63]; o += i + 1 < d.size() ? t[v >> 6 & 63] : '='; o += i + 2 < d.size() ? t[v & 63] : '=';
    }
    return o;
}
// Model uji: dua tulang (root di (0,0,0), tip di (0,1,0)), 4 vertex (dua bawah ke tulang 0, dua atas ke tulang 1), klip "swing": root berputar 90 derajat di Z selama 1 detik.
static std::vector<uint8_t> ArmBin() {
    std::vector<uint8_t> b; auto f = [&](float v) { uint8_t x[4]; memcpy(x, &v, 4); b.insert(b.end(), x, x + 4); };
    for (float v : {0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 2.f, 0.f, 1.f, 2.f, 0.f}) f(v);                     // pos 0..48
    for (int v : {0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}) b.push_back((uint8_t)v);                // joints 48..64
    for (int i = 0; i < 4; i++) { f(1.f); f(0.f); f(0.f); f(0.f); }                                        // weights 64..128
    for (uint16_t v : {0, 1, 3, 0, 3, 2}) { b.push_back((uint8_t)(v & 255)); b.push_back((uint8_t)(v >> 8)); } // idx 128..140
    for (float v : {1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f}) f(v);  // ibm 140..204
    for (float v : {1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, -1.f, 0.f, 1.f}) f(v); // ..268
    f(0.f); f(1.f);                                                                                        // times 268..276
    for (float v : {0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.70710678f, 0.70710678f}) f(v);                         // rot 276..308
    return b;
}
static std::string ArmJson(const std::string& uri, size_t binLen, bool skin = true, const char* extra = "") {
    std::string j = "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":" + std::to_string(binLen) + (uri.empty() ? "" : ",\"uri\":\"" + uri + "\"") + "}],"
        "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":48},{\"buffer\":0,\"byteOffset\":48,\"byteLength\":16},{\"buffer\":0,\"byteOffset\":64,\"byteLength\":64},"
        "{\"buffer\":0,\"byteOffset\":128,\"byteLength\":12},{\"buffer\":0,\"byteOffset\":140,\"byteLength\":128},{\"buffer\":0,\"byteOffset\":268,\"byteLength\":8},{\"buffer\":0,\"byteOffset\":276,\"byteLength\":32}],"
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":4,\"type\":\"VEC3\"},{\"bufferView\":1,\"componentType\":5121,\"count\":4,\"type\":\"VEC4\"},"
        "{\"bufferView\":2,\"componentType\":5126,\"count\":4,\"type\":\"VEC4\"},{\"bufferView\":3,\"componentType\":5123,\"count\":6,\"type\":\"SCALAR\"},"
        "{\"bufferView\":4,\"componentType\":5126,\"count\":2,\"type\":\"MAT4\"},{\"bufferView\":5,\"componentType\":5126,\"count\":2,\"type\":\"SCALAR\"},{\"bufferView\":6,\"componentType\":5126,\"count\":2,\"type\":\"VEC4\"}],"
        "\"nodes\":[{\"name\":\"root\",\"children\":[1]},{\"name\":\"tip\",\"translation\":[0,1,0]},{\"name\":\"body\",\"mesh\":0" + std::string(skin ? ",\"skin\":0" : "") + "}],";
    if (skin) j += "\"skins\":[{\"joints\":[0,1],\"inverseBindMatrices\":4}],";
    j += "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"JOINTS_0\":1,\"WEIGHTS_0\":2},\"indices\":3}]}],"
         "\"animations\":[{\"name\":\"swing\",\"samplers\":[{\"input\":5,\"output\":6,\"interpolation\":\"LINEAR\"}],\"channels\":[{\"sampler\":0,\"target\":{\"node\":0,\"path\":\"rotation\"}}]}]" + std::string(extra) + "}";
    return j;
}
static std::vector<uint8_t> ArmGLB(const std::vector<uint8_t>& bin, bool skin = true) {
    std::string js = ArmJson("", bin.size(), skin); while (js.size() % 4) js += ' ';
    std::vector<uint8_t> o; auto u32 = [&](uint32_t v) { uint8_t x[4]; memcpy(x, &v, 4); o.insert(o.end(), x, x + 4); };
    std::vector<uint8_t> bb = bin; while (bb.size() % 4) bb.push_back(0);
    o.insert(o.end(), {'g', 'l', 'T', 'F'}); u32(2); u32((uint32_t)(12 + 8 + js.size() + 8 + bb.size()));
    u32((uint32_t)js.size()); u32(0x4E4F534Au); o.insert(o.end(), js.begin(), js.end());
    u32((uint32_t)bb.size()); u32(0x004E4942u); o.insert(o.end(), bb.begin(), bb.end());
    return o;
}
// Posisi yang diharapkan: titik glTF -> cermin X -> pusatkan pada bounding box pose bind (x -1..0, y 0..2) -> skala 1/2.
static V3 ArmExpect(float x, float y, float z) { return V3{(-x + 0.5f) * 0.5f, (y - 1.f) * 0.5f, z * 0.5f}; }
static bool NearV(V3 a, V3 b) { return Near(a.x, b.x) && Near(a.y, b.y) && Near(a.z, b.z); }

static void TestSkeleton() {
    // matriks
    { float t[3] = {1, 2, 3}, q[4] = {0, 0, 0.70710678f, 0.70710678f}, sc[3] = {2, 1, 1}; Mat4 a = M4FromTRS(t, q, sc), inv, id;
      CHECK(M4Inverse(a, inv)); id = M4Mul(inv, a); for (int c = 0; c < 4; c++) for (int r = 0; r < 4; r++) CHECK(Near(id.m[c * 4 + r], c == r ? 1.f : 0.f));
      CHECK(NearV(M4Point(a, V3{1, 0, 0}), V3{1, 4, 3})); // skala x2, putar 90 derajat Z: (2,0,0) -> (0,2,0), lalu + (1,2,3)
      Mat4 z{}; CHECK(!M4Inverse(z, inv)); }
    const std::vector<uint8_t> bin = ArmBin(); CHECK(bin.size() == 308);
    SkinnedModel m; std::string err;
    // .glb
    const std::vector<uint8_t> glb = ArmGLB(bin);
    CHECK(ParseGLTF(glb.data(), glb.size(), nullptr, m, &err));
    CHECK(m.vertCount() == 4 && m.jointCount() == 2 && m.clips.size() == 1 && m.clips[0].name == "swing" && Near(m.clips[0].duration, 1.f) && m.idx.size() == 6);
    CHECK(m.idx[0] == 0 && m.idx[1] == 3 && m.idx[2] == 1); // urutan segitiga dibalik karena cermin X
    std::vector<Mat4> pal; Mesh me;
    SkinPalette(m, -1, 0.f, false, pal); SkinPose(m, pal, me);   // pose bind
    CHECK(NearV(me.verts[0], ArmExpect(0, 0, 0)) && NearV(me.verts[1], ArmExpect(1, 0, 0)) && NearV(me.verts[2], ArmExpect(0, 2, 0)) && NearV(me.verts[3], ArmExpect(1, 2, 0)));
    { float lo = 9, hi = -9, mx = 0; for (const V3& v : me.verts) { lo = std::min(lo, v.y); hi = std::max(hi, v.y); mx = std::max(mx, std::max(fabsf(v.x), fabsf(v.z))); } CHECK(Near(hi - lo, 1.f) && Near(lo + hi, 0.f) && mx <= 0.5f + 1e-4f); }
    CHECK(me.uv.size() == 8 && me.uvIdx == me.idx && me.hasUV(0));
    SkinPalette(m, 0, 1.f, false, pal); SkinPose(m, pal, me);    // akhir klip: root diputar 90 derajat Z (di ruang glTF)
    CHECK(NearV(me.verts[0], ArmExpect(0, 0, 0)) && NearV(me.verts[1], ArmExpect(0, 1, 0)) && NearV(me.verts[2], ArmExpect(-2, 0, 0)) && NearV(me.verts[3], ArmExpect(-2, 1, 0)));
    SkinPalette(m, 0, 0.5f, false, pal); SkinPose(m, pal, me);   // tengah klip: 45 derajat
    { const float c = 0.70710678f; CHECK(NearV(me.verts[1], ArmExpect(c, c, 0)) && NearV(me.verts[3], ArmExpect(-c, 3.f * c, 0))); } // (1,0)->(c,c); (1,2)->(c-2c, c+2c)
    { std::vector<Mat4> p1, p2; SkinPalette(m, 0, 0.25f, true, p1); SkinPalette(m, 0, 1.25f, true, p2); bool same = true; for (size_t i = 0; i < p1.size(); i++) for (int k = 0; k < 16; k++) same = same && Near(p1[i].m[k], p2[i].m[k]); CHECK(same); // berulang
      SkinPalette(m, 0, 5.f, false, p1); SkinPalette(m, 0, 1.f, false, p2); same = true; for (size_t i = 0; i < p1.size(); i++) for (int k = 0; k < 16; k++) same = same && Near(p1[i].m[k], p2[i].m[k]); CHECK(same); // berhenti di akhir
      SkinPalette(m, 7, 0.5f, true, p1); SkinPalette(m, -1, 0.f, true, p2); same = true; for (size_t i = 0; i < p1.size(); i++) for (int k = 0; k < 16; k++) same = same && Near(p1[i].m[k], p2[i].m[k]); CHECK(same); } // klip tak ada = pose istirahat
    // .gltf dengan data URI (base64) memberi hasil sama
    { const std::string js = ArmJson("data:application/octet-stream;base64," + B64Enc(bin), bin.size()); SkinnedModel g; CHECK(ParseGLTF((const uint8_t*)js.data(), js.size(), nullptr, g, &err) && g.vertCount() == 4);
      SkinPalette(g, 0, 1.f, false, pal); SkinPose(g, pal, me); CHECK(NearV(me.verts[2], ArmExpect(-2, 0, 0))); }
    // kesalahan
    { SkinnedModel g; std::string e2; const std::string noSkin = ArmJson("data:;base64," + B64Enc(bin), bin.size(), false);
      CHECK(!ParseGLTF((const uint8_t*)noSkin.data(), noSkin.size(), nullptr, g, &e2) && e2.find("skin") != std::string::npos);
      const std::string junk = "{ bukan json"; CHECK(!ParseGLTF((const uint8_t*)junk.data(), junk.size(), nullptr, g, &e2));
      std::vector<uint8_t> shortBin(bin.begin(), bin.begin() + 200); const std::vector<uint8_t> g2 = ArmGLB(shortBin);
      CHECK(!ParseGLTF(g2.data(), g2.size(), nullptr, g, &e2) && e2.find("batas") != std::string::npos);        // accessor melewati buffer
      std::vector<uint8_t> trunc(glb.begin(), glb.begin() + 60); CHECK(!ParseGLTF(trunc.data(), trunc.size(), nullptr, g, &e2)); // GLB terpotong
      const std::string ext = ArmJson("../luar.bin", bin.size()); CHECK(!ParseGLTF((const uint8_t*)ext.data(), ext.size(), [](const std::string&, std::vector<uint8_t>&) { return false; }, g, &e2));
      CHECK(!ParseGLTF(nullptr, 0, nullptr, g, &e2)); }
    // berkas + registri + render
    {
        namespace fsx = std::filesystem; fsx::path d = fsx::temp_directory_path() / "ds_skel_test"; fsx::create_directories(d);
        { std::ofstream f(d / "arm.glb", std::ios::binary); f.write((const char*)glb.data(), (std::streamsize)glb.size()); }
        { std::ofstream f(d / "arm.bin", std::ios::binary); f.write((const char*)bin.data(), (std::streamsize)bin.size()); }
        { std::ofstream f(d / "ext.gltf"); f << ArmJson("arm.bin", bin.size()); }
        { std::ofstream f(d / "evil.gltf"); f << ArmJson("../arm.bin", bin.size()); }
        SkinnedModel g; CHECK(LoadSkinnedFile((d / "ext.gltf").string().c_str(), g, &err) && g.vertCount() == 4); // buffer eksternal di folder yang sama
        CHECK(!LoadSkinnedFile((d / "evil.gltf").string().c_str(), g, &err));                                     // keluar folder ditolak
        CHECK(!LoadSkinnedFile((d / "tidak_ada.glb").string().c_str(), g, &err));
        CHECK(IsSkinnedPath("Models/A.GLB") && IsSkinnedPath("x.gltf") && !IsSkinnedPath("x.obj") && !IsSkinnedPath("glb"));
        Mesh bindMesh; CHECK(LoadSkinnedAsset((d / "arm.glb").string().c_str(), "Models/arm.glb", bindMesh, &err) && bindMesh.triCount() == 2 && FindSkinned("Models/arm.glb") && !FindSkinned("Models/lain.glb"));
        Obj cam{}; cam.name = "C"; cam.type = 6; cam.active = true; cam.pos[2] = -5; for (int k = 0; k < 3; k++) cam.scl[k] = 1;
        Obj o = MakeObj("Arm"); o.type = OT_MESH; o.mesh = "Models/arm.glb"; for (int k = 0; k < 3; k++) o.scl[k] = 3.f;
        o.comps.push_back(Comp{CK_SkelAnim, {0.f, 1.f, 0.f}, {0, 0, 0}});
        std::vector<Obj> w{cam, o}; std::vector<ScreenTri> tris; auto lookup = [&](const std::string&) -> const Mesh* { return &bindMesh; };
        auto sumX = [&]() { float s = 0; for (const ScreenTri& t : tris) for (int k = 0; k < 3; k++) s += t.x[k]; return s; };
        RenderFromCamera(w, 400, 300, false, lookup, tris); CHECK(!tris.empty()); const float x0 = sumX();
        w[1].comps[0].st[0] = 1.f; RenderFromCamera(w, 400, 300, false, lookup, tris); CHECK(!tris.empty() && fabsf(sumX() - x0) > 1.f); // pose berubah mengikuti waktu klip
        w[1].comps[0].v[0] = 9.f; w[1].comps[0].st[0] = 0.f; RenderFromCamera(w, 400, 300, false, lookup, tris); CHECK(Near(sumX(), x0));  // klip tak ada = pose bind
        w[1].comps.clear(); w[1].comps.push_back(Comp{CK_SkelAnim, {0.f, 2.f, 1.f}, {0, 0, 0}}); Physics ph; std::vector<char> hit; ScriptInput in; SimStep(w, ph, hit, 0.25f, false, in);
        CHECK(Near(w[1].comps[0].st[0], 0.5f)); // kecepatan 2 x 0,25 dtk
        ClearSkinned(); CHECK(!FindSkinned("Models/arm.glb"));
        fsx::remove_all(d);
    }
}

static void TestOcclusionBatch() {
    // acuan independen = algoritma lama (rotXYZ per kueri), dibandingkan dengan jalur data-oriented baru pada 600 garis acak
    auto refWalls = [](const std::vector<Obj>& objs, const float l[3], const float s[3]) {
        const V3 a{l[0], l[1], l[2]}, b{s[0], s[1], s[2]}; int walls = 0;
        for (const Obj& w : objs) {
            if (!w.active || w.type != 2) continue;
            const V3 ax[3] = {rotXYZ(V3{1, 0, 0}, w.rot), rotXYZ(V3{0, 1, 0}, w.rot), rotXYZ(V3{0, 0, 1}, w.rot)};
            auto inside = [&](V3 p) { V3 r = p - V3{w.pos[0], w.pos[1], w.pos[2]}; for (int k = 0; k < 3; k++) if (fabsf(dot3(r, ax[k])) > fabsf(w.scl[k]) * 0.5f) return false; return true; };
            if (inside(a) || inside(b)) continue;
            const V3 rel = a - V3{w.pos[0], w.pos[1], w.pos[2]}, dir = b - a; float t0 = 0.f, t1 = 1.f; bool hit = true;
            for (int k = 0; k < 3 && hit; k++) {
                const float sd = dot3(rel, ax[k]), v = dot3(dir, ax[k]), half = fabsf(w.scl[k]) * 0.5f;
                if (fabsf(v) < 1e-6f) { if (fabsf(sd) > half) hit = false; continue; }
                float p = (-half - sd) / v, q = (half - sd) / v; t0 = std::max(t0, std::min(p, q)); t1 = std::min(t1, std::max(p, q)); if (t0 > t1) hit = false;
            }
            if (hit) walls++;
        }
        return walls;
    };
    unsigned seed = 12345u; auto rnd = [&]() { seed = seed * 1664525u + 1013904223u; return (float)(seed >> 8) / (float)(1 << 24); };
    std::vector<Obj> objs;
    for (int i = 0; i < 12; i++) { Obj o = MakeObj("W"); o.type = i % 5 == 4 ? 3 : 2; o.active = i != 7; for (int k = 0; k < 3; k++) { o.pos[k] = rnd() * 20.f - 10.f; o.rot[k] = rnd() * 360.f; o.scl[k] = 0.2f + rnd() * 6.f; } objs.push_back(o); }
    std::vector<OccBox> boxes; BuildOccluders(objs, boxes); CHECK(boxes.size() == 9); // 12 - 2 bola - 1 nonaktif
    const float L[3] = {rnd() * 16.f - 8.f, rnd() * 16.f - 8.f, rnd() * 16.f - 8.f}; const int N = 600; std::vector<float> src((size_t)N * 3); for (float& v : src) v = rnd() * 24.f - 12.f;
    std::vector<Occl> got((size_t)N); AudioOcclusionBatch(boxes, L, src.data(), N, got.data()); int blocked = 0, bad = 0;
    for (int i = 0; i < N; i++) {
        const int rw = refWalls(objs, L, &src[(size_t)i * 3]); blocked += rw > 0;
        const Occl o1 = AudioOcclusion(objs, L, &src[(size_t)i * 3]);
        if (got[(size_t)i].walls != rw || o1.walls != rw || !Near(got[(size_t)i].gain, o1.gain) || !Near(got[(size_t)i].muffle, o1.muffle)) bad++;
    }
    CHECK(bad == 0 && blocked > 30 && blocked < N - 30); // uji cukup beragam: ada yang terhalang, ada yang tidak
}

int main() {
    TestFrustumCull(); TestMeshAnim(); TestTorchShadow(); TestAudioFx();
    TestRoundTrip(); TestNameEscaping(); TestLegacyV1(); TestBadInput(); TestFileIO(); TestScript(); TestLog();
    TestOverlap(); TestFallAndLand(); TestBounce(); TestTriggerAndKinematic(); TestEnterOnce(); TestDynamicPair(); TestCollisionEvent();
    TestSim(); TestGfx(); TestRender(); TestPNG(); TestJPEG(); TestOBJ(); TestOBJUV(); TestMeshTexture(); TestTouch(); TestNodeText(); TestNewScriptNodes(); TestUI(); TestVariablesAndIf(); TestIfScene(); TestKeysAndFollow(); TestJump(); TestAssets(); TestAssetRefs(); TestLoadScene(); TestMouseLook(); TestSaveLoad(); TestRelativeMove(); TestFonts(); TestWaitAndActive(); TestLookAtFxAndLock(); TestSaveUiAndDarkness(); TestSpatialAudio(); TestSkeleton(); TestOcclusionBatch();
    if (g_fail) { printf("%d cek gagal\n", g_fail); return 1; }
    printf("Semua test lulus\n");
    return 0;
}
