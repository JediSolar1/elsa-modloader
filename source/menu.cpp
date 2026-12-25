// The ELSA page: four tabs, cards like the outfit page, a details box, and the note that the game has to be restarted by hand.
#include "ui.hpp"
static volatile bool s_visible; static bool s_dirty; static int s_tab = 2, s_at[4], s_first[4], s_box; static u64 s_held, s_repeatAt; static u32 s_storeSeen; static bool s_leaving, s_closing; static u32 s_ticks; static int s_light; static bool s_storeLater; static int s_picker;      // 2 courts, 3 Super Speed, 4 CPU Miis
enum Box { None, Friends, Details, RestartNote };
static const char* const kTabs[] = {"Game Altering", "Map Additions", "Customization", "Store"};
bool MenuVisible() { return s_visible; }
int MenuLight() { return s_light; }                                     // 0 black ... 256 normal, for the same fade as the game's own pages
bool PickerOpen() { return s_visible && s_picker == 2; }
static struct { u64 now, down; u32 at; } s_from[64];      // what each controller holds, see MenuInput
void MenuOpen(int what) { for (auto& f : s_from) f = {}; s_picker = what > 1 ? what : 0; if (what == 2) PickOpen(); if (what == 3) SpeedOpen(); if (what == 4) CpuOpen(); s_box = what == 1 ? Friends : None; s_dirty = true; s_held = ~0ull; s_light = 0; s_closing = s_leaving = false; s_visible = true; s_storeLater = s_tab == 3 && !s_picker; }
static int List(int* out) { int n = 0; if (s_tab == 3) { for (int i = 0; i < g_storeCount; i++) out[n++] = i; return n; } for (int i = 0; i < g_modCount; i++) if (g_mods[i].category == s_tab) out[n++] = i; return n; }

static void Button(int& right, char k, const char* label) {              // from right to left
    char t[2] = {k, 0}; right -= TextWidth(R20, label); Print(R20, right, 694, kWhite, label); right -= 34; Round(right, 675, 26, 26, 13, kWhite); Centre(B20, right + 13, 695, kNavy, t, 26); right -= 30;
}
static void Shoulder(int x, const char* t) { Round(x, 33, 26, 26, 13, kNavy); Centre(B20, x + 13, 53, kWhite, t, 26); }
static void Badge(int x, int y, Icon i, u32 c) { Round(x, y, 44, 44, 22, kWhite); Round(x + 3, y + 3, 38, 38, 19, c); DrawIcon(i, false, x + 10, y + 10, kWhite); }
static void Tag(int right, int y, const char* t, u32 c) { int w = TextWidth(B20, t) + 26; Round(right - w, y, w, 28, 14, c); Print(B20, right - w + 13, y + 21, kWhite, t); }

static void Card(int slot, int index, bool selected) {
    f32 x = 48 + 302 * slot, y = 138; bool on = true, pending = false; const char *name, *author, *folder; Category cat; char path[200];
    if (s_tab == 3) { StoreItem& s = g_store[index]; name = s.name; author = s.author; folder = s.folder; cat = s.category; on = true; Line(path, sizeof path) << SD "store/" << folder << ".qoi"; }
    else { Mod& m = g_mods[index]; name = m.name; author = m.author; folder = m.folder; cat = m.category; on = m.on; pending = m.on != m.active; Line(path, sizeof path) << SD "mods/" << folder << "/card.qoi"; }
    Round(x, y + 5, 278, 404, 30, Alpha(kNavy, 70)); Round(x, y, 278, 404, 30, selected ? kOrange : kWhite);
    f32 b = selected ? 7 : 5; u32 plate = selected ? kTeal : on ? kNavy : kGrey;
    Round(x + b, y + b, 278 - 2 * b, 404 - 2 * b, 25, plate); Round(x + b, y + b, 278 - 2 * b, 80, 25, on ? Rgb(0xd5e6ea) : Rgb(0xe4e4e2)); Fill(x + b, y + 45, 278 - 2 * b, 266, on ? Rgb(0xd5e6ea) : Rgb(0xe4e4e2));
    static const Icon kIcon[] = {Gear, MapPin, Shirt};
    if (!Picture(path, x + 5, y + 5, 268, 306, on ? 255 : 110, selected ? 2 : 0, 25)) DrawIcon(kIcon[cat], true, x + 119, y + 135, kTeal);
    Centre(B23, x + 139, y + 351, kWhite, name, 250); char by[48]; Line(by, sizeof by) << "by " << author; Centre(R17, x + 139, y + 379, kWhite, by, 250);
    int right = x + 262;
    if (s_tab == 3) { static const char* const kState[] = {"", "Installed", "Waiting", "Loading", "Update", "Failed"}; u8 st = g_store[index].state; if (!st) Badge(x + 218, y + 17, Down, kOrange); else if (st == 1) Badge(x + 218, y + 17, Tick, kTeal); else Tag(right, y + 17, kState[st], st == 5 ? Rgb(0xc0392b) : kOrange); }
    else { if (on) Badge(x + 218, y + 17, Tick, kTeal); else Tag(right, y + 17, "Off", kGrey); if (pending) Tag(right, y + 275, "After restart", kOrange); }
}
static void Info(const char* t, Icon i, u32 c) { Round(48, 568, 1184, 64, 32, kWhite); DrawIcon(i, false, 73, 588, c); Print(R20, 115, 607, kInk, t, 1090); }
static void BoxFrame(int h, const char* title) { Fill(0, 0, kW, kH, Alpha(kNavy, 150)); int y = 330 - h / 2; Round(240, y, 800, h, 32, kWhite); Round(240, y, 800, 74, 32, kTeal); Fill(240, y + 40, 800, 34, kTeal); Print(B28, 276, y + 48, kWhite, title, 730); }

static void Draw() {
    Backdrop(); Round(48, 17, 58, 58, 29, kWhite); Round(52, 21, 50, 50, 25, kTeal); DrawIcon(Puzzle, true, 57, 26, kWhite); Print(B28, Print(X42, 124, 60, kInk, "ELSA") + 14, 60, kTeal, "- Modloader");
    int x = 1206; Shoulder(x, "R"); x -= 10;
    for (int i = 3; i >= 0; i--) { int w = TextWidth(B20, kTabs[i]) + 46; x -= w; Round(x, 23, w, 46, 23, kWhite); Round(x + 3, 26, w - 6, 40, 20, i == s_tab ? kTeal : kMint); Print(B20, x + 23, 53, i == s_tab ? kWhite : kInk, kTabs[i]); x -= 8; }
    Shoulder(x - 28, "L"); Round(-20, 93, 843, 6, 3, Rgb(0x1f86c7)); Round(-20, 101, 402, 4, 2, Rgb(0xf062dc)); Round(834, 92, 8, 8, 4, Rgb(0x2ab5bd));
    int list[kMaxMods], n = List(list), &at = s_at[s_tab], &first = s_first[s_tab]; if (at >= n) at = n ? n - 1 : 0; if (at < first) first = at; if (at > first + 3) first = at - 3;
    for (int i = 0; i < 4 && first + i < n; i++) Card(i, list[first + i], first + i == at);
    if (n > 4) for (int i = 0; i < n && i < 40; i++) Round(640 - n * 9 + i * 18, 552, 10, 10, 5, i == at ? kOrange : kWhite);
    char t[400]; Line l(t, sizeof t);
    if (!n) {
        Round(48, 138, 1184, 404, 30, Alpha(kWhite, 150)); DrawIcon(s_tab == 3 ? Shop : Puzzle, true, 620, 270, kTeal);
        Centre(B28, 640, 360, kInk, s_tab == 3 ? "Mod store" : "No mods here yet", 1100); Centre(R20, 640, 396, kInk, s_tab == 3 ? g_storeNote : "Copy mods to elsa/mods on the SD card, or look in the store.", 1100);
        Info(s_tab == 3 ? "Mods come from github.com/JediSolar1/switch-sports-mods" : "The other tabs hold the other kinds of mods.", s_tab == 3 ? Shop : Puzzle, kTeal);
    } else if (s_tab == 3) Info(g_storeNote, Shop, kTeal);
    else {
        Mod& m = g_mods[list[at]]; const Mod* other = nullptr; for (int i = 0; i < g_modCount; i++) if (&g_mods[i] != &m && m.shared && g_mods[i].shared && g_mods[i].wanted == m.wanted) other = &g_mods[i];
        if (m.on != m.active) { l << m.name << (m.on ? " turns on" : " turns off") << " the next time you start the game."; Info(t, Restart, kOrange); }
        else if (other) { l << m.name << " and " << other->name << " were made with the same ID. Both work."; Info(t, Tick, kTeal); }
        else if (m.clashFiles) { l << m.name << " changes " << m.clashFiles << " files that another mod also changes. The other mod wins."; Info(t, Alert, kOrange); }
        else Info(m.about, m.on ? Tick : Cross, m.on ? kTeal : kGrey);
    }
    Fill(0, 656, kW, 64, kNavy); int right = 1232; Button(right, 'B', "Back"); if (n) Button(right, 'X', "Details"); if (n && !(s_tab == 3 && g_store[list[at]].state && g_store[list[at]].state < 4)) Button(right, 'A', s_tab == 3 ? (g_store[list[at]].state == 4 ? "Update" : "Download") : "On / Off");
    if (s_leaving) Print(R20, 48, 694, kYellow, "Finishing the download...", right - 60);
    else if (RestartNeeded()) { DrawIcon(Restart, false, 48, 676, kYellow); Print(R20, 82, 694, kYellow, "Close and restart the game to load your changes", right - 90); } else Print(R20, 48, 694, kYellow, "Changes start after you restart the game", right - 60);
    if (s_box == Friends) { BoxFrame(270, "Mods are on"); Wrap(R20, 276, 316, 728, 32, 5, kInk, "Play with Friends uses the internet, so it only opens without mods.|Turn off every mod here, then close and restart the game."); }
    if (s_box == RestartNote) { BoxFrame(270, "Restart needed"); Wrap(R20, 276, 316, 728, 32, 5, kInk, "Your changes are saved, but they are not loaded yet.|Close the game from the HOME Menu and start it again to load them."); }
    if (s_box == Details && n) {
        BoxFrame(400, s_tab == 3 ? g_store[list[at]].name : g_mods[list[at]].name); int y = 252; Line l(t, sizeof t);
        if (s_tab == 3) { StoreItem& s = g_store[list[at]]; l << "Version " << s.version << " by " << s.author; Print(B20, 276, y, kTeal, t, 728); Wrap(R20, 276, y + 38, 728, 30, 7, kInk, s.about); }
        else { Mod& m = g_mods[list[at]]; l << "Version " << m.version << " by " << m.author; Print(B20, 276, y, kTeal, t, 728); y = Wrap(R20, 276, y + 38, 728, 30, 6, kInk, m.about);
            if (m.type == Outfit) { Line q(t, sizeof t); q << "Made with outfit ID " << m.wanted; if (m.number) q << ", runs as ID " << m.number; q << "."; Print(R20, 276, y + 12, kGrey, t, 728); } }
    }
}
bool MenuFrame(u32* canvas) { s_ticks++; if (g_storeChange != s_storeSeen) { s_storeSeen = g_storeChange; s_dirty = true; } if (g_storePicture) { g_storePicture = false; DropPictures(); s_dirty = true; } if (s_leaving && !StoreBusy()) { s_leaving = false; s_closing = true; }
    if (!s_visible) return false; if (s_picker == 2) { if (PickBusy() && (s_closing || !s_light)) return false; if (PickFresh()) s_dirty = true; }      // the big picture is being read
    s_light += s_closing ? -13 : 13; if (s_light >= 256) { s_light = 256; if (s_storeLater) { s_storeLater = false; StoreOpen(); } } if (s_light <= 0) { s_light = 0; if (s_closing) s_visible = s_closing = false; }
    if (s_picker == 4 && CpuFresh()) s_dirty = true;                     // more pictures of Miis are there
    if (!s_dirty) return false; s_dirty = false; g_px = canvas; if (s_picker == 2) PickDraw(s_closing); else if (s_picker == 3) SpeedDraw(); else if (s_picker == 4) CpuDraw(); else Draw(); return true; }

static void Leave() { if (StoreBusy()) s_leaving = true; else s_closing = true; }      // the network has to be free before the game goes on
// Called for every controller, one after the other, while the frames are counted by another thread. A frame can start in the middle of such a round, so
// each controller keeps its own place: a button is only up when its own controller says so. down: also pressed since the last look, for slow frames.
void MenuInput(u64 b, s32 lx, s32 ly, int slot) {
    if (lx < -16000) b |= 1 << 12; if (lx > 16000) b |= 1 << 14; (void)ly;
    b |= (b >> 4 | b >> 8) & 0xf000;                                    // both sticks count as arrows; a single right Joy-Con only has the right one
    if (b & (1 << 24 | 1 << 26)) b |= 1 << 6; if (b & (1 << 25 | 1 << 27)) b |= 1 << 7;
    static u32 when; auto& me = s_from[slot & 63]; me.now = b; me.down |= b; me.at = s_ticks; if (s_ticks != when) { when = s_ticks; u64 all = 0; for (auto& f : s_from) { if (s_ticks - f.at < 30) all |= f.down; f.down = f.now; }
        u64 fresh = all & ~s_held; if (all & 0x5000 && all == s_held) { if (s_ticks > s_repeatAt) { fresh = all & 0x5000; s_repeatAt = s_ticks + 8; } } else s_repeatAt = s_ticks + 24;
        s_held = all; if (fresh) {
            s_dirty = true; if (s_leaving || s_closing || s_light < 256) return; if (s_picker) { if (s_picker == 2 ? PickInput(fresh) : s_picker == 3 ? SpeedInput(fresh) : CpuInput(fresh)) s_closing = true; return; } int list[kMaxMods], n = List(list), &at = s_at[s_tab];
            if (s_box) { if (fresh & 0xf) { bool leave = s_box == RestartNote; s_box = None; if (leave) Leave(); } }
            else if (fresh & 2 || fresh & 0x400) { static bool told; if (RestartNeeded() && !told) { told = true; s_box = RestartNote; } else Leave(); }
            else if (fresh & (1 << 6 | 1 << 7)) { s_tab = (s_tab + (fresh & 1 << 6 ? 3 : 1)) % 4; if (s_tab == 3) StoreOpen(); }
            else if (fresh & 0x1000 && at > 0) at--; else if (fresh & 0x4000 && at + 1 < n) at++;
            else if (fresh & 4 && n) s_box = Details;
            else if (fresh & 1 && n) { if (s_tab == 3) StoreGet(list[at]); else Toggle(g_mods[list[at]]); }
        } }
}
