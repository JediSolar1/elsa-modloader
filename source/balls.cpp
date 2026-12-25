// Added tennis balls. A match has one ball for everybody. ELSA hangs the models of all ball mods on it when the match is loaded, and shows the one
// that belongs to the player who serves, until somebody else serves. The normal ball only gets invisible: path, size for the game, shadow and trail stay.
#include "elsa.hpp"
#include "fire.hpp"
constexpr int kMaxBalls = 8; constexpr f32 kRadius = .11f;               // the size of the normal ball that one sees, in metres
struct Ball { Mod* mod; char path[140]; bool looked; s16 bone[fire::kBones]; };      // bone[0] = the ball, then flames and sparks; -1 = not in this model
static Ball s_balls[kMaxBalls]; static int s_ballCount; struct Choice { char mod[64]; }; static Choice s_choice[2][30];      // as for rackets

// ---------------------------------------------------------------- who plays with what
const char* BallChoice(bool guest, u32 id) { return id < 30 ? s_choice[guest][id].mod : ""; }
void ChooseBall(bool guest, u32 id, const char* mod) { if (id >= 30 || StrEq(s_choice[guest][id].mod, mod)) return; Copy(s_choice[guest][id].mod, mod, 64); SaveStateSoon(); }
void BallState(const char* who, const char* mod) { bool g = who[0] == 'g'; u32 i = Num(who + (g ? 6 : 5)); if (i < 30) Copy(s_choice[g][i].mod, mod, 64); }
void AddBall(Mod& m, bool (*borrow)(const char* game, const char* own)) {
    if (s_ballCount == kMaxBalls) { Log("too many tennis balls are on, this one is left out: ", m.name); return; }
    const char* n = m.ball; char file[120], own[120], shader[120]; Line(file, sizeof file) << "Model/" << n << ".bfres.zs"; Line(own, sizeof own) << "Model/" << n << ".product.Nin_NX_NVN.sarc.zs"; Line(shader, sizeof shader) << "Model/" << m.shader << ".product.Nin_NX_NVN.sarc.zs";
    if (!Served(file) || !borrow(own, shader)) { Log("this tennis ball is not complete: ", m.name); return; }      // a missing file would leave the match without a ball
    Ball& b = s_balls[s_ballCount++]; b = {}; b.mod = &m; Line(b.path, sizeof b.path) << "Work/Model/Item/Tennis/" << n << "/output/" << n << ".fmdb";
}
static Ball* BallOf(bool guest, u32 id) {
    if (!s_ballCount) return nullptr;
    const char* want = BallChoice(guest, id); if (!want[0]) return &s_balls[0];      // nothing chosen yet: the first ball that is on
    for (int i = 0; i < s_ballCount; i++) if (StrEq(s_balls[i].mod->id, want)) return &s_balls[i];
    return nullptr;
}
const Mod* BallInUse(bool guest, u32 id) { Ball* b = BallOf(guest, id); return b ? b->mod : nullptr; }
bool BallReady(const Mod& m) { for (int i = 0; i < s_ballCount; i++) if (s_balls[i].mod == &m) return true; return false; }

// ---------------------------------------------------------------- the game's side
s32 BallModels(const char* actor, const char** fmdb, const char** bone, s32 have, s32 room) {      // more models for the actor that is being made; the answer is the new count
    if (!s_ballCount || !(StrEq(actor, "TennisBall") || StrEq(actor, "TennisBall01") || StrEq(actor, "TennisBall02"))) return have;      // hard court, 01 and 02 = the other courts
    for (int i = 0; i < s_ballCount && have < room; i++, have++) fmdb[have] = s_balls[i].path, bone[have] = "Root";
    return have;
}
struct Unit { u8 b[0x18]; s32 count, pad; void*** entry; };
template <class F> static F Virtual(void* o, u32 at) { return *(F*)(*(u8**)o + at); }
static Ball* ServerBall(u8* p) {                                         // the character that got the ball into the hand
    if (*(s32*)(p + 0x628) < 0) {                                        // no controller: the computer, or the second character of one person (the same profile, 0x17937d4)
        u8 *mgr = At<u8*>(0x3682088), *own = nullptr; if (!mgr) return nullptr; s32 n = *(s32*)(mgr + 0x118); u8** list = *(u8***)(mgr + 0x120); if (!list || n > 8) return nullptr;
        for (s32 i = 0; i < n; i++) if (u8* q = list[i]) if (*(s32*)(q + 0x628) >= 0 && *(s32*)(q + 0x648) == *(s32*)(p + 0x648) && *(s32*)(q + 0x63c) == *(s32*)(p + 0x63c)) own = q;
        if (!own) return nullptr; p = own;
    }
    bool guest; u32 id; return RacketPlayer(*(s32*)(p + 0x63c), guest, id) ? BallOf(guest, id) : nullptr;
}
static void Show(void* model, bool on) { s32 n = Virtual<s32 (*)(void*)>(model, 0xc8)(model); for (s32 i = 0; i < n; i++) if (Virtual<bool (*)(void*, s32)>(model, 0x1d0)(model, i) != on) Virtual<void (*)(void*, s32, bool)>(model, 0x1c8)(model, i, on); }
static bool Inverse(const fire::M& a, fire::M& o) {
    auto& m = a.m; f32 c0 = m[1][1] * m[2][2] - m[1][2] * m[2][1], c1 = m[1][2] * m[2][0] - m[1][0] * m[2][2], c2 = m[1][0] * m[2][1] - m[1][1] * m[2][0], d = m[0][0] * c0 + m[0][1] * c1 + m[0][2] * c2;
    if (!(d > 1e-9f || d < -1e-9f)) return false; d = 1 / d;
    o = {{{c0 * d, (m[0][2] * m[2][1] - m[0][1] * m[2][2]) * d, (m[0][1] * m[1][2] - m[0][2] * m[1][1]) * d, 0}, {c1 * d, (m[0][0] * m[2][2] - m[0][2] * m[2][0]) * d, (m[0][2] * m[1][0] - m[0][0] * m[1][2]) * d, 0}, {c2 * d, (m[0][1] * m[2][0] - m[0][0] * m[2][1]) * d, (m[0][0] * m[1][1] - m[0][1] * m[1][0]) * d, 0}}};
    for (int r = 0; r < 3; r++) o.m[r][3] = -(o.m[r][0] * m[0][3] + o.m[r][1] * m[1][3] + o.m[r][2] * m[2][3]); return true;
}
static void LookUp(Ball& b, void* model) {                               // "co" = the ball, "fa0".."fn3" = flames, "ea".."el" = sparks
    b.looked = true; char t[4] = {}; const char* n = t; auto find = [&] { return (s16)Virtual<s32 (*)(void*, const char**)>(model, 0x40)(model, &n); };
    t[0] = 'c'; t[1] = 'o'; b.bone[0] = find(); if (b.bone[0] < 0) b.bone[0] = 0; int k = 1;
    for (int i = 0; i < fire::kFlames; i++) for (int j = 0; j < fire::kJoints; j++) { t[0] = 'f'; t[1] = 'a' + i; t[2] = '0' + j; b.bone[k++] = find(); }
    t[2] = 0; for (int i = 0; i < fire::kSparks; i++) { t[0] = 'e'; t[1] = 'a' + i; b.bone[k++] = find(); }
}
static u8* s_actor; static Ball* s_now; static fire::State s_fire;
static void Draw(u8* actor) {
    void** parts = *(void***)(actor + 0x200); if (!parts || !parts[1]) return; Unit* u = Virtual<Unit* (*)(void*)>(parts[1], 0xc8)(parts[1]); if (!u || u->count < 2) return;
    if (actor != s_actor) { s_actor = actor; s_now = nullptr; s_fire = {}; }
    u8* mgr = At<u8*>(0x36eb508); if (mgr && *(u8**)(mgr + 0x60) == actor) if (u8* p = *(u8**)(mgr + 0x78)) s_now = ServerBall(p);      // only set from the wait before the toss to the serve, and only for the server
    void *stock = *u->entry[0], *mine = nullptr; if (!stock) return;
    for (s32 i = 1; i < u->count; i++) { void* m = *u->entry[i]; const char* n = m ? Virtual<const char* (*)(void*)>(m, 0x28)(m) : nullptr; if (!n) continue;
        for (int k = 0; k < s_ballCount; k++) if (StrEq(s_balls[k].mod->ball, n)) { bool on = &s_balls[k] == s_now; if (on) mine = m; else Show(m, false); } }
    Show(stock, !mine); if (!mine) return; Show(mine, true); Ball& b = *s_now; if (!b.looked) LookUp(b, mine);
    const char* root = "Root"; s32 at = Virtual<s32 (*)(void*, const char**)>(stock, 0x40)(stock, &root); if (at < 0) return;
    fire::M world, back; Virtual<void (*)(void*, fire::M*, s32)>(stock, 0x78)(stock, &world, at); if (!Inverse(world, back)) return;
    static fire::M bones[fire::kBones]; fire::V c{world.m[0][3], world.m[1][3], world.m[2][3]}; fire::Step(s_fire, c, 1 / 60.f); fire::Bones(s_fire, c, kRadius, bones);
    bones[0] = world; for (int k = 0; k < 3; k++) { fire::V a = fire::Unit({world.m[0][k], world.m[1][k], world.m[2][k]}, {0, 1, 0}) * kRadius; bones[0].m[0][k] = a.x; bones[0].m[1][k] = a.y; bones[0].m[2][k] = a.z; }
    // The bones are written relative to the normal ball, so they stay right when the game places the model once more in this frame.
    for (int i = 0; i < fire::kBones; i++) if (b.bone[i] >= 0) {
        fire::M l; for (int r = 0; r < 3; r++) for (int k = 0; k < 4; k++) l.m[r][k] = back.m[r][0] * bones[i].m[0][k] + back.m[r][1] * bones[i].m[1][k] + back.m[r][2] * bones[i].m[2][k] + (k == 3 ? back.m[r][3] : 0);
        Virtual<void (*)(void*, const fire::M*, s32)>(mine, 0x58)(mine, &l, b.bone[i]);
    }
    static const f32 one[3] = {1, 1, 1}; Virtual<void (*)(void*, const fire::M*, const f32*)>(mine, 0x2b8)(mine, &world, one);
}
static void (*s_late)(u8*, void*);
static void My_Late(u8* actor, void* step) { s_late(actor, step); if (s_ballCount && g_ready && !Online()) Draw(actor); }      // last step of the ball in a frame: its place is final
// The game rings a flying ball with its effect Pg_Outline, a disc a little larger than the normal ball. The ball's effect part (0x1723140) starts it while its
// byte +0x99 is set. Cleared before that, the disc never starts for a ball with "outline = no"; the next hit sets the byte again.
static void (*s_effects)(u8*, void*);
static void My_Effects(u8* part, void* step) { if (s_now && s_now->mod->noOutline && g_ready && !Online()) part[0x99] = 0; s_effects(part, step); }
void HookBalls() { s_effects = At<decltype(s_effects)>(0x35401c0); At<decltype(s_effects)>(0x35401c0) = My_Effects; s_late = At<decltype(s_late)>(0x353ebe8); At<decltype(s_late)>(0x353ebe8) = My_Late; }
