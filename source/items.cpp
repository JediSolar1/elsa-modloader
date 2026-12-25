// Custom Items: a fourth button on the game's Customize screen, and behind it a page with one tab for every kind of item (docs/CUSTOM-ITEMS.md).
// The button is a real button of the game: ELSA adds it to a copy of the page's layout file. Behind the button the game opens its own outfit page,
// with the character, the camera, "Back" and "Rotate". ELSA hides the list of that page and draws its own list there.
#include "ui.hpp"
constexpr int kTabs = 12, kIW = 127, kIH = 128, kIcon = 28, kBig = 92; constexpr long kIconBytes = kIW * kIH * 4, kScratch = kMaxMods * kIconBytes, kFileAt = kScratch + 268 * 306 * 4;
static_assert(kFileAt + 0x100000 < (long)sizeof g_netPool);              // the pictures live in the network's memory, which is only in use while the store is open
static const char* const kTitle[kTabs] = {"Outfits", "Hats", "Tennis Rackets", "Tennis Balls", "Masks", "Glasses", "Badminton Rackets", "Volleyballs", "Bowling Balls", "Swords", "Golf Clubs", "Goal Effects"};
static const char* const kOne[kTabs] = {"Outfit", "Hat", "Tennis Racket", "Tennis Ball", "Mask", "Glasses", "Badminton Racket", "Volleyball", "Bowling Ball", "Sword", "Golf Club", "Goal Effect"};
bool ItemKind(const char* v, Mod& m) {                                   // "kind = ..." in mod.ini: the tab, and the game's number of the category (0 = not something to wear)
    static const struct { const char* name; s8 tab; u8 category; } k[] = {{"outfit", 0, 2}, {"hat", 1, 4}, {"head accessory", 1, 5}, {"tennis racket", 2, 0}, {"tennis ball", 3, 0}, {"mask", 4, 7}, {"glasses", 5, 6}, {"monocle", 5, 8},
        {"badminton racket", 6, 0}, {"volleyball", 7, 0}, {"bowling ball", 8, 0}, {"sword", 9, 0}, {"golf club", 10, 0}, {"goal effect", 11, 0}};
    for (auto& e : k) if (StrEq(v, e.name)) { m.tab = e.tab; m.part = e.category; return true; } return false;
}

#ifdef ELSA_HOST
extern const u8 *g_itemsFile, *g_pageFile; bool Unzip(u8* out, long size, const u8* in, long n, u8* work);
#define g_items g_itemsFile
#define g_page g_pageFile
#else
// .global: the linker gives all local labels of a section one shared place in its address table, so g_page would be g_items
asm(".section .rodata\n.global g_items, g_page\n.hidden g_items, g_page\n.balign 8\ng_items: .incbin \"../assets/items.bin\"\n.balign 8\ng_page: .incbin \"../assets/customize.bin\"\n.previous"); extern "C" { [[gnu::visibility("hidden")]] extern const u8 g_items[], g_page[]; }
static bool Unzip(u8* out, long size, const u8* in, long n, u8* work) {  // the game's own zstd, with an empty work space
    memset(work, 0, 0x80000); *(u64*)(work + 0x7190) = 0x8000001; *(u64*)(work + 0x7148) = 0x271f8; *(u8**)(work + 0x7178) = work + 0x271f8;
    return ((u64 (*)(void*, void*, u64, const void*, u64, const void*, u64, const void*))(g_main + 0x21701f0))(work, out, size, in, n, nullptr, 0, nullptr) == (u64)size;
}
#endif

// ---------------------------------------------------------------- the Customize screen with a fourth button, made from the player's own game
static u64 Sum(u64 h, const u8* p, long n) { for (long i = 0; i < n; i++) h = (h ^ p[i]) * 0x100000001b3ull; return h; }
static bool s_button; static const char kPage[] = "Layout/Cmn_CharacterMenu.Nin_NX_NVN.blarc.zs";
void ItemsStart(bool (*replace)(const char*, const char*)) {
    struct Head { u32 magic, before, after, parts; u64 sumBefore, sumAfter; }; const Head& h = *(const Head*)g_page; u8 *zip = g_netPool, *old = zip + 0x100000, *made = zip + 0x200000, *work = zip + 0x500000; const char* file = SD "cache/customize.zs";
    if (h.magic != 0x31444c45 || h.before > 0x100000 || h.after > 0x180000) { Log("Custom Items: the data in this plugin is damaged"); return; }
    Log("Custom Items: getting the Customize screen");
    // the new file is a zstd frame of plain blocks: 9 bytes, then for every 128 KiB 3 bytes and the data
    const long kBlock = 0x20000; long blocks = (h.after + kBlock - 1) / kBlock, size = 9 + blocks * 3 + h.after; auto good = [&](const u8* f, long n) {
        if (n != size) return false; u64 s = 0xcbf29ce484222325ull; for (long i = 0; i < blocks; i++) { long k = (long)h.after - i * kBlock; if (k > kBlock) k = kBlock; s = Sum(s, f + 12 + i * (kBlock + 3), k); } return s == h.sumAfter; };
    if (!good(made, ReadAll(file, made, 0x200000))) {
        char t[200]; Line(t, sizeof t) << "content:/" << kPage; long n = ReadAll(t, zip, 0x100000);
        if (n <= 0 || !Unzip(old, h.before, zip, n, work) || Sum(0xcbf29ce484222325ull, old, h.before) != h.sumBefore) { Log("Custom Items: the Customize screen is not the one of version 1.5.0"); return; }
        u8* o = made; auto put = [&](u32 v, int k) { while (k--) *o++ = (u8)v, v >>= 8; }; put(0xfd2fb528, 4); put(0xa0, 1); put(h.after, 4); long at = 0;
        auto add = [&](const u8* p, long k) { while (k) { if (at % kBlock == 0) { long left = (long)h.after - at, b = left > kBlock ? kBlock : left; put((u32)(b << 3 | (left <= kBlock)), 3); } long room = kBlock - at % kBlock; if (room > k) room = k; memcpy(o, p, room); o += room; p += room; k -= room; at += room; } };
        const u8* p = g_page + sizeof(Head); for (u32 i = 0; i < h.parts; i++) { u32 from, k; memcpy(&from, p, 4); memcpy(&k, p + 4, 4); p += 8; if (at + k > h.after || (from != ~0u && from + k > h.before)) { Log("Custom Items: the data in this plugin is damaged, part ", "", i); return; } if (from == ~0u) { add(p, k); p += (k + 3) & ~3u; } else add(old + from, k); }
        if (!good(made, o - made)) { Log("Custom Items: the new Customize screen came out wrong"); return; }
        if (!WriteAll(file, made, size)) { Log("Custom Items: could not write to the SD card"); return; }
        Log("Custom Items: made the Customize screen with the new button");
    }
    s_button = replace(kPage, file); Log(s_button ? "Custom Items: button is ready" : "Custom Items: another mod changes the Customize screen, so the button is missing");
}
const char16_t* ItemsText(const char* label) { return s_button && StrEq(label, "L_BtnCustom-T_Text") ? u"Custom Items" : nullptr; }

// ---------------------------------------------------------------- the items
static volatile bool s_open, s_closing; static volatile int s_tab, s_dirty; static int s_at[kTabs], s_first; static int s_frames; static volatile int s_quiet;
static volatile u8 s_icon[kMaxMods];                                     // 0 not read yet, 1 there, 2 the mod has no picture
static u8* s_page; static u8* s_part; static void Redraw() { s_dirty = s_dirty + 1; }
template <class T> static T Virtual(void* o, u32 slot) { return (T)(*(void***)o)[slot / 8]; }
template <class T> static T Code(u32 at) { return (T)(g_main + at); }
static u8* Screen() { return At<u8*>(0x36a7590); }                        // EquipScreen; the look that is really worn is at +0x62b8
static int List(int tab, int* out) { int n = 0; if (!Online()) for (int i = 0; i < g_modCount; i++) if (g_mods[i].active && g_mods[i].tab == tab && (!Numbered(g_mods[i]) || g_mods[i].number)) out[n++] = i; return n; }
static u8 Number(const Mod& m) { return Numbered(m) ? m.number : m.part ? m.stock : 0; }
struct Locked { u8* owner; u8* player; u8 locked; };
static Locked Lock() { return Code<Locked (*)()>(0xefd564)(); } static void Unlock(Locked& l) { if (l.locked && l.owner) nn::os::UnlockMutex((nn::os::MutexType*)(l.owner + 0x60)); }
static bool s_known, s_guest; static u32 s_user;                          // who is being edited, for the rackets
static bool Worn(const Mod& m) {
    if (m.type == TennisRacket) return s_known && RacketInUse(s_guest, s_user) == &m;
    if (m.type == TennisBall) return s_known && BallInUse(s_guest, s_user) == &m;
    u8* s = Screen(); u8 n = Number(m); return s && n && s[0x62b8 + m.part] == n; }
static bool Wearable(const Mod& m) {
    u8 n = Number(m); u8* s = Screen(); if (!n || !s || !s[0x90]) return false; u8 body = s[0x62b8], head = s[0x62b9], c = m.part;
    if (m.type == Piece) return body <= 1;                               // added hats and masks fit Miis too (hats.cpp)
    if (c >= 4 && head == 7 && !GearFits(c, n)) return false; if ((c == 4 || c == 5 || c == 7) && body > 1) return false;      // Miis wear no hats, glasses or masks; special characters no hats and masks
    s32 player = 0; if (void* data = At<void*>(0x3724290)) Code<bool (*)(void*, s32*, u32)>(0x261bf9c)(data, &player, 0x0dbae318);   // GameSequence.EditControlPlayerIndex
    return Code<u32 (*)(u32, u8, s32)>(0x83c224)(c, n, player) > 0;       // the game stops when a piece is confirmed that the player does not have
}
static void Sound(u32 id) { u8* s = Screen(); if (!s) return; *(u32*)(s + 0x63d0) = id; if (*(s32*)(s + 0x63d4) <= 0) if (void* p = At<void*>(0x36ab8f0)) Code<void (*)(void*, u32)>(0xf5bda0)(p, id); }
static void PutOn(const Mod& m) {
    auto wear = Code<void (*)(u32, u8)>(0xefde04); u8 other = m.part == 4 ? 5 : m.part == 5 ? 4 : m.part == 6 ? 8 : m.part == 8 ? 6 : 0; if (other) wear(other, 0); wear(m.part, Number(m));
}
static const Mod* Chosen() { int l[kMaxMods], n = List(s_tab, l); return s_at[s_tab] < n ? &g_mods[l[s_at[s_tab]]] : nullptr; }
static void Preview() {                                                  // like the game's own list: back to the look that is worn, then the new piece
    u8* s = Screen(); if (!s) return; const Mod* m = Chosen(); bool on = m && Wearable(*m); Code<void (*)(void*, bool)>(0xef9c9c)(s, !on); if (on) PutOn(*m);
}
static void Wear() {
    const Mod* m = Chosen(); u8* s = Screen(); if (!m || !s) return;
    if (m->type == TennisRacket && s_known && RacketReady(*m)) { ChooseRacket(s_guest, s_user, Worn(*m) ? "stock" : m->id); Sound(35); Redraw(); return; }      // again on the same one: back to the game's racket
    if (m->type == TennisBall && s_known && BallReady(*m)) { ChooseBall(s_guest, s_user, Worn(*m) ? "stock" : m->id); Sound(35); Redraw(); return; }
    if (!Wearable(*m)) { Sound(4); return; }
    if (m->type == Piece) {                                              // the game's own "confirm" only knows pieces that are in the save
        bool off = Worn(*m); if (off) Code<void (*)(u32, u8)>(0xefde04)(m->part, 0); else PutOn(*m);
        Locked l = Lock(); bool ok = l.player && l.player[0x68c + m->part] == (off ? 0 : Number(*m)); if (ok) memcpy(s + 0x62b8, l.player + 0x68c, 0x74); else Log("Custom Items: the game did not take ", m->name); Unlock(l);
        s32 player = 0; if (void* data = At<void*>(0x3724290)) Code<bool (*)(void*, s32*, u32)>(0x261bf9c)(data, &player, 0x0dbae318); if (void* mgr = ok && !off ? At<void*>(0x3682088) : nullptr) Code<void (*)(void*, s32, s32)>(0xf181dc)(mgr, player, m->part == 4 ? 2 : 3);
        Sound(off ? 12 : 35); Redraw(); return;
    }
    Locked l = Lock(); bool on = l.player && l.player[0x68c + m->part] == Number(*m); Unlock(l); if (!on) PutOn(*m);
    Code<void (*)(u32)>(0xefee3c)(m->part); l = Lock(); if (l.player && l.player[0x68c + m->part] == Number(*m)) memcpy(s + 0x62b8, l.player + 0x68c, 0x74); else Log("Custom Items: the game did not take ", m->name); Unlock(l);
    Sound(35); Redraw();
}
static void LoadIcon(int i) {                                            // icon.qoi (127 x 128), or the middle of the mod's card
    char path[200]; const Mod& m = g_mods[i]; u32* out = (u32*)(g_netPool + i * kIconBytes); u8* f = g_netPool + kFileAt; Line(path, sizeof path) << SD "mods/" << m.folder << "/icon.qoi";
    long n = ReadAll(path, f, sizeof g_netPool - kFileAt); if (n > 0 && Qoi(f, n, out, kIW, kIH)) { s_icon[i] = 1; return; }
    Line(path, sizeof path) << SD "mods/" << m.folder << "/card.qoi"; n = ReadAll(path, f, sizeof g_netPool - kFileAt); u32* big = (u32*)(g_netPool + kScratch); if (n <= 0 || !Qoi(f, n, big, 268, 306)) { s_icon[i] = 2; return; }
    for (int y = 0; y < kIH; y++) for (int x = 0; x < kIW; x++) { u32 c[4] = {}; for (int k = 0; k < 9; k++) { u32 p = big[(18 + (y * 270 + 45 + k / 3 * 90) / kIH) * 268 + (x * 268 + 45 + k % 3 * 90) / kIW]; for (int q = 0; q < 4; q++) c[q] += p >> 8 * q & 255; } out[y * kIW + x] = c[0] / 9 | c[1] / 9 << 8 | c[2] / 9 << 16 | c[3] / 9 << 24; }
    s_icon[i] = 1;
}

// ---------------------------------------------------------------- controllers: the game's page only sees ZL and ZR
// each controller and style has its own place; down = also pressed since the last look
static struct { u64 now, down; int when; } s_pad[64]; static u64 s_held; static int s_repeat;
bool ItemsOpen() { return s_open && !s_closing; }
void ItemsInput(u32 slot, u64 b, s32 lx, s32 ly) {
    if (lx < -16000) b |= 1 << 12; if (lx > 16000) b |= 1 << 14; if (ly > 16000) b |= 1 << 13; if (ly < -16000) b |= 1 << 15; b |= (b >> 4 | b >> 8) & 0xf000;
    if (b & (1 << 24 | 1 << 26)) b |= 1 << 6; if (b & (1 << 25 | 1 << 27)) b |= 1 << 7; auto& p = s_pad[slot & 63]; p.now = b; p.down |= b; p.when = s_frames;
}
static u64 Fresh() {
    u64 all = 0; for (auto& p : s_pad) if (s_frames - p.when < 10) all |= p.now | p.down, p.down = 0; u64 f = all & ~s_held; const u64 arrows = 0xf000;
    if (all != s_held) s_repeat = 24; else if (all & arrows && --s_repeat <= 0) { f = all & arrows; s_repeat = 7; } s_held = all; return f;
}

// ---------------------------------------------------------------- the game's two pages
using Listener = void (*)(u8* part, u8* event); static bool s_wanted, s_hidden; static u8* s_enum;
static void (*o_topSetup)(u8*, void*), (*o_tabsSetup)(u8*, void*), (*o_enumSetup)(u8*, void*); static Listener o_done, o_enter, o_leave, o_update;
static void Hide(u8* page, bool hide) { static const char* const kHide[] = {"N_Window", "N_Btn"}; for (const char* n : kHide) if (u8* p = Virtual<u8* (*)(void*, const char* const*)>(page, 0x3a8)(page, &n)) p[0x58] = (p[0x58] & ~1) | !hide; }
static void My_Done(u8* part, u8* button) {                              // a button of the Customize screen was pressed and its animation is over
    o_done(part, button); const char* n = button ? *(const char**)(button + 0x18) : nullptr; s_wanted = false; if (!g_ready || !s_button || !n || !StrEq(n, "L_BtnCustom")) return;
    u8* result = s_enum ? *(u8**)(s_enum + 0x68) : nullptr; if (!result) { Log("Custom Items: the page has no result"); return; }
    s_wanted = true; *(u32*)(result + 0x38) = 2; if (result[0x60]) { u8* f = result + 0x40; (**(void (***)(void*, u32))f)(f, 2); }      // the answer "Outfits & Accessories"
}
static void My_Enter(u8* part, u8* e) {
    o_enter(part, e); GearTabs(part); u8* page = *(u8**)(part + 0x10) - 0x178; if (s_hidden) { Hide(page, false); s_hidden = false; } if (!s_wanted) return;
    s_wanted = false; s_page = page; s_part = part; Hide(page, true); s_hidden = true; s_frames = 0; for (auto& p : s_pad) p = {0, 0, -100}; s_held = ~0ull; s_quiet = 0; s_first = 0; s_tab = 0; for (auto& i : s_icon) i = 0;
    { Locked p = Lock(); s_known = p.player && RacketPlayer(*(s32*)(p.player + 0x63c), s_guest, s_user); Unlock(p); }
    int l[kMaxMods]; for (int t = 0; t < kTabs; t++) { int n = List(t, l); if (s_at[t] >= n) s_at[t] = 0; for (int i = 0; i < n; i++) if (Worn(g_mods[l[i]])) s_at[t] = i; }
    s_closing = false; Redraw(); s_open = true;
}
static void My_Leave(u8* part, u8* e) { o_leave(part, e); if (part == s_part) s_closing = true; }
static void Close() { Sound(12); s_closing = true; Virtual<void (*)(void*, int)>(s_page, 0x30)(s_page, -1); }
static void My_Update(u8* part, u8* e) {
    o_update(part, e); if (!s_open || part != s_part) return; s_quiet = 0; if (s_closing) return; Hide(s_page, true); s_frames++;
    int l[kMaxMods], n = List(s_tab, l); for (int i = 0; i < n; i++) if (!s_icon[l[i]]) { LoadIcon(l[i]); Redraw(); break; }
    if (s_page[0x16e] == 3 || (s8)s_page[0x16d] < 0) { s_closing = true; return; } u64 f = Fresh(); if (s_page[0x16e] != 2 || s_frames < 14) return;
    static bool first; if (s_frames == 14) first = true; if (first) { first = false; Preview(); }
    int &at = s_at[s_tab], was = at;
    if (f & 2) { Close(); return; }
    if (f & (1 << 6 | 1 << 7)) { s_tab = (s_tab + (f & 1 << 6 ? kTabs - 1 : 1)) % kTabs; s_first = 0; Redraw(); Sound(14); Preview(); return; }
    if (f & 1) { Wear(); return; }
    if (f & 0x1000 && at > 0) at--; else if (f & 0x4000 && at + 1 < n) at++; else if (f & 0x2000 && at >= 5) at -= 5; else if (f & 0x8000 && at / 5 < (n - 1) / 5) at = at + 5 < n ? at + 5 : n - 1;
    if (at != was) { Redraw(); Sound(15); Preview(); }
}
void HookItems() {
    auto swap = [](u32 at, auto& old, auto now) { old = At<decltype(now)>(at); At<decltype(now)>(at) = now; }; using Setup = void (*)(u8*, void*);
    static auto take = [](u8* part, u32 at, Listener& old, Listener mine) { auto& f = *(Listener*)(part + at); if (f != mine) { old = f; f = mine; } };
    swap(0x3559148, o_enumSetup, (Setup)[](u8* part, void* p) { o_enumSetup(part, p); s_enum = part; });
    swap(0x359a938, o_topSetup, (Setup)[](u8* part, void* p) { o_topSetup(part, p); take(part, 0x1c0, o_done, My_Done);
        // the "!" for new things: the game always clears the badges in its unused places from +0x220
        static const char* const badge = "L_BtnCustom/L_NewIcon"; if (s_button) *(void**)(part + 0x220) = Code<void* (*)(void*, const char* const*)>(0x18bf758)(part, &badge); });
    swap(0x359a6a8, o_tabsSetup, (Setup)[](u8* part, void* p) { o_tabsSetup(part, p); take(part, 0x90, o_enter, My_Enter); take(part, 0xf8, o_leave, My_Leave); take(part, 0x160, o_update, My_Update); });
}

// ---------------------------------------------------------------- drawing, 1280 x 720; everything outside the shapes below stays the game's own picture
static u32 Page(int x, int y) { f32 t = y < 300 ? 0 : (y - 300) / 300.f; return Blend(Rgb(0xd1dee7), Blend(Rgb(0xa9b9c8), Rgb(0xc0ced9), x / 832.f), t > 1 ? 1 : t); }      // the game's background, only seen in soft edges
static void Stamp(const u8* a, int z, int x, int y, u32 c) { for (int j = 0; j < z; j++) for (int i = 0; i < z; i++) if (u8 v = a[j * z + i]) Dot(x + i, y + j, c, v); }
static void TabIcon(int i, bool big, int x, int y, u32 c) { const u8* a = g_items + 4; Stamp(big ? a + i * kBig * kBig : a + kTabs * kBig * kBig + i * kIcon * kIcon, big ? kBig : kIcon, x, y, c); }
static void Hatch(f32 x, f32 y, f32 w, f32 h, f32 r, bool square, u32 c) {      // the game's striped plate; square = the lower corners are not round
    for (int j = 0; j < (int)h; j++) for (int i = 0; i < (int)w; i++) {
        f32 px = i + .5f, py = j + .5f, dx = px < r ? r - px : px - (w - r), dy = py < r ? r - py : square ? -1 : py - (h - r), a = dx > 0 && dy > 0 ? r + .5f - Root(dx * dx + dy * dy) : 1; if (a <= 0) continue;
        int s = (i * 82 + j * 57 + 8000) / 100 % 19; Dot((int)x + i, (int)y + j, s < 5 ? Blend(c, kWhite, .28f) : c, a >= 1 ? 255 : (u32)(a * 255)); }
}
struct Shape { f32 x, y, w, h, top, bottom; };                           // with the radius of the upper and lower corners
constexpr int kX0 = 28, kY0 = 22, kX1 = 826, kY1 = 590;
static int Shapes(Shape* s) {
    int n = 0; s[n++] = {31, 84, 792, 503, 13, 13}; s[n++] = {31, 35, 34, 34, 4, 4}; s[n++] = {783, 35, 34, 34, 4, 4};
    f32 x = 74; for (int i = 0; i < kTabs; i++) if (i == s_tab) { s[n++] = {x, 24, 207, 66, 24, 0}; x += 212; } else { s[n++] = {x, 28, 40, 50, 16, 16}; x += 44; } return n;
}
static void Key(int x, const char* t) { Round(x, 38, 34, 31, 4, Alpha(Rgb(0x5a6e82), 110)); Round(x, 35, 34, 31, 4, kWhite); Centre(B23, x + 17, 59, Rgb(0x8f9aa2), t, 34); }
static void Cell(int x, int y, const Mod& m, int index, bool selected) {
    bool worn = Worn(m); if (!selected && !worn) Round(x, y + 4, kIW, kIH, 15, Alpha(Rgb(0x7892a6), 190)); if (selected || worn) Round(x - 5, y - 5, kIW + 10, kIH + 10, 20, selected ? Rgb(0x0fa79d) : Rgb(0x2fc0a4));
    const u32* pic = s_icon[index] == 1 ? (u32*)(g_netPool + index * kIconBytes) : nullptr; const f32 r = 15;
    for (int j = 0; j < kIH; j++) for (int i = 0; i < kIW; i++) {
        f32 px = i + .5f, py = j + .5f, dx = px < r ? r - px : px - (kIW - r), dy = py < r ? r - py : py - (kIH - r), a = dx > 0 && dy > 0 ? r + .5f - Root(dx * dx + dy * dy) : 1; if (a <= 0) continue;
        f32 t = (px + py) / (kIW + kIH); u32 c = t < .45f ? Blend(Rgb(0xbcd9ee), Rgb(0xd5e9f3), t / .45f) : Blend(Rgb(0xd5e9f3), Rgb(0xd2f3e8), (t - .45f) / .55f); if (pic) { u32 v = pic[j * kIW + i]; c = Blend(c, v | 0xff000000, (v >> 24) / 255.f); }
        Dot(x + i, y + j, c, a >= 1 ? 255 : (u32)(a * 255)); }
    if (!pic) TabIcon(m.tab, true, x + 18, y + 18, Rgb(0x5f8ba3));
    if (worn) { Round(x + 99, y - 9, 37, 37, 18.5f, Rgb(0x2fc0a4)); Stroke(x + 109, y + 10, x + 115, y + 16, 2.2f, kWhite); Stroke(x + 115, y + 16, x + 126, y + 4, 2.2f, kWhite); }
}
static void Draw() {
    static int list[kMaxMods]; int tab = s_tab, n = List(tab, list), at = s_at[tab]; if (at >= n) at = n ? n - 1 : 0;
    for (int y = kY0 - 2; y < kY1 + 2; y++) for (int x = kX0 - 2; x < kX1 + 2; x++) g_px[y * kW + x] = Page(x, y);
    Round(31, 87, 792, 500, 13, Alpha(Rgb(0x5a7891), 90)); Round(31, 84, 792, 500, 13, kWhite);
    for (int j = 0; j < 488; j++) { f32 r = 7, py = j + .5f, dy = py < r ? r - py : py - (488 - r); f32 in = dy > 0 ? r - Root(r * r - dy * dy) : 0; u32 c = Blend(Rgb(0xbdcedb), Rgb(0xb1c4d3), j / 488.f); Fill(37 + (int)(in + .5f), 90 + j, 780 - 2 * (int)(in + .5f), 1, c); }
    Key(31, "L"); Key(783, "R"); int x = 74;
    for (int i = 0; i < kTabs; i++) if (i == tab) {
        for (int j = 24; j < 90; j++) { f32 dy = 48 - (j + .5f); f32 in = dy > 0 ? 24 - Root(576 - dy * dy) : 0; int a = (int)in; for (int k = a; k < 207 - a; k++) { f32 c = k == a || k == 206 - a ? 1 - (in - a) : 1; Dot(x + k, j, kWhite, (u32)(c * 255)); } }
        Hatch(x + 6, 30, 195, 60, 18, true, Rgb(0xc3e6e4)); int left = x + (207 - 31 - TextWidth(R17, kTitle[i])) / 2; TabIcon(i, false, left, 44, Rgb(0x0c4a63)); Print(R17, left + 31, 65, Rgb(0x0c4a63), kTitle[i]); x += 212;
    } else { Round(x, 32, 40, 46, 15, Alpha(Rgb(0x6e8ca0), 140)); Round(x, 28, 40, 46, 15, kWhite); Hatch(x + 3, 32, 34, 38, 12, false, Rgb(0xc9e9e7)); TabIcon(i, false, x + 6, 37, Rgb(0x0c4a63)); x += 44; }
    if (!n) {
        TabIcon(tab, true, 381, 268, Rgb(0x5f8ba3)); char t[80]; Line(t, sizeof t) << "No " << kOne[tab] << " Mods Installed"; Centre(B28, 427, 405, Rgb(0x0c4a63), Online() ? "Custom items only work offline" : t, 760); return;
    }
    int row = at / 5, rows = (n + 4) / 5; if (row < s_first) s_first = row; if (row > s_first + 2) s_first = row - 2; static const s16 kX[] = {77, 220, 363, 507, 650}, kY[] = {138, 280, 422};
    for (int i = s_first * 5; i < n && i < s_first * 5 + 15; i++) if (i != at) Cell(kX[i % 5], kY[i / 5 - s_first], g_mods[list[i]], list[i], false);
    if (rows > 3) { f32 part = 390.f * 3 / rows; Round(797, 150, 6, 390, 3, Alpha(kNavy, 50)); Round(797, 150 + (390 - part) * s_first / (rows - 3), 6, part, 3, Rgb(0x0fa79d)); }
    const Mod& m = g_mods[list[at]]; int cx = kX[at % 5], cy = kY[row - s_first]; Cell(cx, cy, m, list[at], true); Chevron(cx - 6, cy + 65, 1.0f, false);
    int w = TextWidth(B23, m.name); if (w > 560) w = 560; int b = cx + 63 - (w + 46) / 2; if (b < 44) b = 44; if (b + w + 46 > 810) b = 810 - w - 46;
    Round(b, cy - 45, w + 46, 37, 18.5f, Rgb(0x343c42)); for (int j = 0; j < 9; j++) Fill(cx + 55 + j, cy - 9 + j, 17 - 2 * j, 1, Rgb(0x343c42)); Print(B23, b + 23, cy - 19, kWhite, m.name, 565);
}

// Called for every finished frame. The parts are given line by line where the edge is round, in one piece where it is straight.
static f32 s_slide; static u32 s_half;
bool ItemsVisible() { return s_open; }
int ItemsParts(u32* canvas, int w, int h, ThumbLine* line, int room, bool& fresh, ItemsArea& area) {
    if (!s_open) return 0; s_quiet = s_quiet + 1; if (s_quiet > 60) s_closing = true;            // the game left the page in a way ELSA did not see
    s_slide += s_closing ? -.12f : .08f; if (s_slide > 1) s_slide = 1; if (s_slide <= 0) { s_slide = 0; if (s_closing) { s_open = false; s_closing = false; return 0; } }
    if (h * 16 != w * 9 || w > 1920 || w < kW) return 0; f32 k = w / (f32)kW;
    static int drawn = -1, lw; fresh = false; if (drawn != s_dirty || lw != w) { drawn = s_dirty; lw = w; g_px = canvas; Draw(); fresh = true; s_half ^= 1; }
    area = {(int)(kX0 * k), (int)(kY0 * k), (int)((kX1 - kX0) * k), (int)((kY1 - kY0) * k), 0}; area.at = s_half * (u32)(area.w * area.h);
    f32 left = 1 - s_slide; int move = (int)(left * left * 840 * k), n = 0; Shape s[kTabs + 3]; int count = Shapes(s);
    for (int i = 0; i < count; i++) {
        const Shape& q = s[i]; int y0 = (int)(q.y * k), y1 = (int)((q.y + q.h) * k + .99f), sa = 0, sb = 0; bool started = false;
        for (int j = y0; j < y1; j++) {
            f32 py = (j + .5f) / k - q.y, r = 0, dy = 0; if (py < q.top) r = q.top, dy = q.top - py; else if (py > q.h - q.bottom) r = q.bottom, dy = py - (q.h - q.bottom); f32 in = dy > 0 ? r - Root(r * r - dy * dy) : 0;
            int a = (int)((q.x + in) * k - 1), b = (int)((q.x + q.w - in) * k + 2); int d = a > sa ? a - sa : sa - a, e = b > sb ? b - sb : sb - b;
            if (started && d <= 2 && e <= 2) { ThumbLine& l = line[n - 1]; int end = l.x + l.w; if (a < l.x) l.x = a; if (b > end) end = b; l.w = end - l.x; l.h++; }
            else { if (n == room) return 0; line[n++] = {a, j, b - a, 1, 0}; started = true; sa = a; sb = b; }
        }
    }
    int used = 0; for (int i = 0; i < n; i++) {                          // cut to the drawn area, then to the screen while the page slides in
        ThumbLine l = line[i]; int xe = l.x + l.w, ye = l.y + l.h; if (l.x < area.x) l.x = area.x; if (l.y < area.y) l.y = area.y; if (xe > area.x + area.w) xe = area.x + area.w; if (ye > area.y + area.h) ye = area.y + area.h;
        if (l.x < move) l.x = move; l.w = xe - l.x; l.h = ye - l.y; if (l.w <= 0 || l.h <= 0) continue; l.at = (area.at + (u32)((l.y - area.y) * area.w + l.x - area.x)) * 4; l.x -= move; line[used++] = l; }
    return used;
}
