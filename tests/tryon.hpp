// Trying a piece on is not wearing it: state.ini only changes when the editor confirms a look or closes. s_ed stands in for the game's editor (*0x36a7590).
#pragma once
static void TestTryOn() {
    static u8 s_ed[0x9000]; void* before = At<void*>(0x36a7590); At<void*>(0x36a7590) = s_ed; memset(s_ed, 0, sizeof s_ed); s32 user[2] = {0, 6}; u8* u = s_mgr + 0x78 + 6 * 0x118 + 0x80; u8 e[0x74];
    const Mod *outfit = nullptr, *piece[2] = {}; for (int i = 0; i < g_modCount; i++) { const Mod& m = g_mods[i]; if (!m.active || !m.number) continue; if (m.type == Outfit && !outfit) outfit = &m; if (m.type == Piece) piece[m.part == 7] = &m; } if (!outfit) return;
    auto store = [&](u8 clothes, u8 cap = 0, u8 glasses = 0, u8 mouth = 0) { memset(e, 0, sizeof e); e[1] = 7; e[2] = clothes; e[4] = cap; e[6] = glasses; e[7] = mouth; memset(e + 0x18, 0x21, 0x5c); hk_SaveProfile(s_mgr, e, user); CHECK(u[2] == clothes && u[4] == cap && u[6] == glasses && u[7] == mouth); };
    auto confirm = [&] { memcpy(s_ed + 0x62b8, e, 0x74); SettleWear(); }; auto open = [&] { memcpy(s_ed + 0x62b8, e, 0x74); s_ed[0x90] = 1; }; auto close = [&] { s_ed[0x90] = 0; SettleWear(); };
    auto line = [&](const char* key) { RunWorker(); std::istringstream f(All(SdDir + "/elsa/state.ini")); string l, k = string(key) + " user 6 = "; if (!*key) k = "user 6 = "; while (std::getline(f, l)) if (l.rfind(k, 0) == 0) { if (!l.empty() && l.back() == '\r') l.pop_back(); return l.substr(k.size()); } return string("-"); };
    string worn = string("5 ") + outfit->id;
    store(5); CHECK(line("") == "5"); open();                             // outside the editor a look counts at once
    store(outfit->number); CHECK(line("") == "5"); store(5); CHECK(line("") == "5");      // tried on, and back
    store(33); store(outfit->number); CHECK(line("") == "5"); confirm(); CHECK(line("") == worn && s_saved[0][6] == 5);      // confirmed: the save keeps the stock outfit that was worn, not one that was only tried on
    store(33); CHECK(line("") == worn); store(outfit->number); CHECK(line("") == worn && s_saved[0][6] == 5);      // a stock outfit tried on over the added one
    store(5); CHECK(line("") == worn); close(); CHECK(line("") == "5");   // "cancel": the game stores the old look without a confirm and closes the editor
    for (int k = 0; k < 2; k++) if (piece[k]) { const char* key = k ? "mask" : "hat"; u8 n = piece[k]->number; open(); store(5, k ? 0 : n, 0, k ? n : 0); CHECK(line(key) == "-"); confirm(); CHECK(line(key) == piece[k]->id); store(5); CHECK(line(key) == piece[k]->id); close(); CHECK(line(key) == "-"); }
    if (GearFits(6, 1)) { open(); store(5, 0, 1); CHECK(line("gear") == "-"); confirm(); CHECK(line("gear") == "0 0 1 0 0"); store(5); CHECK(line("gear") == "0 0 1 0 0"); close(); CHECK(line("gear") == "-"); }
    At<void*>(0x36a7590) = before; printf("trying on: checked with an outfit%s%s%s\n", piece[0] ? ", a hat" : "", piece[1] ? ", a mask" : "", GearFits(6, 1) ? ", stock glasses" : "");
}
