// Super Speed: a faster tennis for local matches, with its own page of options behind the button X in Match Settings. A mod with "type = speed" switches it on.
// The game works out the whole flight of the ball at the moment of the hit, and everything reads that stored flight: the ball, the players who run to it,
// the computer players, the hit test, the camera and the judge. So only this flight is made shorter in time. Its path stays the same, so a ball that
// clears the net still clears it and lands on the same spot, only earlier.
#include "ui.hpp"
struct Point { f32 v[9]; s32 step; }; struct Event { f32 pos[3]; s32 step; u8 flags, pad[3]; };      // place, speed, spin; flags 1 court, 2 net, 4 post, 0x10 water
struct Course { void* param; s32 last; Event event[8]; Point point[300]; u8 pad[4]; Point *volley, *swing; };
static_assert(sizeof(Point) == 0x28 && sizeof(Event) == 0x14 && offsetof(Course, event) == 0xc && offsetof(Course, point) == 0xac && offsetof(Course, volley) == 0x2f90 && offsetof(Course, swing) == 0x2f98);
static int s_opt[3], s_kept[3]; static bool s_on; static f32 s_now = 1;       // speed 0..3, 1 = only the ball, 1 = rally boost; s_now: the speed of the last hit
static const f32 kSpeed[] = {1, 1.25f, 1.5f, 2}; constexpr f32 kBoost = .06f, kMost = 2.5f;
static bool Active() { return s_on && g_ready && s_opt[0] && At<u32>(0x370e270) == 0; }      // Play Locally only

// ---------------------------------------------------------------- the flight
f32 SpeedFor(int hits) { f32 k = kSpeed[s_opt[0]] * (s_opt[2] && hits > 1 ? 1 + kBoost * (hits - 1) : 1); return k < kMost ? k : kMost; }
void SpeedCourse(Course& c, f32 k) {                                     // k > 1. A new step never lies before its old one, so this works in place
    int end = c.last; if (end < 2 || end > 299 || !(k > 1)) return; int volley = c.volley ? (int)(c.volley - c.point) : -1, swing = c.swing ? (int)(c.swing - c.point) : -1, nv = 0, ns = 0; f32 dv = 1e9f, ds = 1e9f;
    auto dist = [](f32 a, f32 b) { return a < b ? b - a : a - b; }; int from = 0, to = 0, e = 0;      // from: old step, to: new step, where this part begins
    while (from < end) {                                                 // part by part: every touch (court, net) keeps a step of its own
        int stop = end, hit = -1; if (e < 8 && c.event[e].step > from && c.event[e].step <= end) stop = c.event[e].step, hit = e++; else e = 8;
        int n = (int)((stop - from) / k + .5f); if (n < 1) n = 1;
        for (int i = from ? 1 : 0; i <= n; i++) {
            f32 t = from + (f32)(stop - from) * i / n; int a = (int)t; if (i == n) a = stop, t = (f32)stop; f32 f = t - a; Point p = c.point[a]; if (f > 0 && a < end) for (int j = 0; j < 9; j++) p.v[j] += (c.point[a + 1].v[j] - p.v[j]) * f;
            p.step = to + i; c.point[to + i] = p; if (dist(t, (f32)volley) < dv) dv = dist(t, (f32)volley), nv = to + i; if (dist(t, (f32)swing) < ds) ds = dist(t, (f32)swing), ns = to + i;
        }
        from = stop; to += n; if (hit >= 0) c.event[hit].step = to;
    }
    for (int i = to + 1; i <= end; i++) { c.point[i] = {}; c.point[i].step = -1; } c.last = to; if (volley <= swing && ns < nv) ns = nv; if (volley > swing && swing >= 0 && nv <= ns) { if (nv) ns = nv - 1; else nv = ns + 1; }      // swing before volley = "no good place", as in the game
    if (volley >= 0) c.volley = &c.point[nv]; if (swing >= 0) c.swing = &c.point[ns];
}
struct Mark { f32 v[9]; s32 last; }; static Mark s_mark;                      // how the flight looked after it was shortened: different = the game made a new one
static Mark Look(const Course& c) { Mark m; memcpy(m.v, c.point[0].v, 12); memcpy(m.v + 3, c.point[1].v, 24); m.last = c.last; return m; }
static void (*o_ball)(u8*);
static void My_Ball(u8* mgr) {
    o_ball(mgr); if (!Active()) { s_mark = {}; s_now = 1; return; } u32 mode = *(u32*)(mgr + 0x70); if (mode != 3 && mode != 4) { s_now = kSpeed[s_opt[0]]; return; }      // 3 serve, 4 shot; the toss stays as it is
    auto* c = *(Course**)(mgr + 0x68); if (!c || c->last < 2) return; Mark m = Look(*c); if (!memcmp(&m, &s_mark, sizeof m)) return;
    static int hits; hits = mode == 3 ? 1 : hits + 1; s_now = SpeedFor(hits); static int told; bool tell = told < 40; int was = c->last;
    SpeedCourse(*c, s_now); s_mark = Look(*c); if (tell) { told++; char t[80]; Line(t, sizeof t) << "Super Speed: hit " << hits << ", " << (int)(s_now * 100 + .5f) << " %, steps " << was << " to "; Log(t, "", c->last); }
}

// ---------------------------------------------------------------- the players
static void (*o_run[4])(u8*); static constexpr u32 kRun[4] = {0x3542008, 0x3542020, 0x3542160, 0x3542178};      // begin to run and begin to go back, local player and base class
template <int i> static void My_Run(u8* move) {
    f32* v = (f32*)(move + 0x3d8); f32 most = v[2]; v[2] = -1; o_run[i](move); if (v[2] == -1) { v[2] = most; return; }      // the game has not set the speeds
    if (!Active() || s_opt[1] || s_now <= 1) return; for (int k = 0; k < 3; k++) v[k] *= s_now; if (v[0] > 1) v[0] = 1;      // share of the way per frame, smallest and largest speed
}
static void (*o_think)(u8*);
static void My_Think(u8* ai) {                                           // a computer player waits a few frames before some swings; with a faster ball that has to be shorter too
    s32 &side = *(s32*)(ai + 0xcc), &wait = *(s32*)(ai + 0xd0), was = side; o_think(ai); if (Active() && s_now > 1 && was == 3 && side != 3 && wait > 0 && wait < 200000) wait = (s32)(wait / s_now);      // 216000 = lets the ball pass
}

// ---------------------------------------------------------------- Match Settings
static const char* const kLabel[] = {"Speed", "What Speeds Up", "Rally Boost"}; static const char* const kChoice[3][4] = {{"Off", "Fast", "Super", "Insane"}, {"Ball and Players", "Ball Only"}, {"Off", "On"}}; static constexpr int kChoices[3] = {4, 2, 2};
static const char* const kAbout[3][4] = {
    {"The normal game.", "The ball flies 1.25 times as fast.", "The ball flies 1.5 times as fast.", "The ball flies twice as fast. Swing early!"},
    {"The players run faster too, so they still reach the ball.", "The players run at their normal speed. Much harder!"},
    {"The ball keeps the same speed in the whole rally.", "Every hit makes the ball a little faster, until somebody misses."}};
static int s_want, s_wait, s_row; static bool s_shown, s_dirtyAll; static volatile int s_sound;
template <class T> static T Virtual(void* o, u32 slot) { return (T)(*(void***)o)[slot / 8]; }
static void (*o_open)(u8*), (*o_update)(u8*, f32);
static void My_Open(u8* page) { o_open(page); s_want = 0; ChipHide(0); }
static void Sound(u8* page, const char* suffix) { u8* g = *(u8**)(page + 0x1f0); if (u8* b = g ? *(u8**)(g + 0x38) : nullptr) Virtual<void (*)(void*, void*, const char*)>(page, 0x288)(page, b, suffix); }
static void My_Update(u8* page, f32 dt) {
    u32 layout = *(u32*)(page + 0x1b4); if (!g_ready || !s_on || layout < 3 || layout > 5 || At<u32>(0x370e270) != 0) { o_update(page, dt); return; }
    if (int s = s_sound) { s_sound = 0; Sound(page, s == 1 ? "_on" : "_decide"); }
    if (s_want) {                                                        // black screen, the options open behind it, and the other way round
        if (!s_shown) { if (Covered() || ++s_wait > 90) { s_shown = true; MenuOpen(3); } }
        else if (!MenuVisible()) { s_shown = false; s_want = 0; UncoverScreen(); ((void (*)(void*, bool))(g_main + 0x1b38884))(page, true); }
        return;
    }
    // the game's own bits here: 1 A, 2 B, 4 ZL, 8 X, 0x10 Y, 0x20 ZR
    u32** in = At<u32**>(0x36f2248); u32* pad = in ? in[0] : nullptr; auto open = [&] { return page[0x16e] == 2 && (s8)page[0x16d] >= 0 && !CourtsBusy() && !g_covered; };
    if (open() && pad && pad[2] & 8 && !(pad[2] & 1)) { s_want = 1; s_wait = 0; s_shown = false; ChipHide(0); ChipHide(1); CourtsPause(); CoverScreen(); Sound(page, "_decide"); return; }
    o_update(page, dt); char t[48]; Line(t, sizeof t) << (s_opt[0] ? "Speed: " : "Super Speed: ") << kChoice[0][s_opt[0]]; if (open()) ChipShow(0, t, s_opt[0]); else ChipHide(0);
}
void SpeedOpen() { s_row = 0; s_dirtyAll = true; memcpy(s_kept, s_opt, sizeof s_opt); }
bool SpeedInput(u64 fresh) {                                             // true: close the page. A keeps the new options, B takes them back
    if (fresh & 2) { memcpy(s_opt, s_kept, sizeof s_opt); s_sound = 2; return true; } if (fresh & 1) { if (memcmp(s_opt, s_kept, sizeof s_opt)) SaveStateSoon(); s_sound = 2; return true; }
    int rows = s_opt[0] ? 3 : 1; if (fresh & 0x2000) s_row = (s_row + rows - 1) % rows; else if (fresh & 0x8000) s_row = (s_row + 1) % rows;
    int &v = s_opt[s_row], n = kChoices[s_row]; if (fresh & 0x1000 && v) v--; else if (fresh & 0x4000 && v + 1 < n) v++; return false;
}
void SpeedDraw() {
    if (s_dirtyAll) { s_dirtyAll = false; Backdrop(); Shade(0, 153, 150, 0); Shade(640, 720, 0, 192); Title(640, 88, "Super Speed"); int r = Hint(1250, 1, "OK"); r = Hint(r, 2, "Back"); Hint(r, 0, "Select"); }
    Round(73, 150, 1133, 470, 28, kWhite); Round(77, 154, 1125, 462, 25, Rgb(0xe0edee)); const u32 ink = Rgb(0x0d3b52);
    for (int i = 0; i < 3; i++) {
        int y = 178 + i * 92, n = kChoices[i]; bool live = !i || s_opt[0], here = i == s_row;
        if (here) { Fill(107, y, 1066, 76, Rgb(0xf4f9f9)); Fill(107, y + 76, 1066, 4, kTeal); Chevron(103, y + 38, 1, false); } else Fill(107, y + 77, 1066, 1, Rgb(0xa9b9bd));
        Print(B28, 140, y + 48, live ? ink : Rgb(0x9fb0b5), kLabel[i], 300); int x0 = 480, cw = 640 / n; Round(x0, y + 10, 640, 56, 28, Rgb(live ? 0xc3d9d9 : 0xd3dfe0));
        for (int k = 0; k < n; k++) { bool on = k == s_opt[i]; if (on) { Round(x0 + k * cw - 2, y + 8, cw + 4, 60, 30, kWhite); Round(x0 + k * cw + 2, y + 12, cw - 4, 52, 26, live ? kTeal : Rgb(0xb4c6c9)); } Centre(B23, x0 + k * cw + cw / 2, y + 46, on ? kWhite : live ? ink : Rgb(0x9fb0b5), kChoice[i][k], cw - 24); }
        if (here) { if (s_opt[i]) Chevron(x0 - 26, y + 38, .6f, true); if (s_opt[i] + 1 < n) Chevron(x0 + 666, y + 38, .6f, false); }
    }
    Round(107, 480, 1066, 112, 22, kWhite); Print(B23, 140, 522, kTeal, kChoice[s_row][s_opt[s_row]], 1000); Print(R20, 140, 562, kInk, kAbout[s_row][s_opt[s_row]], 1000);
}

// ---------------------------------------------------------------- start
void SpeedState(const char* v) { for (int i = 0; i < 3; i++) { s32 n = Num(v); s_opt[i] = n >= 0 && n < kChoices[i] ? n : 0; while (*v && *v != ' ') v++; while (*v == ' ') v++; } }
const int* SpeedOptions() { return s_opt; }
void LoadSpeed() { for (int i = 0; i < g_modCount; i++) s_on |= g_mods[i].active && g_mods[i].type == TennisSpeed; if (s_on) Log("Super Speed: option", "", s_opt[0] * 100 + s_opt[1] * 10 + s_opt[2]); }
void HookSpeed() {                                                       // after HookCourts: both use the page Match Settings
    auto swap = [](u32 at, auto& old, auto now) { old = At<decltype(now)>(at); At<decltype(now)>(at) = now; };
    swap(0x3580460, o_open, My_Open); swap(0x35805b8, o_update, My_Update); swap(0x35409d8, o_ball, My_Ball); swap(0x3541a18, o_think, My_Think);
    swap(kRun[0], o_run[0], My_Run<0>); swap(kRun[1], o_run[1], My_Run<1>); swap(kRun[2], o_run[2], My_Run<2>); swap(kRun[3], o_run[3], My_Run<3>);
}
