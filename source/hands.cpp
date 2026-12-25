// Own arm movements for a racket mod with a second model for the other hand. The game's tennis animations hold one racket with both hands; here each hand
// keeps its own thing. Right after the game has worked out the pose of a frame, the arms get the pose of the mod's file moves.bin (made by a script such as
// mods/ned-antlers/source/moves.py). In a movement without an own arm pose the game's arm is kept. The free hand is closed like the racket hand.
#include "elsa.hpp"
#ifdef ELSA_HOST
#include <math.h>
static f32 Root(f32 v) { return sqrtf(v); }
#else
static f32 Root(f32 v) { f32 r; asm("fsqrt %s0, %s1" : "=w"(r) : "w"(v)); return r; }
#endif
struct Quat { f32 v[4]; };                                               // x y z w
struct Clip { char name[20]; u8 mode, arm[2], grip; f32 length, blend; u32 keys; };      // mode: 0 again and again, 1 once, 2 follows the legs
struct Key { f32 time; Quat q[2][5]; };                                  // [racket hand, other hand][collar bone left, collar bone right, upper arm, forearm, wrist]
static u8 s_pool[0x20000]; static u32 s_used;
constexpr int kBones = 4 * 2 + 15 * 2;                                   // left then right: collar bone, two arm bones, wrist; then the fingers
struct Body { u8* actor; void* model; const u8* moves; s16 bone[kBones], leg[2]; bool started; const Clip* clip; char name[20]; f32 time, fade, grip, run; Quat now[2][4], from[2][4]; Quat game[kBones]; f32 wrote[kBones][9]; bool mine[kBones]; };
static Body s_body[8]; static u32 s_next;

const u8* LoadMoves(const Mod& m) {
    char path[160]; Line(path, sizeof path) << SD "mods/" << m.folder << "/moves.bin"; u8* p = s_pool + s_used; long n = ReadAll(path, p, sizeof s_pool - s_used), at = 8;
    if (n < 8 || memcmp(p, "EHND", 4)) { Log("no arm movements: ", m.name); return nullptr; }
    for (u32 i = *(u32*)(p + 4); i; i--) { auto* c = (Clip*)(p + at); if (at + (long)sizeof(Clip) > n || c->name[19] || !c->keys || c->keys > 256 || c->mode > 2 || !(c->length > 0) || !(c->blend >= 1) || (c->mode == 2 && c->keys != 2)) { Log("the arm movements are damaged: ", m.name); return nullptr; } at += sizeof(Clip) + c->keys * sizeof(Key); }
    if (at != n) { Log("the arm movements are damaged: ", m.name); return nullptr; }
    s_used += u32(n + 15) & ~15u; return p;
}
static const Clip* FindClip(const u8* p, const char* name) { long at = 8; for (u32 i = *(u32*)(p + 4); i; i--) { auto* c = (const Clip*)(p + at); if (StrEq(c->name, name)) return c; at += sizeof(Clip) + c->keys * sizeof(Key); } return nullptr; }

// ---------------------------------------------------------------- turns
static Quat Mix(const Quat& a, const Quat& b, f32 t) {
    f32 d = 0; for (int i = 0; i < 4; i++) d += a.v[i] * b.v[i]; f32 k = d < 0 ? -t : t, n = 0; Quat r; for (int i = 0; i < 4; i++) { r.v[i] = a.v[i] * (1 - t) + b.v[i] * k; n += r.v[i] * r.v[i]; }
    if (n < 1e-6f) return t < .5f ? a : b; n = 1 / Root(n); for (f32& x : r.v) x *= n; return r;
}
static Quat FromMatrix(const f32* m) {                                   // 3 rows of 4
    f32 a = m[0], b = m[5], c = m[10], t = a + b + c, s; Quat q;
    if (t > 0) { s = Root(t + 1) * 2; q = {{(m[9] - m[6]) / s, (m[2] - m[8]) / s, (m[4] - m[1]) / s, s / 4}}; }
    else if (a > b && a > c) { s = Root(1 + a - b - c) * 2; q = {{s / 4, (m[1] + m[4]) / s, (m[2] + m[8]) / s, (m[9] - m[6]) / s}}; }
    else if (b > c) { s = Root(1 + b - a - c) * 2; q = {{(m[1] + m[4]) / s, s / 4, (m[6] + m[9]) / s, (m[2] - m[8]) / s}}; }
    else { s = Root(1 + c - a - b) * 2; q = {{(m[2] + m[8]) / s, (m[6] + m[9]) / s, s / 4, (m[4] - m[1]) / s}}; }
    return q;
}
static void ToMatrix(const Quat& q, f32* m) {
    f32 x = q.v[0], y = q.v[1], z = q.v[2], w = q.v[3];
    m[0] = 1 - 2 * (y * y + z * z); m[1] = 2 * (x * y - z * w); m[2] = 2 * (x * z + y * w); m[4] = 2 * (x * y + z * w); m[5] = 1 - 2 * (x * x + z * z); m[6] = 2 * (y * z - x * w); m[8] = 2 * (x * z - y * w); m[9] = 2 * (y * z + x * w); m[10] = 1 - 2 * (x * x + y * y);
}
static f32 Clamp01(f32 v) { return v < 0 ? 0 : v > 1 ? 1 : v; } static f32 Soft(f32 v) { v = Clamp01(v); return v * v * (3 - 2 * v); }

// ---------------------------------------------------------------- the player's bones
template <class F> static F Virtual(void* o, u32 at) { return *(F*)(*(u8**)o + at); }
static void Local(void* model, s32 bone, f32* m) { f32 scale[3]; Virtual<void (*)(void*, f32*, f32*, s32)>(model, 0x68)(model, m, scale, bone); }
static Quat Read(Body& b, int i) {                                       // the game's own turn; in a frame without animation step the bone still has ours
    f32 m[12]; Local(b.model, b.bone[i], m);
    if (b.mine[i]) { bool same = true; for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) same &= m[r * 4 + c] == b.wrote[i][r * 3 + c]; if (same) return b.game[i]; }
    b.mine[i] = false; return b.game[i] = FromMatrix(m);
}
static void Write(Body& b, int i, const Quat& q) {
    f32 m[12]; Local(b.model, b.bone[i], m); ToMatrix(q, m); Virtual<void (*)(void*, const f32*, s32)>(b.model, 0x58)(b.model, m, b.bone[i]);
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) b.wrote[i][r * 3 + c] = m[r * 4 + c]; b.mine[i] = true;
}
void HandsStart(u8* actor, void* model, const u8* moves) {               // model: the body, or null when this player has no second model
    for (Body& b : s_body) if (b.actor == actor) b.actor = nullptr;
    if (!model || !moves) return;
    Body& b = s_body[s_next++ % 8]; b.actor = nullptr; memset(&b, 0, sizeof b); b.model = model; b.moves = moves; int k = 0; char name[24]; const char* n = name; bool all = true;
    auto find = [&] { s32 i = Virtual<s32 (*)(void*, const char**)>(model, 0x40)(model, &n); all &= i >= 0; return s16(i); };
    static const char *const kSide[] = {"_L", "_R"}, *const kArm[] = {"Clavicle", "Arm_1", "Arm_2", "Wrist"}, *const kFinger[] = {"A_", "B_", "C_", "D_", "E_"};
    for (const char* side : kSide) for (const char* part : kArm) { Line(name, sizeof name) << part << side; b.bone[k++] = find(); }
    for (const char* side : kSide) for (const char* f : kFinger) for (int j = 1; j < 4; j++) { Line(name, sizeof name) << "Finger_" << f << j << side; b.bone[k++] = find(); }
    k = 0; for (const char* side : kSide) { Line(name, sizeof name) << "Leg_1" << side; b.leg[k++] = find(); }
    if (!all) { Log("this body has other bones, no arm movements"); return; }
    b.fade = 1; b.actor = actor;
}
static u8* AnimSetOf(u8* actor) { u8** c = *(u8***)(actor + 0x200); if (!c || *(u32*)(actor + 0x1f8) <= 8 || !c[8]) return nullptr; u8* p = *(u8**)(c[8] + 0x18); return p ? *(u8**)(p + 0x18) : nullptr; }
static bool Backhand(u8* actor) {                                        // part 1 (move), its target, side
    struct List { u32 n, pad; u8** at; }; if (*(u32*)(actor + 0x500) <= 1 || *(u32*)(actor + 0x510) <= 1) return false; List& l = (*(List**)(actor + 0x508))[1]; s32 i = (*(s32**)(actor + 0x518))[1];
    if (i < 0 || u32(i) >= l.n || !l.at[i]) return false; u8* target = *(u8**)(l.at[i] + 0x138); return target && *(s32*)(target + 0x10) != 0;
}
static Quat Pose(const Body& b, int who, int bone, bool left) {
    const Clip& c = *b.clip; auto* k = (const Key*)(&c + 1); int q = bone ? bone + 1 : left ? 0 : 1; if (c.mode == 2) return Mix(k[0].q[who][q], k[1].q[who][q], b.run);
    u32 i = 0; while (i + 1 < c.keys && k[i + 1].time <= b.time) i++; if (i + 1 >= c.keys) return k[i].q[who][q];
    return Mix(k[i].q[who][q], k[i + 1].q[who][q], Soft((b.time - k[i].time) / (k[i + 1].time - k[i].time)));
}
static void Step(Body& b, f32 frames) {
    u8* set = AnimSetOf(b.actor); u8* slot = set && *(s32*)(set + 0x18) > 0 ? **(u8***)(set + 0x20) : nullptr; const char* name = slot ? *(const char**)(slot + 0x10) : nullptr; if (!name) name = "";
    if (!b.started || strncmp(b.name, name, sizeof b.name - 1)) {        // another movement
        Copy(b.name, name, sizeof b.name); const Clip* c = nullptr; if (StrEq(name, "Swing") && Backhand(b.actor)) c = FindClip(b.moves, "SwingBack"); if (!c) c = FindClip(b.moves, b.name);
        b.clip = c; b.time = 0; b.fade = b.started ? 0 : 1; memcpy(b.from, b.now, sizeof b.from); if (!b.started) b.grip = c && c->grip;
    }
    f32 speed = slot ? *(f32*)(slot + 0xd4) : 1; if (!(speed >= 0 && speed <= 4)) speed = 1; f32 dt = frames >= 0 && frames <= 8 ? frames * speed : 1; const Clip* c = b.clip; b.time += dt; b.fade = Clamp01(b.fade + dt / (c ? c->blend : 10));
    if (c && !c->mode) while (b.time >= c->length) b.time -= c->length;
    bool lefty = *(s32*)(b.actor + 0x688) == 1;
    if (c && c->mode == 2) {                                             // the arm swings against the leg on its side. Thigh: x runs along the bone, on the right side upwards; y of the hip is front
        f32 l[12], r[12]; Local(b.model, b.leg[0], l); Local(b.model, b.leg[1], r); f32 d = l[4] + r[4]; if (lefty) d = -d; f32 want = Clamp01(.5f + d * .55f); b.run += (want - b.run) * (b.fade < .2f ? 1 : Clamp01(.4f * dt));
    }
    for (int who = 0; who < 2; who++) for (int i = 0; i < 4; i++) {
        bool left = (who == 0) == lefty; int at = (left ? 0 : 4) + i; Quat game = Read(b, at); bool own = c && c->arm[who]; Quat q = own ? Pose(b, who, i, left) : game;
        if (b.fade < 1) q = Mix(b.from[who][i], q, Soft(b.fade)); b.now[who][i] = q; if (own || b.fade < 1 || b.mine[at]) Write(b, at, q);
    }
    f32 grip = c && c->grip ? 1 : 0; b.grip = b.grip < grip ? Clamp01(b.grip + dt / 6) : b.grip > grip ? Clamp01(b.grip - dt / 6) : b.grip;
    for (int i = 0; i < 15; i++) { int from = 8 + (lefty ? 0 : 15) + i, to = 8 + (lefty ? 15 : 0) + i; Quat a = Read(b, from), g = Read(b, to); if (b.grip > 0 || b.mine[to]) Write(b, to, Mix(g, a, b.grip)); }
    b.started = true;
}
static void (*s_afterAnim)(u8*, f32);
static void My_AfterAnim(u8* actor, f32 frames) { if (!Online()) for (Body& b : s_body) if (b.actor == actor) { Step(b, frames); break; } s_afterAnim(actor, frames); }
void HookHands() { s_afterAnim = At<decltype(s_afterAnim)>(0x353f228); At<decltype(s_afterAnim)>(0x353f228) = My_AfterAnim; }      // slot 0x1e0 of the tennis player: after the animation, before physics and matrices
