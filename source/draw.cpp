// Draws the menu into plain memory. Colours are 8 bit R, G, B, A.
#include "ui.hpp"
u32* g_px;
#ifdef ELSA_HOST
extern const u8* g_uiFile;
#define g_ui g_uiFile
#include <cmath>
#else
asm(".section .rodata\n.balign 8\ng_ui: .incbin \"../assets/ui.bin\"\n.previous"); extern "C" { extern const u8 g_ui[]; }
#endif
struct Glyph { u16 x, y; u8 w, h; s8 ox, oy; u16 adv, pad; }; struct FontHead { u16 size; s16 asc, desc; u16 pad; Glyph g[256]; };
static_assert(sizeof(FontHead) == 8 + 256 * 12);
static const FontHead& F(Font f) { return *(const FontHead*)(g_ui + 12 + f * sizeof(FontHead)); }
static const u16* Icons() { return (const u16*)(g_ui + 12 + 6 * sizeof(FontHead)); }
static const u8* Letters() { return (const u8*)Icons() + *(const u16*)(g_ui + 10) * 8; }
static inline void Mix(u32& d, u32 c, u32 a) {
    a = a * (c >> 24) / 255; if (!a) return; if (a >= 255) { d = c | 0xff000000; return; }
    u32 r0 = d & 255, b0 = d >> 16 & 255, g0 = d >> 8 & 255, r1 = c & 255, b1 = c >> 16 & 255, g1 = c >> 8 & 255;
    d = ((r0 * (255 - a) + r1 * a + 127) / 255) | ((g0 * (255 - a) + g1 * a + 127) / 255) << 8 | ((b0 * (255 - a) + b1 * a + 127) / 255) << 16 | 0xff000000;
}
void Fill(int x, int y, int w, int h, u32 c) { for (int j = y < 0 ? 0 : y; j < y + h && j < kH; j++) for (int i = x < 0 ? 0 : x; i < x + w && i < kW; i++) Mix(g_px[j * kW + i], c, 255); }
#ifdef ELSA_HOST
static inline f32 Sqrt(f32 v) { return sqrtf(v); }
#else
static inline f32 Sqrt(f32 v) { f32 r; asm("fsqrt %s0, %s1" : "=w"(r) : "w"(v)); return r; }
#endif
f32 Root(f32 v) { return v > 0 ? Sqrt(v) : 0; }
void Dot(int x, int y, u32 c, u32 a) { if (x >= 0 && y >= 0 && x < kW && y < kH) Mix(g_px[y * kW + x], c, a); }
void Round(f32 x, f32 y, f32 w, f32 h, f32 r, u32 c) {
    if (r > w / 2) r = w / 2; if (r > h / 2) r = h / 2;
    for (int j = (int)y < 0 ? 0 : (int)y; j < y + h && j < kH; j++) {
        f32 py = j + .5f, dy = py < y + r ? y + r - py : py > y + h - r ? py - (y + h - r) : 0;
        for (int i = (int)x < 0 ? 0 : (int)x; i < x + w && i < kW; i++) {
            f32 px = i + .5f, dx = px < x + r ? x + r - px : px > x + w - r ? px - (x + w - r) : 0;
            f32 a = 1; if (dx > 0 && dy > 0) a = r + .5f - Sqrt(dx * dx + dy * dy); else { f32 m = dx > dy ? dx : dy; if (m > 0) a = r + .5f - m; }
            if (a > 0) Mix(g_px[j * kW + i], c, a >= 1 ? 255 : (u32)(a * 255));
        }
    }
}
static u32 Next(const char*& s) { u32 c = (u8)*s++; if (c < 0x80) return c; if ((c & 0xe0) == 0xc0) return (c & 0x1f) << 6 | ((u8)*s++ & 0x3f); while (((u8)*s & 0xc0) == 0x80) s++; return '?'; }
int TextWidth(Font f, const char* s, int n) { u32 w = 0; const char* e = s; while (*s && s - e < n) { u32 c = Next(s); w += F(f).g[c < 256 ? c : '?'].adv; } return (w + 63) / 64; }
static void Stamp(int sx, int sy, int w, int h, int x, int y, u32 c) {
    const u8* a = Letters(); int aw = *(const u16*)(g_ui + 4);
    for (int j = 0; j < h; j++) if (y + j >= 0 && y + j < kH) for (int i = 0; i < w; i++) if (x + i >= 0 && x + i < kW) if (u8 v = a[(sy + j) * aw + sx + i]) Mix(g_px[(y + j) * kW + x + i], c, v);
}
int Print(Font f, int x, int y, u32 c, const char* s, int room) {
    int dots = TextWidth(f, s) > room ? TextWidth(f, "...") : 0; u32 at = x * 64, end = (x + room - dots) * 64;
    while (*s) { u32 k = Next(s); const Glyph& g = F(f).g[k < 256 ? k : '?']; if (dots && at + g.adv > end) return Print(f, at / 64, y, c, "..."); Stamp(g.x, g.y, g.w, g.h, (at + 32) / 64 + g.ox, y + g.oy, c); at += g.adv; }
    return (at + 63) / 64;
}
void Centre(Font f, int cx, int y, u32 c, const char* s, int room) { int w = TextWidth(f, s); if (w > room) w = room; Print(f, cx - w / 2, y, c, s, room); }
int Wrap(Font f, int x, int y, int w, int step, int lines, u32 c, const char* s) {
    char t[256]; int n = 0;
    while (*s && n < lines) {
        int take = 0, i = 0; for (; s[i] && s[i] != '|'; i++) if (s[i] == ' ' && TextWidth(f, s, i) <= w) take = i; else if (s[i] == ' ' && take) break;
        if ((!s[i] || s[i] == '|') && TextWidth(f, s, i) <= w) take = i; if (!take) take = i;
        if (n == lines - 1) take = strlen(s);
        Copy(t, s, take + 1 < 256 ? take + 1 : 256); Print(f, x, y + n * step, c, t, w); s += take; if (*s) s++; n++;
    }
    return y + n * step;
}
void DrawIcon(Icon i, bool big, int x, int y, u32 c) { const u16* p = Icons() + (i + (big ? 10 : 0)) * 4; Stamp(p[0], p[1], p[2], p[3], x, y, c); }
void Backdrop() {                                                       // light at the top left, darker at the bottom right, a few soft rings
    for (int y = 0; y < kH; y++) for (int x = 0; x < kW; x++) {
        u32 t = (x * 5 + y * 13) * 256 / (kW * 5 + kH * 13); u32 r = 0xf2 - (0xf2 - 0xb0) * t / 256, g = 0xf8 - (0xf8 - 0xcb) * t / 256, b = 0xf8 - (0xf8 - 0xd1) * t / 256;
        g_px[y * kW + x] = r | g << 8 | b << 16 | 0xff000000;
    }
}
// ---- pictures
struct Slot { u64 key; int w, h; u32 used; }; static Slot s_slot[10]; static u32 s_pic[10][268 * 306]; static u8 s_file[0x80000]; static u32 s_time;
bool Qoi(const u8* p, long n, u32* out, int w, int h) {
    if (n < 22 || memcmp(p, "qoif", 4)) return false; auto be = [&](int o) { return (int)(p[o] << 24 | p[o + 1] << 16 | p[o + 2] << 8 | p[o + 3]); };
    if (be(4) != w || be(8) != h) return false;
    u32 seen[64] = {}; u8 r = 0, g = 0, b = 0, a = 255; int run = 0; long i = 14, end = n - 8;
    for (int k = 0; k < w * h; k++) {
        if (run) run--; else if (i < end) {
            u8 c = p[i++];
            if (c == 0xfe) { r = p[i]; g = p[i + 1]; b = p[i + 2]; i += 3; } else if (c == 0xff) { r = p[i]; g = p[i + 1]; b = p[i + 2]; a = p[i + 3]; i += 4; }
            else if (c < 0x40) { u32 v = seen[c]; r = v; g = v >> 8; b = v >> 16; a = v >> 24; }
            else if (c < 0x80) { r += (c >> 4 & 3) - 2; g += (c >> 2 & 3) - 2; b += (c & 3) - 2; }
            else if (c < 0xc0) { u8 d = p[i++]; int v = (c & 63) - 32; r += v - 8 + (d >> 4); g += v; b += v - 8 + (d & 15); }
            else run = c & 63;
            seen[(r * 3 + g * 5 + b * 7 + a * 11) % 64] = r | g << 8 | b << 16 | (u32)a << 24;
        }
        out[k] = r | g << 8 | b << 16 | (u32)a << 24;
    }
    return true;
}
void DropPictures() { for (auto& s : s_slot) s = {}; }
static_assert(sizeof s_pic[0] >= kFaces * kFace * kFace * 2);
u16* FaceRoom(int block, bool& made) {                                  // made: take a place if it has none (then made says if it is new). Otherwise only look
    u64 key = 0xface0000ull + block; int at = 0; for (int i = 0; i < 10; i++) { if (s_slot[i].key == key) { made = false; s_slot[i].used = ++s_time; return (u16*)s_pic[i]; } if (s_slot[i].used < s_slot[at].used) at = i; }
    if (!made) return nullptr; s_slot[at] = {key, 0, 0, ++s_time}; return (u16*)s_pic[at];
}
const u32* Pixels(const char* path, int w, int h) {
    if (w * h > 268 * 306) return nullptr;
    u64 key = Hash(path); int at = 0; for (int i = 0; i < 10; i++) { if (s_slot[i].key == key) { at = i; goto ready; } if (s_slot[i].used < s_slot[at].used) at = i; }
    { long n = ReadAll(path, s_file, sizeof s_file); s_slot[at] = {key, 0, 0, 0}; if (n > 0 && Qoi(s_file, n, s_pic[at], w, h)) s_slot[at].w = w, s_slot[at].h = h; }
ready:
    s_slot[at].used = ++s_time; return s_slot[at].w != w || s_slot[at].h != h ? nullptr : s_pic[at];
}
bool Picture(const char* path, int x, int y, int w, int h, u32 fade, int inset, f32 round) {
    const u32* pic = Pixels(path, w, h); if (!pic) return false;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) if (x + i >= 0 && x + i < kW && y + j >= 0 && y + j < kH) {
        if (i < inset || j < inset || i >= w - inset) continue;
        f32 a = 1, px = i + .5f - inset, py = j + .5f - inset, right = w - 2 * inset - px, dx = px < right ? round - px : round - right, dy = round - py;       // round corners at the top
        if (dx > 0 && dy > 0) { a = round + .5f - Sqrt(dx * dx + dy * dy); if (a <= 0) continue; if (a > 1) a = 1; }
        u32 v = pic[j * w + i]; Mix(g_px[(y + j) * kW + x + i], v | 0xff000000, (u32)((v >> 24) * fade / 255 * a));
    }
    return true;
}
