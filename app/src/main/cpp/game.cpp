#include "raylib.h"
#include "rlgl.h"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <map>
#include <string>
#include <vector>

static const int PORT = 7777;
static const char* MAP[22] = {
    "########################",
    "#RRRRRRRRRRRRRRRRRRRRRR#",
    "#RSRRRRRRRRRRRRRRRRRRRR#",
    "#RRRRRRRRRRRRRRRRRRRRRR#",
    "###########YY###########",
    "#YYYYYYYYYYYYYYYYYYYYYY#",
    "#YYYYYYYYYYYYYYYYYYYYYY#",
    "###########..###########",
    "#......#.......#.......#",
    "#.dd...#.......#...N...#",
    "#..N...................#",
    "#...dd.#.......#.......#",
    "####.###########.#######",
    "#......................#",
    "#..##..###..###..##....#",
    "#..##.....N............#",
    "#......###..###..##..N.#",
    "#......................#",
    "####.####.####.####.####",
    "#..dd...#.......#..dd..#",
    "#.......#...E...#......#",
    "########################",
};
struct Line { const char* who; const char* text; };
static const char* STORY[4] = {
    "Tahun 2009, 12 siswa Geng Sekolah hilang saat malam ujian. Tak seorang pun ditemukan.",
    "Pak Darto, guru piket, mengunci semua gerbang dari dalam malam itu.",
    "Ia mengira siswa mencuri soal ujian. Mereka lari bersembunyi di ruang bawah.",
    "Pak Darto menyesal, tapi terlambat. Gerbang hijau hanya terbuka bagi yang tahu kebenaran.",
};
static const char* NOTEWHO[4] = {"Catatan 1", "Catatan 2", "Catatan 3", "Catatan 4"};
static const Line REACT[4] = {
    {"Rina", "Dua belas orang hilang begitu saja? Pantas sekolah ini ditinggalkan."},
    {"Dodi", "Pak Darto?! Guru yang itu... pantas tadi kudengar langkah kaki."},
    {"Bayu", "Jadi mereka cuma bersembunyi, dan tidak ada yang pernah mencari."},
    {"Rina", "Itu dia! Cari gerbang hijau di ruang bawah, cepat!"},
};

struct P2 { float x, z; };
struct Peer { int id; float x, z; double seen; sockaddr_in addr; };

static char cellAt(int x, int z) {
    if (x < 0 || z < 0 || z >= 22 || x >= 24) return '#';
    return MAP[z][x];
}
static bool blocked(float x, float z) {
    const float r = 0.25f;
    const float o[4][2] = {{-r, -r}, {r, -r}, {-r, r}, {r, r}};
    for (auto& d : o)
        { char c = cellAt((int)floorf(x + d[0]), (int)floorf(z + d[1])); if (c == '#' || c == 'd') return true; }
    return false;
}
static void tryMove(float& x, float& z, float dx, float dz) {
    if (!blocked(x + dx, z)) x += dx;
    if (!blocked(x, z + dz)) z += dz;
}
static std::vector<P2> findAll(char c) {
    std::vector<P2> v;
    for (int z = 0; z < 22; z++)
        for (int x = 0; x < 24; x++)
            if (MAP[z][x] == c) v.push_back({x + 0.5f, z + 0.5f});
    return v;
}
static float dist(float a, float b, float c, float d) { return sqrtf((a - c) * (a - c) + (b - d) * (b - d)); }
static void DrawCubeTex(Texture2D t, Vector3 p, float w, float h, float l, Color c) {
    float x = p.x, y = p.y, z = p.z, a = w / 2, b = h / 2, d = l / 2;
    rlCheckRenderBatchLimit(24);
    rlSetTexture(t.id);
    rlBegin(RL_QUADS);
    rlColor4ub(c.r, c.g, c.b, c.a);
    rlNormal3f(0, 0, 1);
    rlTexCoord2f(0, 0); rlVertex3f(x - a, y - b, z + d); rlTexCoord2f(1, 0); rlVertex3f(x + a, y - b, z + d);
    rlTexCoord2f(1, 1); rlVertex3f(x + a, y + b, z + d); rlTexCoord2f(0, 1); rlVertex3f(x - a, y + b, z + d);
    rlNormal3f(0, 0, -1);
    rlTexCoord2f(1, 0); rlVertex3f(x - a, y - b, z - d); rlTexCoord2f(1, 1); rlVertex3f(x - a, y + b, z - d);
    rlTexCoord2f(0, 1); rlVertex3f(x + a, y + b, z - d); rlTexCoord2f(0, 0); rlVertex3f(x + a, y - b, z - d);
    rlNormal3f(0, 1, 0);
    rlTexCoord2f(0, 1); rlVertex3f(x - a, y + b, z - d); rlTexCoord2f(0, 0); rlVertex3f(x - a, y + b, z + d);
    rlTexCoord2f(1, 0); rlVertex3f(x + a, y + b, z + d); rlTexCoord2f(1, 1); rlVertex3f(x + a, y + b, z - d);
    rlNormal3f(0, -1, 0);
    rlTexCoord2f(1, 1); rlVertex3f(x - a, y - b, z - d); rlTexCoord2f(0, 1); rlVertex3f(x + a, y - b, z - d);
    rlTexCoord2f(0, 0); rlVertex3f(x + a, y - b, z + d); rlTexCoord2f(1, 0); rlVertex3f(x - a, y - b, z + d);
    rlNormal3f(1, 0, 0);
    rlTexCoord2f(1, 0); rlVertex3f(x + a, y - b, z - d); rlTexCoord2f(1, 1); rlVertex3f(x + a, y + b, z - d);
    rlTexCoord2f(0, 1); rlVertex3f(x + a, y + b, z + d); rlTexCoord2f(0, 0); rlVertex3f(x + a, y - b, z + d);
    rlNormal3f(-1, 0, 0);
    rlTexCoord2f(0, 0); rlVertex3f(x - a, y - b, z - d); rlTexCoord2f(1, 0); rlVertex3f(x - a, y - b, z + d);
    rlTexCoord2f(1, 1); rlVertex3f(x - a, y + b, z + d); rlTexCoord2f(0, 1); rlVertex3f(x - a, y + b, z - d);
    rlEnd();
    rlSetTexture(0);
}
static std::vector<std::string> split(const std::string& s, char c) {
    std::vector<std::string> out; std::string cur;
    for (char ch : s) { if (ch == c) { out.push_back(cur); cur.clear(); } else cur += ch; }
    out.push_back(cur);
    return out;
}
static int openSock(bool bindPort) {
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s < 0) return -1;
    int on = 1;
    setsockopt(s, SOL_SOCKET, SO_BROADCAST, &on, sizeof on);
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    a.sin_port = htons(bindPort ? PORT : 0);
    if (bind(s, (sockaddr*)&a, sizeof a) < 0) { close(s); return -1; }
    fcntl(s, F_SETFL, O_NONBLOCK);
    return s;
}
static void sendTo(int s, const std::string& m, const sockaddr_in& a) {
    if (s >= 0) sendto(s, m.c_str(), m.size(), 0, (const sockaddr*)&a, sizeof a);
}
static uint64_t keyOf(const sockaddr_in& a) { return ((uint64_t)a.sin_addr.s_addr << 16) | a.sin_port; }


static const char* VS =
    "#version 100\n"
    "attribute vec3 vertexPosition; attribute vec2 vertexTexCoord; attribute vec4 vertexColor;\n"
    "uniform mat4 mvp;\n"
    "varying vec3 fragPos; varying vec2 fragTexCoord; varying vec4 fragColor;\n"
    "void main(){ fragPos=vertexPosition; fragTexCoord=vertexTexCoord; fragColor=vertexColor;\n"
    " gl_Position=mvp*vec4(vertexPosition,1.0); }\n";
static const char* VS_M =
    "#version 100\n"
    "attribute vec3 vertexPosition; attribute vec2 vertexTexCoord; attribute vec4 vertexColor;\n"
    "uniform mat4 mvp; uniform mat4 matModel;\n"
    "varying vec3 fragPos; varying vec2 fragTexCoord; varying vec4 fragColor;\n"
    "void main(){ fragPos=vec3(matModel*vec4(vertexPosition,1.0)); fragTexCoord=vertexTexCoord; fragColor=vertexColor;\n"
    " gl_Position=mvp*vec4(vertexPosition,1.0); }\n";
static const char* FS =
    "#version 100\n"
    "precision mediump float;\n"
    "varying vec3 fragPos; varying vec2 fragTexCoord; varying vec4 fragColor;\n"
    "uniform sampler2D texture0; uniform vec4 colDiffuse;\n"
    "uniform vec3 viewPos; uniform vec3 viewDir; uniform float flick; uniform float amb;\n"
    "void main(){\n"
    " vec4 t=texture2D(texture0,fragTexCoord)*colDiffuse*fragColor;\n"
    " vec3 d=fragPos-viewPos; float dist=length(d);\n"
    " float cone=dot(normalize(d),viewDir);\n"
    " float spot=smoothstep(0.78,0.95,cone)*flick;\n"
    " float att=1.0/(1.0+0.10*dist*dist);\n"
    " float light=amb+spot*att*3.0+att*0.15;\n"
    " float fog=clamp(1.0-dist/13.0,0.0,1.0);\n"
    " gl_FragColor=vec4(t.rgb*light*fog,1.0); }\n";

static std::vector<std::string> wrapText(const std::string& t, int maxW, int fs) {
    std::vector<std::string> out; std::string cur, word;
    for (size_t i = 0; i <= t.size(); i++) {
        if (i == t.size() || t[i] == ' ') {
            std::string test = cur.empty() ? word : cur + " " + word;
            if (!cur.empty() && MeasureText(test.c_str(), fs) > maxW) { out.push_back(cur); cur = word; } else cur = test;
            word.clear();
        } else word += t[i];
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

int main(int, char**) {
    InitWindow(0, 0, "Horror School Gang");
    SetTargetFPS(60);
    InitAudioDevice();
    bool audioOK = IsAudioDeviceReady();
    Sound sStep{}, sChime{}, sScare{}, sBeat{}, sDrone{};
    if (audioOK) {
        sStep = LoadSound("step.wav"); sBeat = LoadSound("beat.wav"); sChime = LoadSound("chime.wav");
        sScare = LoadSound("scare.wav"); sDrone = LoadSound("drone.wav");
        SetSoundVolume(sDrone, 0.5f);
    }
    auto play = [&](Sound& snd) { if (audioOK) PlaySound(snd); };
    Texture2D texWall = LoadTexture("wall.png");
    Texture2D texFloor = LoadTexture("floor.png");
    Texture2D texCeil = LoadTexture("ceiling.png");
    Texture2D texWood = LoadTexture("wood.png");
    Texture2D texRoad = LoadTexture("road.png"), texGrass = LoadTexture("grass.png");
    for (Texture2D* t : {&texWall, &texFloor, &texCeil, &texWood, &texRoad, &texGrass}) SetTextureFilter(*t, TEXTURE_FILTER_BILINEAR);
    Shader shM = LoadShaderFromMemory(VS_M, FS);
    Model ghost = LoadModel("ghost.glb");
    for (int i = 0; i < ghost.materialCount; i++) ghost.materials[i].shader = shM;
    Shader sh = LoadShaderFromMemory(VS, FS);
    int locPos = GetShaderLocation(sh, "viewPos");
    int locDir = GetShaderLocation(sh, "viewDir");
    int locFlick = GetShaderLocation(sh, "flick");
    int mPos = GetShaderLocation(shM, "viewPos"), mDir = GetShaderLocation(shM, "viewDir"), mFlick = GetShaderLocation(shM, "flick");
    float gyaw = 0, pitch = 0; double lastStep = 0, lastBeat = 0;
    int locAmb = GetShaderLocation(sh, "amb"), mAmb = GetShaderLocation(shM, "amb");
    bool introDone = false, sawGate = false, sawDoor = false, endSaid = false;
    std::vector<Line> dq; double dStart = -1;
    auto say = [&](std::initializer_list<Line> ls) { for (auto& l : ls) dq.push_back(l); };
    P2 rez{11.5f, 8.5f};

    auto notes = findAll('N');
    P2 spawn = findAll('S')[0];
    P2 ex = findAll('E')[0];
    float px = spawn.x, pz = spawn.z, yaw = 0;
    bool started = false, host = false, hasSrv = false, win = false;
    int sock = -1, myId = -1;
    sockaddr_in srv{};
    std::map<uint64_t, Peer> peers;
    struct Other { int id; float x, z; };
    std::vector<Other> others;
    float gx = 20.5f, gz = 17.5f, flash = 0;
    unsigned mask = 0;
    int nextId = 1;
    std::string msg; double msgT = -100, tick = 0;
    int stickId = -1; Vector2 stickO{0, 0}, mv{0, 0};
    std::map<int, Vector2> looks;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        double now = GetTime();
        float w = (float)GetScreenWidth(), h = (float)GetScreenHeight();
        BeginDrawing();
        ClearBackground((started && pz < 7.0f) ? Color{10, 12, 30, 255} : BLACK);

        // ---------- MENU ----------
        if (!started) {
            DrawText("HORROR SCHOOL GANG", (int)(w * 0.08f), (int)(h * 0.12f), (int)(h * 0.12f), RED);
            DrawText("SOLO atau multiplayer WiFi/Hotspot lokal (tanpa batas pemain)", (int)(w * 0.08f), (int)(h * 0.28f), (int)(h * 0.045f), GRAY);
            Rectangle b[3] = {
                {w * 0.06f, h * 0.45f, w * 0.26f, h * 0.22f},
                {w * 0.37f, h * 0.45f, w * 0.26f, h * 0.22f},
                {w * 0.68f, h * 0.45f, w * 0.26f, h * 0.22f}};
            const char* t[3] = {"SOLO", "HOST", "JOIN"};
            for (int i = 0; i < 3; i++) {
                DrawRectangleRec(b[i], DARKGRAY);
                DrawText(t[i], (int)(b[i].x + b[i].width * 0.2f), (int)(b[i].y + b[i].height * 0.3f), (int)(h * 0.09f), WHITE);
            }
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                Vector2 m = GetMousePosition();
                if (CheckCollisionPointRec(m, b[0])) { started = true; host = true; myId = 0; }
                else if (CheckCollisionPointRec(m, b[1])) {
                    sock = openSock(true);
                    if (sock >= 0) { started = true; host = true; myId = 0; }
                } else if (CheckCollisionPointRec(m, b[2])) {
                    sock = openSock(false);
                    if (sock >= 0) started = true;
                }
            }
            EndDrawing();
            continue;
        }

        // ---------- INPUT ----------
        if (myId >= 0 && !win) {
            std::vector<int> cur;
            int tc = GetTouchPointCount();
            for (int i = 0; i < tc; i++) {
                int id = GetTouchPointId(i);
                Vector2 p = GetTouchPosition(i);
                cur.push_back(id);
                if (id == stickId) {
                    mv.x = (p.x - stickO.x) / 90.f; mv.y = (p.y - stickO.y) / 90.f;
                    float l = sqrtf(mv.x * mv.x + mv.y * mv.y);
                    if (l > 1) { mv.x /= l; mv.y /= l; }
                } else if (looks.count(id)) {
                    yaw += (p.x - looks[id].x) * 0.006f;
                    pitch -= (p.y - looks[id].y) * 0.006f;
                    if (pitch > 1.3f) pitch = 1.3f;
                    if (pitch < -1.3f) pitch = -1.3f;
                    looks[id] = p;
                } else if (p.x < w * 0.5f && stickId < 0) {
                    stickId = id; stickO = p;
                } else looks[id] = p;
            }
            bool stickAlive = false;
            for (int id : cur) if (id == stickId) stickAlive = true;
            if (!stickAlive) { stickId = -1; mv = {0, 0}; }
            for (auto it = looks.begin(); it != looks.end();) {
                bool alive = false;
                for (int id : cur) if (id == it->first) alive = true;
                it = alive ? std::next(it) : looks.erase(it);
            }
            float sp = 2.6f * dt, c = cosf(yaw), s = sinf(yaw);
            tryMove(px, pz, (c * -mv.y - s * mv.x) * sp, (s * -mv.y + c * mv.x) * sp);
            if (sqrtf(mv.x * mv.x + mv.y * mv.y) > 0.2f && now - lastStep > 0.45) { lastStep = now; play(sStep); }
            for (size_t i = 0; i < notes.size(); i++)
                if (!(mask & (1u << i)) && dist(px, pz, notes[i].x, notes[i].z) < 0.8f) {
                    mask |= 1u << i;
                    int n = __builtin_popcount(mask) - 1; if (n < 0) n = 0; if (n > 3) n = 3;
                    say({Line{NOTEWHO[n], STORY[n]}, REACT[n]});
                    play(sChime);
                }
        }

        // ---------- NETWORK RECV ----------
        if (sock >= 0) {
            char buf[1024];
            sockaddr_in from; socklen_t fl;
            for (;;) {
                fl = sizeof from;
                ssize_t n = recvfrom(sock, buf, sizeof buf - 1, 0, (sockaddr*)&from, &fl);
                if (n <= 0) break;
                buf[n] = 0;
                auto p = split(buf, '|');
                const std::string& k = p[0];
                if (host && k == "J") {
                    uint64_t key = keyOf(from);
                    if (!peers.count(key)) peers[key] = Peer{nextId++, spawn.x, spawn.z, now, from};
                    sendTo(sock, "I|" + std::to_string(peers[key].id), from);
                } else if (host && k == "P" && p.size() >= 4) {
                    auto it = peers.find(keyOf(from));
                    if (it != peers.end()) {
                        it->second.x = (float)atof(p[1].c_str());
                        it->second.z = (float)atof(p[2].c_str());
                        it->second.seen = now;
                        mask |= (unsigned)atoi(p[3].c_str()) & 15u;
                    }
                } else if (!host && k == "I" && p.size() >= 2) {
                    if (myId < 0) { myId = atoi(p[1].c_str()); srv = from; hasSrv = true; }
                } else if (!host && k == "S" && p.size() >= 6) {
                    { float ngx = (float)atof(p[1].c_str()), ngz = (float)atof(p[2].c_str());
                      if (fabsf(ngx - gx) + fabsf(ngz - gz) > 0.001f) gyaw = atan2f(ngz - gz, ngx - gx);
                      gx = ngx; gz = ngz; }
                    mask |= (unsigned)atoi(p[3].c_str()) & 15u;
                    win = p[4] == "1";
                    others.clear();
                    for (auto& e : split(p[5], ';')) {
                        auto f = split(e, ',');
                        if (f.size() == 3) {
                            int id = atoi(f[0].c_str());
                            if (id != myId) others.push_back({id, (float)atof(f[1].c_str()), (float)atof(f[2].c_str())});
                        }
                    }
                } else if (!host && k == "R") { px = rez.x; pz = rez.z; flash = 1; play(sScare); }
            }
        }

        // ---------- HOST: GHOST + WIN ----------
        if (host && !win) {
            std::vector<P2> all{{px, pz}};
            for (auto& kv : peers) all.push_back({kv.second.x, kv.second.z});
            float bd = 1e9f; P2 bt = all[0];
            for (auto& a : all) { if (a.z < 8.0f) continue; float d = dist(a.x, a.z, gx, gz); if (d < bd) { bd = d; bt = a; } }
            float d = fmaxf(bd, 0.01f); bool any = bd < 1e8f;
            if (any) {
                gx += (bt.x - gx) / d * 1.7f * dt;
                gz += (bt.z - gz) / d * 1.7f * dt;
                gyaw = atan2f(bt.z - gz, bt.x - gx);
            }
            bool caught = false;
            if (dist(px, pz, gx, gz) < 0.8f) { px = rez.x; pz = rez.z; flash = 1; play(sScare); caught = true; }
            for (auto& kv : peers) {
                Peer& pe = kv.second;
                if (dist(pe.x, pe.z, gx, gz) < 0.8f) {
                    pe.x = rez.x; pe.z = rez.z; sendTo(sock, "R", pe.addr); caught = true;
                }
            }
            if (caught) { gx = 20.5f; gz = 17.5f; }
            if (mask == 15)
                for (auto& a : all) if (dist(a.x, a.z, ex.x, ex.z) < 1.0f) win = true;
        }
        if (!host && mask == 15 && dist(px, pz, ex.x, ex.z) < 1.0f) win = true;

        // ---------- NETWORK SEND ----------
        if (now - tick > 0.05) {
            tick = now;
            if (host) {
                for (auto it = peers.begin(); it != peers.end();)
                    it = (now - it->second.seen > 5.0) ? peers.erase(it) : std::next(it);
                others.clear();
                char tmp[64];
                snprintf(tmp, sizeof tmp, "0,%.2f,%.2f", px, pz);
                std::string list = tmp;
                for (auto& kv : peers) {
                    Peer& pe = kv.second;
                    others.push_back({pe.id, pe.x, pe.z});
                    snprintf(tmp, sizeof tmp, ";%d,%.2f,%.2f", pe.id, pe.x, pe.z);
                    list += tmp;
                }
                char head[96];
                snprintf(head, sizeof head, "S|%.2f|%.2f|%u|%d|", gx, gz, mask, win ? 1 : 0);
                std::string m = std::string(head) + list;
                for (auto& kv : peers) sendTo(sock, m, kv.second.addr);
            } else if (hasSrv) {
                char tmp[96];
                snprintf(tmp, sizeof tmp, "P|%.2f|%.2f|%u", px, pz, mask);
                sendTo(sock, tmp, srv);
            } else {
                sockaddr_in bc{};
                bc.sin_family = AF_INET;
                bc.sin_addr.s_addr = htonl(INADDR_BROADCAST);
                bc.sin_port = htons(PORT);
                sendTo(sock, "J", bc);
            }
        }

        // ---------- CERITA & DIALOG ----------
        if (myId >= 0) {
            if (!introDone) {
                introDone = true;
                say({{"Dodi", "Itu dia... SMA Harapan Bangsa. Kosong sejak tahun 2009."},
                     {"Rina", "Katanya 12 anggota Geng Sekolah hilang di sana. Kita cari tahu kebenarannya."},
                     {"Bayu", "Dari jalan raya, lewat gerbang depan. Jangan jauh-jauh, dan jaga senter."}});
            }
            if (!sawGate && pz > 4.1f) {
                sawGate = true;
                say({{"Rina", "Gerbangnya terbuka sendiri... seperti menunggu kita."},
                     {"Dodi", "Aku tidak suka ini. Ayo cepat masuk."}});
            }
            if (!sawDoor && pz > 7.1f) {
                sawDoor = true;
                play(sBeat);
                say({{"Bayu", "Dingin sekali di dalam. Cari catatan yang tertinggal di kelas-kelas."},
                     {"???", "...kembalikan... soal ujianku..."}});
            }
            if (win && !endSaid) {
                endSaid = true;
                say({{"Pak Darto", "Akhirnya ada yang tahu kebenarannya... maafkan aku, anak-anak."},
                     {"Rina", "Kita keluar... dan mereka akhirnya bisa tenang."}});
            }
        }
        if (!dq.empty()) {
            if (dStart < 0) dStart = now;
            if (now - dStart > 2.8 + 0.045 * strlen(dq.front().text)) { dq.erase(dq.begin()); dStart = -1; }
        }

        // ---------- AUDIO ----------
        if (audioOK) {
            if (!IsSoundPlaying(sDrone)) PlaySound(sDrone);
            float g0 = dist(px, pz, gx, gz);
            if (g0 < 7.f && now - lastBeat > 0.5 + g0 * 0.12) { lastBeat = now; PlaySound(sBeat); }
        }

        // ---------- RENDER 3D ----------
        Camera3D cam{};
        cam.position = {px, 0.9f, pz};
        cam.target = {px + cosf(yaw) * cosf(pitch), 0.9f + sinf(pitch), pz + sinf(yaw) * cosf(pitch)};
        cam.up = {0, 1, 0};
        cam.fovy = 65.0f;
        cam.projection = CAMERA_PERSPECTIVE;
        float vpos[3] = {px, 0.9f, pz}, vdir[3] = {cosf(yaw) * cosf(pitch), sinf(pitch), sinf(yaw) * cosf(pitch)};
        float flick = 0.92f + 0.08f * sinf((float)now * 17.f);
        if (fmodf((float)now, 9.0f) < 0.12f) flick = 0.25f;
        SetShaderValue(sh, locPos, vpos, SHADER_UNIFORM_VEC3);
        SetShaderValue(sh, locDir, vdir, SHADER_UNIFORM_VEC3);
        float amb = (pz < 7.0f) ? 0.30f : 0.08f;
        SetShaderValue(sh, locAmb, &amb, SHADER_UNIFORM_FLOAT);
        SetShaderValue(shM, mAmb, &amb, SHADER_UNIFORM_FLOAT);
        SetShaderValue(sh, locFlick, &flick, SHADER_UNIFORM_FLOAT);
        SetShaderValue(shM, mPos, vpos, SHADER_UNIFORM_VEC3);
        SetShaderValue(shM, mDir, vdir, SHADER_UNIFORM_VEC3);
        SetShaderValue(shM, mFlick, &flick, SHADER_UNIFORM_FLOAT);
        BeginMode3D(cam);
        BeginShaderMode(sh);
        for (int dz = -11; dz <= 11; dz++)
            for (int dx = -11; dx <= 11; dx++) {
                int cx = (int)px + dx, cz = (int)pz + dz;
                if (cx < 0 || cz < 0 || cx >= 24 || cz >= 22) continue;
                if (dist(px, pz, cx + 0.5f, cz + 0.5f) > 12.f) continue;
                char ch = cellAt(cx, cz);
                if (ch == '#') {
                    DrawCubeTex(texWall, {cx + 0.5f, 1.25f, cz + 0.5f}, 1, 2.5f, 1, WHITE);
                } else {
                    DrawCubeTex((ch == 'Y') ? texGrass : (ch == 'R' || ch == 'S') ? texRoad : texFloor, {cx + 0.5f, -0.01f, cz + 0.5f}, 1, 0.02f, 1, WHITE);
                    if (!(ch == 'R' || ch == 'Y' || ch == 'S')) DrawCubeTex(texCeil, {cx + 0.5f, 2.51f, cz + 0.5f}, 1, 0.02f, 1, WHITE);
                    if (ch == 'd') {
                        DrawCubeTex(texWood, {cx + 0.5f, 0.72f, cz + 0.5f}, 0.9f, 0.08f, 0.7f, WHITE);
                        DrawCubeTex(texWood, {cx + 0.5f, 0.35f, cz + 0.5f}, 0.7f, 0.7f, 0.5f, WHITE);
                    }
                }
            }
        for (auto& o : others) {
            DrawCube({o.x, 0.6f, o.z}, 0.45f, 1.2f, 0.3f, SKYBLUE);
            DrawSphere({o.x, 1.35f, o.z}, 0.2f, Color{230, 200, 170, 255});
        }
        float bob = sinf((float)now * 4.f) * 0.05f;
        EndShaderMode();
        DrawModelEx(ghost, {gx, bob, gz}, {0, 1, 0}, -gyaw * 57.29578f, {1, 1, 1}, WHITE);
        // benda bercahaya (tanpa shader supaya tetap terlihat)
        for (size_t i = 0; i < notes.size(); i++)
            if (!(mask & (1u << i)) && dist(px, pz, notes[i].x, notes[i].z) < 10.f)
                DrawCube({notes[i].x, 0.5f + 0.1f * sinf((float)now * 3.f), notes[i].z}, 0.25f, 0.35f, 0.05f, YELLOW);
        static const P2 lamps[3] = {{4.5f, 3.6f}, {12.5f, 3.6f}, {19.5f, 3.6f}};
        for (auto& L : lamps)
            if (dist(px, pz, L.x, L.z) < 12.f) {
                DrawCube({L.x, 1.2f, L.z}, 0.12f, 2.4f, 0.12f, DARKGRAY);
                DrawCube({L.x, 2.45f, L.z}, 0.35f, 0.15f, 0.35f, Color{255, 220, 120, 255});
            }
        if (dist(px, pz, ex.x, ex.z) < 10.f) DrawCube({ex.x, 1.0f, ex.z}, 0.4f, 2.0f, 0.4f, mask == 15 ? GREEN : DARKGREEN);
        if (dist(px, pz, gx, gz) < 10.f) {
            float ex1 = gx + cosf(gyaw) * 0.2f, ez1 = gz + sinf(gyaw) * 0.2f;
            float sx = -sinf(gyaw) * 0.1f, sz = cosf(gyaw) * 0.1f;
            DrawCube({ex1 + sx, 1.98f + bob, ez1 + sz}, 0.06f, 0.06f, 0.06f, RED);
            DrawCube({ex1 - sx, 1.98f + bob, ez1 - sz}, 0.06f, 0.06f, 0.06f, RED);
        }
        EndMode3D();

        // ---------- HUD ----------
        float gd = dist(px, pz, gx, gz);
        if (gd < 3.f) DrawRectangle(0, 0, (int)w, (int)h, Color{150, 0, 0, (unsigned char)(90 * (1.f - gd / 3.f))});
        if (flash > 0) { DrawRectangle(0, 0, (int)w, (int)h, Color{255, 0, 0, (unsigned char)(255 * flash)}); flash -= dt; }
        char hud[96];
        snprintf(hud, sizeof hud, "Catatan: %d/4   Pemain: %d", __builtin_popcount(mask), (int)others.size() + 1);
        DrawText(hud, 12, (int)(h * 0.03f), (int)(h * 0.05f), WHITE);
        const char* obj = pz < 4.2f ? "Tujuan: masuk lewat gerbang sekolah" : pz < 7.2f ? "Tujuan: masuk ke gedung sekolah" : mask != 15 ? "Tujuan: kumpulkan 4 catatan" : "";
        DrawText(obj, 12, (int)(h * 0.09f), (int)(h * 0.04f), LIGHTGRAY);
        if (myId < 0) DrawText("Mencari host di jaringan lokal...", (int)(w * 0.2f), (int)(h * 0.5f), (int)(h * 0.07f), ORANGE);
        if (mask == 15 && !win) DrawText("Semua catatan terkumpul! Menuju gerbang hijau!", 12, (int)(h * 0.12f), (int)(h * 0.05f), GREEN);
        if (win) {
            DrawRectangle(0, 0, (int)w, (int)h, Color{0, 0, 0, 140});
            DrawText("KALIAN KELUAR! TAMAT", (int)(w * 0.12f), (int)(h * 0.45f), (int)(h * 0.12f), GREEN);
        }
        if (stickId >= 0) {
            DrawCircleLines((int)stickO.x, (int)stickO.y, 50, WHITE);
            DrawCircle((int)(stickO.x + mv.x * 50), (int)(stickO.y + mv.y * 50), 20, Color{255, 255, 255, 128});
        }
        if (!dq.empty()) {
            float bh = h * 0.27f, by = h - bh - h * 0.02f;
            DrawRectangle((int)(w * 0.04f), (int)by, (int)(w * 0.92f), (int)bh, Color{0, 0, 0, 190});
            const Line& l = dq.front();
            std::string who = l.who;
            Color nc = who == "Rina" ? PINK : who == "Dodi" ? SKYBLUE : who == "Bayu" ? LIME : (who == "???" || who == "Pak Darto") ? RED : YELLOW;
            DrawText(l.who, (int)(w * 0.06f), (int)(by + h * 0.02f), (int)(h * 0.055f), nc);
            int fs = (int)(h * 0.048f), ty = (int)(by + h * 0.09f);
            for (auto& ln : wrapText(l.text, (int)(w * 0.88f), fs)) {
                DrawText(ln.c_str(), (int)(w * 0.06f), ty, fs, WHITE);
                ty += (int)(fs * 1.25f);
            }
        }
        EndDrawing();
    }
    CloseWindow();
    return 0;
}
