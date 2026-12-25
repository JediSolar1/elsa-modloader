// Map Selector against a stand-in for the Match Settings page: the panes, the row, the fader and the scene start.
#pragma once
struct FakePane { void** table; u8 rest[0x1a8]; u8* b() { return (u8*)this; } f32& f(u32 o) { return *(f32*)(b() + o); } char16_t* text() { return *(char16_t**)(b() + 0xd8); } };
static std::map<string, FakePane*> s_panes; static u8 s_fakePage[0x300], s_fakeGroup[0x80], s_fakeButton[0x40], s_fakeCourt[0x400]; static void* s_paneTable[0x40]; static void* s_pageTable[0x90];
static int s_backs, s_started, s_sounds; static string s_startScene;
static void FakeAlloc(FakePane* p, void*, u32 n) { *(char16_t**)(p->b() + 0xd8) = (char16_t*)calloc(n + 1, 2); *(u16*)(p->b() + 0x110) = n + 1; }
static int FakeText(FakePane* p, const char16_t* t, u32, u32 n) { u32 room = *(u16*)(p->b() + 0x110) - 1; if (n > room) n = room; memcpy(p->text(), t, n * 2); p->text()[n] = 0; *(u16*)(p->b() + 0x112) = n; return n; }
static void FakePaneAdd(const char* path, f32 x, f32 y, f32 w, f32 h, bool vis, const char16_t* text = nullptr) { auto* p = (FakePane*)calloc(1, sizeof(FakePane)); p->table = s_paneTable; p->f(0x30) = x; p->f(0x34) = y; p->f(0x48) = p->f(0x4c) = 1; p->f(0x50) = w; p->f(0x54) = h; p->b()[0x58] = vis; if (text) { FakeAlloc(p, nullptr, 13); FakeText(p, text, 0, (u32)std::u16string(text).size()); } s_panes[path] = p; }
static u8* FakeFind(void*, const char* const* path) { auto i = s_panes.find(*path); return i == s_panes.end() ? nullptr : i->second->b(); }
static bool FakeYes(void*) { return true; } static void FakeSound(void*, void*, const char*) { s_sounds++; }
static void FakeOpen(u8*) {} static void FakeUpdate(u8*, f32) { s_backs++; } static void FakePress(u8*, u8*) {} static void FakeStart() { s_started++; s_startScene = At<const char*>(0x3533ef8 + 8 * (s_started % 3)); } static void FakeCourtInit(u8* c, void* with) { CHECK(with == s_fakeGroup); *(s32*)(c + 0x38c) = 0; }
static int s_ends; static u8 s_fakeNode[0x57a8]; static void FakeSettingsEnd(u8*) { s_ends++; }
static void PutFakePage() {                                              // before ElsaModuleInit, which takes these over
    At<void*>(0x3580460) = (void*)FakeOpen; At<void*>(0x35805b8) = (void*)FakeUpdate; At<void*>(0x3580328) = (void*)FakePress; At<void*>(0x3532058) = (void*)FakeStart; At<void*>(0x352f580) = (void*)FakeSettingsEnd; At<void*>(0x35412d8) = (void*)FakeCourtInit;
}
static u8* Snapshot() { size_t n = 0; auto* s = (u8*)calloc(s_panes.size(), 0x120); for (auto& [k, p] : s_panes) memcpy(s + 0x120 * n++, p->b(), 0x120); return s; }
extern "C" __declspec(dllimport) int __stdcall VirtualProtect(void*, size_t, unsigned long, unsigned long*);
static void TestCourts(const string& out) {
    { unsigned long old; u8* code = g_main + 0x1b38884; CHECK(VirtualProtect(code, 1, 0x40, &old)); *code = 0xc3; }      // UIPage_ResetButtons does nothing here
    auto open = At<void (*)(u8*)>(0x3580460); auto update = At<void (*)(u8*, f32)>(0x35805b8); auto press = At<void (*)(u8*, u8*)>(0x3580328); auto start = At<void (*)()>(0x3532058); auto init = At<void (*)(u8*, void*)>(0x35412d8);
    for (int i = 0; i < 0x90; i++) s_pageTable[i] = nullptr; s_pageTable[0x3a8 / 8] = (void*)FakeFind; s_pageTable[0x408 / 8] = (void*)FakeYes; s_pageTable[0x288 / 8] = (void*)FakeSound; s_paneTable[0x130 / 8] = (void*)FakeText;
    for (auto [n, y, vis] : {std::tuple{"L_TnsTeam", 135.f, true}, {"L_TnsCPULevel", -80.f, true}, {"L_TnsGame", -200.f, true}, {"L_BwlCPU", -70.f, false}}) { string r = n; FakePaneAdd(n, 0, y, 1600, 130, vis); if (r == "L_TnsTeam") { FakePaneAdd("L_TnsTeam/N_null_04", 200, 0, 30, 40, true); continue; } for (auto [k, ky, h] : {std::tuple{"/P_Bg", 0.f, 130.f}, {"/P_BgSelect", -61.f, 8.f}, {"/W_BtnLine", 61.f, 100.f}, {"/P_Line", -64.f, 2.f}}) FakePaneAdd(_strdup((r + k).c_str()), k[1] == 'W' ? 230.f : 0.f, ky, 1600, h, true); }
    for (auto* n : {"P_ArwL", "P_ArwR", "L_ArwL", "L_ArwR", "L_Choice00", "L_Choice01", "L_Choice02"}) FakePaneAdd(_strdup((string("L_BwlCPU/") + n).c_str()), 100, 0, 330, 100, true);
    for (auto* n : {"W_BtnBaseSelect", "W_BtnPtnSelect", "W_BtnBase", "W_BtnPtn"}) FakePaneAdd(_strdup((string("L_BwlCPU/L_Choice01/") + n).c_str()), 0, 0, 330, 100, true);
    FakePaneAdd("L_BwlCPU/T_ListTitle", -760, 0, 359, 52, true, u"CPU Inclusion"); FakePaneAdd("L_BwlCPU/L_Choice01/T_Text", 0, 0, 300, 52, true, u"With CPU"); FakePaneAdd("L_BwlCPU/L_Choice01/T_TextOff", 0, 0, 300, 52, true, u"With CPU");
    *(void***)s_fakePage = s_pageTable; *(u8**)(s_fakePage + 0x1f0) = s_fakeGroup; s_fakePage[0x16e] = 2; *(u8**)(s_fakeGroup + 0x38) = s_fakeButton; s_fakeGroup[9] = 1; *(s32*)(s_fakeGroup + 0x50) = 0; *(const char**)(s_fakeButton + 0x18) = "L_BwlCPU";
    static u32 pad[64]; static u32* in[1] = {pad}; At<void*>(0x36f2248) = in; u32& layout = *(u32*)(s_fakePage + 0x1b4);
    auto name = [&] { string s; for (const char16_t* t = s_panes["L_BwlCPU/L_Choice01/T_Text"]->text(); *t; t++) s += (char)*t; return s; }; auto shown = [&] { return (s_panes["L_BwlCPU"]->b()[0x58] & 1) != 0; };
    auto hit = [&](u32 b) { pad[2] = b; update(s_fakePage, 1); pad[2] = 0; }; int n = CourtCount(); printf("courts %d\n", n); CHECK(n == 9);
    // bowling, and tennis in a friend room, stay as they are
    u8* stock = Snapshot(); layout = 7; open(s_fakePage); update(s_fakePage, 1); CHECK(!memcmp(stock, Snapshot(), s_panes.size() * 0x120)); layout = 4; At<u32>(0x370e270) = 2; open(s_fakePage); CHECK(!shown()); At<u32>(0x370e270) = 3; open(s_fakePage); CHECK(!shown()); At<u32>(0x370e270) = 0;
    // the row
    open(s_fakePage); update(s_fakePage, 1); CHECK(shown() && name() == "Random" && s_panes["L_BwlCPU"]->f(0x34) == -268 && s_fakeGroup[9] == 0); hit(0x8800000); CHECK(name() == "Random"); s_fakeGroup[0x4c] = 1;
    hit(0x8800000); CHECK(name() == "Hard"); hit(0x8800000); CHECK(name() == "Clay"); hit(0x4400000); hit(0x4400000); CHECK(name() == "Random" && s_sounds == 4); string longest; for (int i = 0; i < n; i++) { hit(0x8800000); if (name().size() > longest.size()) longest = name(); } CHECK(longest == "A very lon..."); printf("longest name in the row: %s\n", longest.c_str());
    // which court the match gets
    auto play = [&] { start(); init(s_fakeCourt, s_fakeGroup); return s_startScene + " " + std::to_string(*(s32*)(s_fakeCourt + 0x38c)); }; hit(0x8800000); CHECK(play() == "Scene/RegularTennis 0"); hit(0x8800000); CHECK(play() == "Scene/RegularTennis01 0" && play() == "Scene/RegularTennis01 0"); hit(0x8800000); CHECK(play() == "Scene/RegularTennis02 0"); hit(0x8800000); CHECK(play() == "Scene/TestCourtA 2");
    At<u32>(0x370e270) = 1; std::map<string, int> online; for (int i = 0; i < 3; i++) online[play()]++; CHECK(online.size() == 3 && online.count("Scene/RegularTennis 0")); At<u32>(0x370e270) = 0; for (int i = 0; i < 4; i++) hit(0x4400000); CHECK(name() == "Random"); std::map<string, int> dice; for (int i = 0; i < 900; i++) dice[play()]++; CHECK(dice.size() == 8); for (auto& [k, c] : dice) { printf("  random: %-28s %d\n", k.c_str(), c); CHECK(c > 60); }
    // "Change Match Settings" during a match: another court needs its scene, the same court does not
    { unsigned long old; u8* code = g_main + 0x261ad4c; CHECK(VirtualProtect(code, 1, 0x40, &old)); *code = 0xc3; auto end = At<void (*)(u8*)>(0x352f580); int& step = *(s32*)(s_fakeNode + 0x40); int& sport = *(s32*)(s_fakeNode + 0x110); step = 16; sport = 5; s_fakeNode[0x576c] = 1;
      int ends = 0; auto loads = [&] { int was = s_started; end(s_fakeNode); CHECK(s_ends == ++ends); return s_started - was; };
      hit(0x8800000); hit(0x8800000); CHECK(name() == "Clay" && play() == "Scene/RegularTennis01 0"); CHECK(loads() == 0); hit(0x8800000); CHECK(name() == "Grass");
      step = 17; CHECK(loads() == 0); step = 8; CHECK(loads() == 0); step = 16; sport = 3; CHECK(loads() == 0); sport = 5; s_fakeNode[0x576c] = 0; CHECK(loads() == 0); s_fakeNode[0x576c] = s_fakeNode[0x576d] = 1; CHECK(loads() == 0); s_fakeNode[0x576d] = 0; At<u32>(0x370e270) = 2; CHECK(loads() == 0); At<u32>(0x370e270) = 0;
      CHECK(loads() == 1 && s_startScene == "Scene/RegularTennis02"); CHECK(loads() == 0); hit(0x4400000); hit(0x8800000); CHECK(loads() == 0); for (int i = 0; i < 3; i++) hit(0x4400000); CHECK(name() == "Random"); CHECK(loads() == 1 && loads() == 0); }
    // the page: A on the row, fade, choose, back
    auto frames = [&](int k) { for (int i = 0; i < k; i++) { s_sleeps = 0; CourtStep(); MenuInput(0, 0, 0); MenuFrame(s_canvas); CHECK(!(PickBusy() && MenuLight() > 0 && MenuLight() < 256)); update(s_fakePage, 1); } }; auto key = [&](int bit) { MenuInput(1ull << bit, 0, 0); MenuFrame(s_canvas); MenuInput(0, 0, 0); MenuFrame(s_canvas); MenuInput(0, 0, 0); frames(3); };
    auto shot = [&](const char* f) { std::ofstream o(out + "/" + f + ".rgba", std::ios::binary); o.write((char*)s_canvas, sizeof s_canvas); };
    int backs = s_backs; hit(1); CHECK(!MenuVisible()); hit(2); CHECK(s_backs == backs); CHECK(MenuVisible() && PickerOpen()); for (int i = 0; i < 5; i++) { MenuFrame(s_canvas); CHECK(MenuLight() == 0); } frames(30); CHECK(MenuLight() == 256); shot("m20-random");
    key(14); shot("m21-hard"); key(14); shot("m22-clay"); key(14); shot("m23-grass"); for (int i = 0; i < 4; i++) key(14); shot("m24-scrolled"); key(12); key(12); key(12); key(12); key(0); frames(40); CHECK(!MenuVisible() && name() == "Grass"); CHECK(!PickBusy());
    press(s_fakePage, s_fakeButton); frames(40); CHECK(PickerOpen()); shot("m25-again"); key(12); key(1); frames(40); CHECK(!MenuVisible() && name() == "Grass"); update(s_fakePage, 1); CHECK(s_backs > backs);
    // one push is one step, also when a new frame starts while the game is still asking the controllers one after the other (seen on the console)
    { s_fakePage[0x16d] = 0; hit(1); frames(40); CHECK(PickerOpen()); extern int CourtAt(); int from = CourtAt(), many = CourtCount(); for (int cut = 0; cut < 5; cut++) for (int slow = 0; slow < 2; slow++) {
        auto series = [&](bool down, int tick) { for (int c = 0; c < 5; c++) { if (c == tick) MenuFrame(s_canvas); MenuInput(c == 1 && down ? 1ull << 14 : 0, 0, 0, c); } };
        for (int i = 0; i < 4; i++) series(false, 0); for (int i = 0; i < 6; i++) series(true, slow && i % 2 ? 9 : (cut + i * slow) % 5); for (int i = 0; i < 4; i++) series(false, cut);
        from = (from + 1) % many; if (CourtAt() != from) { printf("frame starts at controller %d, slow %d: at %d, should be at %d\n", cut, slow, CourtAt(), from); CHECK(false); from = CourtAt(); } for (int i = 0; i < 9; i++) CourtStep(), MenuFrame(s_canvas); }
      key(1); frames(40); CHECK(!MenuVisible()); }
    // closing while the big picture is still being read must wait for it
    hit(1); frames(40); MenuInput(1ull << 14, 0, 0); MenuFrame(s_canvas); MenuInput(0, 0, 0); MenuFrame(s_canvas); MenuInput(2, 0, 0); MenuFrame(s_canvas); MenuInput(0, 0, 0); MenuFrame(s_canvas); CHECK(PickBusy()); for (int i = 0; i < 10; i++) MenuFrame(s_canvas); CHECK(MenuLight() == 256); frames(40); CHECK(!MenuVisible());
    // the small picture on a screen, docked and handheld
    for (int w : {1920, 1280}) { int h = w * 9 / 16; static u32 mem[4 * 0x8000]; static ThumbLine l[kThumbLines]; for (int focus = 0; focus < 2; focus++) { s_fakeGroup[0x4c] = focus; bool fresh; int k = 0; std::vector<u32> screen(w * h, focus ? 0xff788e00u : 0xffd1d19eu); for (int i = 0; i < 12; i++) { update(s_fakePage, 1); k = CourtThumb(mem, w, h, l, fresh); } CHECK(k > 0 && !fresh); int px = 0; for (int i = 0; i < k; i++) { CHECK(l[i].at % 1024 == 0 && l[i].x > 0 && l[i].w <= 256 && l[i].y + l[i].h < h); for (int y = 0; y < l[i].h; y++, px += l[i].w) memcpy(&screen[(l[i].y + y) * w + l[i].x], mem + l[i].at / 4 + y * 256, l[i].w * 4); }
        printf("thumbnail %d: %d parts, %d pixels, first at %d %d\n", w, k, px, l[0].x, l[0].y); std::ofstream o(out + "/t" + std::to_string(w) + (focus ? "-on" : "-off") + ".raw", std::ios::binary); int x0 = w * 700 / 1920, y0 = h * 730 / 1080, cw = w * 300 / 1920, ch = h * 120 / 1080; for (int y = 0; y < ch; y++) o.write((char*)&screen[(y0 + y) * w + x0], cw * 4); } }
    // leaving the page; then bowling gets its row back
    s_fakePage[0x16d] = 0xff; update(s_fakePage, 1); bool fresh; static ThumbLine l[kThumbLines]; static u32 mem[4 * 0x8000]; CHECK(CourtThumb(mem, 1920, 1080, l, fresh) == 0); s_fakePage[0x16d] = 0; layout = 7; open(s_fakePage); CHECK(!shown() && name() == "With CPU" && s_fakeGroup[9] == 1); int at = 0; for (auto& [k, p] : s_panes) { u8* a = stock + 0x120 * at++; CHECK(!memcmp(a + 0x30, p->b() + 0x30, 0x28) && (a[0x58] & 1) == (p->b()[0x58] & 1)); }
    RunWorker(); CHECK(All(SdDir + "/elsa/state.ini").find("court = jedisolar1.map-selector/03-grass") != string::npos);
}
