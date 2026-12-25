// Added tennis rackets. The game knows 15 rackets and keeps the number of a stock one in the save; ELSA only changes which model file is loaded
// when the player of a match is made. A racket mod can bring a second model, which goes into the other hand.
#include "elsa.hpp"
struct Racket { Mod* mod; const u8* moves; char path[2][140]; };                          // [0] racket, [1] other hand, empty = none
static Racket s_rackets[kMaxMods]; static int s_racketCount;
struct Choice { char mod[64]; }; static Choice s_choice[2][30];          // [guest][number of the profile]: empty = nothing chosen, "stock" = the game's own racket

// ---------------------------------------------------------------- who plays with what
const char* RacketChoice(bool guest, u32 id) { return id < 30 ? s_choice[guest][id].mod : ""; }
void ChooseRacket(bool guest, u32 id, const char* mod) { if (id >= 30 || StrEq(s_choice[guest][id].mod, mod)) return; Copy(s_choice[guest][id].mod, mod, 64); SaveStateSoon(); }
void RacketState(const char* who, const char* mod) { bool g = who[0] == 'g'; u32 i = Num(who + (g ? 6 : 5)); if (i < 30) Copy(s_choice[g][i].mod, mod, 64); }      // "user 3" or "guest 0"
void AddRacket(Mod& m, bool (*borrow)(const char* game, const char* own)) {
    Racket& r = s_rackets[s_racketCount]; r = {}; r.mod = &m;
    for (int i = 0; i < 2; i++) {
        const char* n = m.racket[i]; if (!n[0]) continue;
        char file[120], own[120], shader[120]; Line(file, sizeof file) << "Model/" << n << ".bfres.zs"; Line(own, sizeof own) << "Model/" << n << ".product.Nin_NX_NVN.sarc.zs"; Line(shader, sizeof shader) << "Model/" << m.shader << ".product.Nin_NX_NVN.sarc.zs";
        if (!Served(file) || !borrow(own, shader)) { Log("this racket is not complete: ", m.name); return; }      // a missing file would leave the player without any model
        Line(r.path[i], sizeof r.path[i]) << "Work/Model/Item/Tennis/" << n << "/output/" << n << ".fmdb";
    }
    if (m.moves && r.path[1][0]) r.moves = LoadMoves(m);
    s_racketCount++;
}
static Racket* RacketOf(bool guest, u32 id) {
    if (!s_racketCount) return nullptr;
    const char* want = RacketChoice(guest, id); if (!want[0]) return &s_rackets[0];      // nothing chosen yet: the first racket that is on
    for (int i = 0; i < s_racketCount; i++) if (StrEq(s_rackets[i].mod->id, want)) return &s_rackets[i];
    return nullptr;
}

// ---------------------------------------------------------------- the game's side
bool RacketPlayer(s32 at, bool& guest, u32& id) {                         // the number of a profile in the game's list: which user or guest is it
    u8* mgr = At<u8*>(0x36a86b0); if (!mgr || at < 0 || at > 100) return false; u8* p = ((u8**)(mgr + 0x8158))[at]; if (!p) return false;
    u64 user = p - (mgr + 0x78), other = p - (mgr + 0x938); guest = user >= 8 * 0x118; if (guest && other >= 30 * 0x118) return false;
    id = u32((guest ? other : user) / 0x118); return true;
}
const Mod* RacketInUse(bool guest, u32 id) { Racket* r = RacketOf(guest, id); return r ? r->mod : nullptr; }
bool RacketReady(const Mod& m) { for (int i = 0; i < s_racketCount; i++) if (s_rackets[i].mod == &m) return true; return false; }
struct SubModels { u8* actor; const char** fmdb; const char** bone; f32* scale; f32* rotation; const char** key; s32 room; };
static u8* SetupInfo(u8* actor) {                                        // the PlayerSetupInfo that the game itself reads the racket number from (0x1d140e8)
    u8** parts = *(u8***)(actor + 0x200); u8* board = parts && parts[0] ? *(u8**)(parts[0] + 0x10) : nullptr; if (!board) return nullptr;
    struct Slot { u32 hash, index; }; auto* slot = *(Slot**)(board + 0x2b8); u32 size = *(u32*)(board + 0x2c4), h = 0x739e9c1a; if (!slot || !size) return nullptr;
    for (u32 n = 0, i = h % size; n < size; n++, i = (i + 1) % size) if (slot[i].hash == h) return slot[i].index < *(u32*)(board + 0x288) ? (*(u8***)(board + 0x290))[slot[i].index] : nullptr;
    return nullptr;
}
static Racket* RacketOf(u8* actor) {
    u8* info = SetupInfo(actor); if (!info) return nullptr;                // the profile decides, not the person at +8: that is -1 for the computer, but also for the second character of one person (0x1740b30). Computer players have profiles of their own, which RacketPlayer refuses.
    bool guest; u32 id; return RacketPlayer(*(s32*)(info + 0xc), guest, id) ? RacketOf(guest, id) : nullptr;
}
static s32 (*s_subModels)(SubModels*);
static s32 My_SubModels(SubModels* a) {
    s32 n = s_subModels(a); if (g_ready && !Online()) if (const char* who = *(const char**)(a->actor + 0x18)) n = BallModels(who, a->fmdb, a->bone, n, a->room);
    if (n != 1 || !g_ready || a->room < 2 || Online()) return n;
    const char* name = *(const char**)(a->actor + 0x18); if (!name || !StrEq(name, "TennisPlayer")) return n;
    HandsStart(a->actor, nullptr, nullptr);                                // this place in memory may have been another player before
    Racket* r = RacketOf(a->actor); if (!r) return n;
    a->fmdb[0] = r->path[0]; if (!r->path[1][0]) return n;
    a->fmdb[1] = r->path[1]; a->bone[1] = "ItemPoint_L"; return 2;         // the hand is set again below
}
// The game hangs every extra model on the racket hand, at the start and when the strong hand changes.
static const char* const kDown[] = {"zkl_Root", "zpine_1", "zpine_2"};     // bones of a packed racket below the first one, down to the one with the shape (racket.py)
struct Unit { u8 b[0x18]; s32 count, pad; void*** entry; }; struct Bone { s16 model, bone; };
template <class F> static F Virtual(void* o, u32 at) { return *(F*)(*(u8**)o + at); }
static void OtherHand(u8* draw, bool attach, bool start = false) {
    u8* player = *(u8**)(draw + 0x308); if (start && player) HandsStart(player, nullptr, nullptr); void** parts = player ? *(void***)(player + 0x200) : nullptr; if (!parts || !parts[1]) return;
    Unit* u = Virtual<Unit* (*)(void*)>(parts[1], 0xc8)(parts[1]); if (!u || u->count < 3) return;
    void *racket = *u->entry[1], *other = *u->entry[2]; if (!racket || !other) return;
    const char* name = Virtual<const char* (*)(void*)>(other, 0x28)(other); const Racket* ours = nullptr; if (!name) return;
    for (int i = 0; i < s_racketCount; i++) if (s_rackets[i].path[1][0] && StrEq(s_rackets[i].mod->racket[1], name)) ours = &s_rackets[i];
    if (!ours) return; if (start && ours->moves) HandsStart(player, *u->entry[0], ours->moves);
    if (attach) {
        const char* hand = *(s32*)(player + 0x688) == 1 ? "ItemPoint_R" : "ItemPoint_L";
        for (s16 i = 0; i < u->count; i++) { s32 b = Virtual<s32 (*)(void*, const char**)>(*u->entry[i], 0x40)(*u->entry[i], &hand); if (b == -1) continue; Bone at{i, s16(b)}; ((bool (*)(Unit*, void*, Bone*, bool))(g_main + 0x2019af8))(u, other, &at, true); break; }
    }
    bool show = **(u32**)((u8*)racket + 0x110) & 1;                         // seen exactly when the racket is seen
    s32 n = Virtual<s32 (*)(void*)>(other, 0xc8)(other); for (s32 i = 0; i < n; i++) Virtual<void (*)(void*, s32, bool)>(other, 0x1c8)(other, i, show);
}
static void (*s_start)(u8*); static void (*s_update)(u8*);
static void My_Start(u8* draw) { s_start(draw); if (s_racketCount) OtherHand(draw, true, true); }
static void My_Update(u8* draw) { u8 was = draw[0x451]; s_update(draw); if (s_racketCount) OtherHand(draw, was != draw[0x451]); }
// In a replay the game puts the recorded place on the first bone of the racket only. The shape of our models hangs further down the skeleton, and nobody
// records the other hand, so both would stay in the pose of the live player.
struct Place { f32 m[12]; };                                             // 3 rows of 4
static Place operator*(const Place& a, const Place& b) {
    Place r; for (int i = 0; i < 3; i++) for (int k = 0; k < 4; k++) r.m[i * 4 + k] = a.m[i * 4] * b.m[k] + a.m[i * 4 + 1] * b.m[4 + k] + a.m[i * 4 + 2] * b.m[8 + k] + (k == 3 ? a.m[i * 4 + 3] : 0); return r;
}
static s32 BoneOf(void* model, const char* name) { return Virtual<s32 (*)(void*, const char**)>(model, 0x40)(model, &name); }
static Place LocalOf(void* model, s32 bone) { Place p; f32 scale[3]; Virtual<void (*)(void*, Place*, f32*, s32)>(model, 0x68)(model, &p, scale, bone); return p; }
static Place WorldOf(void* model, s32 bone) { Place p; Virtual<void (*)(void*, Place*, s32)>(model, 0x78)(model, &p, bone); return p; }
static void PutBones(void* model, Place p, bool first) {                 // p: the first bone; the others down to the one with the shape follow
    auto put = [&](s32 b) { Virtual<void (*)(void*, const Place*, s32)>(model, 0x70)(model, &p, b); }; if (first) put(0);
    for (const char* n : kDown) { s32 b = BoneOf(model, n); if (b < 0) return; p = p * LocalOf(model, b); put(b); }
}
static bool Ours(void* model, int hand) { const char* n = model ? Virtual<const char* (*)(void*)>(model, 0x28)(model) : nullptr; if (n) for (int i = 0; i < s_racketCount; i++) if (s_rackets[i].path[hand][0] && StrEq(s_rackets[i].mod->racket[hand], n)) return true; return false; }
static void (*s_replay)(u8*);
static void My_Replay(u8* part) {
    s_replay(part); u8* player = *(u8**)(part + 0x180); if (!s_racketCount || !player || *(s32*)(part + 0x1f0) < 1 || Online()) return;
    void** parts = *(void***)(player + 0x200); if (!parts || !parts[1]) return; Unit* u = Virtual<Unit* (*)(void*)>(parts[1], 0xc8)(parts[1]); if (!u || u->count < 2) return;
    if (void* racket = *u->entry[1]; Ours(racket, 0)) PutBones(racket, WorldOf(racket, 0), false);
    void* other = u->count > 2 ? *u->entry[2] : nullptr; if (!Ours(other, 1)) return;
    void* body = *u->entry[0]; s32 hand = BoneOf(body, *(s32*)(player + 0x688) == 1 ? "ItemPoint_R" : "ItemPoint_L"); if (hand >= 0) PutBones(other, WorldOf(body, hand) * LocalOf(other, 0), true);
}
void HookRackets() {
    s_replay = At<decltype(s_replay)>(0x3542710); At<decltype(s_replay)>(0x3542710) = My_Replay;      // TennisPlayerReplay, slot 0x188
    s_subModels = At<decltype(s_subModels)>(0x362f8e8); At<decltype(s_subModels)>(0x362f8e8) = My_SubModels;
    s_start = At<decltype(s_start)>(0x3541cc8); At<decltype(s_start)>(0x3541cc8) = My_Start; s_update = At<decltype(s_update)>(0x3541ce0); At<decltype(s_update)>(0x3541ce0) = My_Update;
}
