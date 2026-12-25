// Match Settings with Map Selector, Super Speed and CPU Miis at once. All three take over the same two entries of the page's table, so both orders of hooking are checked.
#pragma once
static void TestTogether(const string& out, bool turned) {
    if (turned) { PutFakePage(); PutFakeSpeed(); BeforeCpus(); HookCourts(); HookCpus(); HookSpeed(); }      // the stand-ins of the game again, then the other order
    printf("order: %s\n", turned ? "CPU Miis first" : "Super Speed first"); { unsigned long old; u8* code = g_main + 0x1b38884; CHECK(VirtualProtect(code, 1, 0x40, &old)); *code = 0xc3; } Jump(0x1d26390, (void*)+[](s32) -> s32 { return s_sport; }); s_sport = 5; SpeedState("0 0 0"); CpuState("normal");
    for (auto& t : s_pageTable) t = nullptr; s_pageTable[0x3a8 / 8] = (void*)FakeFind; s_pageTable[0x408 / 8] = (void*)FakeYes; s_pageTable[0x288 / 8] = (void*)FakeSound; s_paneTable[0x130 / 8] = (void*)FakeText;
    static u8* mgr = (u8*)calloc(1, 0x9000); s_cpuMgr = mgr; At<u8*>(0x36a86b0) = mgr; At<u8*>(0x3727e40) = s_module; *(u8**)(s_module + 0x2c0) = s_dbHolder; StockCpus(); s_miis.clear(); for (int i = 0; i < 9; i++) s_miis.push_back(MakeMii(i, u"Ann")); At<void*>(0x36f20f0) = nullptr;
    memset(s_fakePage, 0, sizeof s_fakePage); *(void***)s_fakePage = s_pageTable; *(u8**)(s_fakePage + 0x1f0) = s_fakeGroup; *(u8**)(s_fakeGroup + 0x38) = s_fakeButton; s_fakePage[0x16e] = 2; *(u32*)(s_fakePage + 0x1b4) = 4; At<u32>(0x370e270) = 0; g_covered = false;
    static u32 pad[64]; static u32* in[1] = {pad}; At<void*>(0x36f2248) = in; auto open = At<void (*)(u8*)>(0x3580460); auto update = At<void (*)(u8*, f32)>(0x35805b8);
    static ThumbLine l[2][kThumbLines]; ItemsArea a[2]; bool fresh; int n[2]; auto show = [&] { g_presents++; for (int s = 0; s < 2; s++) n[s] = ChipParts(s, s_canvas, 1920, 1080, l[s], fresh, a[s]); return (n[0] ? 1 : 0) | (n[1] ? 2 : 0); };
    auto tick = [&](u32 b = 0) { pad[2] = b; update(s_fakePage, 1); pad[2] = 0; return show(); }; auto run = [&](int k) { int seen = 0; for (int i = 0; i < k; i++) { MenuInput(0, 0, 0); MenuFrame(s_canvas); seen |= tick(); } return seen; };
    auto key = [&](int bit) { MenuInput(1ull << bit, 0, 0); MenuFrame(s_canvas); MenuInput(0, 0, 0); MenuFrame(s_canvas); MenuInput(0, 0, 0); run(2); };
    open(s_fakePage); int backs = s_backs; CHECK(tick() == 3 && tick() == 3 && s_backs == backs + 2);                 // both buttons, and the game's own page runs once per frame
    CHECK(a[1].x + a[1].w < a[0].x); auto end = [&](int s) { u32 e = 0; for (int i = 0; i < n[s]; i++) { u32 v = l[s][i].at + (u32)((l[s][i].h - 1) * a[s].w + l[s][i].w) * 4; if (v > e) e = v; } return e; }; for (int i = 0; i < 9; i++) { ChipShow(0, i & 1 ? "a" : "b", false); ChipShow(1, i & 1 ? "c" : "d", true); show(); CHECK(n[0] && n[1] && l[0][0].at >= 0x80000 && end(0) <= 0x140000 && l[1][0].at >= 0x140000 && end(1) <= 0x200000); }
    auto visit = [&](u32 button, const char* f) {                        // one page opens, nothing else happens behind it, B closes it, everything is back
        backs = s_backs; CHECK(tick(button) == 0 && g_covered); for (u32 b : {8u, 0x10u, 0x18u, 1u, 2u}) CHECK(tick(b) == 0); CHECK(run(60) == 0 && MenuVisible() && MenuLight() == 256 && !PickerOpen()); for (u32 b : {8u, 0x10u, 0x18u, 1u, 2u}) CHECK(tick(b) == 0); CHECK(MenuVisible() && s_backs == backs);
        if (f) { std::ofstream o(out + "/" + f + (turned ? "-turned" : "") + ".rgba", std::ios::binary); o.write((char*)s_canvas, sizeof s_canvas); } };
    auto back = [&] { key(1); run(60); CHECK(!MenuVisible() && !g_covered && tick() == 3 && s_backs > backs); };
    for (int i = 0; i < 3; i++) { visit(8, "m95-speed"); key(14); CHECK(SpeedOptions()[0] == 1); back(); CHECK(SpeedOptions()[0] == 0); visit(0x10, "m96-cpus"); back(); }
    visit(0x18, nullptr); back();                                        // X and Y in the same frame: one page, and only one
    visit(8, nullptr); key(14); key(14); key(0); run(60); CHECK(!MenuVisible() && SpeedOptions()[0] == 2 && tick() == 3); visit(0x10, nullptr); key(14); key(0); run(60); CHECK(!MenuVisible() && tick() == 3);
    RunWorker(); string st = All(SdDir + "/elsa/state.ini"); CHECK(st.find("speed = 2 0 0") != string::npos && st.find("cpu = random") != string::npos);
    if (CourtCount()) {                                                  // the Map Selector's own page: both buttons go away and come back
        s_fakeGroup[0x4c] = 1; auto runc = [&](int k) { int seen = 0; for (int i = 0; i < k; i++) { s_sleeps = 0; CourtStep(); seen |= run(1); } return seen; }; if (s_panes.count("L_BwlCPU/L_Choice01/T_Text")) { tick(1); runc(9); CHECK(runc(60) == 0 && PickerOpen()); for (u32 b : {8u, 0x10u}) CHECK(tick(b) == 0); key(1); runc(60); CHECK(!MenuVisible() && tick() == 3); printf("with the page of the Map Selector\n"); } s_fakeGroup[0x4c] = 0;
    }
    for (u32 net : {1u, 2u, 3u}) { At<u32>(0x370e270) = net; for (int i = 0; i < 9; i++) tick(); CHECK(tick(8) == 0 && tick(0x10) == 0 && !g_covered); } At<u32>(0x370e270) = 0; *(u32*)(s_fakePage + 0x1b4) = 7; for (int i = 0; i < 9; i++) tick(); CHECK(tick(8) == 0 && tick(0x10) == 0 && !g_covered); *(u32*)(s_fakePage + 0x1b4) = 4;
    // in the match: both at work
    s_sport = 5; s_players = {{false}, {false}, {true}, {true}}; for (auto& p : s_players) p.profile = -1; At<void (*)(u8*)>(0x3542d78)(nullptr); CHECK(s_players[2].look[1] == 7 && s_players[3].look[1] == 7);
    for (auto& p : s_players) p.profile = -1, p.look[1] = 0; memset(mgr + 0x84e4, 0, 16); int person = 0; for (auto& p : s_players) { u8 info[0x120] = {}; *(s32*)(info + 8) = p.cpu ? -1 : person++; *(s32*)(info + 0xc) = -1; *(FakePlayer**)(info + 0x100) = &p; At<void (*)(u8*, u8*, u32, bool)>(0x3542d60)(nullptr, info, 0, true); }      // a new match
    CHECK(s_players[0].profile == -1 && s_players[2].look[1] == 7 && s_players[3].look[1] == 7 && s_players[2].profile != s_players[3].profile);
    *(u8**)(s_ballMgr + 0x60) = s_ballActor; *(Course**)(s_ballMgr + 0x68) = &s_course; *(void***)(s_ballActor + 0x200) = s_ballParts; *(s32*)(s_ballMgr + 0x70) = 4; *(s32*)(s_hits + 0x74) = 2; s_shotKind = 1; s_newShot = 1; At<void (*)(u8*)>(0x35409d8)(s_ballMgr); CheckFlight(1.5f, true);
    SpeedState("0 0 0"); CpuState("normal"); At<void (*)(u8*)>(0x34f7d60)(mgr);
}
