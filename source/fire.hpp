// The motion of a burning ball: 14 flames with 4 bones each and 12 sparks, worked out every frame in world space. No game code in here,
// so that the preview on the PC (source/preview.cpp) moves exactly like the ball in the game.
#pragma once
namespace fire {
constexpr int kFlames = 14, kJoints = 4, kSparks = 12, kBones = 1 + kFlames * kJoints + kSparks;      // bone 0 = the ball itself
using f = float; struct V { f x, y, z; }; struct M { f m[3][4]; };
inline V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; } inline V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; } inline V operator*(V a, f k) { return {a.x * k, a.y * k, a.z * k}; }
inline f Dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; } inline V Cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline f Sqrt(f v) { if (!(v > 1e-12f)) return 0; union { f a; unsigned i; } u{v}; u.i = 0x1fbd1df5 + (u.i >> 1); for (int k = 0; k < 3; k++) u.a = .5f * (u.a + v / u.a); return u.a; }
inline f Len(V a) { return Sqrt(Dot(a, a)); } inline V Unit(V a, V other) { f l = Len(a); return l > 1e-5f ? a * (1 / l) : other; }
inline f Sin(f a) {                                                      // a in turns, not in radians; good to 0.001
    a -= (f)(int)a; if (a < 0) a += 1; f s = a < .5f ? 1.f : -1.f, x = a < .5f ? a : a - .5f; f y = 16 * x * (.5f - x); return s * y * (.775f + .225f * y);
}
inline f Clamp(f v, f lo, f hi) { return v < lo ? lo : v > hi ? hi : v; }
inline f Random(unsigned n) { n = (n ^ 61) ^ (n >> 16); n *= 9; n ^= n >> 4; n *= 0x27d4eb2d; n ^= n >> 15; return (n & 0xffff) / 65536.f; }
struct State { f time = 0; V flow{0, 1, 0}; V last{}; bool started = false; };     // flow: where the fire is blown to, and how far (1 = at rest)

inline V Around(int i, int n) { f y = 1 - 2 * (i + .5f) / n, r = Sqrt(1 - y * y); return {r * Sin(i * .381966f + .25f), y, r * Sin(i * .381966f)}; }      // n directions, evenly spread

// Once per frame. at = middle of the ball in metres, dt in seconds.
inline void Step(State& s, V at, f dt) {
    if (!s.started) { s.started = true; s.last = at; s.flow = {0, 1, 0}; }
    V move = at - s.last; s.last = at; f way = Len(move); s.time += dt; if (s.time > 3600) s.time -= 3600;
    if (way > 2.5f || dt <= 0) move = {0, 0, 0};                         // the ball was put somewhere else
    V want = V{0, 1, 0} + move * (dt > 0 ? -.17f / dt : 0); f l = Len(want); if (l > 3.1f) want = want * (3.1f / l);
    s.flow = s.flow + (want - s.flow) * Clamp(dt * 14, 0, 1);
}

// Model space of a flame: root at y = 0, tip at y = 1, joints at 0, 1/3, 2/3 and 1, widest place 1 across. A spark is 1 across, around the origin.
inline void Bones(const State& s, V c, f r, M* out) {                    // out[1 .. kBones - 1]; r = radius of the ball
    f power = Len(s.flow); V wind = Unit(s.flow, {0, 1, 0}); f t = s.time;
    for (int i = 0; i < kFlames; i++) {
        V d = Unit(Around(i, kFlames) + wind * .62f, wind); f a = Random(i * 7 + 1), b = Random(i * 7 + 2), along = Dot(d, wind) * .5f + .5f;      // most flames start on the lee side (along = 1), so the ball itself stays in sight
        V side = Unit(Cross(wind, d), Unit(Cross(wind, {1, 0, .3f}), {0, 0, 1})), out2 = Cross(side, wind);
        f beat = 1 + .20f * Sin(t * (2.3f + a) + b) + .13f * Sin(t * (5.1f + 2 * b) + a);
        f length = r * (.35f + 2.15f * along * along) * (.55f + .45f * power) * beat, width = r * (.17f + .33f * along) * (1.04f - .10f * (power - 1));
        V p[kJoints], y = Unit(d * .8f + wind * .6f, d); p[0] = c + d * (r * .84f);
        for (int k = 1; k < kJoints; k++) {
            f h = k / 3.f; V dir = Unit(d * (.75f * (1 - h) * (1 - h)) + wind * (.35f + h), wind);
            f wave = t * (2.1f + .8f * a) - h * .55f + b; dir = Unit(dir + side * (.38f * h * Sin(wave)) + out2 * (.30f * h * Sin(wave * 1.31f + a) - .16f * h * along), dir);
            p[k] = p[k - 1] + dir * (length / 3); V o = p[k] - c; f far = Len(o), least = r * (1.0f + .16f * h); if (far < least) p[k] = c + Unit(o, d) * least;      // never through the ball
        }
        V x = Unit(Cross(d, wind), side); y = Unit(p[1] - p[0], y);
        for (int k = 0; k < kJoints; k++) {
            V n = k == 0 ? p[1] - p[0] : k == kJoints - 1 ? p[k] - p[k - 1] : p[k + 1] - p[k - 1]; y = Unit(n, y); x = Unit(x - y * Dot(x, y), side); V z = Cross(x, y);
            f w = width * (1 + .20f * Sin(t * 3.4f - k * .27f + a)), at = k / 3.f; V X = x * w, Y = y * length, Z = z * w, P = p[k] - Y * at;
            out[1 + i * kJoints + k] = {{{X.x, Y.x, Z.x, P.x}, {X.y, Y.y, Z.y, P.y}, {X.z, Y.z, Z.z, P.z}}};
        }
    }
    for (int i = 0; i < kSparks; i++) {
        f a = Random(i * 5 + 101), life = t * (1.1f + .7f * a) + a * 8; int turn = (int)life; f h = life - turn; V d = Around((turn * 5 + i * 7) % 31, 31); f b = Random(turn * 31 + i);
        if (Dot(d, wind) < -.2f) d = d * -1;
        V side = Unit(Cross(wind, d), {1, 0, 0}), p = c + d * (r * (.95f + .35f * h)) + wind * (r * h * (1.4f + 1.9f * b) * (.45f + .75f * power)) + side * (r * .22f * h * Sin(t * 1.9f + b));
        f z = r * (.10f + .07f * b) * Clamp(4 * h * (1 - h) * 1.2f, .01f, 1), u = Sin(t * 1.3f + a), v = Sin(t * 1.3f + a + .25f);
        out[1 + kFlames * kJoints + i] = {{{z * v, 0, z * u, p.x}, {0, z * 1.5f, 0, p.y}, {-z * u, 0, z * v, p.z}}};
    }
}
}
