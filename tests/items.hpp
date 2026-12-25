// Custom Items against stand-ins for the Customize screen and the outfit page. The game functions that ELSA calls are small jumps to the functions below.
#pragma once
const u8 *g_itemsFile, *g_pageFile; static std::vector<char> Bytes(const string& p) { std::ifstream f(p, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }
static string s_out; static int s_unzips; bool Unzip(u8* out, long size, const u8* in, long n, u8*) { s_unzips++; auto b = Bytes(s_out + "/page.raw"); if (n < 4 || memcmp(in, "\x28\xb5\x2f\xfd", 4) || (long)b.size() != size) return false; memcpy(out, b.data(), size); return true; }
static u8 s_scr[0x9000], s_player[0x800], s_actor[0x80]; static int s_locks, s_previews, s_reverts, s_confirms, s_closes, s_plays; static u32 s_lastSound; static u8 s_owned[11][256];
struct FakeLocked { u8* owner; u8* player; u8 locked; }; static FakeLocked FakeLock() { s_locks++; return {s_actor, s_player, 1}; }
namespace nn::os { void UnlockMutex(MutexType* m) { CHECK((u8*)m == s_actor + 0x60); s_locks--; } }
static void FakeRevert(u8* scr, bool) { s_reverts++; memcpy(s_player + 0x68c, scr + 0x62b8, 0x74); } static void FakePreview(u32 cat, u8 id) { s_previews++; CHECK(id || (cat >= 4 && cat <= 8)); s_player[0x68c + cat] = id; }
static void FakeConfirm(u32 cat) { s_confirms++; CHECK(s_owned[cat][s_player[0x68c + cat]] || s_player[0x68c + cat] >= kFirstAddedId); } static void FakePlay(void*, u32 id) { s_plays++; s_lastSound = id; } static bool FakeS32(void*, s32* out, u32 key) { CHECK(key == 0x0dbae318); *out = 0; return true; }
static u32 FakeState(u32 c, u8 id, s32 p) { return id >= kFirstAddedId ? hk_GetEquipState(c, id, p) : s_owned[c][id]; }
static void FakeClose(u8* page, int why) { CHECK(why == -1); s_closes++; page[0x16d] = 0xff; }
static u8 s_enumPart[0x100], s_result[0x100], s_top[0x300], s_tabs[0x300], s_editPage[0x400]; static u8 s_window[0x80], s_btn[0x80]; static void* s_editTable[0x90]; static int s_calls[4];
static u8* EditPane(void*, const char* const* n) { return !strcmp(*n, "N_Window") ? s_window : !strcmp(*n, "N_Btn") ? s_btn : nullptr; }
static void Fake0(u8*, u8*) { s_calls[0]++; } static void Fake1(u8*, u8*) { s_calls[1]++; } static void Fake2(u8*, u8*) { s_calls[2]++; } static void Fake3(u8*, u8*) { s_calls[3]++; }
static void Jump(u32 at, void* to); static void* FakeBadge(void*, const char* const* n) { return !strcmp(*n, "L_BtnCustom/L_NewIcon") ? s_btn : nullptr; }
static void PutFakeItems() { Jump(0x18bf758, (void*)FakeBadge); auto none = (void*)+[](u8*, void*) {}; At<void*>(0x3559148) = none; At<void*>(0x359a938) = none; At<void*>(0x359a6a8) = none; }
static void Jump(u32 at, void* to) { unsigned long old; u8* c = g_main + at; CHECK(VirtualProtect(c, 16, 0x40, &old)); c[0] = 0x48; c[1] = 0xb8; memcpy(c + 2, &to, 8); c[10] = 0xff; c[11] = 0xe0; }
static void TestItems(const string& out) {
    Jump(0xefd564, (void*)FakeLock); Jump(0xef9c9c, (void*)FakeRevert); Jump(0xefde04, (void*)FakePreview); Jump(0xefee3c, (void*)FakeConfirm); Jump(0xf5bda0, (void*)FakePlay); Jump(0x261bf9c, (void*)FakeS32); Jump(0x83c224, (void*)FakeState);
    static void* one[1]; At<void*>(0x36a7590) = s_scr; At<void*>(0x36ab8f0) = one; At<void*>(0x3724290) = one; s_scr[0x90] = 1; s_scr[0x62b8 + 2] = 12; s_scr[0x62b8 + 1] = 1; s_scr[0x62b8] = 1;
    auto check = [&] { CHECK(s_locks == 0); }; Text2 t{}; CHECK(FindOwnText(nullptr, "L_BtnCustom-T_Text", &t) && Str(t) == "Custom Items"); CHECK(!FindOwnText(nullptr, "L_BtnOutfit-T_Text", &t));
    // the page file: served in place of the game's, and only made once
    { nn::fs::FileHandle h; CHECK(Slot<Result (*)(nn::fs::FileHandle*, const char*, int)>(0x360e1b0)(&h, "content:/Layout/Cmn_CharacterMenu.Nin_NX_NVN.blarc.zs", 1) == 0); long n; GetFileSize(&n, h); CloseFile(h); CHECK(n == (long)Bytes(SdDir + "/elsa/cache/customize.zs").size()); CHECK(s_unzips == 1); }
    // the game makes its parts
    s_editTable[0x3a8 / 8] = (void*)EditPane; s_editTable[0x30 / 8] = (void*)FakeClose; *(void***)s_editPage = s_editTable; *(u8**)(s_tabs + 0x10) = s_editPage + 0x178; *(u8**)(s_enumPart + 0x68) = s_result; s_window[0x58] = s_btn[0x58] = 3;
    *(void**)(s_top + 0x1c0) = (void*)Fake0; *(void**)(s_tabs + 0x90) = (void*)Fake1; *(void**)(s_tabs + 0xf8) = (void*)Fake2; *(void**)(s_tabs + 0x160) = (void*)Fake3;
    using Setup = void (*)(u8*, void*); using Fn = void (*)(u8*, u8*); for (int i = 0; i < 2; i++) { Slot<Setup>(0x3559148)(s_enumPart, nullptr); Slot<Setup>(0x359a938)(s_top, nullptr); Slot<Setup>(0x359a6a8)(s_tabs, nullptr); }
    CHECK(*(u8**)(s_top + 0x220) == s_btn);
    auto fn = [](u8* p, u32 at) { return *(Fn*)(p + at); }; static u8 button[0x40]; auto press = [&](const char* n) { *(const char**)(button + 0x18) = n; fn(s_top, 0x1c0)(s_top, button); };
    static ThumbLine line[400]; ItemsArea area; bool fresh; static u32 canvas[kW * kH]; static std::vector<u32> frame; int most = 0, W = 1920; auto bg = Bytes(out + "/bg.raw");
    auto present = [&](const char* name = nullptr) { int w = W, h = w * 9 / 16, n = ItemsParts(canvas, w, h, line, 400, fresh, area); if (n > most) most = n; if (!name && n == 0) return n;
        std::vector<u32> screen; if (name) { screen.resize(w * h, 0xffe7ded1u); if (bg.size() == sizeof canvas) for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) screen[y * w + x] = ((u32*)bg.data())[(y * kH / h) * kW + x * kW / w]; }
        CHECK((area.at + (size_t)area.w * area.h) * 4 <= 1920 * 1080 * 4);
        for (int i = 0; i < n; i++) { auto& l = line[i]; CHECK(l.x >= 0 && l.y >= 0 && l.x + l.w <= w && l.y + l.h <= h && l.at % 4 == 0); int from = l.at / 4 - area.at, sx = from % area.w, sy = from / area.w; CHECK(from >= 0 && sx + l.w <= area.w && sy + l.h <= area.h);
            if (name) for (int y = 0; y < l.h; y++) for (int x = 0; x < l.w; x++) { int px = area.x + sx + x, py = area.y + sy + y; screen[(l.y + y) * w + l.x + x] = canvas[(py * kH / h) * kW + px * kW / w]; } }
        if (name) { std::ofstream o(out + "/" + name + ".rgba", std::ios::binary); for (int y = 0; y < kH; y++) for (int x = 0; x < kW; x++) o.write((char*)&screen[(y * h / kH) * w + x * w / kW], 4); } return n; };
    auto tick = [&](u64 b = 0, int n = 1) { for (int i = 0; i < n; i++) { if (ItemsOpen()) { ItemsInput(0, b, 0, 0); ItemsInput(0x20, 0, 0, 0); ItemsInput(9, 0, 0, 0); } fn(s_tabs, 0x160)(s_tabs, nullptr); present(); } }; auto key = [&](int bit) { tick(1ull << bit); tick(); };
    auto openPage = [&](const char* with) { press(with); s_editPage[0x16e] = 1; s_editPage[0x16d] = 0; s_lastSound = 0; fn(s_tabs, 0x90)(s_tabs, nullptr); for (int i = 0; i < 6; i++) tick(1); s_editPage[0x16e] = 2; tick(1, 20); };
    // the other buttons leave everything as it is
    *(u32*)(s_result + 0x38) = 9; openPage("L_BtnOutfit"); CHECK(*(u32*)(s_result + 0x38) == 9 && !ItemsVisible() && (s_window[0x58] & 1) && s_previews == 0 && s_reverts == 0);
    // Custom Items: the button that opened the page is still held and must do nothing
    openPage("L_BtnCustom"); CHECK(*(u32*)(s_result + 0x38) == 2 && ItemsOpen() && !(s_window[0x58] & 1) && !(s_btn[0x58] & 1)); CHECK(s_confirms == 0 && s_reverts == 1 && s_previews == 1); tick(0, 3); check(); present("m40-outfits"); CHECK(s_scr[0x62b8 + 2] == 12);
    int a = s_player[0x68c + 2]; CHECK(a >= kFirstAddedId); key(14); int b = s_player[0x68c + 2]; CHECK(b >= kFirstAddedId && b != a && s_lastSound == 15); key(0); CHECK(s_confirms == 1 && s_scr[0x62b8 + 2] == b && s_lastSound == 35); check(); present("m41-worn"); { int outfits = 0; for (int i = 0; i < g_modCount; i++) outfits += g_mods[i].active && g_mods[i].type == Outfit; if (outfits == 2) key(14); } CHECK(s_player[0x68c + 2] == b);      // nothing further right
    const char* shot[] = {"m42-hats", "m43-tennis", "m43b-tennis-balls", "m44-masks", "m45-glasses", "m46-badminton", "m47-volleyballs", "m48-bowling", "m49-swords", "m50-golf", "m51-goal"}; for (auto* n : shot) { key(7); CHECK(s_player[0x68c + 2] == b && s_lastSound == 14); present(n); } key(7); key(6); key(7); present("m52-again");
    // pressed and released between two looks of the page, while other controllers report nothing
    { int c = s_confirms; ItemsInput(4, 1, 0, 0); ItemsInput(4, 0, 0, 0); tick(0, 2); CHECK(s_confirms == c + 1); }
    // back: the page closes itself, the panel slides out, the game's own list comes back the next time
    key(1); CHECK(s_closes == 1 && !ItemsOpen() && ItemsVisible() && s_lastSound == 12); present("m53-leaving"); fn(s_tabs, 0xf8)(s_tabs, nullptr); for (int i = 0; i < 12; i++) present(); CHECK(!ItemsVisible()); openPage("L_BtnHead"); CHECK(!ItemsVisible() && (s_window[0x58] & 1) && (s_btn[0x58] & 1)); check();
    // the cursor starts on the outfit that is worn; handheld size; a page that disappears without a word
    W = 1280; openPage("L_BtnCustom"); tick(0, 2); CHECK(s_player[0x68c + 2] == b); present("m54-handheld"); for (int i = 0; i < 90; i++) present(); CHECK(!ItemsVisible()); W = 1920;
    // an added hat on a Mii: the first press puts it on, the second takes it off, and the game's own "confirm" is never asked
    { int l = -1; for (int i = 0; i < g_modCount; i++) if (g_mods[i].active && g_mods[i].type == Piece && g_mods[i].part == 4) l = i; if (l >= 0) { u8 num = g_mods[l].number; s_scr[0x62b8 + 1] = s_player[0x68c + 1] = 7; openPage("L_BtnCustom"); tick(0, 2); key(7); CHECK(s_player[0x68c + 4] == num && s_scr[0x62b8 + 4] == 0); int c = s_confirms; present("m59-hat"); key(0);
        CHECK(s_confirms == c && s_scr[0x62b8 + 4] == num && s_lastSound == 35); present("m60-hat-worn"); key(7); key(7); key(7); CHECK(s_player[0x68c + 4] == num && s_player[0x68c + 7]); key(0); CHECK(s_scr[0x62b8 + 7] == s_player[0x68c + 7]); present("m61-mask"); key(0); CHECK(!s_scr[0x62b8 + 7] && !s_player[0x68c + 7] && s_lastSound == 12); key(6); key(6); key(6); key(0); CHECK(!s_scr[0x62b8 + 4]); check(); key(6); key(1); tick(); for (int i = 0; i < 12; i++) present(); s_scr[0x62b8 + 1] = s_player[0x68c + 1] = 1; s_editPage[0x16d] = 0; } }
    // many items, long names, items of the other kinds
    int real = g_modCount; static Mod keep[kMaxMods]; memcpy(keep, g_mods, sizeof keep); int own = 0, hats = 0; for (int i = 0; i < g_modCount; i++) if (g_mods[i].type == Piece) { hats |= g_mods[i].part == 4; g_mods[i].active = false; } while (g_mods[own].type != Outfit) own++;
    for (int i = 0; i < 20; i++) { Mod& m = g_mods[g_modCount++]; m = keep[own]; m.number = 200 + i; if (i == 11) strcpy(m.name, "An outfit with a very long name for the test"); if (i > 17) { m.type = Files; m.number = 0; m.tab = 1; m.part = 4; m.stock = i; strcpy(m.name, i == 18 ? "Owned Hat" : "Locked Hat"); } } s_owned[4][18] = 1;
    openPage("L_BtnCustom"); tick(0, 40); for (int i = 0; i < 3; i++) key(15); present("m55-many"); key(12); key(13); present("m56-many-up"); CHECK(s_scr[0x62b8 + 2] == b);
    { int before = s_confirms; key(7); CHECK(s_player[0x68c + 4] == 18); present("m57-hats"); key(0); CHECK(s_confirms == before + 1 && s_scr[0x62b8 + 4] == 18); key(14); CHECK(s_player[0x68c + 4] == 18); key(0); CHECK(s_confirms == before + 1 && s_lastSound == 4); s_scr[0x62b8 + 1] = 7; key(12); key(0); CHECK(s_confirms == before + 1 + GearFits(4, 18)); s_scr[0x62b8 + 1] = 1; }      // a Mii only with a headwear mod
    At<u32>(0x370e270) = 2; key(6); present("m58-online"); key(0); At<u32>(0x370e270) = 0; check(); memcpy(g_mods, keep, sizeof keep); g_modCount = real; s_editPage[0x16d] = 0xff; tick(); CHECK(!ItemsOpen()); for (int i = 0; i < 12; i++) present(); CHECK(!ItemsVisible()); Mod m{}; m.tab = -1; CHECK(ItemKind("mask", m) && m.tab == 4 && m.part == 7 && !ItemKind("sock", m));
    printf("Custom Items: at most %d parts on a frame\n", most); CHECK(s_calls[0] == 5 + hats && s_calls[1] == 5 + hats && s_calls[2] == 1);
}
