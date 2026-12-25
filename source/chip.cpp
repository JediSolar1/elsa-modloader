// Two extra buttons in the Match Settings page, beside OK: 0 = right of OK, button X (Super Speed); 1 = left of OK, button Y (CPU Miis).
// The page has no free rows, so they are drawn by ELSA and copied onto the finished frame, like the small picture of the Map Selector.
// Use: call ChipShow(side, text, on) in every update of the page while it is open. The button goes away by itself when the calls stop.
//   places on a 1280 x 720 screen: right 835..1187, left 93..445, both y 587..639 (the middle of OK is y 613). Font B23, letters in the round button B20.
//   colours: white edge 4, inside 0xd0eaea with text 0x0d3b52; switched on: inside 0x02a0a4 with white text.
//   memory: bytes 0x80000 + side * 0xc0000 of the frame memory (s_frame in gfx.cpp), 0xc0000 bytes each: right up to 0x140000, left up to 0x200000. The Map Selector has 0..0x80000.
#include "ui.hpp"
struct Chip { char text[48]; bool on; u32 change; volatile int alive; }; static Chip s_chip[2]; u32 g_presents;
constexpr int kX[2] = {835, 93}, kY = 587, kCW = 352, kCH = 52; constexpr u32 kFirst = 0x80000 / 4, kSide = 0xc0000 / 4, kSlot = 0x30000 / 4;
static_assert((kCW * 3 / 2) * (kCH * 3 / 2 + 1) <= (int)kSlot);
void ChipShow(int side, const char* text, bool on) { Chip& c = s_chip[side]; if (!StrEq(c.text, text) || c.on != on) { Copy(c.text, text, sizeof c.text); c.on = on; c.change++; } c.alive = 8; }
void ChipHide(int side) { s_chip[side].alive = 0; }
bool ChipsOpen() { return s_chip[0].alive > 0 || s_chip[1].alive > 0; }
static void Draw(int side, int x, const Chip& c) {
    const u32 edge = Rgb(0x8fa5a8); Fill(x, kY, kCW, kCH, edge); Round(x, kY, kCW, kCH, kCH / 2.f, kWhite); Round(x + 4, kY + 4, kCW - 8, kCH - 8, (kCH - 8) / 2.f, c.on ? kTeal : Rgb(0xd0eaea));
    u32 ink = c.on ? kWhite : Rgb(0x0d3b52); int w = TextWidth(B23, c.text), room = kCW - 78; if (w > room) w = room; int at = x + (kCW - w - 40) / 2; const char key[2] = {side ? 'Y' : 'X', 0};
    Round(at, kY + 11, 30, 30, 15, ink); Centre(B20, at + 15, kY + 33, c.on ? kTeal : kWhite, key, 30); Print(B23, at + 40, kY + 34, ink, c.text, room);
}
// The lines to copy for one button; fresh: its picture was drawn into the canvas and has to be widened into area.at first.
int ChipParts(int side, u32* canvas, int w, int h, ThumbLine* line, bool& fresh, ItemsArea& area) {
    static u32 seen[2], change[2]; static int lw[2], slot[2]; Chip& c = s_chip[side]; fresh = false; if (c.alive <= 0 || h * 16 != w * 9) return 0; c.alive = c.alive - 1;
    fresh = seen[side] + 1 != g_presents || change[side] != c.change || lw[side] != w; seen[side] = g_presents; change[side] = c.change; lw[side] = w;
    if (fresh) { slot[side] = (slot[side] + 1) % 4; g_px = canvas; Draw(side, kX[side], c); }
    f32 k = w / 1280.f; int x0 = (int)(kX[side] * k), y0 = (int)(kY * k); area = {x0, y0, (int)((kX[side] + kCW) * k) - x0, (int)((kY + kCH) * k) - y0, kFirst + side * kSide + slot[side] * kSlot};
    f32 r = area.h / 2.f; int n = 0;
    for (int j = 0; j < area.h; j++) {
        f32 dy = j + .5f - r; int in = (int)(r - Root(r * r - dy * dy) + .5f), len = area.w - 2 * in;
        if (n && line[n - 1].x == x0 + in) line[n - 1].h++; else if (n < kThumbLines) line[n++] = {x0 + in, y0 + j, len, 1, (area.at + (u32)(j * area.w + in)) * 4};
    }
    return n;
}
