// Stock hats, head accessories, glasses, masks and monocles on Miis (docs/STOCK-ON-MIIS.md). Runs only while a mod with "type = headwear" is on.
// The game made these pieces for its own people. For every piece headwear.bin (tools/headwear.py) says how it must be turned, moved and scaled to fit
// each of the 12 Mii face shapes, and how far it moves with the height of this Mii's eyes and mouth or with its hair.
// The save never sees them: a Mii with a hat in the save would stop the game once ELSA is gone (0x846ee8, error 0x28). ELSA keeps them in state.ini.
#include "elsa.hpp"
struct Head { u32 magic, pieces, fits, zero; };
struct Piece1 { u8 category, id, flags, fit, slot, move, pad[2]; f32 m[12][12]; };      // flags: 1 hair for hats, 2 flat nose, 4 hides the Mii's own glasses. fit: 0 none. slot: 0 left 1 right 2 top (on the hair), 255 none. move: 0 nothing, 1 eyes, 2 mouth
struct Shifts { f32 eye[12][19][2], mouth[12][19][2], hair[132][2][3][3]; };           // eye and mouth: up, front. hair: up, front, side
static_assert(sizeof(Piece1) == 584 && sizeof(Shifts) == 13152);
constexpr int kPieces = 160; static u8 s_file[sizeof(Head) + sizeof(Shifts) + kPieces * (sizeof(Piece1) + 4096)]; static bool s_ready; static u8 s_find[5][kFirstAddedId];
static const Head& H() { return *(const Head*)s_file; } static const Shifts& Shift() { return *(const Shifts*)(s_file + sizeof(Head)); }
static const Piece1* All() { return (const Piece1*)(s_file + sizeof(Head) + sizeof(Shifts)); }
void LoadGear(const Mod& m) {
    if (s_ready) return; char path[200]; Line(path, sizeof path) << SD "mods/" << m.folder << "/headwear.bin"; long n = ReadAll(path, s_file, sizeof s_file); const Head& h = H();
    if (n < (long)(sizeof(Head) + sizeof(Shifts)) || h.magic != 0x31525748 || h.pieces > kPieces || h.fits > kPieces || n != (long)(sizeof(Head) + sizeof(Shifts) + h.pieces * sizeof(Piece1) + h.fits * 4096)) { Log("headwear.bin is missing or damaged: ", m.name); return; }
    for (u32 i = 0; i < h.pieces; i++) { const Piece1& p = All()[i]; if (p.category < 4 || p.category > 8 || !p.id || p.id >= kFirstAddedId || p.fit > h.fits) { Log("headwear.bin is damaged: ", m.name); return; } s_find[p.category - 4][p.id] = (u8)(i + 1); }
    s_ready = true; Log("hats, glasses and masks of the game fit Miis: ", "", h.pieces);
}
static const Piece1* Find(u32 category, u8 id) { u8 i = s_ready && category >= 4 && category <= 8 && id < kFirstAddedId ? s_find[category - 4][id] : 0; return i ? &All()[i - 1] : nullptr; }
bool GearOn() { return s_ready && !Online(); }
bool GearFits(u32 category, u8 id) { return GearOn() && Find(category, id); }
u32 GearFlags(const u8* e) { u32 f = 0; if (GearOn()) for (u32 c = 4; c <= 8; c++) if (auto* p = Find(c, e[c])) f |= p->flags; return f; }
const u8* GearFit(u32 category, u8 id) { auto* p = GearOn() ? Find(category, id) : nullptr; return p && p->fit ? s_file + sizeof(Head) + sizeof(Shifts) + H().pieces * sizeof(Piece1) + (p->fit - 1) * 4096 : nullptr; }

// ---------------------------------------------------------------- where the player characters are, noted once per frame by PlayerEquip_Update
struct Wearer { const u8* actor; u8 mii, face, hair, flip, eye, mouth; u32 when; }; static Wearer s_wearer[32]; static u32 s_lock, s_clock;
static void Take() { while (__atomic_exchange_n(&s_lock, 1, __ATOMIC_ACQUIRE)) nn::os::SleepThread({10000}); } static void Give() { __atomic_store_n(&s_lock, 0, __ATOMIC_RELEASE); }
struct LockedActor { u8* actor; u8 counted; u64 pad; };
void GearSeen(u8* equip) {
    if (!s_ready) return; LockedActor l = ((LockedActor (*)(void*))(g_main + 0x85b3e0))(equip + 0x40); if (!l.actor) return;
    const u8 *shown = equip + 0x5d8, *next = equip + 0x64c, *e = next[1] == 7 ? next : shown, *c = e + 0x18; Wearer w = {l.actor, e[1] == 7, c[0x2d], c[0x31], c[0x33], c[0x3a], c[0x49], 0};      // nn::mii::CharInfo
    if (w.face > 11) w.face = 0; if (w.hair > 131) w.hair = 0; w.flip = w.flip != 0; if (w.eye > 18) w.eye = 12; if (w.mouth > 18) w.mouth = 13;
    Take(); w.when = ++s_clock; int k = 0; for (int i = 0; i < 32; i++) { if (s_wearer[i].actor == l.actor) { k = i; break; } if (s_wearer[i].when < s_wearer[k].when) k = i; } s_wearer[k] = w; Give();
    if (l.counted) { s32* count = (s32*)(l.actor + 0x1b0); if (__atomic_load_n(count, __ATOMIC_RELAXED) > 0) __atomic_fetch_sub(count, 1, __ATOMIC_ACQ_REL); }
}
struct Locked { u8* owner; u8* player; u8 locked; }; struct Mtx { f32 m[3][4]; };
static Mtx Times(const Mtx& a, const Mtx& b) { Mtx r; for (int i = 0; i < 3; i++) for (int k = 0; k < 4; k++) r.m[i][k] = a.m[i][0] * b.m[0][k] + a.m[i][1] * b.m[1][k] + a.m[i][2] * b.m[2][k] + (k == 3 ? a.m[i][3] : 0); return r; }
extern "C" {
void orig_FollowAttach(u8* part, u8* unit);
// EquipPart_FollowAttachBone 0xbdb7a0: puts a worn piece in its place, every frame
void hk_FollowAttach(u8* part, u8* unit) {
    orig_FollowAttach(part, unit); const Piece1* p = GearOn() ? Find(part[0x3f0], part[0x3f1]) : nullptr; if (!p) return;
    Locked l = ((Locked (*)(void*, void*, u32))(g_main + 0x93d6b4))(part + 0x3d8, nullptr, 1);
    Wearer w = {}; if (l.player) { Take(); for (auto& s : s_wearer) if (s.actor == l.player) w = s; Give(); }
    u8** comps = w.mii ? *(u8***)(l.player + 0x200) : nullptr;            // only a Mii's pieces hang on the player itself (HangsOnPlayer in hats.cpp)
    if (comps && *(u32*)(l.player + 0x1f8) > 1 && comps[1]) {
        u8* theirs = (*(u8* (***)(void*))comps[1])[0xd0 / 8](comps[1]); u8* model = theirs && *(s32*)(theirs + 0x18) > 0 ? ***(u8****)(theirs + 0x20) : nullptr;
        if (model) {
            static const char* const kHead = "Head"; s32 bone = (*(s32 (***)(void*, const char* const*))model)[0x40 / 8](model, &kHead);
            if (bone >= 0) {
                alignas(16) Mtx head, fit; (*(void (***)(void*, Mtx*, s32))model)[0x78 / 8](model, &head, bone); memcpy(&fit, p->m[w.face], sizeof fit);
                const Shifts& s = Shift(); if (p->move) { const f32* d = p->move == 1 ? s.eye[w.face][w.eye] : s.mouth[w.face][w.mouth]; fit.m[0][3] += d[0]; fit.m[1][3] += d[1]; }
                if (p->slot < 3) for (int i = 0; i < 3; i++) fit.m[i][3] += s.hair[w.hair][w.flip][p->slot][i];
                *(Mtx*)(unit + 0x218) = Times(head, fit); unit[0x260] |= 1;
            }
        }
    }
    if (l.locked && l.owner) nn::os::UnlockMutex((nn::os::MutexType*)(l.owner + 0x60));
}

// ---------------------------------------------------------------- the game's own pages: Hats, Glasses and Masks are open for Miis
static bool EditsMii() { Locked l = ((Locked (*)())(g_main + 0xefd564))(); bool mii = l.player && l.player[0x68c] <= 1 && l.player[0x68d] == 7; if (l.locked && l.owner) nn::os::UnlockMutex((nn::os::MutexType*)(l.owner + 0x60)); return mii; }
void hk_SlideCount(void* list, s32 count, bool blocked) { if (blocked && GearOn() && EditsMii()) blocked = false; ((void (*)(void*, s32, bool))(g_main + 0x1c62538))(list, count, blocked); }      // from CharEditSlideList_SetCategory
bool hk_Locked(u8* screen) {                                             // "open the editor on this piece": kinds 2 to 6 are hats to monocles
    s32 kind = *(s32*)(screen + 0x8fb8); if (kind >= 2 && kind <= 6 && GearOn() && EditsMii()) return false; return ((bool (*)(u8*))(g_main + 0xefa158))(screen);
}
}
void GearTabs(u8* part) {                                                // after CharEditTabs_Enter, which made the tabs grey
    if (!GearOn() || !EditsMii()) return; u8* row = *(u8**)(part + 0x180); if (!row || !row[9]) return; u8* set = *(u8**)(row + 0x368); u8** button = set ? *(u8***)(set + 0x40) : nullptr;
    for (int i = 1; button && i < 4; i++) if (button[i]) (*(void (***)(void*, bool))button[i])[0x130 / 8](button[i], false);
}
