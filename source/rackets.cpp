// Added tennis rackets. The game knows 15 rackets and keeps the number of a stock one in the save; ELSA only changes which model file is loaded
// when the player of a match is made. A racket mod can bring a second model, which goes into the other hand.
#include "elsa.hpp"
struct Racket { Mod* mod; char path[2][140]; };                          // [0] racket, [1] other hand, empty = none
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
    u8* info = SetupInfo(actor); if (!info || *(s32*)(info + 8) < 0) return nullptr;      // -1: played by the computer
    bool guest; u32 id; return RacketPlayer(*(s32*)(info + 0xc), guest, id) ? RacketOf(guest, id) : nullptr;
}
static s32 (*s_subModels)(SubModels*);
static s32 My_SubModels(SubModels* a) {
    s32 n = s_subModels(a); if (g_ready && !Online()) if (const char* who = *(const char**)(a->actor + 0x18)) n = BallModels(who, a->fmdb, a->bone, n, a->room);
    if (n != 1 || !g_ready || a->room < 2 || Online()) return n;
    const char* name = *(const char**)(a->actor + 0x18); if (!name || !StrEq(name, "TennisPlayer")) return n;
    Racket* r = RacketOf(a->actor); if (!r) return n;
    a->fmdb[0] = r->path[0]; if (!r->path[1][0]) return n;
    a->fmdb[1] = r->path[1]; a->bone[1] = "ItemPoint_L"; return 2;         // the hand is set again below
}
// The game hangs every extra model on the racket hand, at the start and when the strong hand changes.
struct Unit { u8 b[0x18]; s32 count, pad; void*** entry; }; struct Bone { s16 model, bone; };
template <class F> static F Virtual(void* o, u32 at) { return *(F*)(*(u8**)o + at); }
static void OtherHand(u8* draw, bool attach) {
    u8* player = *(u8**)(draw + 0x308); void** parts = player ? *(void***)(player + 0x200) : nullptr; if (!parts || !parts[1]) return;
    Unit* u = Virtual<Unit* (*)(void*)>(parts[1], 0xc8)(parts[1]); if (!u || u->count < 3) return;
    void *racket = *u->entry[1], *other = *u->entry[2]; if (!racket || !other) return;
    const char* name = Virtual<const char* (*)(void*)>(other, 0x28)(other); bool ours = false; if (!name) return;
    for (int i = 0; i < s_racketCount; i++) ours |= s_rackets[i].path[1][0] && StrEq(s_rackets[i].mod->racket[1], name);
    if (!ours) return;
    if (attach) {
        const char* hand = *(s32*)(player + 0x688) == 1 ? "ItemPoint_R" : "ItemPoint_L";
        for (s16 i = 0; i < u->count; i++) { s32 b = Virtual<s32 (*)(void*, const char**)>(*u->entry[i], 0x40)(*u->entry[i], &hand); if (b == -1) continue; Bone at{i, s16(b)}; ((bool (*)(Unit*, void*, Bone*, bool))(g_main + 0x2019af8))(u, other, &at, true); break; }
    }
    bool show = **(u32**)((u8*)racket + 0x110) & 1;                         // seen exactly when the racket is seen
    s32 n = Virtual<s32 (*)(void*)>(other, 0xc8)(other); for (s32 i = 0; i < n; i++) Virtual<void (*)(void*, s32, bool)>(other, 0x1c8)(other, i, show);
}
static void (*s_start)(u8*); static void (*s_update)(u8*);
static void My_Start(u8* draw) { s_start(draw); if (s_racketCount) OtherHand(draw, true); }
static void My_Update(u8* draw) { u8 was = draw[0x451]; s_update(draw); if (s_racketCount) OtherHand(draw, was != draw[0x451]); }
void HookRackets() {
    s_subModels = At<decltype(s_subModels)>(0x362f8e8); At<decltype(s_subModels)>(0x362f8e8) = My_SubModels;
    s_start = At<decltype(s_start)>(0x3541cc8); At<decltype(s_start)>(0x3541cc8) = My_Start; s_update = At<decltype(s_update)>(0x3541ce0); At<decltype(s_update)>(0x3541ce0) = My_Update;
}
