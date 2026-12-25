// Shows the menu picture: just before the game hands a finished frame to the screen, the picture is copied over it. No shaders needed.
#include "ui.hpp"
#include <arm_neon.h>
static void* (*s_get)(void*, const char*); static void* s_device; static void* s_tex[8]; static int s_texCount, s_failed;
alignas(0x1000) static u8 s_frame[1920 * 1080 * 4], s_cmdMem[5][0x10000], s_shot[256 * 256 * 4]; static u32 s_canvas[kW * kH];
struct Obj { alignas(16) u8 b[0x200]; }; static Obj s_pool, s_cmdPool, s_shotPool, s_builder, s_cmd[5]; alignas(16) static u8 s_control[5][0x4000];      // the fifth is for the pictures of Miis
static bool s_made; static int s_turn; static u64 s_address;
static void (*o_present)(void*, void*, int); static void (*o_setTextures)(void*, int, void* const*);
template <class T> static T Get(const char* n) { return (T)s_get(s_device, n); }
#define NVN(ret, name, ...) static ret (*p_##name)(__VA_ARGS__)
NVN(void, PoolSetDefaults, void*); NVN(void, PoolSetDevice, void*, void*); NVN(void, PoolSetFlags, void*, int); NVN(void, PoolSetStorage, void*, void*, size_t); NVN(u8, PoolInit, void*, const void*); NVN(u64, PoolAddress, const void*); NVN(void, PoolFlush, const void*, long, size_t);
NVN(u8, CmdInit, void*, void*); NVN(void, CmdMemory, void*, const void*, long, size_t); NVN(void, CmdControl, void*, void*, size_t); NVN(void, CmdBegin, void*); NVN(u64, CmdEnd, void*); NVN(void, CmdBarrier, void*, int); NVN(void, CmdRow, void*, long); NVN(long, CmdGetRow, const void*);
struct Region { int x, y, z, w, h, d; }; NVN(void, CmdCopy, void*, u64, const void*, const void*, const Region*, int); NVN(void, CmdFetch, void*, const void*, const void*, const Region*, u64, int); NVN(void, PoolRefresh, const void*, long, size_t); NVN(void, Submit, void*, int, const u64*); NVN(int, TexWidth, const void*); NVN(int, TexHeight, const void*); NVN(int, TexFormat, const void*); struct Rect { int x, y, w, h; }; NVN(void, WindowCrop, const void*, Rect*);
static bool MakePool(Obj& pool, void* mem, size_t size, int flags) { p_PoolSetDefaults(&s_builder); p_PoolSetDevice(&s_builder, s_device); p_PoolSetFlags(&s_builder, flags); p_PoolSetStorage(&s_builder, mem, size); return p_PoolInit(&pool, &s_builder); }
static bool Make() {
    if (s_made) return true; if (s_failed) return false; s_failed = 1;
#define G(v, n) if (!(p_##v = Get<decltype(p_##v)>("nvn" n))) { Log("missing nvn" n); return false; }
    G(PoolSetDefaults, "MemoryPoolBuilderSetDefaults") G(PoolSetDevice, "MemoryPoolBuilderSetDevice") G(PoolSetFlags, "MemoryPoolBuilderSetFlags") G(PoolSetStorage, "MemoryPoolBuilderSetStorage") G(PoolInit, "MemoryPoolInitialize") G(PoolAddress, "MemoryPoolGetBufferAddress") G(PoolFlush, "MemoryPoolFlushMappedRange")
    G(CmdInit, "CommandBufferInitialize") G(CmdMemory, "CommandBufferAddCommandMemory") G(CmdControl, "CommandBufferAddControlMemory") G(CmdBegin, "CommandBufferBeginRecording") G(CmdEnd, "CommandBufferEndRecording") G(CmdBarrier, "CommandBufferBarrier") G(CmdRow, "CommandBufferSetCopyRowStride") G(CmdGetRow, "CommandBufferGetCopyRowStride")
    G(CmdCopy, "CommandBufferCopyBufferToTexture") G(CmdFetch, "CommandBufferCopyTextureToBuffer") G(PoolRefresh, "MemoryPoolInvalidateMappedRange") G(Submit, "QueueSubmitCommands") G(TexWidth, "TextureGetWidth") G(TexHeight, "TextureGetHeight") G(TexFormat, "TextureGetFormat") G(WindowCrop, "WindowGetCrop")
    if (!MakePool(s_pool, s_frame, (sizeof s_frame + 0xfff) & ~0xfffull, 4 | 0x10)) { Log("nvn: no picture memory"); return false; }
    if (!MakePool(s_shotPool, s_shot, sizeof s_shot, 4 | 0x10)) { Log("nvn: no memory for faces"); return false; }
    if (!MakePool(s_cmdPool, s_cmdMem, sizeof s_cmdMem, 2 | 0x20)) { Log("nvn: no command memory"); return false; }
    for (auto& c : s_cmd) if (!p_CmdInit(&c, s_device)) { Log("nvn: no command buffer"); return false; }
    s_address = p_PoolAddress(&s_pool); s_made = true; Log("menu graphics ready, screen format", "", p_TexFormat(s_tex[0])); return true;
}
static void Stretch(int w, int h) {                                     // 1280 x 720 canvas -> screen size, smooth
    u32* out = (u32*)s_frame; if (w == kW && h == kH) { memcpy(out, s_canvas, sizeof s_canvas); return; }
    static u16 fx[1920], ix[1920]; for (int x = 0; x < w; x++) { u32 p = (u32)(((2 * x + 1) * (u64)kW * 256) / (2 * w)); p = p < 128 ? 0 : p - 128; ix[x] = p >> 8; fx[x] = p & 255; if (ix[x] >= kW - 1) ix[x] = kW - 2, fx[x] = 256; }
    for (int y = 0; y < h; y++) {
        u32 p = (u32)(((2 * y + 1) * (u64)kH * 256) / (2 * h)); p = p < 128 ? 0 : p - 128; u32 iy = p >> 8, fy = p & 255; if (iy >= kH - 1) iy = kH - 2, fy = 256;
        const u32 *a = s_canvas + iy * kW, *b = a + kW; u32* o = out + y * w;
        for (int x = 0; x < w; x++) {
            u32 i = ix[x], f = fx[x]; auto row = [&](u32 p0, u32 p1, u32& rb, u32& g) { rb = (((p0 & 0xff00ff) * (256 - f) + (p1 & 0xff00ff) * f) >> 8) & 0xff00ff; g = (((p0 >> 8 & 255) * (256 - f) + (p1 >> 8 & 255) * f) >> 8); };
            u32 r0, g0, r1, g1; row(a[i], a[i + 1], r0, g0); row(b[i], b[i + 1], r1, g1);
            o[x] = (((r0 * (256 - fy) + r1 * fy) >> 8) & 0xff00ff) | ((g0 * (256 - fy) + g1 * fy) >> 8) << 8 | 0xff000000;
        }
    }
}
static void StretchPart(const ItemsArea& a, int w, int h) {               // the same for a part of the picture, which is stored without gaps
    u32* o = (u32*)s_frame + a.at; if (w == kW) { for (int y = 0; y < a.h; y++) memcpy(o + y * a.w, s_canvas + (a.y + y) * kW + a.x, a.w * 4); return; }
    for (int y = a.y; y < a.y + a.h; y++) {
        u32 p = (u32)(((2 * y + 1) * (u64)kH * 256) / (2 * h)) - 128, fy = p & 255; const u32 *r0 = s_canvas + (p >> 8) * kW, *r1 = r0 + kW;
        for (int x = a.x; x < a.x + a.w; x++) {
            u32 q = (u32)(((2 * x + 1) * (u64)kW * 256) / (2 * w)) - 128, i = q >> 8, f = q & 255; auto row = [&](u32 p0, u32 p1, u32& rb, u32& g) { rb = (((p0 & 0xff00ff) * (256 - f) + (p1 & 0xff00ff) * f) >> 8) & 0xff00ff; g = (((p0 >> 8 & 255) * (256 - f) + (p1 >> 8 & 255) * f) >> 8); };
            u32 b0, g0, b1, g1; row(r0[i], r0[i + 1], b0, g0); row(r1[i], r1[i + 1], b1, g1); *o++ = (((b0 * (256 - fy) + b1 * fy) >> 8) & 0xff00ff) | ((g0 * (256 - fy) + g1 * fy) >> 8) << 8 | 0xff000000;
        }
    }
}
// While the page fades, a new picture is needed every frame. The game leaves no memory for a second one, so the slow half (making the rows wider)
// is done once, into the memory of the network, which is never open during a fade. The rest is quick.
static_assert(sizeof g_netPool >= 1920 * kH * 4);
static void Widen(int w) {
    u32* o = (u32*)g_netPool; for (int y = 0; y < kH; y++) { const u32* a = s_canvas + y * kW; for (int x = 0; x < w; x++) {
        u32 p = (u32)(((2 * x + 1) * (u64)kW * 256) / (2 * w)); p = p < 128 ? 0 : p - 128; u32 i = p >> 8, f = p & 255; if (i >= kW - 1) i = kW - 2, f = 256;
        u32 rb = (((a[i] & 0xff00ff) * (256 - f) + (a[i + 1] & 0xff00ff) * f) >> 8) & 0xff00ff, g = ((a[i] >> 8 & 255) * (256 - f) + (a[i + 1] >> 8 & 255) * f) >> 8; *o++ = rb | g << 8 | 0xff000000; } }
}
static void Fade(int w, int h, int light) {
    const u8* rows = w == kW ? (u8*)s_canvas : g_netPool; uint8x8_t l = vdup_n_u8(light / 2); uint8x16_t solid = vreinterpretq_u8_u32(vdupq_n_u32(0xff000000));
    for (int y = 0; y < h; y++) {
        u32 p = (u32)(((2 * y + 1) * (u64)kH * 256) / (2 * h)); p = p < 128 ? 0 : p - 128; u32 iy = p >> 8, fy = p & 255; if (iy >= kH - 1) iy = kH - 2, fy = 256;
        const u8 *a = rows + iy * w * 4, *b = a + w * 4; u8* o = s_frame + y * w * 4; uint8x8_t f1 = vdup_n_u8(fy / 2), f0 = vdup_n_u8(128 - fy / 2);
        for (int x = 0; x < w * 4; x += 16) {
            uint8x16_t s = vld1q_u8(a + x), t = vld1q_u8(b + x);
            uint8x8_t lo = vshrn_n_u16(vmlal_u8(vmull_u8(vget_low_u8(s), f0), vget_low_u8(t), f1), 7), hi = vshrn_n_u16(vmlal_u8(vmull_u8(vget_high_u8(s), f0), vget_high_u8(t), f1), 7);
            vst1q_u8(o + x, vorrq_u8(solid, vcombine_u8(vshrn_n_u16(vmull_u8(lo, l), 7), vshrn_n_u16(vmull_u8(hi, l), 7))));
        }
    }
}
// Reads one picture of a Mii that the game has already drawn. The graphics chip copies it, and three frames later it is certainly there.
static void FetchFace(void* queue) {
    static int wait, w, h; if (wait) { if (--wait) return; p_PoolRefresh(&s_shotPool, 0, sizeof s_shot); FaceTake((const u32*)s_shot, w, h); return; }
    void* t = FaceTexture(); if (!t || !Make()) return; w = p_TexWidth(t); h = p_TexHeight(t); static bool told; if (!told) { told = true; Log("picture of a Mii: width", "", w); Log("picture of a Mii: format", "", p_TexFormat(t)); }
    if (w < kFace || h < kFace || w > 256 || h > 256) { FaceTake(nullptr, w, h); return; }
    void* c = &s_cmd[4]; Region r = {0, 0, 0, w, h, 1}; p_CmdMemory(c, &s_cmdPool, 4 * sizeof s_cmdMem[0], sizeof s_cmdMem[0]); p_CmdControl(c, s_control[4], sizeof s_control[0]); p_CmdBegin(c);
    p_CmdBarrier(c, 1 | 0x10); p_CmdRow(c, w * 4); p_CmdFetch(c, t, nullptr, &r, p_PoolAddress(&s_shotPool), 0); p_CmdBarrier(c, 1 | 0x10); u64 handle = p_CmdEnd(c); p_Submit(queue, 1, &handle); wait = 4;
}
static void My_Present(void* queue, void* window, int index) {
    g_presents++; FetchFace(queue);
    if (MenuVisible() && index >= 0 && index < s_texCount && s_tex[index] && Make()) {
        void* t = s_tex[index]; int w = p_TexWidth(t), h = p_TexHeight(t); static int lw, lh;
        Rect v = {0, 0, 0, 0}; p_WindowCrop(window, &v);                // handheld: the game keeps a 1920 x 1080 picture and shows 1280 x 720 of it
        if (v.w > 0 && v.h > 0 && v.x >= 0 && v.y >= 0 && v.x + v.w <= w && v.y + v.h <= h) { w = v.w; h = v.h; } else v.x = v.y = 0;
        if (w <= 1920 && h <= 1080) {
            static bool fading; bool fresh = MenuFrame(s_canvas) || w != lw || h != lh; int light = MenuLight(); lw = w; lh = h;
            // ELSA's thread may be reading a file into the memory of the network. The console takes that memory away from the game during the read,
            // so it must not even be looked at then. The page of the courts is completely black for that time.
            if (light < 256 && (!light || (PickerOpen() && PickBusy()))) { u32* o = (u32*)s_frame; for (int i = 0; i < w * h; i++) o[i] = 0xff000000; fading = false; fresh = true; }
            else if (light < 256 && !(w & 3)) { if ((fresh || !fading) && w != kW) Widen(w); Fade(w, h, light); fading = fresh = true; } else if (fresh || fading) { Stretch(w, h); fading = false; fresh = true; }
            if (fresh) p_PoolFlush(&s_pool, 0, (size_t)w * h * 4);
            int k = s_turn = (s_turn + 1) % 4; void* c = &s_cmd[k]; Region r = {v.x, v.y, 0, w, h, 1};
            p_CmdMemory(c, &s_cmdPool, k * sizeof s_cmdMem[0], sizeof s_cmdMem[0]); p_CmdControl(c, s_control[k], sizeof s_control[0]); p_CmdBegin(c);
            p_CmdBarrier(c, 1 | 0x10); p_CmdRow(c, w * 4); p_CmdCopy(c, s_address, t, nullptr, &r, 0); p_CmdBarrier(c, 1 | 0x10);
            u64 handle = p_CmdEnd(c); p_Submit(queue, 1, &handle);
        }
    }
    else if (ItemsVisible() && index >= 0 && index < s_texCount && s_tex[index] && Make()) {     // the page "Custom Items" on the Customize screen
        void* t = s_tex[index]; int w = p_TexWidth(t), h = p_TexHeight(t); Rect v = {0, 0, 0, 0}; p_WindowCrop(window, &v);
        if (v.w > 0 && v.h > 0 && v.x >= 0 && v.y >= 0 && v.x + v.w <= w && v.y + v.h <= h) { w = v.w; h = v.h; } else v.x = v.y = 0;
        static ThumbLine line[400]; static ItemsArea area; bool fresh = false; int n = ItemsParts(s_canvas, w, h, line, 400, fresh, area);
        if (n) {
            if (fresh) { StretchPart(area, w, h); p_PoolFlush(&s_pool, area.at * 4l, (size_t)area.w * area.h * 4); }
            int k = s_turn = (s_turn + 1) % 4; void* c = &s_cmd[k]; p_CmdMemory(c, &s_cmdPool, k * sizeof s_cmdMem[0], sizeof s_cmdMem[0]); p_CmdControl(c, s_control[k], sizeof s_control[0]); p_CmdBegin(c); p_CmdBarrier(c, 1 | 0x10); p_CmdRow(c, area.w * 4);
            for (int i = 0; i < n; i++) { Region r = {v.x + line[i].x, v.y + line[i].y, 0, line[i].w, line[i].h, 1}; p_CmdCopy(c, s_address + line[i].at, t, nullptr, &r, 0); }
            p_CmdBarrier(c, 1 | 0x10); static bool told; if (!told) { told = true; if (auto used = Get<size_t (*)(const void*)>("nvnCommandBufferGetCommandMemoryUsed")) Log("Custom Items: parts of the page", "", n), Log("command memory used, of 65536", "", (long)used(c)); }
            u64 handle = p_CmdEnd(c); p_Submit(queue, 1, &handle);
        }
    }
    else if ((CourtCount() || ChipsOpen()) && index >= 0 && index < s_texCount && s_tex[index] && Make()) {      // Match Settings: the small picture in the row "Map Selector" and the buttons beside OK
        void* t = s_tex[index]; int w = p_TexWidth(t), h = p_TexHeight(t); Rect v = {0, 0, 0, 0}; p_WindowCrop(window, &v);
        if (v.w > 0 && v.h > 0 && v.x >= 0 && v.y >= 0 && v.x + v.w <= w && v.y + v.h <= h) { w = v.w; h = v.h; } else v.x = v.y = 0;
        static ThumbLine line[3][kThumbLines]; static ItemsArea area[2]; bool fresh = false; int n[3] = {}; if (w <= 1920 && h <= 1080) {
            if (CourtCount()) n[0] = CourtThumb((u32*)s_frame, w, h, line[0], fresh); if (n[0] && fresh) p_PoolFlush(&s_pool, 0, 4 * 0x20000);
            for (int s = 0; s < 2; s++) { fresh = false; n[1 + s] = ChipParts(s, s_canvas, w, h, line[1 + s], fresh, area[s]); if (n[1 + s] && fresh) { StretchPart(area[s], w, h); p_PoolFlush(&s_pool, area[s].at * 4l, (size_t)area[s].w * area[s].h * 4); } } }
        if (n[0] + n[1] + n[2]) {
            int k = s_turn = (s_turn + 1) % 4; void* c = &s_cmd[k]; p_CmdMemory(c, &s_cmdPool, k * sizeof s_cmdMem[0], sizeof s_cmdMem[0]); p_CmdControl(c, s_control[k], sizeof s_control[0]); p_CmdBegin(c); p_CmdBarrier(c, 1 | 0x10);
            for (int s = 0; s < 3; s++) if (n[s]) { p_CmdRow(c, s ? area[s - 1].w * 4 : 1024); for (int i = 0; i < n[s]; i++) { auto& l = line[s][i]; Region r = {v.x + l.x, v.y + l.y, 0, l.w, l.h, 1}; p_CmdCopy(c, s_address + l.at, t, nullptr, &r, 0); } }
            p_CmdBarrier(c, 1 | 0x10); static bool told; if (!told) { told = true; if (auto used = Get<size_t (*)(const void*)>("nvnCommandBufferGetCommandMemoryUsed")) Log("Match Settings: parts drawn by ELSA", "", n[0] + n[1] + n[2]), Log("command memory used, of 65536", "", (long)used(c)); }
            u64 handle = p_CmdEnd(c); p_Submit(queue, 1, &handle);
        }
    }
    o_present(queue, window, index);
}
static void My_SetTextures(void* builder, int n, void* const* t) { s_texCount = n > 8 ? 8 : n; for (int i = 0; i < s_texCount; i++) s_tex[i] = t[i]; o_setTextures(builder, n, t); }
static void* My_Get(void* device, const char* name) {
    if (device) s_device = device; void* p = s_get(device, name); if (!p) return p;
    if (StrEq(name, "nvnDeviceGetProcAddress")) return (void*)My_Get;
    if (StrEq(name, "nvnQueuePresentTexture")) { o_present = (decltype(o_present))p; return (void*)My_Present; }
    if (StrEq(name, "nvnWindowBuilderSetTextures")) { o_setTextures = (decltype(o_setTextures))p; return (void*)My_SetTextures; }
    return p;
}
void* GfxBootstrap(const char* name) { void* p = nvnBootstrapLoader(name); if (p && StrEq(name, "nvnDeviceGetProcAddress")) { s_get = (decltype(s_get))p; return (void*)My_Get; } return p; }

// ---------------------------------------------------------------- controllers: while the menu is open the game sees no buttons
using namespace nn::hid; static u32 s_release;
template <class S, int kind> static int States(S* out, int room, const u32& id) {
    int n = PadStates(out, room, id); if (n < 0) n = GetNpadStates(out, room, id); if (n <= 0) return n;
    bool menu = MenuVisible(); u64 all = out[0].buttons; if (menu) MenuInput(out[0].buttons, out[0].lx, out[0].ly, kind * 9 + (id < 8 ? id : 8));
    bool items = ItemsOpen(); if (items) ItemsInput(kind * 9 + (id < 8 ? id : 8), all, out[0].lx, out[0].ly);
    u32 bit = 1u << (id & 31); if (menu || items || MenuVisible()) s_release = ~0u; else if (!(all & 0xffff)) s_release &= ~bit;      // the button that closed the menu must not reach the game
    if (menu || items || (s_release & bit)) for (int i = 0; i < n; i++) { out[i].buttons = items ? out[i].buttons & 0x300 : 0; out[i].lx = out[i].ly = out[i].rx = out[i].ry = 0; }
    return n;
}
void HookInput() {
    At<void*>(0x360ec40) = (void*)States<NpadFullKeyState, 0>; At<void*>(0x360ec48) = (void*)States<NpadJoyLeftState, 1>; At<void*>(0x360ec50) = (void*)States<NpadJoyRightState, 2>;
    At<void*>(0x360ec58) = (void*)States<NpadHandheldState, 3>; At<void*>(0x360ec60) = (void*)States<NpadJoyDualState, 4>;
}
