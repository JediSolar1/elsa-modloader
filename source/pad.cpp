// Mods of the type "controls": a Pro Controller counts as a pair of Joy-Con, and a PC can hold controllers of its own.
// The game reads its controllers in one place (0x1f0168c, once per frame), so it is enough to answer the SDK calls made there.
// The PC writes sd:/elsa/control/in.txt (tools/pad.py does it). Nothing listens on the network.
//   id N                                         a new number for every file; ELSA answers with "done N" in out.txt
//   p MASK                                       which of the players 1 to 4 have a controller held by the PC
//   o PLAYER                                     hold it level again, pointing forward
//   s FRAMES PLAYER BUTTONS LX LY RX RY [right: AX AY AZ GX GY GZ [left: the same six]]
//                                                buttons in hex, sticks -32767 to 32767, movement (without gravity) in 1/1000 g, turning in 1/1000 turns per second
//   end
#include "elsa.hpp"
using namespace nn::hid;
bool g_padOn;
struct Motion { f32 acc[3], gyro[3]; };
struct Step { u8 kind, pad; u16 frames; u64 buttons; s32 stick[4]; Motion m[2]; };       // m[0] left hand, m[1] right hand
struct Axes { f32 a[3][3]; f32 angle[3]; };
struct Pad { u64 buttons; s32 stick[4]; Motion now[2], last[2]; Axes axes[2]; NpadState states[16]; SixAxisSensorState sensor[2][16]; s64 number, sample; };
static Pad s_pad[4]; static u8 s_mask, s_fake[4]; static u32 s_wanted = 0x1f; static SixAxisSensorHandle s_hand[4][2], s_full[4]; static int s_thirds;     // s_fake: 1 a Pro Controller, 2 held by the PC
static Step s_step[2048]; static int s_count, s_at, s_wait; static u32 s_run; static char s_text[0x40000]; static long s_id = -1, s_told = -1;

static void Level(Pad& p) { for (auto& x : p.axes) { x = {}; x.a[0][0] = x.a[1][1] = x.a[2][2] = 1; } }
static void Turn(Axes& x, const f32* w) {                                // one motion sample of 5 ms; w in turns per second around the controller's own axes
    f32 k = 6.2831853f * .005f, X = w[0] * k, Y = w[1] * k, Z = w[2] * k; auto& a = x.a; f32 n[2][3];
    for (int i = 0; i < 3; i++) { n[0][i] = a[0][i] + Z * a[1][i] - Y * a[2][i]; n[1][i] = a[1][i] + X * a[2][i] - Z * a[0][i]; x.angle[i] += w[i] * .005f; }
    f32 l = 0, d = 0; for (int i = 0; i < 3; i++) l += n[0][i] * n[0][i]; for (int i = 0; i < 3; i++) a[0][i] = n[0][i] * (1.5f - .5f * l);       // stays a clean rotation; the length is always close to 1
    for (int i = 0; i < 3; i++) d += a[0][i] * n[1][i]; l = 0; for (int i = 0; i < 3; i++) { n[1][i] -= d * a[0][i]; l += n[1][i] * n[1][i]; } for (int i = 0; i < 3; i++) a[1][i] = n[1][i] * (1.5f - .5f * l);
    for (int i = 0; i < 3; i++) { int j = (i + 1) % 3, m = (i + 2) % 3; a[2][i] = a[0][j] * a[1][m] - a[0][m] * a[1][j]; }
}
static void Tick() {                                                     // once per frame, before the game reads the controllers
    if (__atomic_load_n(&s_run, __ATOMIC_ACQUIRE)) {
        if (s_wait) s_wait--;
        while (!s_wait && s_at < s_count) {
            Step& s = s_step[s_at++]; if (s.kind == 'p') { s_mask = s.pad; continue; } Pad& p = s_pad[s.pad]; if (s.kind == 'o') { Level(p); continue; }
            p.buttons = s.buttons; memcpy(p.stick, s.stick, sizeof p.stick); memcpy(p.now, s.m, sizeof p.now); s_wait = s.frames;
        }
        if (!s_wait && s_at == s_count) __atomic_store_n(&s_run, 0, __ATOMIC_RELEASE);
    }
    s_thirds += 10; int n = s_thirds / 3; s_thirds %= 3;                 // 200 motion samples per second, 60 frames
    for (Pad& p : s_pad) {
        if (!p.number) Level(p);
        memmove(p.states + 1, p.states, sizeof(NpadState) * 15); NpadState& t = p.states[0]; t = {}; t.number = ++p.number; t.buttons = p.buttons; t.lx = p.stick[0]; t.ly = p.stick[1]; t.rx = p.stick[2]; t.ry = p.stick[3]; t.attr = 0x15;
        if (t.lx < -16000) t.buttons |= 1 << 16; if (t.ly > 16000) t.buttons |= 1 << 17; if (t.lx > 16000) t.buttons |= 1 << 18; if (t.ly < -16000) t.buttons |= 1 << 19;
        if (t.rx < -16000) t.buttons |= 1 << 20; if (t.ry > 16000) t.buttons |= 1 << 21; if (t.rx > 16000) t.buttons |= 1 << 22; if (t.ry < -16000) t.buttons |= 1 << 23;
        for (int j = 1; j <= n; j++) { p.sample++; for (int h = 0; h < 2; h++) {
            f32 k = (f32)j / n, w[3], a[3]; for (int i = 0; i < 3; i++) { w[i] = p.last[h].gyro[i] + (p.now[h].gyro[i] - p.last[h].gyro[i]) * k; a[i] = p.last[h].acc[i] + (p.now[h].acc[i] - p.last[h].acc[i]) * k; }
            Axes& x = p.axes[h]; Turn(x, w); memmove(p.sensor[h] + 1, p.sensor[h], sizeof(SixAxisSensorState) * 15); SixAxisSensorState& s = p.sensor[h][0]; s = {}; s.deltaTime = 5000000; s.number = p.sample; s.attr = 1;
            for (int i = 0; i < 3; i++) { s.acc[i] = a[i] - x.a[i][2]; s.gyro[i] = w[i] + (p.sample & 1 ? .0002f : -.0002f); s.angle[i] = x.angle[i]; }      // a sensor is never perfectly still; the game takes that for a broken one
            memcpy(s.dir, x.a, sizeof s.dir);
        } }
        memcpy(p.last, p.now, sizeof p.last);
    }
}
static u32 Seen() { return s_wanted & 4 ? 4 : s_wanted & 0x10 ? 0x10 : s_wanted & 8 ? 8 : 4; }        // the kind of controller the game wants to see now
static NpadStyleSet My_GetStyle(const u32& id) {
    NpadStyleSet r = GetNpadStyleSet(id); if (!g_padOn) return r; if (id == 0) Tick(); if (id > 3) return r;
    s_fake[id] = Online() ? 0 : s_mask >> id & 1 ? 2 : r.bits & 1 ? 1 : 0;      // never in online modes
    if (s_fake[id]) r.bits = Seen(); return r;
}
static void My_SetStyles(NpadStyleSet s) { if (g_padOn) { s_wanted = s.bits; s.bits |= 1; } SetSupportedNpadStyleSet(s); }
int PadStates(NpadState* out, int room, u32 id) {                        // -1: a real pair or a real Joy-Con, ask the SDK
    if (!g_padOn || id > 3 || !s_fake[id]) return -1; int n = room < 16 ? room : 16;
    if (s_fake[id] == 2) memcpy(out, s_pad[id].states, n * sizeof *out); else n = GetNpadStates((NpadFullKeyState*)out, room, id);
    u32 seen = Seen(); for (int i = 0; i < n; i++) {
        NpadState& s = out[i]; if (!(s.attr & 1)) continue; s.attr = seen == 4 ? 0x15 : seen == 8 ? 5 : 0x11;
        if (seen == 0x10) {                                              // one right Joy-Con: either stick works, L is the button on its side
            if (s.rx < 8000 && s.rx > -8000 && s.ry < 8000 && s.ry > -8000) { s.rx = s.lx; s.ry = s.ly; s.buttons |= s.buttons >> 16 << 20 & 0xf00000; }
            if (s.buttons & 0x40) s.buttons |= 1 << 26; s.buttons &= 0xcf006af; s.lx = s.ly = 0;
        }
    }
    return n;
}
static int My_GetHandles(SixAxisSensorHandle* h, int room, const u32& id, NpadStyleSet style) {
    int n = GetSixAxisSensorHandles(h, room, id, style); if (!g_padOn || id > 3 || n <= 0) return n;
    for (int i = 0; i < 2; i++) s_hand[id][i] = h[n == 2 ? i : 0]; s_hand[id][0].v = n == 2 ? h[0].v : 0;       // 0 left, 1 right
    SixAxisSensorHandle f; if (GetSixAxisSensorHandles(&f, 1, id, {1}) == 1) { if (s_full[id].v != f.v) StartSixAxisSensor(f); s_full[id] = f; }
    return n;
}
static bool Whose(const SixAxisSensorHandle& h, int& id, int& hand) { if (g_padOn) for (id = 0; id < 4; id++) if (s_fake[id]) for (hand = 0; hand < 2; hand++) if (s_hand[id][hand].v == h.v && h.v) return true; return false; }
static int My_SensorStates(SixAxisSensorState* out, int room, const SixAxisSensorHandle& h) {
    int id, hand; if (!Whose(h, id, hand)) return GetSixAxisSensorStates(out, room, h);
    if (s_fake[id] == 1) { int n = GetSixAxisSensorStates(out, room, s_full[id]); if (n > 0 && out[0].attr & 1 && (out[0].acc[0] != 0 || out[0].acc[1] != 0 || out[0].acc[2] != 0)) return n; }     // a controller without a sensor lies still
    int n = room < 16 ? room : 16; memcpy(out, s_pad[id].sensor[hand], n * sizeof *out); return n;
}
static bool My_NewlyAssigned(const SixAxisSensorHandle& h) { int a, b; return !Whose(h, a, b) && IsSixAxisSensorDeviceNewlyAssigned(h); }
static bool My_FirmwareUpdate(const SixAxisSensorHandle& h) { int a, b; return !Whose(h, a, b) && IsFirmwareUpdateAvailableForSixAxisSensor(h); }
static Result My_Support(ControllerSupportResultInfo* out, const ControllerSupportArg& arg) {        // the console's own window would only accept real Joy-Con
    if (g_padOn) { int n = 0; bool fake = false; for (u32 i = 0; i < 4; i++) { if (!s_fake[i] && !(GetNpadStyleSet(i).bits & Seen())) break; n++; fake |= s_fake[i] != 0; }
        int need = arg.single ? 1 : arg.least; if (fake && n >= need) { *out = {}; out->players = (s8)(n > arg.most ? arg.most : n); if (arg.single) out->players = 1; Log("controller window skipped, players", "", n); return 0; } }
    return ShowControllerSupport(out, arg);
}
static bool Paint(NpadControllerColor* c, u32 id) { if (!g_padOn || id > 3 || !s_fake[id]) return false; *c = {{0, 163, 166, 255}, {0, 60, 70, 255}}; return true; }
static Result My_Color(NpadControllerColor* c, const u32& id) { return Paint(c, id) ? 0 : GetNpadControllerColor(c, id); }
static Result My_Colors(NpadControllerColor* l, NpadControllerColor* r, const u32& id) { return Paint(l, id) && Paint(r, id) ? 0 : GetNpadControllerColor(l, r, id); }

// ---------------------------------------------------------------- the command file, read by ELSA's own thread
static s64 Number(char*& p, int base) {
    while (*p == ' ') p++; bool minus = *p == '-'; if (minus) p++; s64 v = 0;
    for (;; p++) { int d = *p >= '0' && *p <= '9' ? *p - '0' : *p >= 'a' && *p <= 'f' ? *p - 'a' + 10 : 99; if (d >= base) return minus ? -v : v; v = v * base + d; }
}
static bool More(char*& p) { while (*p == ' ') p++; return *p && *p != '\n' && *p != '\r'; }
static bool Answer(const char* what, long n, long line = -1) { char t[80]; Line l(t, sizeof t); l << what << n; if (line >= 0) l << " line " << line; l << "\n"; return WriteAll(SD "control/out.txt", t, strlen(t)); }
void PadStep(bool first) {
    if (!g_padOn) return; if (first) MakeFolders(SD "control/in.txt");
    if (!__atomic_load_n(&s_run, __ATOMIC_ACQUIRE) && s_id != s_told && Answer("done ", s_id)) s_told = s_id;                // the PC may be reading the file: then once more next time
    long n = ReadAll(SD "control/in.txt", s_text, sizeof s_text - 1); if (n < 8) return; s_text[n] = 0; while (n && (u8)s_text[n - 1] <= ' ') s_text[--n] = 0;
    char* p = s_text; if (!Starts(p, "id ") || !StrEq(s_text + n - 3, "end")) return; p += 3; long id = (long)Number(p, 10); if (id == s_id) return;
    if (first) { s_id = s_told = id; return; }                          // left over from the last start of the game
    __atomic_store_n(&s_run, 0, __ATOMIC_RELEASE); nn::os::SleepThread({40000000}); int k = 0; long line = 1;       // a new file replaces the old one, also in the middle
    for (;;) {
        while (*p && *p != '\n') p++; if (!*p) break; p++; line++; while (*p == ' ') p++; char c = *p; if (c == 'e' || !c) break; if (c == '\n' || c == '\r' || c == '#') continue;
        if ((c != 's' && c != 'p' && c != 'o') || k == 2048) { if (Answer("bad ", id, line)) s_id = s_told = id; return; }
        p++; Step& s = s_step[k++]; s = {}; s.kind = c;
        if (c == 'p') { s.pad = Number(p, 10) & 15; continue; } if (c == 'o') { s.pad = (Number(p, 10) - 1) & 3; continue; }
        s.frames = (u16)Number(p, 10); s.pad = (Number(p, 10) - 1) & 3; s.buttons = Number(p, 16); for (s32& v : s.stick) v = (s32)Number(p, 10);
        for (int h = 1; h >= 0 && More(p); h--) { for (f32& v : s.m[h].acc) v = Number(p, 10) / 1000.f; for (f32& v : s.m[h].gyro) v = Number(p, 10) / 1000.f; }
    }
    s_id = id; s_count = k; s_at = s_wait = 0; Answer("running ", id); __atomic_store_n(&s_run, 1, __ATOMIC_RELEASE);
}
void HookPads() {
    At<void*>(0x360ec38) = (void*)My_GetStyle; At<void*>(0x360ec30) = (void*)My_SetStyles; At<void*>(0x360ec68) = (void*)My_GetHandles; At<void*>(0x360d6a0) = (void*)My_SensorStates;
    At<void*>(0x360d690) = (void*)My_NewlyAssigned; At<void*>(0x360d688) = (void*)My_FirmwareUpdate; At<void*>(0x360f508) = (void*)My_Support;
    At<void*>(0x360ea38) = (void*)My_Color; At<void*>(0x360ea40) = (void*)My_Colors;
}
