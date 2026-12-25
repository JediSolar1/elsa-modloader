// Added hats and masks: new pieces with their own number that also Miis can wear (docs/ADD-A-HAT.md).
// The game itself takes hats and masks away from a Mii, and it hangs a hat on the hair item, which a Mii does not have. So ELSA
//   1. hides added pieces from the game's check of a whole look,
//   2. hangs them on the player itself. Their model has a bone "Follow_Head", which the game moves with the player's head,
//   3. switches a Mii's head to its own hair for hats and its flat nose for masks. Both are part of every Mii in the system's Mii library.
//   4. moves the hair that would stick out through the piece inside it.
#include "elsa.hpp"
const Mod* AddedItem(u32 category, u8 number) {
    if (number >= kFirstAddedId) for (int i = 0; i < g_modCount; i++) { const Mod& m = g_mods[i]; if (m.active && Numbered(m) && m.number == number && m.part == category) return &m; } return nullptr;
}
// Numbers of mods stay on this console: other players get a stock outfit, no hat and no mask instead.
static void OnlyStock(u8* e) { if (e[2] >= kFirstAddedId) e[2] = 1; if (e[4] >= kFirstAddedId) e[4] = 0; if (e[7] >= kFirstAddedId) e[7] = 0; if (e[1] == 7) memset(e + 4, 0, 5); }      // a Mii in the game never has hats, glasses or masks, so nobody else may get one that does
extern "C" {
bool orig_Validate(void*, const u8*, void*); bool orig_SetLastHuman(s32, s32, s32, const void*); void orig_MovePairToFront(void*, const u8*, s32, u32);
bool hk_Validate(void* registry, const u8* equip, void* result) {
    if (Online()) OnlyStock(const_cast<u8*>(equip));      // online nobody wears an added piece. Every caller checks its own copy of the look and goes on with it, so the Mii itself stays as it is
    bool cap = AddedItem(4, equip[4]), mask = AddedItem(7, equip[7]), gear = false; if (equip[1] == 7) for (int c = 4; c <= 8; c++) gear |= GearFits(c, equip[c]);
    if (!cap && !mask && !gear) return orig_Validate(registry, equip, result);
    alignas(8) u8 e[0x74]; memcpy(e, equip, sizeof e); if (cap) e[4] = 0; if (mask) e[7] = 0; if (gear) for (int c = 4; c <= 8; c++) if (GearFits(c, e[c])) e[c] = 0; return orig_Validate(registry, e, result);      // only read during the call
}
// The look that the save remembers for the way back from a Mii or a special character: no numbers of mods there.
bool hk_SetLastHuman(s32 id, s32 category, s32 player, const void* who) { if (id >= kFirstAddedId && id < 256 && (category == 2 || category == 4 || category == 7)) id = category == 2; return orig_SetLastHuman(id, category, player, who); }
void hk_MovePairToFront(void* list, const u8* pair, s32 player, u32 member) { if (*pair < kFirstAddedId) orig_MovePairToFront(list, pair, player, member); }
// Everything that tells other consoles how a player looks goes through this function (0x8baff8): 0x100 bytes, the look is at +0x48.
void orig_SendPlayer(void*, const u8*, const void*, u32, u32);
void hk_SendPlayer(void* session, const u8* packet, const void* extra, u32 bytes, u32 flag) { alignas(8) u8 p[0x100]; memcpy(p, packet, sizeof p); OnlyStock(p + 0x48); orig_SendPlayer(session, p, extra, bytes, flag); }
bool HangsOnPlayer(const u8* equip, u32 category) { if (category < 4 || category > 8) return false; u8 n = equip[0x58 + category * 0x80 + 0x73]; if (!n) n = equip[0x64c + category]; return AddedItem(category, n) || (equip[0x64d] == 7 && GearFits(category, n)); }
}

// ---------------------------------------------------------------- hair under a hat, a hood or a mask
// Each such mod has a table fit.bin with the room inside it (tools/fit.py). While a Mii wears it, ELSA moves the points of the Mii's hair, and for a mask
// also those of nose and beard, inside that room. This only changes the picture data that the Mii library made for this one head, never the Mii itself.
// The points as they were are kept, so the hair is back to normal once the piece is taken off.
struct V3 { f32 x, y, z; }; struct Point { u16 y, z, x, w; };          // half precision numbers. The game asks the Mii library for this order: up, front, side
struct Loaded { u8* shape; u32 bytes; u32 worn; s16 kept; };            // a part of a Mii's head that the Mii library made
struct Kept { Loaded* of; u32 used; Point p[1024]; };
static Loaded s_loaded[1024]; static Kept s_kept[96]; static int s_nextLoaded; static u32 s_frame, s_hairLock; static u8 s_fit[kMaxMods][64 * 64]; static bool s_hasFit[kMaxMods];
static void Take() { while (__atomic_exchange_n(&s_hairLock, 1, __ATOMIC_ACQUIRE)) nn::os::SleepThread({10000}); } static void Give() { __atomic_store_n(&s_hairLock, 0, __ATOMIC_RELEASE); }
static f32 Wide(u16 h) { u32 e = h >> 10 & 31, m = h & 1023; f32 v = e ? 0 : m / 16777216.f; if (e) { u32 b = (e + 112) << 23 | m << 13; memcpy(&v, &b, 4); } return h >> 15 ? -v : v; }
static u16 Half(f32 v) { u16 s = v < 0 ? 0x8000 : 0; if (v < 0) v = -v; if (v < 1 / 16384.f) return s | (u16)(v * 16777216.f + .5f); u32 b; memcpy(&b, &v, 4); b += 1 << 12; return s | (u16)((b >> 13) - (112 << 10)); }
#ifdef ELSA_HOST
#include <math.h>
static f32 Root(f32 v) { return sqrtf(v); }
#else
static f32 Root(f32 v) { f32 r; asm("fsqrt %s0, %s1" : "=w"(r) : "w"(v)); return r; }
#endif
static f32 Abs(f32 v) { return v < 0 ? -v : v; }
static f32 Room(const u8* fit, V3 d) {                                  // d has length 1. The same as clamp() in tools/fit.py
    f32 s = Abs(d.x) + Abs(d.y) + Abs(d.z), x = d.x / s, z = d.z / s; if (d.y < 0) { f32 a = (1 - Abs(z)) * (x < 0 ? -1 : 1); z = (1 - Abs(x)) * (z < 0 ? -1 : 1); x = a; }
    auto at = [](f32 v, int& i) { v = v * 32 + 31.5f; if (v < 0) v = 0; if (v > 63) v = 63; i = (int)v; if (i > 62) i = 62; return v - i; }; int i, k; f32 u = at(x, i), v = at(z, k); const u8* f = fit + k * 64 + i;
    return ((f[0] * (1 - u) + f[1] * u) * (1 - v) + (f[64] * (1 - u) + f[65] * u) * v) * .002f;
}
static void Tuck(Point* out, const Point* in, int n, const u8* const* fits, int count) {
    constexpr f32 S = .71875f, CX = 0, CY = (1.430f - 1.1841f) / S, CZ = (-.025f - .0026f) / S;      // the middle of the head in the space of the Mii library: outfit = S * point + (0, 1.1841, .0026)
    for (int i = 0; i < n; i++) {
        out[i] = in[i]; V3 d = {Wide(in[i].x) - CX, Wide(in[i].y) - CY, Wide(in[i].z) - CZ}; f32 r = Root(d.x * d.x + d.y * d.y + d.z * d.z); if (!(r > .01f && r < 4)) continue; d = {d.x / r, d.y / r, d.z / r};
        f32 most = r; for (int k = 0; k < count; k++) { f32 l = Room(fits[k], d); if (l < .5f && l / S < most) most = l / S; }
        if (most < r) { out[i].x = Half(CX + d.x * most); out[i].y = Half(CY + d.y * most); out[i].z = Half(CZ + d.z * most); }
    }
}
static void Forget(Loaded& l) { if (l.kept) s_kept[l.kept - 1].of = nullptr; l = {}; }
extern "C" void hk_LoadShape(u8* shape, void* device, void* pool, u8* res, s32 kind, s32 index, const f32* axis, const V3* offset, const V3* scale, bool flip, void* work) {      // the Mii library makes a part of a head
    ((void (*)(u8*, void*, void*, u8*, s32, s32, const f32*, const V3*, const V3*, bool, void*))(g_main + 0x802060))(shape, device, pool, res, kind, index, axis, offset, scale, flip, work);
    Take(); if (kind == 1) { u8* first = shape - 0x270; for (auto& l : s_loaded) if (l.shape >= first && l.shape < first + 13 * 0x270) Forget(l); }      // the face comes first: everything known about an older head at this place is over
    else {
        for (auto& l : s_loaded) if (l.shape == shape) Forget(l);
        u64 n = *(u64*)(shape + 0x168); bool usual = Abs(axis[0] - .01f) < 1e-4f && !axis[1] && !axis[2] && !axis[3];
        if (usual && n && n <= sizeof(Kept::p) && n % 8 == 0) { Loaded& l = s_loaded[s_nextLoaded++ % 1024]; Forget(l); l = {shape, (u32)n, 0, 0}; }
    }
    Give();
}
// 1 to kMaxMods = an added piece, from there on the rooms of the game's own hats and masks in the order they are first worn
static const u8* s_stockFit[255 - kMaxMods]; static const u8* RoomOf(int f) { return f <= kMaxMods ? s_fit[f - 1] : s_stockFit[f - kMaxMods - 1]; }
static int FitOf(const Mod* m, u32 category = 0, u8 id = 0) {
    if (m) return s_hasFit[m - g_mods] ? int(m - g_mods) + 1 : 0; const u8* f = id ? GearFit(category, id) : nullptr; if (!f) return 0;
    for (int i = 0; i < 255 - kMaxMods; i++) { if (!s_stockFit[i]) s_stockFit[i] = f; if (s_stockFit[i] == f) return kMaxMods + 1 + i; } return 0;
}
static void Hair(u8* head, const Mod* clothes, const Mod* cap, const Mod* mask, const u8* shown) {
    u8* mii = *(u8**)(head + 0x308); u8* model = mii ? *(u8**)(mii + 0xd0) : nullptr; if (!model || (*(u32*)(model + 0x48b8) & 0x1b) != 0x1b) return;      // hair, hair for hats, nose, flat nose
    int c = FitOf(clothes), h = FitOf(cap, 4, shown[4]), m = FitOf(mask, 7, shown[7]); u8* first = model + 0x4c8; Take();
    for (auto& l : s_loaded) {
        if (l.shape < first || l.shape >= first + 13 * 0x270) continue; int part = int(l.shape - first) / 0x270; bool hair = part >= 2 && part <= 7; if (part == 1 || part == 12) continue;
        u32 worn = hair ? c | h << 8 | m << 16 : m << 16; if (l.kept) s_kept[l.kept - 1].used = s_frame; if (worn == l.worn) continue;
        void* at = ((void* (*)(void*))(g_main + 0x805350))(l.shape); if (!at) continue;
        if (!l.kept) { int k = 0; for (int i = 0; i < 96; i++) { if (!s_kept[i].of) { k = i; break; } if (s_frame - s_kept[i].used > s_frame - s_kept[k].used) k = i; }
            Kept& b = s_kept[k]; if (b.of) b.of->shape = nullptr, b.of->kept = 0; b.of = &l; l.kept = k + 1; b.used = s_frame; memcpy(b.p, at, l.bytes); }
        const u8* fits[3]; int n = 0; for (int i = 0; i < 24; i += 8) if (int f = worn >> i & 255) fits[n++] = RoomOf(f);
        Tuck((Point*)at, s_kept[l.kept - 1].p, l.bytes / 8, fits, n); ((void (*)(void*, u64))(g_main + 0x805360))(l.shape, l.bytes); l.worn = worn;
        if (!worn) { s_kept[l.kept - 1].of = nullptr; l.kept = 0; }
    }
    Give();
}
void LoadFits() {
    for (int i = 0; i < g_modCount; i++) if (g_mods[i].active && Numbered(g_mods[i])) {
        static u8 b[4 + 64 * 64 + 1]; char path[200]; Line(path, sizeof path) << SD "mods/" << g_mods[i].folder << "/fit.bin"; if (ReadAll(path, b, sizeof b) == 4 + 64 * 64 && !memcmp(b, "FIT1", 4)) { memcpy(s_fit[i], b + 4, 64 * 64); s_hasFit[i] = true; }
    }
}

// ---------------------------------------------------------------- PlayerEquip_Update, once per frame for every character
struct LockedActor { u8* actor; u8 counted; u64 pad; };                 // the game writes the first 16 bytes; the third word makes the compiler return it the way the game does
using Update = void (*)(u8*, void*, void*, void*); static Update s_update;
static u8* HeadModel(u8* actor) {                                       // the way the game goes to set a Mii's face (0xbdf2a8)
    u8** comps = *(u8***)(actor + 0x200); u8* comp = comps ? comps[1] : nullptr; if (!comp) return nullptr;
    u8* unit = (*(u8* (***)(void*))comp)[0xc8 / 8](comp); if (!unit || *(s32*)(unit + 0x18) < 2) return nullptr;
    u8** entry = (*(u8****)(unit + 0x20))[1]; u8* head = entry ? *entry : nullptr; if (!head) return nullptr;
    return (*(bool (***)(void*, const void*))head)[0](head, g_main + 0x367f0e0) ? head : nullptr;      // a Mii head
}
static void Mii(u8* equip, bool hat, bool flat, const Mod* clothes, const Mod* cap, const Mod* mask, const u8* shown, bool ownGlasses) {
    u8* link = equip + 0x58 + 0x80 + 0x10; if (!link[0x18]) return;
    LockedActor l = ((LockedActor (*)(void*))(g_main + 0x85b3e0))(link);
    if (!l.actor) return;
    if (u8* head = HeadModel(l.actor)) {
        s32 hair = *(s32*)(head + 0x314), nose = *(s32*)(head + 0x318), h = hat && *(s32*)(head + 0x328) >= 0, n = flat && *(s32*)(head + 0x330) >= 0;
        if (hair != 2 && (hair != h || nose != n)) ((void (*)(void*, s32, s32))(g_main + 0x275b118))(head, h, n);      // 2 = a Mii without any hair, the game never uses it
        if (s32 g = *(s32*)(head + 0x324); g >= 0) {                     // the Mii's own glasses go away under other glasses
            u32& bits = (*(u32**)(head + 0x108))[g / 32]; u32 bit = 1u << g % 32; if (!!(bits & bit) != ownGlasses) { bits ^= bit; if (auto changed = *(void (**)(void*))(head + 0x178)) changed(head + 0x100); }
        }
        Hair(head, clothes, cap, mask, shown);
    }
    if (l.counted) { s32* count = (s32*)(l.actor + 0x1b0); if (__atomic_load_n(count, __ATOMIC_RELAXED) > 0) __atomic_fetch_sub(count, 1, __ATOMIC_ACQ_REL); }
}
struct HairCall { void* const* table; u8* equip; };
static void SendHair(HairCall* c, s32 part) { ((void (*)(void*, s32))(g_main + 0xbe7548))(c->equip, part); }
static void My_Update(u8* equip, void* a, void* b, void* c) {
    u32& type = *(u32*)(equip + 0x8d0); u32 before = type; s_update(equip, a, b, c); if (!g_ready) return; s_frame++; SettleWear(); GearSeen(equip);
    const u8 *shown = equip + 0x5d8, *next = equip + 0x64c; const Mod *clothes = AddedItem(2, shown[2]), *cap = AddedItem(4, shown[4]), *mask = AddedItem(7, shown[7]); bool hood = clothes && clothes->hatHair;
    if (shown[1] == 7) { u32 f = GearFlags(shown); Mii(equip, hood || (cap && cap->hatHair) || f & 1, (mask && mask->flatNose) || f & 2, clothes, cap, mask, shown, !(f & 4)); return; }
    if (shown[0] > 1 || shown[4] || next[4]) return;                     // special characters have no hair item, and a hat asks for its own kind of hair
    // the game's own people: a raised hood asks for half of the hair, like most hats do. The game sets this back to 0 at every change of a piece
    if (u32 want = hood ? 2 : 0; type != want || before != want) {
        type = want; equip[0x8d4] = 0; static void* table[1]; table[0] = (void*)SendHair; HairCall call = {table, equip}; ((void (*)(void*, s32, void*))(g_main + 0xbe6a50))(equip, 3, &call);
    }
}

// ---------------------------------------------------------------- replays
// The game records the places of the first 24 bones of a worn hat or mask, and while it plays them back it does not move "Follow_" bones (0xbdbf00, 0xbdc144).
// "Follow_Head" of an added piece comes much later in its skeleton, so the piece stayed where it is in the resting pose: above the head of a player who bends the
// knees. Nothing hangs on the early bones of such a piece. So the place of a late Follow_ bone is recorded as that of bone 23 (22, ...) and copied back from there;
// the game mixes it between two recorded frames exactly as it does with the player's own bones. No piece of the game has a Follow_ bone that late.
constexpr int kRecorded = 24, kSpare = 4;
struct FollowBone { u8 b[0x60]; s16 model, bone; }; struct Turned { f32 m[12]; };
struct PoseFrame { Turned bone[kRecorded]; s32 count; u8 rest[0x18]; }; static_assert(sizeof(PoseFrame) == 0x49c);
struct Unit { u8 b[0x18]; s32 count, pad; u8*** entry; };
static void Replay(u8* part, Unit* unit) {
    s32 n = *(s32*)(part + 0x448); auto** follow = *(FollowBone***)(part + 0x450); auto* ring = *(PoseFrame**)(part + 0x4b8); s32 room = *(s32*)(part + 0x4c0), first = *(s32*)(part + 0x4c4), count = *(s32*)(part + 0x4c8);
    if (part[0x3f0] < 3 || !part[0x4e4] || n < 1 || n > 128 || !follow || !ring || count < 1 || room < 1) return;      // body, head and clothes have room for 128 bones
    const FollowBone* late[kSpare]; int k = 0; for (s32 i = 0; i < n && k < kSpare; i++) if (auto* f = follow[i]; f && f->bone >= kRecorded && f->model >= 0 && f->model < unit->count) late[k++] = f;
    if (!k) return; u8* replay = ((u8* (*)(u8*))(g_main + 0xbe07e8))(part); if (!replay) return;
    auto is = [&](u32 slot) { return (*(bool (***)(void*))replay)[slot / 8](replay); }; bool plays = is(0xd8); if (!plays && !is(0xd0)) return;
    PoseFrame& newest = ring[(first + count - 1) % room];
    for (int i = 0; i < k; i++) {
        u8* model = *unit->entry[late[i]->model]; if (!model) continue; s32 spare = kRecorded - 1 - i; alignas(16) Turned t; auto read = (*(void (***)(void*, Turned*, s32))model)[0x78 / 8]; auto write = (*(void (***)(void*, const Turned*, s32))model)[0x70 / 8];
        if (plays) { read(model, &t, spare); write(model, &t, late[i]->bone); } else if (newest.count == kRecorded) { read(model, &t, late[i]->bone); newest.bone[spare] = t; }
    }
}
static void (*s_pose)(u8*, Unit*);
static void My_Pose(u8* callback, Unit* unit) { s_pose(callback, unit); if (g_ready && unit && !Online()) Replay(callback - 0x40, unit); }      // the last step of a worn piece's pose, every frame
void HookHats() { s_update = At<Update>(0x34e46c8); At<Update>(0x34e46c8) = My_Update; s_pose = At<decltype(s_pose)>(0x34e4368); At<decltype(s_pose)>(0x34e4368) = My_Pose; }
