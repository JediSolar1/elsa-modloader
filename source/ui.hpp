#pragma once
#include "elsa.hpp"
constexpr int kW = 1280, kH = 720;
enum Font { R17, R20, B20, B23, B28, X42 };
enum Icon { Tick, Cross, Puzzle, Restart, Down, Alert, Gear, MapPin, Shirt, Shop };
constexpr u32 Rgb(u32 v) { return (v >> 16 & 255) | (v & 0xff00) | (v & 255) << 16 | 0xff000000; }       // 0xRRGGBB -> canvas
constexpr u32 Alpha(u32 c, u32 a) { return (c & 0xffffff) | a << 24; }
constexpr u32 kInk = Rgb(0x234255), kNavy = Rgb(0x015164), kTeal = Rgb(0x02a0a4), kOrange = Rgb(0xf7a63b), kYellow = Rgb(0xffd98f), kWhite = Rgb(0xffffff), kMint = Rgb(0xe6f3f1), kGrey = Rgb(0x5f7885);
extern u32* g_px;
void Fill(int x, int y, int w, int h, u32 c);
void Round(f32 x, f32 y, f32 w, f32 h, f32 r, u32 c);
int TextWidth(Font f, const char* s, int n = 1 << 30);
int Print(Font f, int x, int y, u32 c, const char* s, int room = 4000);       // y = base line; returns the x after the text; too long text ends in "..."
void Centre(Font f, int cx, int y, u32 c, const char* s, int room);
int Wrap(Font f, int x, int y, int w, int step, int lines, u32 c, const char* s);
void DrawIcon(Icon i, bool big, int x, int y, u32 c);
void Backdrop();
bool Picture(const char* path, int x, int y, int w, int h, u32 fade, int inset, f32 round);          // QOI file with exactly w x h pixels
void DropPictures();
const u32* Pixels(const char* path, int w, int h);                       // the picture from the memory of the cards, at most 268 x 306 pixels in all
bool Qoi(const u8* file, long size, u32* out, int w, int h); f32 Root(f32 v); void Dot(int x, int y, u32 c, u32 a);
constexpr int kFace = 128, kFaces = 10; u16* FaceRoom(int block, bool& made);      // room for ten face pictures of 128 x 128 in the memory of the cards; other pages may take it away again
void* FaceTexture(); void FaceTake(const u32* px, int w, int h);                       // cpus.cpp: the game's picture of a Mii that gfx.cpp should fetch, and what it got
u32 Blend(u32 a, u32 b, f32 t); void Stroke(f32 x0, f32 y0, f32 x1, f32 y1, f32 r, u32 c); void Chevron(f32 x, f32 y, f32 z, bool left); void Title(int cx, int y, const char* t); int Hint(int right, int on, const char* t); void Shade(int y0, int y1, int top, int bottom);      // courts.cpp
