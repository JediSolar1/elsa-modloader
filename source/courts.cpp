// Map Selector: a row "Map Selector" in the Match Settings page of tennis, and a page with a picture of every court.
// Courts are only data: any mod can add some with courts/<name>.ini (docs/ADD-A-COURT.md). A mod with "type = courts" switches the row on.
#include "ui.hpp"
struct Court { char key[100], name[40], scene[56], big[160], small[160]; char16_t name16[40]; u8 surface; };          // key = mod id/file name, scene is empty for Random
static Court s_court[kMaxCourts]; static int s_count, s_choice; static bool s_on; char g_courtKey[100];
static const char* const kStock[] = {"Scene/RegularTennis", "Scene/RegularTennis01", "Scene/RegularTennis02"};      // hard, clay, grass
int CourtCount() { return s_count; }
static bool IsStock(const Court& c) { for (auto* s : kStock) if (StrEq(c.scene, s)) return true; return false; }

// ---------------------------------------------------------------- the list
static bool LoadCourt(const Mod& m, const char* file, bool (*hasScene)(const char*)) {
    static char buf[0x1000]; char path[300], *p = buf, *k, *v; Line(path, sizeof path) << SD "mods/" << m.folder << "/courts/" << file;
    long n = ReadAll(path, buf, sizeof buf - 1); if (n <= 0) return false; buf[n] = 0; Court& c = s_court[s_count]; c = {}; char stem[64]; Copy(stem, file, sizeof stem); stem[strlen(stem) - 4] = 0;
    Line(c.key, sizeof c.key) << m.id << "/" << stem; bool random = false;
    while (Ini(p, k, v)) {
        if (StrEq(k, "name")) Copy(c.name, v, sizeof c.name); else if (StrEq(k, "surface")) c.surface = StrEq(v, "clay") ? 1 : StrEq(v, "grass") ? 2 : 0;
        else if (StrEq(k, "scene")) { random = StrEq(v, "random"); if (!random) Line(c.scene, sizeof c.scene) << "Scene/" << v; }
        else if (StrEq(k, "picture")) Line(c.big, sizeof c.big) << SD "mods/" << m.folder << "/courts/" << v;
        else if (StrEq(k, "small")) Line(c.small, sizeof c.small) << SD "mods/" << m.folder << "/courts/" << v;
    }
    if (!c.name[0] || (!random && !c.scene[0])) { Log("this court needs a name and a scene: ", c.key); return false; }
    if (!random) { Line(path, sizeof path) << c.scene << ".engine__scene__SceneParam.bgyml"; if (!hasScene(path)) { Log("this court is left out, its scene file is missing: ", c.key); return false; } }
    else for (int i = 0; i < s_count; i++) if (!s_court[i].scene[0]) return false;                     // one Random is enough
    Utf16(c.name16, c.name, 40); s_count++; return true;
}
static void LoadFrom(const Mod& m, bool (*hasScene)(const char*)) {
    char path[200]; static char names[kMaxCourts][64]; int n = 0; long got; nn::fs::DirectoryHandle d; static nn::fs::DirectoryEntry e; Line(path, sizeof path) << SD "mods/" << m.folder << "/courts";
    if (OpenDirectory(&d, path, 2)) return;
    while (n < kMaxCourts && ReadDirectory(&got, &e, d, 1) == 0 && got == 1) { long len = strlen(e.name); if (len > 4 && len < 64 && e.name[0] != '.' && StrEq(e.name + len - 4, ".ini")) Copy(names[n++], e.name, 64); }
    CloseDirectory(d);
    for (int i = 1; i < n; i++) for (int k = i; k && strcmp(names[k - 1], names[k]) > 0; k--) { char t[64]; memcpy(t, names[k], 64); memcpy(names[k], names[k - 1], 64); memcpy(names[k - 1], t, 64); }
    for (int i = 0; i < n; i++) if (s_count < kMaxCourts) LoadCourt(m, names[i], hasScene); else { Log("too many courts, the rest is left out"); break; }
}
void LoadCourts(bool (*hasScene)(const char*)) {                         // the selector's own courts first, then those of other mods, Random at the end
    for (int i = 0; i < g_modCount; i++) s_on |= g_mods[i].active && g_mods[i].type == Courts; if (!s_on) return;
    for (int own = 1; own >= 0; own--) for (int i = 0; i < g_modCount; i++) if (g_mods[i].active && (g_mods[i].type == Courts) == own) LoadFrom(g_mods[i], hasScene);
    static Court t; for (int i = 0; i + 1 < s_count; i++) if (!s_court[i].scene[0]) { t = s_court[i]; s_court[i] = s_court[i + 1]; s_court[i + 1] = t; }
    s_choice = s_count ? s_count - 1 : 0; for (int i = 0; i < s_count; i++) if (StrEq(s_court[i].key, g_courtKey)) s_choice = i;
    Log("courts to choose from", "", s_count); if (s_count < 2) s_on = false;
}
static void Choose(int i) { s_choice = i; Copy(g_courtKey, s_court[i].key, sizeof g_courtKey); SaveStateSoon(); }

// ---------------------------------------------------------------- which court the match gets
// The game has a table with the three scene names. It points to these texts, so nothing in the game's own data changes later.
static char s_scene[3][56]; static int s_playing = -1, s_startedWith = -1; static void (*o_start)(); static void (*o_court)(u8*, void*);
static bool Local() { return At<u32>(0x370e270) == 0; }                  // Play Locally, the only place where the row exists
static u32 Dice(u32 n) { static u32 x = 0x9e3779b9; x ^= (u32)(u64)At<void*>(0x36f2248) ^ (u32)nnosGetSystemTick(); x ^= x << 13; x ^= x >> 17; x ^= x << 5; return (u32)((u64)x * n >> 32); }
static void My_StartMatch() {
    for (int i = 0; i < 3; i++) Copy(s_scene[i], kStock[i], sizeof s_scene[i]); s_playing = -1; s_startedWith = s_choice;
    if (g_ready && s_on && Local()) {
        int c = s_choice; if (!s_court[c].scene[0]) c = (int)Dice(s_count - 1);      // Random is the last one. The game's own pick is always Hard until every player has finished a local match
        s_playing = c; for (auto& s : s_scene) Copy(s, s_court[c].scene, sizeof s);
    }
    Log("Map Selector: match starts on ", At<const char*>(0x3533ef8), At<u32>(0x370e270)); o_start();
}
static void My_TennisCourtInit(u8* court, void* with) {                      // the game only knows the surface of its own three courts
    o_court(court, with); { u8* m = At<u8*>(0x372aca0); Log("Map Selector: the game loaded ", m ? *(const char**)(m + 0x188) : "?", *(s32*)(court + 0x38c)); } if (s_playing >= 0 && Local() && !IsStock(s_court[s_playing])) *(s32*)(court + 0x38c) = s_court[s_playing].surface;
}

// "Change Match Settings" in the pause menu starts the next match in the court that is already loaded. With another court chosen, ask for its scene,
// the way the menu does. This is the end of the settings (step 16 = the match starts now); the game has made the screen black by then.
static void (*o_settingsEnd)(u8*);
static void My_SettingsEnd(u8* node) {
    bool again = *(s32*)(node + 0x40) == 16 && node[0x576c] && !node[0x576d] && *(s32*)(node + 0x110) == 5;       // in a match scene, not its first match, tennis
    o_settingsEnd(node); if (!again || !g_ready || !s_on || !Local() || s_choice == s_startedWith) return;
    ((void (*)(void*, bool, u32))(g_main + 0x261ad4c))(At<void*>(0x3724290), true, 0x1713397e); My_StartMatch();   // GameSequence.IsRequestGameSetting, the new scene clears it
}

// ---------------------------------------------------------------- the row. It is the row "CPU Inclusion" of bowling, which is hidden on the same page in tennis.
struct Edit { const char* path; char what; f32 to; u8* pane; f32 was; };
static Edit s_edit[] = {
    {"L_TnsTeam", 'y', 141}, {"L_TnsTeam/N_null_04", 's', .94f}, {"L_TnsCPULevel", 'y', -52}, {"L_TnsGame", 'y', -160}, {"L_BwlCPU", 'y', -268}, {"L_BwlCPU", 'v', 1},
#define ROW(r) {r "/P_Bg", 'h', 108}, {r "/P_BgSelect", 'y', -50}, {r "/W_BtnLine", 'y', 50}, {r "/P_Line", 'y', -53}
    ROW("L_TnsCPULevel"), ROW("L_TnsGame"), ROW("L_BwlCPU"),
#undef ROW
    {"L_BwlCPU/W_BtnLine", 'x', 230}, {"L_BwlCPU/W_BtnLine", 'w', 970}, {"L_BwlCPU/L_Choice00", 'v', 0}, {"L_BwlCPU/L_Choice02", 'v', 0}, {"L_BwlCPU/L_Choice01", 'v', 1}, {"L_BwlCPU/L_Choice01", 'x', 0},
    {"L_BwlCPU/P_ArwL", 'x', -530}, {"L_BwlCPU/P_ArwR", 'x', 530}, {"L_BwlCPU/L_ArwL", 'x', -530}, {"L_BwlCPU/L_ArwR", 'x', 530},
#define C "L_BwlCPU/L_Choice01/"
    {C "W_BtnBaseSelect", 'w', 960}, {C "W_BtnPtnSelect", 'w', 960}, {C "W_BtnBase", 'w', 960}, {C "W_BtnPtn", 'w', 960}, {C "T_Text", 'x', 58}, {C "T_Text", 'w', 620}, {C "T_TextOff", 'x', 58}, {C "T_TextOff", 'w', 620},
};
struct Words { const char* path; u8* pane; char16_t was[48]; }; static Words s_words[] = {{"L_BwlCPU/T_ListTitle"}, {C "T_Text"}, {C "T_TextOff"}};
#undef C
static u8 *s_page, *s_group; static bool s_applied, s_wasUsable; static int s_want, s_wait; static bool s_shown;
static volatile bool s_thumb, s_focus; static volatile int s_sound;
template <class T> static T Virtual(void* o, u32 slot) { return (T)(*(void***)o)[slot / 8]; }
static u8* Pane(const char* path) { return Virtual<u8* (*)(void*, const char* const*)>(s_page, 0x3a8)(s_page, &path); }
static f32& Field(Edit& e) { u8* p = e.pane; return *(f32*)(p + (e.what == 'x' ? 0x30 : e.what == 'y' ? 0x34 : e.what == 's' ? 0x48 : e.what == 'w' ? 0x50 : 0x54)); }
static void Set(Edit& e, f32 v) {
    if (!e.pane) return; u8& flags = e.pane[0x58];
    if (e.what == 'v') { flags = (flags & ~1) | (v != 0); return; }
    if (Field(e) == v) return; Field(e) = v; if (e.what == 's') *(f32*)(e.pane + 0x4c) = v; flags |= 0x10;
}
// A text keeps the room it got when the page was built. Asking for more later stops the game: its memory functions for texts are gone by then.
static u32 Room(u8* pane) { u8* letters = *(u8**)(pane + 0x148); s32 n = *(u16*)(pane + 0x110) - 1, m = letters ? *(s32*)(letters + 0x98) : n; return n < m ? n : m > 0 ? m : 0; }
static void SetText(u8* pane, const char16_t* t) {
    u32 n = 0, room = Room(pane); while (t[n]) n++; char16_t cut[48]; if (n > room && room > 3 && room < 48) { memcpy(cut, t, room * 2); for (u32 i = room - 3; i < room; i++) cut[i] = '.'; cut[room] = 0; t = cut; n = room; }
    Virtual<int (*)(void*, const char16_t*, u32, u32)>(pane, 0x130)(pane, t, 0, n);
}
static void ShowName() { for (int i = 1; i < 3; i++) if (s_words[i].pane) SetText(s_words[i].pane, s_court[s_choice].name16); }
static void Restore() {                                                  // bowling uses the same page object
    if (!s_applied) return; s_applied = false; s_thumb = false;
    for (auto& e : s_edit) if (e.pane && Pane(e.path) == e.pane) Set(e, e.was);
    for (auto& w : s_words) if (w.pane && Pane(w.path) == w.pane) SetText(w.pane, w.was);
    if (*(u8**)(s_page + 0x1f0) == s_group) s_group[9] = s_wasUsable;
}
static void Apply() {
    s_group = *(u8**)(s_page + 0x1f0); if (!s_group) return;
    for (auto& e : s_edit) { e.pane = Pane(e.path); if (!e.pane) { Log("Map Selector: the page has no ", e.path); continue; } e.was = e.what == 'v' ? (f32)(e.pane[0x58] & 1) : Field(e); }
    for (auto& w : s_words) { w.pane = Pane(w.path); if (!w.pane || w.pane[0x117] || !*(char16_t**)(w.pane + 0xd8)) { Log("Map Selector: no text ", w.path); return; } }
    if (!Pane("L_BwlCPU")) return;
    for (auto& w : s_words) {
        const char16_t* t = *(char16_t**)(w.pane + 0xd8); int n = *(u16*)(w.pane + 0x112), k = 0; for (; k < n && k < 47; k++) w.was[k] = t[k]; w.was[k] = 0;
        static int told; if (told < 3) { told++; Log("Map Selector: letters that fit in ", w.path, Room(w.pane)); }
    }
    for (auto& e : s_edit) Set(e, e.to);
    SetText(s_words[0].pane, u"Map Selector"); ShowName(); s_wasUsable = s_group[9]; s_group[9] = 0;                  // the row's own left and right would switch the CPU row off
    void** entry = *(void***)(s_group + 0x58); int count = *(s32*)(s_group + 0x50); for (int i = 0; i < count; i++) ((void (*)(void*, bool, bool))(g_main + 0x1abf21c))(entry[i], i == 1, true);
    s_applied = true; s_want = 0; s_shown = false;
}
static void (*o_open)(u8*), (*o_update)(u8*, f32), (*o_button)(u8*, u8*);
static void My_Open(u8* page) {
    s_page = page; Restore(); o_open(page); s_thumb = false; u32 layout = *(u32*)(page + 0x1b4);
    if (g_ready && s_on && Local() && layout >= 3 && layout <= 5) Apply();
}
static void Wanted() { if (s_want) return; s_want = 1; s_wait = 0; s_thumb = false; CoverScreen(); }
static void My_Button(u8* page, u8* button) {
    o_button(page, button); const char* n = *(const char**)(button + 0x18); if (s_applied && page == s_page && n && StrEq(n, "L_BwlCPU")) Wanted();
}
bool CourtsBusy() { return s_want; } void CourtsPause() { s_thumb = false; }
static void Sound(const char* suffix) { if (u8* b = *(u8**)(s_group + 0x38)) Virtual<void (*)(void*, void*, const char*)>(s_page, 0x288)(s_page, b, suffix); }
static void My_Update(u8* page, f32 dt) {
    if (!s_applied || page != s_page) { o_update(page, dt); return; }
    for (auto& e : s_edit) Set(e, e.to);
    if (int s = s_sound) { s_sound = 0; Sound(s == 1 ? "_on" : "_decide"); }
    if (s_want) {                                                        // the screen goes black, the court page opens behind it, and the other way round
        s_thumb = false;
        if (!s_shown) { if (Covered() || ++s_wait > 90) { s_shown = true; MenuOpen(2); } }
        else if (!MenuVisible()) { s_shown = false; s_want = 0; ShowName(); UncoverScreen(); ((void (*)(void*, bool))(g_main + 0x1b38884))(page, true); }
        return;                                                          // the page must not see "back" now
    }
    bool open = page[0x16e] == 2 && (s8)page[0x16d] >= 0; s_focus = s_group[0x4c];
    u32** in = At<u32**>(0x36f2248); u32* pad = in ? in[0] : nullptr;
    if (open && s_group[0x4c] && pad) {
        u32 hit = pad[2] | pad[4]; int step = hit & 0x4400000 ? -1 : hit & 0x8800000 ? 1 : 0;                         // pressed or repeated
        if (pad[2] & 1) { Wanted(); return; }
        if (step && Virtual<bool (*)(void*)>(page, 0x408)(page)) { Choose((s_choice + step + s_count) % s_count); ShowName(); Sound("_on"); }
    }
    s_thumb = open; o_update(page, dt); if ((s8)page[0x16d] < 0) s_thumb = false;
}
void HookCourts() {
    for (int i = 0; i < 3; i++) { Copy(s_scene[i], kStock[i], sizeof s_scene[i]); At<const char*>(0x3533ef8 + 8 * i) = s_scene[i]; }
    auto swap = [](u32 at, auto& old, auto now) { old = At<decltype(now)>(at); At<decltype(now)>(at) = now; };
    swap(0x3532058, o_start, My_StartMatch); swap(0x352f580, o_settingsEnd, My_SettingsEnd); swap(0x35412d8, o_court, My_TennisCourtInit); swap(0x3580460, o_open, My_Open); swap(0x35805b8, o_update, My_Update); swap(0x3580328, o_button, My_Button);
}

// ---------------------------------------------------------------- pictures
constexpr int kSW = 320, kSH = 180; constexpr long kFileAt = kW * kH * 4;    // the big picture is made in the network's memory, its file is read behind it
static u32 Smooth(const u32* s, int w, int h, f32 x, f32 y) {
    x = x < 0 ? 0 : x > w - 1.01f ? w - 1.01f : x; y = y < 0 ? 0 : y > h - 1.01f ? h - 1.01f : y; int i = (int)x, j = (int)y; u32 fx = (u32)((x - i) * 256), fy = (u32)((y - j) * 256); const u32 *a = s + j * w + i, *b = a + w; u32 o = 0;
    for (int c = 0; c < 24; c += 8) o |= (((a[0] >> c & 255) * (256 - fx) + (a[1] >> c & 255) * fx) * (256 - fy) + ((b[0] >> c & 255) * (256 - fx) + (b[1] >> c & 255) * fx) * fy) >> 16 << c; return o | 0xff000000;
}
static u32 Shrunk(const u32* s, f32 w, f32 h, f32 px, f32 py) {          // the pixel px, py of the picture cut to w x h
    f32 k = kSW / w < kSH / h ? kSW / w : kSH / h, x0 = (kSW - w * k) / 2, y0 = (kSH - h * k) * .55f; u32 rb = 0, g = 0;
    for (int i = 0; i < 4; i++) { u32 c = Smooth(s, kSW, kSH, x0 + (px + (i & 1 ? .75f : .25f)) * k - .5f, y0 + (py + (i & 2 ? .75f : .25f)) * k - .5f); rb += c & 0xff00ff; g += c >> 8 & 255; }
    return (rb >> 2 & 0xff00ff) | g >> 2 << 8 | 0xff000000;
}
u32 Blend(u32 a, u32 b, f32 t) { u32 k = t <= 0 ? 0 : t >= 1 ? 256 : (u32)(t * 256), o = 0; for (int c = 0; c < 24; c += 8) o |= ((a >> c & 255) * (256 - k) + (b >> c & 255) * k) >> 8 << c; return o | 0xff000000; }

// The small picture in the row. It is copied onto the finished frame line by line, so its left end can be round and its right end slanted.
int CourtThumb(u32* out, int w, int h, ThumbLine* line, bool& fresh) {   // every line starts at a multiple of 256 pixels
    static int step, slot, was = -1; static bool focus; static int lw; if (!s_thumb || h * 16 != w * 9) { step = 0; return 0; }
    fresh = step < 8 || was != s_choice || focus != s_focus || lw != w; if (step < 8) step++; was = s_choice; focus = s_focus; lw = w;
    const f32 k = w / 1920.f, X = 720 * k, Y = 748 * k, W = 230 * k, H = 80 * k, R = 40 * k; int x0 = (int)X, y0 = (int)(Y + .5f), rows = (int)(Y + H + .5f) - y0, n = 0;
    if (fresh) slot = (slot + 1) % 4; u32* px = out + slot * 0x8000;
    const u32* pic = fresh ? Pixels(s_court[s_choice].small, kSW, kSH) : nullptr; static bool have; if (fresh) have = pic; if (!have) return 0;
    u32 pill = focus ? Rgb(0x008e78) : Rgb(0x9ed1d1);
    for (int j = 0; j < rows; j++) {
        f32 y = y0 + j + .5f - Y, dy = y - R, l = R - Root(R * R - dy * dy), r = W - .12f * W * y / H; int a = (int)(X + l), b = (int)(X + r) + 1; u32* o = px + j * 256;
        if (fresh) for (int i = a; i < b; i++) {
            f32 x = i + .5f - X; u32 c = Blend(pill, Shrunk(pic, W, H, x - .5f, y - .5f), step / 8.f); f32 in = x + .5f - l, end = r - x + .5f;
            if (in < 1) c = Blend(Rgb(0xedf1f1), c, in); if (end < 1) c = Blend(pill, c, end); o[i - a] = c;
        }
        if (n && line[n - 1].x == a && line[n - 1].w == b - a) line[n - 1].h++; else if (n < kThumbLines) line[n++] = {a, y0 + j, b - a, 1, (u32)(slot * 0x8000 + j * 256) * 4};
    }
    (void)x0; return n;
}

// ---------------------------------------------------------------- the page with all courts
static volatile int s_load; static int s_at, s_first, s_have; static bool s_bigOk, s_full;      // s_load: 0 nothing to do, 1 ELSA's thread uses the memory, 2 it is finished
void PickOpen() { s_at = s_choice; s_first = 0; s_have = s_at; s_full = true; __atomic_store_n(&s_load, 1, __ATOMIC_RELEASE); }
int CourtAt() { return s_at; }
bool PickBusy() { return __atomic_load_n(&s_load, __ATOMIC_ACQUIRE) == 1; }
bool PickFresh() { if (__atomic_load_n(&s_load, __ATOMIC_ACQUIRE) != 2) return false; s_load = 0; s_full = true; return true; }
void CourtStep() {
    if (!PickBusy()) return; const char* f = s_court[s_have].big; long n = f[0] ? ReadAll(f, g_netPool + kFileAt, sizeof g_netPool - kFileAt) : -1;
    s_bigOk = n > 0 && Qoi(g_netPool + kFileAt, n, (u32*)g_netPool, kW, kH); if (!s_bigOk && f[0]) Log("could not show ", f); __atomic_store_n(&s_load, 2, __ATOMIC_RELEASE);
}
bool PickInput(u64 fresh) {                                             // true: close the page
    int n = s_count; if (fresh & 2) { s_sound = 2; return true; } if (fresh & 1) { Choose(s_at); s_sound = 2; return true; }
    if (fresh & 0x1000) s_at = (s_at + n - 1) % n, s_sound = 1; else if (fresh & 0x4000) s_at = (s_at + 1) % n, s_sound = 1; return false;
}
void Stroke(f32 x0, f32 y0, f32 x1, f32 y1, f32 r, u32 c) {       // a thick line with round ends
    f32 dx = x1 - x0, dy = y1 - y0, len = dx * dx + dy * dy; int ya = (int)((y0 < y1 ? y0 : y1) - r - 1), yb = (int)((y0 > y1 ? y0 : y1) + r + 2), xa = (int)((x0 < x1 ? x0 : x1) - r - 1), xb = (int)((x0 > x1 ? x0 : x1) + r + 2);
    for (int y = ya; y < yb; y++) for (int x = xa; x < xb; x++) { f32 px = x + .5f - x0, py = y + .5f - y0, t = len > 0 ? (px * dx + py * dy) / len : 0; t = t < 0 ? 0 : t > 1 ? 1 : t; px -= dx * t; py -= dy * t; f32 a = r + .5f - Root(px * px + py * py); if (a > 0) Dot(x, y, c, a >= 1 ? 255 : (u32)(a * 255)); }
}
static void Racket(f32 cx, f32 cy, u32 c) {                              // own drawing: racket and ball
    for (int y = -30; y < 30; y++) for (int x = -34; x < 34; x++) {      // head: an ellipse, turned by 45 degrees
        f32 u = (x + .5f + 6 + y + .5f + 6) * .7071f, v = (x + .5f + 6 - y - .5f - 6) * .7071f, d = Root(u * u / 196 + v * v / 324), a = d > 0 ? 13 * (d - 1) : -13; f32 ring = 2.6f - (a < 0 ? -a : a), net = 0;
        if (a < 0) { f32 p = u + 28, q = v + 28; p -= 7 * (int)(p / 7); q -= 7 * (int)(q / 7); p = 1.1f - (p > 3.5f ? p - 3.5f : 3.5f - p); q = 1.1f - (q > 3.5f ? q - 3.5f : 3.5f - q); net = p > q ? p : q; }
        f32 k = ring > net ? ring : net; if (k > 0) Dot((int)cx + x, (int)cy + y, c, k >= 1 ? 255 : (u32)(k * 255)); }
    Stroke(cx + 6, cy + 6, cx + 22, cy + 22, 3.2f, c); Round(cx + 14, cy - 22, 13, 13, 6.5f, c);
}
void Shade(int y0, int y1, int top, int bottom) { for (int y = y0; y < y1; y++) Fill(0, y, kW, 1, Alpha(Rgb(0x0a2230), top + (bottom - top) * (y - y0) / (y1 - y0))); }
void Title(int cx, int y, const char* t) {
    int w = TextWidth(X42, t), x = cx - (w + 84) / 2; for (int i = 3; i; i--) Print(X42, x + 84, y + i, Alpha(Rgb(0x000000), 60), t); Racket(x + 34, y - 13, Alpha(Rgb(0x000000), 70)); Racket(x + 34, y - 15, kWhite); Print(X42, x + 84, y, kWhite, t);
    Round(73, 117, 1111, 7, 3, Alpha(Rgb(0x000000), 60)); Round(73, 115, 1111, 7, 3, Rgb(0xedf1f1)); Round(1193, 114, 9, 9, 4.5f, Rgb(0xedf1f1));
}
int Hint(int right, int on, const char* t) {                       // on: 0 stick, 1 the right button (A), 2 the lower one (B)
    right -= TextWidth(B23, t); Print(B23, right, 703, Alpha(Rgb(0x000000), 110), t); Print(B23, right, 701, kWhite, t); f32 x = right - 22, y = 693;
    if (!on) { Round(x - 9, y - 11, 18, 18, 9, kWhite); Round(x - 6, y + 8, 12, 4, 2, kWhite); } else { static const s8 at[4][2] = {{0, -9}, {9, 0}, {0, 9}, {-9, 0}}; for (int i = 0; i < 4; i++) { f32 a = x + at[i][0], b = y + at[i][1]; Round(a - 5, b - 5, 10, 10, 5, kWhite); if (i != on) Round(a - 3.4f, b - 3.4f, 6.8f, 6.8f, 3.4f, Rgb(0x2b4350)); } }
    return right - 60;
}
static void Card(const Court& c, f32 x, f32 y, f32 w, f32 h, bool selected, bool now) {
    const f32 bar = 38; f32 b = 4; if (selected) { Round(x - 5, y - 2, w + 10, h + 12, 20, Alpha(kNavy, 60)); Round(x - 5, y - 5, w + 10, h + 10, 20, kTeal); } else Round(x, y + 3, w, h, 15, Alpha(kNavy, 45)); Round(x, y, w, h, 15, kWhite);
    const u32* pic = c.small[0] ? Pixels(c.small, kSW, kSH) : nullptr; f32 iw = w - 2 * b, ih = h - 2 * b, r = 11, ph = ih - bar;
    for (int j = 0; j < (int)ih; j++) for (int i = 0; i < (int)iw; i++) {
        f32 px = i + .5f, py = j + .5f, dx = px < r ? r - px : px - (iw - r), dy = py < r ? r - py : py - (ih - r), a = dx > 0 && dy > 0 ? r + .5f - Root(dx * dx + dy * dy) : 1; if (a <= 0) continue; if (a > 1) a = 1; u32 v;
        if (py < ph) v = pic ? Shrunk(pic, iw, ph, (f32)i, (f32)j) : Rgb(0xd5e6ea);
        else { f32 t = (py - ph) / bar; int s = (i * 82 + j * 57 + 4000) / 100 % 38; bool stripe = s >= 15 && s < 21; v = selected ? Blend(Rgb(0x0bbcab), Rgb(0x068f8b), t) : Rgb(0xc8e8e8); if (stripe) v = Blend(v, kWhite, selected ? .12f : .18f); }
        Dot((int)(x + b) + i, (int)(y + b) + j, v, (u32)(a * 255));
    }
    if (!pic) DrawIcon(MapPin, true, (int)(x + w / 2 - 20), (int)(y + ph / 2 - 16), kTeal);
    if (selected) Centre(B23, (int)(x + w / 2), (int)(y + h - 13), Alpha(Rgb(0x000000), 90), c.name, (int)w - 24); Centre(B23, (int)(x + w / 2), (int)(y + h - 15), selected ? kWhite : Rgb(0x0d3b52), c.name, (int)w - 24);
    if (now) { Round(x + w - 40, y + 8, 32, 32, 16, kWhite); Round(x + w - 37, y + 11, 26, 26, 13, kTeal); Stroke(x + w - 31, y + 24, x + w - 26, y + 29, 1.8f, kWhite); Stroke(x + w - 26, y + 29, x + w - 17, y + 19, 1.8f, kWhite); }
}
void Chevron(f32 x, f32 y, f32 z, bool left) { f32 d = left ? -z : z; for (int i = 0; i < 2; i++) { u32 c = i ? Rgb(0xffa836) : kWhite; f32 r = (i ? 4 : 7.3f) * z; Stroke(x - 7 * d, y - 16 * z, x + 7 * d, y, r, c); Stroke(x + 7 * d, y, x - 7 * d, y + 16 * z, r, c); } }
void PickDraw(bool closing) {
    if (s_full) {                                                       // moving the cursor only changes the panel; the big picture follows as soon as it is read
        s_full = false; if (s_bigOk) memcpy(g_px, g_netPool, kW * kH * 4); else Backdrop();
        Shade(0, 153, 176, 0); Shade(640, 720, 0, 192); Title(640, 88, "Map Selector"); int r = Hint(1250, 1, "OK"); r = Hint(r, 2, "Back"); Hint(r, 0, "Select");
        for (int i = 0; i < 6; i++) Round(73 - i, 463 - i, 1133 + 2 * i, 197 + 2 * i, 23 + i, Alpha(kNavy, 14));
    }
    Round(73, 460, 1133, 197, 23, kWhite); for (int y = 0; y < 189; y++) { f32 dy = y < 19 ? 19 - y - .5f : y > 169 ? y - 169.5f : 0; int in = (int)(19 - Root(361 - dy * dy)); Fill(77 + in, 464 + y, 1125 - 2 * in, 1, y < 104 ? Blend(Rgb(0xd5e7eb), Rgb(0xe6f3ec), y / 104.f) : Blend(Rgb(0xe6f3ec), Rgb(0xd3e8ea), (y - 104) / 85.f)); }
    const int show = 6; int n = s_count, seen = n < show ? n : show; if (s_at < s_first) s_first = s_at; if (s_at >= s_first + show) s_first = s_at - show + 1;
    f32 step = n <= 4 ? 262 : n == 5 ? 218 : 179, w = step - (n <= 4 ? 14 : 10), h = 147, x0 = 640 - (seen * step - (step - w)) / 2, y = n > show ? 475 : 485;
    for (int i = 0; i < seen; i++) if (s_first + i != s_at) Card(s_court[s_first + i], x0 + i * step, y, w, h, false, s_first + i == s_choice);
    f32 sx = x0 + (s_at - s_first) * step; Card(s_court[s_at], sx, y, w, h, true, s_at == s_choice); Chevron(sx - 4, y + 72, 1.0f, false);
    if (n > show) {                                                      // where we are in a longer list
        f32 track = 600, part = track * show / n; Round(640 - track / 2, 638, track, 6, 3, Alpha(kNavy, 50)); Round(640 - track / 2 + (track - part) * s_first / (n - show), 638, part, 6, 3, kTeal);
        if (s_first) Chevron(84, 548, .7f, true); if (s_first + show < n) Chevron(1196, 548, .7f, false);
    }
    if (!closing && s_at != s_have && !PickBusy()) { s_have = s_at; __atomic_store_n(&s_load, 1, __ATOMIC_RELEASE); }
}
