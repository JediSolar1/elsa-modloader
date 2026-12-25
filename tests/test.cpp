// Runs ELSA's mod loading, number giving, file serving, save protection and menu on a PC, with folders in place of the SD card and the game's files.
extern "C" __declspec(dllimport) int __stdcall VirtualProtect(void*, size_t, unsigned long, unsigned long*);
#include <sstream>
#include <filesystem>
#include <map>
#include <fstream>
#include <vector>
#include <string>
#include "../source/ui.hpp"
namespace fsys = std::filesystem; using std::string; static string SdDir, RomDir; const u8* g_uiFile;
static string Real(const char* p) { string s = p; if (s.starts_with("elsa:/")) return SdDir + s.substr(5); if (s.starts_with("content:/Model/Ply_Clothes19.product")) return SdDir + "/shader-stand-in"; if (s.starts_with("content:/")) return RomDir + "/" + s.substr(9); return s; }
#define CHECK(x) do { if (!(x)) { printf("WRONG line %d: %s\n", __LINE__, #x); s_bad++; } } while (0)
static int s_bad; struct Stop {}; static int s_ops, s_cutAt; static bool s_cutPower, s_cutHit;
static bool Cut() { if (++s_ops != s_cutAt) return false; s_cutHit = true; if (s_cutPower) throw Stop(); return true; }      // this change on the SD card fails, or the power goes off before it
namespace nn::fs {
struct Dir { std::vector<fsys::directory_entry> e; size_t at = 0; };
Result MountSdCardForDebug(const char*) { return 0; } Result MountRom(const char*, void*, size_t) { return 0; }
Result OpenFile(FileHandle* h, const char* p, int m) { auto r = Real(p); if (!fsys::is_regular_file(r)) return 1; h->h = fopen(r.c_str(), m == 1 ? "rb" : "r+b"); return h->h ? 0 : 1; }
void CloseFile(FileHandle h) { fclose((FILE*)h.h); } Result GetFileSize(long* n, FileHandle h) { fseek((FILE*)h.h, 0, 2); *n = ftell((FILE*)h.h); return 0; }
Result ReadFile(FileHandle h, long o, void* b, size_t n) { fseek((FILE*)h.h, o, 0); return fread(b, 1, n, (FILE*)h.h) != n; }
Result WriteFile(FileHandle h, long o, const void* b, size_t n, const WriteOption&) { fseek((FILE*)h.h, o, 0); return fwrite(b, 1, n, (FILE*)h.h) != n; }
Result CreateFile(const char* p, long n) { if (Cut()) return 1; auto r = Real(p); if (fsys::exists(r)) return 1; FILE* f = fopen(r.c_str(), "wb"); if (!f) return 1; fclose(f); fsys::resize_file(r, n); return 0; }
Result DeleteFile(const char* p) { if (Cut()) return 1; std::error_code e; return !fsys::is_regular_file(Real(p)) || !fsys::remove(Real(p), e); } Result DeleteDirectory(const char* p) { if (Cut()) return 1; std::error_code e; return !fsys::remove(Real(p), e); }
Result CreateDirectory(const char* p) { std::error_code e; return !fsys::create_directory(Real(p), e); } Result RenameFile(const char* a, const char* b) { if (Cut()) return 1; std::error_code e; if (fsys::exists(Real(b))) return 1; fsys::rename(Real(a), Real(b), e); return !!e; }
Result RenameDirectory(const char* a, const char* b) { return RenameFile(a, b); }
Result OpenDirectory(DirectoryHandle* d, const char* p, int m) { auto r = Real(p); if (!fsys::is_directory(r)) return 1; auto* x = new Dir; for (auto& e : fsys::directory_iterator(r)) if (e.is_directory() ? m & 1 : m & 2) x->e.push_back(e); d->h = x; return 0; }
Result ReadDirectory(long* n, DirectoryEntry* o, DirectoryHandle d, long room) { auto* x = (Dir*)d.h; *n = 0; while (*n < room && x->at < x->e.size()) { auto& e = x->e[x->at++]; auto& t = o[(*n)++]; memset(&t, 0, sizeof t); strcpy(t.name, e.path().filename().string().c_str()); t.type = e.is_directory() ? 0 : 1; } return 0; }
void CloseDirectory(DirectoryHandle d) { delete (Dir*)d.h; }
Result GetEntryType(DirectoryEntryType* t, const char* p) { auto r = Real(p); if (!fsys::exists(r)) return 1; *t = fsys::is_directory(r) ? DirectoryEntryType_Directory : DirectoryEntryType_File; return 0; }
}
static void (*s_worker)(void*); static int s_sleeps;
namespace nn::os { Result CreateThread(ThreadType*, void (*f)(void*), void*, void*, size_t, int) { s_worker = f; return 0; } void StartThread(ThreadType*) {} void SleepThread(nn::TimeSpan) { if (++s_sleeps > 8) throw Stop(); } }
static string s_repo, s_own; static int s_net;
bool NetOpen() { CHECK(!s_net); s_net = 1; return true; } void NetClose() { s_net = 0; }
long NetGet(const char* p, bool (*sink)(const void*, long), long most) { CHECK(s_net); std::ifstream f(*p == '/' ? s_own + p : s_repo + "/" + p, std::ios::binary); if (!f) return -1; std::vector<char> b((std::istreambuf_iterator<char>(f)), {}); if ((long)b.size() > most) return -1; for (size_t i = 0; i < b.size(); i += 1000) if (!sink(b.data() + i, (long)std::min<size_t>(1000, b.size() - i))) return -1; return (long)b.size(); }
static void RunWorker() { s_sleeps = 0; try { s_worker(nullptr); } catch (Stop&) {} }
void* GfxBootstrap(const char*) { return nullptr; } void HookInput() {}
// the game's side
static u8 s_mgr[0x3000]; static u8 s_saved[2][30]; static const u8* s_queued; struct Text2 { const char16_t* text; s32 length, index; u32 file, pad; };
extern "C" {
void ElsaModuleInit(); u32 hk_GetEquipState(u32, u8, s32); void AppendAdded(void*); u32 hk_SizeFind(void*, const char* const*); void hk_LoadProfile(u8*, const s32*); void hk_SaveProfile(u8*, const void*, const s32*); bool FindOwnText(const void*, const char*, Text2*);
u32 orig_GetEquipState(u32, u8, s32) { return 1; } void orig_SetEquipState(u32, u8, s32, u32) {} void orig_MoveToFront(void*, const u8*, s32, u32) {} u32 orig_SizeFind(void*, const char* const*) { return 777; }
static u8* Prof(const s32* w) { return s_mgr + (*(const u8*)w ? 0x938 : 0x78) + w[1] * 0x118 + 0x80; }
void orig_LoadProfile(u8*, const s32* w) { Prof(w)[2] = s_saved[*(const u8*)w][w[1]]; } void orig_SaveProfile(u8*, const u8* e, const s32* w) { memmove(Prof(w), e, 0x74); s_saved[*(const u8*)w][w[1]] = e[2]; s_queued = e + 0x18; }
// Like the game: the Mii data is only read when the queue runs, after the caller has returned.
__declspec(noinline) static void UseStack() { volatile u8 x[0x2000]; for (int i = 0; i < 0x2000; i++) x[i] = 0xEE; }
static bool MiiSaved(u8 v) { UseStack(); for (int i = 0; i < 0x5c; i++) if (s_queued[i] != v) return false; return true; }
void CallFindText(Text2* o, const void*, const char* l) { static std::map<string, std::u16string> k; auto& s = k[l]; if (s.empty()) for (const char* c = l; *c; c++) s += (char16_t)*c; o->text = s.c_str(); o->length = (s32)s.size(); }
}
static string Str(const Text2& t) { string s; for (int i = 0; i < t.length; i++) s += (char)t.text[i]; return s; }
static u32 s_canvas[kW * kH];
static void Picture(const char* name) { MenuFrame(s_canvas); std::ofstream f(string(name) + ".rgba", std::ios::binary); f.write((char*)s_canvas, sizeof s_canvas); }
static void Press(int bit) { for (int i = 0; i < 3 || (i < 30 && MenuLight() < 256); i++) { MenuInput(0, 0, 0); MenuFrame(s_canvas); } MenuInput(1ull << bit, 0, 0); MenuFrame(s_canvas); MenuInput(0, 0, 0); MenuFrame(s_canvas); MenuInput(0, 0, 0); }
template <class T> static T Slot(u32 o) { return (T)At<void*>(o); }
// ---- controllers: player 1 has a Pro Controller without a sensor, nobody else is there
namespace nn::hid {
static u32 s_allowed; NpadStyleSet GetNpadStyleSet(const u32& id) { return {id == 0 && s_allowed & 1 ? 1u : 0u}; } void SetSupportedNpadStyleSet(NpadStyleSet s) { s_allowed = s.bits; }
int GetNpadStates(NpadFullKeyState* o, int n, const u32&) { for (int i = 0; i < n; i++) { memset(o + i, 0, sizeof *o); o[i].number = 100 - i; o[i].attr = 1; o[i].buttons = 0x241; o[i].lx = 20000; } return n; }
int GetSixAxisSensorHandles(SixAxisSensorHandle* h, int room, const u32& id, NpadStyleSet s) { h[0].v = s.bits << 8 | id << 4 | 1; if (room > 1) h[1].v = h[0].v + 1; return s.bits == 4 ? 2 : 1; } void StartSixAxisSensor(const SixAxisSensorHandle&) {}
int GetSixAxisSensorStates(SixAxisSensorState* o, int n, const SixAxisSensorHandle&) { memset(o, 0, n * sizeof *o); return n; } bool IsSixAxisSensorDeviceNewlyAssigned(const SixAxisSensorHandle&) { return true; } bool IsFirmwareUpdateAvailableForSixAxisSensor(const SixAxisSensorHandle&) { return true; }
Result ShowControllerSupport(ControllerSupportResultInfo*, const ControllerSupportArg&) { return 77; } Result GetNpadControllerColor(NpadControllerColor*, const u32&) { return 5; } Result GetNpadControllerColor(NpadControllerColor*, NpadControllerColor*, const u32&) { return 5; }
}
static void WriteText(const string& s) { s_sleeps = 0; std::ofstream(SdDir + "/elsa/control/in.txt", std::ios::binary) << s; }
static string ReadText() { std::ifstream f(SdDir + "/elsa/control/out.txt"); string s; std::getline(f, s); return s; }
static void TestPads() {
    using namespace nn::hid; auto style = (NpadStyleSet (*)(const u32&))At<void*>(0x360ec38); auto allow = (void (*)(NpadStyleSet))At<void*>(0x360ec30); auto handles = (int (*)(SixAxisSensorHandle*, int, const u32&, NpadStyleSet))At<void*>(0x360ec68);
    auto sensor = (int (*)(SixAxisSensorState*, int, const SixAxisSensorHandle&))At<void*>(0x360d6a0); auto support = (Result (*)(ControllerSupportResultInfo*, const ControllerSupportArg&))At<void*>(0x360f508); static NpadState t[16]; static SixAxisSensorState m[16]; ControllerSupportResultInfo info; ControllerSupportArg arg{1, 1};
    g_padOn = false; allow({4}); CHECK(s_allowed == 4 && style(0).bits == 0); g_padOn = true; PadStep(true); allow({4}); CHECK(s_allowed == 5); CHECK(style(0).bits == 4 && style(1).bits == 0 && style(0x20).bits == 0);
    CHECK(PadStates(t, 16, 0) == 16 && t[0].attr == 0x15 && t[0].buttons == 0x241 && t[0].lx == 20000); CHECK(PadStates(t, 16, 1) == -1); SixAxisSensorHandle h[2]; CHECK(handles(h, 2, 0, {4}) == 2);
    CHECK(sensor(m, 16, h[1]) == 16 && m[0].attr == 1 && m[0].acc[2] == -1 && m[0].gyro[0] != 0 && m[0].number - m[1].number == 1); CHECK(support(&info, arg) == 0 && info.players == 1); arg.least = arg.most = 2; CHECK(support(&info, arg) == 77);
    allow({0x18}); CHECK(style(0).bits == 0x10); PadStates(t, 16, 0); CHECK(t[0].attr == 0x11 && t[0].rx == 20000 && !t[0].lx && t[0].buttons == (0x201 | 1 << 26)); allow({4});
    // the PC takes players 1 and 2: button A for 3 frames, then a quarter turn to the left in half a second
    WriteText("id 41\np 3\no 1\ns 3 1 1 0 0 0 32767\ns 30 1 0 0 0 0 0 500 0 0 0 0 500\ns 5 1 0 0 0 0 0\nend\n"); PadStep(); CHECK(ReadText() == "running 41"); int pressed = 0; s64 last = 0; bool rising = true;
    for (int f = 0; f < 3; f++) { CHECK(style(0).bits == 4); PadStates(t, 16, 0); pressed += t[0].buttons & 1; CHECK(t[0].buttons & 1 << 21); } CHECK(pressed == 3 && style(1).bits == 4); handles(h, 2, 0, {4}); CHECK(support(&info, arg) == 0 && info.players == 2);
    for (int f = 0; f < 45; f++) { style(0); PadStates(t, 16, 0); CHECK(!(t[0].buttons & 1)); sensor(m, 16, h[1]); rising &= !last || (m[0].number > last && m[0].number - last < 5); last = m[0].number; } CHECK(rising);
    printf("after a quarter turn: x axis %.3f %.3f %.3f  y axis %.3f %.3f %.3f\n", m[0].dir[0][0], m[0].dir[0][1], m[0].dir[0][2], m[0].dir[1][0], m[0].dir[1][1], m[0].dir[1][2]); CHECK(m[0].dir[0][1] > .99f && m[0].dir[1][0] < -.99f && m[0].acc[2] < -.99f && fabsf(m[0].acc[0]) < .01f);
    sensor(m, 16, h[0]); CHECK(m[0].dir[0][0] > .99f); PadStep(); CHECK(ReadText() == "done 41"); WriteText("id 42\nx\nend"); PadStep(); CHECK(ReadText() == "bad 42 line 2"); WriteText("id 43\np 0\n"); PadStep(); CHECK(ReadText() == "bad 42 line 2"); WriteText("id 43\np 0\nend"); PadStep(); style(0); PadStep(); CHECK(ReadText() == "done 43"); CHECK(style(1).bits == 0);
    At<u32>(0x370e270) = 1; s_allowed = 1; CHECK(style(0).bits == 1 && PadStates(t, 16, 0) == -1); At<u32>(0x370e270) = 0; g_padOn = false;
}
// ---- ELSA's own update, with the power cut before every single change on the SD card
static string All(const string& p) { std::ifstream f(p, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }
static void Put(const string& p, const string& s) { fsys::create_directories(fsys::path(p).parent_path()); std::ofstream(p, std::ios::binary) << s; }
static string Sum(const string& s) { u64 h = 0xcbf29ce484222325; for (u8 c : s) h = (h ^ c) * 0x100000001b3; char t[60]; sprintf(t, "%d %016llx", (int)s.size(), (unsigned long long)h); return t; }
static const string s_name[] = {"npdm.bin", "plugin.bin", "patch.ips"}; static string s_now[] = {"new npdm!", string(70000, 'n'), "new patch!"};
static void Offer(int damage) { string l = "format = 1\nversion = 99.0.1\nabout = Test.\n"; for (int i = 0; i < 3; i++) { l += s_name[i] + " = " + Sum(s_now[i]) + "\n"; Put(s_own + "/update/" + s_name[i], i == damage ? s_now[i].substr(1) + "x" : s_now[i]); } Put(s_own + "/update/update.ini", l); }
static void TestOwnUpdate(const string& out) {
    const string live[] = {SdDir + "/atmosphere/contents/0100D2F00D5C0000/exefs/main.npdm", SdDir + "/atmosphere/contents/0100D2F00D5C0000/exefs/subsdk1", SdDir + "/atmosphere/exefs_patches/ELSA - Modloader/2F6883E890A578CE341BF36530F0883B705C4834.ips"};
    string was[] = {"old npdm", string(5000, 'o'), "old patch"}; auto& now = s_now; int cuts = 0, finished = 0, stock = 0;
    auto reset = [&] { for (int i = 0; i < 3; i++) Put(live[i], was[i]); fsys::remove_all(SdDir + "/elsa/update"); fsys::remove_all(SdDir + "/elsa/old"); g_updateReady = false; g_store[0].state = 4; };
    auto is = [&](string* v) { return All(live[0]) == v[0] && All(live[1]) == v[1] && All(live[2]) == v[2]; };
    auto cut = [&](int at, bool power) { s_cutAt = at; s_cutPower = power; s_ops = 0; StoreGet(0); s_sleeps = 0; bool hit = false; try { s_worker(nullptr); } catch (Stop&) { hit = s_cutHit; } s_cutAt = 0; s_cutHit = false; s_net = 0; return hit; };
    for (int f = 0; f < 5; f++) { static Mod m; Put(SdDir + "/elsa/mods/test.format/mod.ini", "format = " + std::to_string(f) + "\nid = test.format\nname = Format\ntype = courts\n"); CHECK(LoadMod("test.format", m) == (f >= 1 && f <= 3)); } fsys::remove_all(SdDir + "/elsa/mods/test.format");   // 2: made for 0.2.0 or later, 3: for 0.3.0 or later
    CHECK(g_store[0].state == 1 && StrEq(g_store[0].id, "elsa"));
    for (int d = 0; d < 3; d++) { Offer(d); reset(); cut(0, false); CHECK(g_store[0].state == 5 && is(was) && !g_updateReady && !fsys::exists(SdDir + "/elsa/update")); }
    Offer(-1); for (int keep = 0; keep < 2; keep++) {                   // keep: the npdm is the same in both versions
        if (keep) was[0] = now[0]; reset(); cut(0, false); CHECK(g_store[0].state == 1 && is(now) && g_updateReady && !fsys::exists(SdDir + "/elsa/update")); int ops = s_ops; CHECK(ops > 10);
        for (int at = 1; at <= ops; at++) for (int power = 0; power < 2; power++) {
            reset(); bool hit = cut(at, power); CHECK(hit || !power); cuts++; bool plugin = All(live[1]) == was[1] || All(live[1]) == now[1], npdm = All(live[0]) == was[0] || All(live[0]) == now[0], patch = fsys::exists(live[2]);
            CHECK(!patch || (plugin && npdm)); if (patch) CHECK(is(was) || is(now));      // the patch is only there with the plugin and the settings it belongs to
            if (!power) { CHECK(is(was) || is(now)); CHECK(g_updateReady == is(now) || is(was)); continue; }
            if (!plugin || !npdm) { stock++; continue; }                  // the game starts without ELSA
            g_updateReady = false; FinishOwnUpdate(); CHECK(is(was) || is(now)); CHECK(!fsys::exists(SdDir + "/elsa/update")); finished++;
        }
    }
    printf("own update: %d interruptions, %d finished or undone at the next start, %d leave the game without ELSA\n", cuts, finished, stock); g_updateReady = false;
}
extern "C" u64 nnosGetSystemTick() { static u64 t = 88172645463325252ull; t ^= t << 13; t ^= t >> 7; t ^= t << 17; return t; }
alignas(0x1000) u8 g_netPool[0x600000];
#include "courts.hpp"
#include "hats.hpp"
#include "items.hpp"
#include "gear.hpp"
#include "tryon.hpp"
#include "cpus.hpp"
#include "hands.hpp"
// ---- tennis rackets: a made-up player with the fields that the game code reads
static s32 s_attachModel, s_attachBone, s_attachCalls; static void* s_attached; static s32 s_startCalls;
struct RacketModel { void** table; const char* name; std::map<string, int> bones; u8 pad[0x300]; };
static s32 RacketFind(RacketModel* m, const char** n) { auto i = m->bones.find(*n); return i == m->bones.end() ? -1 : i->second; }
static const char* RacketName(RacketModel* m) { return m->name; } static s32 RacketMaterials(void*) { return 1; } static void* RacketUnit(void** part) { return part[1]; }
static void RacketShow(u8* m, s32 i, bool on) { u32* w = *(u32**)(m + 0x110); *w = (*w & ~(1u << i)) | (u32)on << i; }
static bool RacketAttach(void*, void* m, s16* b, bool) { s_attached = m; s_attachModel = b[0]; s_attachBone = b[1]; s_attachCalls++; return true; }
struct SubArg { u8* actor; const char** fmdb; const char** bone; f32 *scale, *rotation; const char** key; s32 room; };
static s32 RacketSubs(SubArg* a) { a->fmdb[0] = "stock"; a->bone[0] = "ItemPoint_R"; return 1; } static void RacketStart(u8*) { s_startCalls++; } static void RacketUpdate(u8* d) { u8* p = *(u8**)(d + 0x308); d[0x451] = *(s32*)(p + 0x688) == 1; }
static void BeforeRackets() { At<void*>(0x362f8e8) = (void*)RacketSubs; At<void*>(0x3541cc8) = (void*)RacketStart; At<void*>(0x3541ce0) = (void*)RacketUpdate;
    u8* c = g_main + 0x2019af8; unsigned long old; VirtualProtect(c, 16, 0x40, &old); c[0] = 0x48; c[1] = 0xb8; void* f = (void*)RacketAttach; memcpy(c + 2, &f, 8); c[10] = 0xff; c[11] = 0xe0; }      // mov rax, f; jmp rax
static void TestRackets() {
    Mod* m = nullptr; for (int i = 0; i < g_modCount; i++) if (g_mods[i].type == TennisRacket && g_mods[i].active) m = &g_mods[i]; CHECK(m); if (!m) return;
    static u8 actor[0x800], board[0x500], info[0x200], comp[0x40]; static u8* parts[14]; static struct { u32 h, i; } slot[7]; static u8* val[3]; static u8** pm = (u8**)calloc(1, 0x9000); At<void*>(0x36a86b0) = pm; u8* mgr = (u8*)pm;
    *(const char**)(actor + 0x18) = "TennisPlayer"; *(u8***)(actor + 0x200) = parts; parts[0] = comp; *(u8**)(comp + 0x10) = board; *(void**)(board + 0x2b8) = slot; *(u32*)(board + 0x2c4) = 7; *(u32*)(board + 0x288) = 3; *(u8***)(board + 0x290) = val;
    u32 h = 0x739e9c1a; for (auto& x : slot) x = {1, 0}; slot[(h % 7 + 2) % 7] = {h, 2}; val[2] = info; auto list = (u8**)(mgr + 0x8158); for (int i = 0; i < 8; i++) list[i] = mgr + 0x78 + i * 0x118; for (int i = 0; i < 30; i++) list[8 + i] = mgr + 0x938 + i * 0x118; list[50] = mgr + 0x5000;
    const char *f[32], *b[32], *k[32]; f32 sc[96], ro[96]; SubArg a{actor, f, b, sc, ro, k, 32}; auto ask = [&](s32 user, s32 prof) { *(s32*)(info + 8) = user; *(s32*)(info + 0xc) = prof; f[0] = f[1] = ""; return Slot<s32 (*)(SubArg*)>(0x362f8e8)(&a); };
    string want = string("Work/Model/Item/Tennis/") + m->racket[0] + "/output/" + m->racket[0] + ".fmdb", other = string("Work/Model/Item/Tennis/") + m->racket[1] + "/output/" + m->racket[1] + ".fmdb";
    CHECK(ask(0, 0) == 2 && want == f[0] && other == f[1] && StrEq(b[1], "ItemPoint_L")); CHECK(ask(0, 8) == 2); CHECK(ask(-1, 0) == 2 && want == f[0]); list[60] = mgr + 0x2a08; list[61] = mgr + 0x2a08 + 15 * 0x118; CHECK(ask(-1, 60) == 1 && StrEq(f[0], "stock")); CHECK(ask(-1, 61) == 1); ChooseRacket(false, 0, "stock"); CHECK(ask(-1, 0) == 1 && ask(-1, 1) == 2); ChooseRacket(false, 0, "");      /* second character of a person; two computer players; two people with different rackets */ CHECK(ask(0, -1) == 1); CHECK(ask(0, 50) == 1); CHECK(ask(0, 70) == 1);
    ChooseRacket(true, 0, "stock"); CHECK(ask(0, 8) == 1); CHECK(ask(0, 9) == 2 && ask(0, 0) == 2); ChooseRacket(true, 0, m->id); CHECK(ask(0, 8) == 2); ChooseRacket(false, 3, "stock"); CHECK(ask(0, 3) == 1);
    RunWorker(); string st = All(SdDir + "/elsa/state.ini"); CHECK(st.find(string("racket guest 0 = ") + m->id) != string::npos && st.find("racket user 3 = stock") != string::npos); RacketState("user 4", "stock"); CHECK(ask(0, 4) == 1); ChooseRacket(false, 4, "");
    for (u32 mode : {1u, 2u}) { At<u32>(0x370e270) = mode; CHECK(ask(0, 0) == 1); } At<u32>(0x370e270) = 0; a.room = 1; CHECK(ask(0, 0) == 1); a.room = 32;
    *(const char**)(actor + 0x18) = "BadmintonPlayer"; CHECK(ask(0, 0) == 1); *(const char**)(actor + 0x18) = "TennisPlayer"; slot[(h % 7 + 2) % 7].h = 5; CHECK(ask(0, 0) == 1);
    for (int i = 0; i < 2; i++) { const char* n = m->racket[i]; string p = string("Model/") + n + ".bfres.zs", q = "content:/" + p; const char* c = p.c_str(); nn::fs::FileHandle fh; CHECK(hk_SizeFind(nullptr, &c) == 0); CHECK(Slot<Result (*)(nn::fs::FileHandle*, const char*, int)>(0x360e1b0)(&fh, q.c_str(), 1) == 0); nn::fs::CloseFile(fh); CHECK(Served((string("Model/") + n + ".product.Nin_NX_NVN.sarc.zs").c_str())); }
    // hands
    static void* table[0x80]; table[0x28 / 8] = (void*)RacketName; table[0x40 / 8] = (void*)RacketFind; table[0xc8 / 8] = (void*)RacketMaterials; table[0x1c8 / 8] = (void*)RacketShow;
    static RacketModel body, racket, second; static u32 seen[3] = {1, 1, 0}; int q = 0; for (auto* x : {&body, &racket, &second}) { x->table = table; *(u32**)((u8*)x + 0x110) = &seen[q++]; } body.name = "Ply_BodyHumanBone"; body.bones = {{"ItemPoint_L", 33}, {"ItemPoint_R", 63}}; racket.name = m->racket[0]; second.name = m->racket[1];
    static void *e0[] = {&body}, *e1[] = {&racket}, *e2[] = {&second}, **entry[] = {e0, e1, e2}; static struct { u8 b[0x18]; s32 n, p; void*** e; } unit; unit.n = 3; unit.e = entry; static void* pt[0x40]; pt[0xc8 / 8] = (void*)RacketUnit; static void* part[2] = {pt, &unit}; parts[1] = (u8*)part;
    static u8 draw[0x500]; *(u8**)(draw + 0x308) = actor; auto start = Slot<void (*)(u8*)>(0x3541cc8), update = Slot<void (*)(u8*)>(0x3541ce0); *(s32*)(actor + 0x688) = 0;
    start(draw); CHECK(s_startCalls == 1 && s_attachCalls == 1 && s_attached == &second && s_attachModel == 0 && s_attachBone == 33 && seen[2] == 1); update(draw); CHECK(s_attachCalls == 1);
    *(s32*)(actor + 0x688) = 1; update(draw); CHECK(s_attachCalls == 2 && s_attachBone == 63); seen[1] = 0; update(draw); CHECK(seen[2] == 0 && s_attachCalls == 2); seen[1] = 1; update(draw); CHECK(seen[2] == 1);
    second.name = "Itm_Other"; start(draw); CHECK(s_attachCalls == 2); unit.n = 2; start(draw); CHECK(s_attachCalls == 2); parts[1] = nullptr; start(draw); CHECK(s_startCalls == 4);
    if (m->moves) TestHands(*m); if (m->racket[1][0]) TestReplay(*m);
    printf("rackets: %s with %s and %s\n", m->name, m->racket[0], m->racket[1]);
}
// the tab "Tennis Rackets", for the second guest
static void TestItemRackets(const string& out, bool balls = false) {
    static u8 player[0x800], scr[0x9000], own[0x80], page[0x400], tabs[0x300], top[0x300], part[0x100], result[0x100], w[0x80], button[0x40]; static void* table[0x90]; struct L { u8* o; u8* p; u8 l; };
    static u8 *s_pl = player, *s_ow = own; Jump(0xefd564, (void*)+[]() -> L { s_locks++; return {s_actor, s_pl, 1}; }); Jump(0xef9c9c, (void*)+[](u8*, bool) {}); Jump(0x83c224, (void*)FakeState); Jump(0xefde04, (void*)+[](u32, u8) {}); At<void*>(0x36a7590) = scr; scr[0x90] = 1; *(s32*)(player + 0x63c) = 9;
    table[0x3a8 / 8] = (void*)+[](void*, const char* const*) { return w; }; table[0x30 / 8] = (void*)+[](u8*, int) {}; *(void***)page = table; *(u8**)(tabs + 0x10) = page + 0x178; *(u8**)(part + 0x68) = result; auto none = +[](u8*, u8*) {};
    *(void**)(top + 0x1c0) = (void*)none; for (u32 a : {0x90, 0xf8, 0x160}) *(void**)(tabs + a) = (void*)none; using Setup = void (*)(u8*, void*); using Fn = void (*)(u8*, u8*); Slot<Setup>(0x3559148)(part, nullptr); Slot<Setup>(0x359a938)(top, nullptr); Slot<Setup>(0x359a6a8)(tabs, nullptr);
    *(const char**)(button + 0x18) = "L_BtnCustom"; (*(Fn*)(top + 0x1c0))(top, button); page[0x16e] = 2; (*(Fn*)(tabs + 0x90))(tabs, nullptr); static u32 canvas[kW * kH]; static ThumbLine line[400]; ItemsArea area; bool fresh;
    auto tick = [&](u64 b) { ItemsInput(9, b, 0, 0); (*(Fn*)(tabs + 0x160))(tabs, nullptr); ItemsParts(canvas, 1920, 1080, line, 400, fresh, area); }; auto key = [&](int b) { tick(1ull << b); tick(0); }; for (int i = 0; i < 20; i++) tick(0);
    if (balls) {                                                         // the tab after the rackets
        key(7); key(7); key(7); const Mod* m = BallInUse(true, 1); CHECK(m); std::ofstream(out + "/m70-balls.rgba", std::ios::binary).write((char*)canvas, sizeof canvas); key(0); CHECK(StrEq(BallChoice(true, 1), "stock") && !BallInUse(true, 1)); key(0); CHECK(m && BallInUse(true, 1) == m && StrEq(BallChoice(true, 1), m->id)); return; }
    key(7); key(7);
    const Mod* m = RacketInUse(true, 1); CHECK(m && !RacketChoice(true, 1)[0]); std::ofstream(out + "/m60-rackets.rgba", std::ios::binary).write((char*)canvas, sizeof canvas);
    key(0); CHECK(StrEq(RacketChoice(true, 1), "stock") && !RacketInUse(true, 1)); std::ofstream(out + "/m61-rackets-stock.rgba", std::ios::binary).write((char*)canvas, sizeof canvas); key(0); CHECK(m && StrEq(RacketChoice(true, 1), m->id) && RacketInUse(true, 1) == m); CHECK(!RacketChoice(true, 2)[0] && s_locks == 0);
}
// ---- tennis balls: a made-up ball actor, ball manager and players
#include "../source/fire.hpp"
struct BallModel { void** table; const char* name; u32* seen; u8 pad[0x100]; fire::M local[128], root; int rooted; }; static std::map<string, int> s_ballBones; static fire::M s_ballWorld; static int s_lateCalls, s_discs;
static void BeforeBalls() { At<void*>(0x353ebe8) = (void*)+[](u8*, void*) { s_lateCalls++; }; At<void*>(0x35401c0) = (void*)+[](u8* p, void*) { s_discs += p[0x99]; }; }
static void TestBalls(const string& out) {
    std::vector<Mod*> all; for (int i = 0; i < g_modCount; i++) if (g_mods[i].type == TennisBall && g_mods[i].active) all.push_back(&g_mods[i]); CHECK(!all.empty()); if (all.empty()) return; Mod* m = all[0]; int count = (int)all.size(); CHECK(BallReady(*m));
    static u8 actor[0x3000], ballMgr[0x100], plMgr[0x200], pl[4][0x800]; static u8* parts[14]; static u8** pm = (u8**)calloc(1, 0x9000); At<void*>(0x36a86b0) = pm; u8* mgr = (u8*)pm; auto list = (u8**)(mgr + 0x8158); for (int i = 0; i < 8; i++) list[i] = mgr + 0x78 + i * 0x118; for (int i = 0; i < 30; i++) list[8 + i] = mgr + 0x938 + i * 0x118; list[50] = mgr + 0x5000;
    // which models the ball gets
    At<void*>(0x362f8e8); const char *f[32], *b[32], *k[32]; f32 sc[96], ro[96]; SubArg a{actor, f, b, sc, ro, k, 32}; auto ask = [&](const char* n) { *(const char**)(actor + 0x18) = n; return Slot<s32 (*)(SubArg*)>(0x362f8e8)(&a) - 1; };      // the stand-in for the game always answers 1
    string want = string("Work/Model/Item/Tennis/") + m->ball + "/output/" + m->ball + ".fmdb"; for (const char* n : {"TennisBall", "TennisBall01", "TennisBall02"}) { CHECK(ask(n) == count); CHECK(want == f[1] && StrEq(b[1], "Root")); }
    CHECK(ask("TennisBallShadow") == 0 && ask("VolleyBall") == 0); for (u32 mode : {1u, 2u}) { At<u32>(0x370e270) = mode; CHECK(ask("TennisBall") == 0); } At<u32>(0x370e270) = 0; a.room = 1; CHECK(ask("TennisBall") == 0); a.room = 32; *(const char**)(actor + 0x18) = "TennisBall";
    string p = string("Model/") + m->ball + ".bfres.zs", q = "content:/" + p; const char* cp = p.c_str(); nn::fs::FileHandle fh; CHECK(hk_SizeFind(nullptr, &cp) == 0); CHECK(Slot<Result (*)(nn::fs::FileHandle*, const char*, int)>(0x360e1b0)(&fh, q.c_str(), 1) == 0); nn::fs::CloseFile(fh);
    // a unit with the normal ball, all ball mods; the matrices are kept as the game would
    static void* table[0x80]; table[0x28 / 8] = (void*)+[](BallModel* x) { return x->name; }; table[0x40 / 8] = (void*)+[](BallModel* x, const char** n) -> s32 { if (StrEq(x->name, "Itm_Tns_Ball00")) return StrEq(*n, "Root") ? 3 : -1; auto i = s_ballBones.find(*n); return i == s_ballBones.end() ? -1 : i->second; };
    table[0xc8 / 8] = (void*)+[](BallModel*) -> s32 { return 2; }; table[0x1c8 / 8] = (void*)+[](BallModel* x, s32 i, bool on) { x->seen[i] = on; }; table[0x1d0 / 8] = (void*)+[](BallModel* x, s32 i) -> bool { return x->seen[i]; };
    table[0x78 / 8] = (void*)+[](BallModel*, fire::M* o, s32 i) { CHECK(i == 3); *o = s_ballWorld; }; table[0x58 / 8] = (void*)+[](BallModel* x, const fire::M* l, s32 i) { CHECK(i >= 0 && i < 128); x->local[i] = *l; }; table[0x2b8 / 8] = (void*)+[](BallModel* x, const fire::M* w, const f32* s) { CHECK(s[0] == 1); x->root = *w; x->rooted++; };
    int at = 5; s_ballBones["co"] = at++; for (int i = 0; i < 14; i++) for (int j = 0; j < 4; j++) s_ballBones[string("f") + char('a' + i) + char('0' + j)] = at++; for (int i = 0; i < 12; i++) s_ballBones[string("e") + char('a' + i)] = at++;
    static BallModel model[9]; static u32 seen[9][2]; static void* e[9][1]; static void** entry[9]; for (int i = 0; i <= count; i++) { model[i].table = table; model[i].name = i ? all[i - 1]->ball : "Itm_Tns_Ball00"; model[i].seen = seen[i]; seen[i][0] = seen[i][1] = 1; e[i][0] = &model[i]; entry[i] = e[i]; }
    static struct { u8 b[0x18]; s32 n, p; void*** e; } unit; unit.n = count + 1; unit.e = entry; static void* pt[0x40]; pt[0xc8 / 8] = (void*)RacketUnit; static void* part[2] = {pt, &unit}; parts[1] = (u8*)part; *(u8***)(actor + 0x200) = parts;
    At<u8*>(0x36eb508) = ballMgr; *(u8**)(ballMgr + 0x60) = actor; At<u8*>(0x3682088) = plMgr; static u8* players[4] = {pl[0], pl[1], pl[2], pl[3]}; *(s32*)(plMgr + 0x118) = 4; *(u8***)(plMgr + 0x120) = players;
    auto player = [&](int i, s32 user, s32 profile, s32 team) { *(s32*)(pl[i] + 0x628) = user; *(s32*)(pl[i] + 0x63c) = profile; *(s32*)(pl[i] + 0x648) = team; }; player(0, 0, 8, 0); player(1, -1, 8, 0); player(2, -1, 60, 1); player(3, 1, 9, 1);
    s_ballWorld = {{{0, 0, 3.25f, 1}, {0, 3.25f, 0, 2}, {-3.25f, 0, 0, 3}}}; auto frame = [&](int holder) { *(u8**)(ballMgr + 0x78) = holder < 0 ? nullptr : pl[holder]; Slot<void (*)(u8*, void*)>(0x353ebe8)(actor, nullptr); int on = -1; for (int i = 0; i <= count; i++) { CHECK(seen[i][0] == seen[i][1]); if (seen[i][0]) { CHECK(on < 0); on = i; } } return on; };
    ChooseBall(true, 0, m->id); ChooseBall(true, 1, "stock");
    CHECK(frame(-1) == 0); CHECK(frame(0) == 1); CHECK(frame(-1) == 1); CHECK(frame(3) == 0); CHECK(frame(-1) == 0); CHECK(frame(1) == 1);       // nobody yet; first guest; rally; second guest has the normal ball; rally; second character of the first guest
    CHECK(frame(2) == 0); player(1, -1, 61, 0); CHECK(frame(1) == 0); player(1, -1, 8, 0);                                                      // two computer players
    if (count > 1) { ChooseBall(true, 1, all[1]->id); CHECK(frame(3) == 2); CHECK(frame(0) == 1); } ChooseBall(true, 1, ""); CHECK(frame(3) == 1); CHECK(frame(0) == 1);
    // the game's disc around the ball: only gone for a ball with "outline = no", only offline, and back for the next server
    static u8 fx[0x100]; auto disc = [&] { fx[0x99] = 1; fx[0x98] = 1; s_discs = 0; Slot<void (*)(u8*, void*)>(0x35401c0)(fx, nullptr); CHECK(fx[0x98] == 1); return s_discs; }; bool none = false;
    for (int i = 0; i < count; i++) { ChooseBall(true, 0, all[i]->id); CHECK(frame(0) == i + 1); CHECK(disc() == !all[i]->noOutline); none |= all[i]->noOutline; At<u32>(0x370e270) = 1; CHECK(disc() == 1); At<u32>(0x370e270) = 0; CHECK(frame(2) == 0 && disc() == 1); }
    printf("a ball without the disc: %s\n", none ? "yes" : "no"); ChooseBall(true, 0, m->id); CHECK(frame(0) == 1);
    for (u32 mode : {1u, 2u}) { At<u32>(0x370e270) = mode; int r = model[1].rooted; frame(3); CHECK(model[1].rooted == r); } At<u32>(0x370e270) = 0;
    // the places in the world: the ball in the middle with 11 cm radius, all flames near it, in flight behind it
    auto world = [&](int bone, fire::V v) { auto go = [](const fire::M& x, fire::V y) { return fire::V{x.m[0][0] * y.x + x.m[0][1] * y.y + x.m[0][2] * y.z + x.m[0][3], x.m[1][0] * y.x + x.m[1][1] * y.y + x.m[1][2] * y.z + x.m[1][3], x.m[2][0] * y.x + x.m[2][1] * y.y + x.m[2][2] * y.z + x.m[2][3]}; }; return go(model[1].root, go(model[1].local[bone], v)); };
    for (int i = 0; i < 100; i++) frame(-1); fire::V c = world(5, {0, 0, 0}), rim = world(5, {1, 0, 0}) - c; CHECK(fabsf(c.x - 1) < 1e-4f && fabsf(c.y - 2) < 1e-4f && fabsf(c.z - 3) < 1e-4f && fabsf(fire::Len(rim) - .11f) < 1e-4f && rim.z < -.109f);
    float top = 0, far = 0; for (int i = 0; i < 14; i++) { fire::V t = world(6 + i * 4 + 3, {0, 1, 0}) - c; far = fmaxf(far, fire::Len(t)); top = fmaxf(top, t.y); } printf("at rest: highest flame %.2f m, longest %.2f m\n", top, far); CHECK(top > .15f && far < .5f);
    for (int i = 0; i < 40; i++) { s_ballWorld.m[0][3] += .4f; frame(-1); } c = world(5, {0, 0, 0}); float back = 0; far = 0; for (int i = 0; i < 14; i++) { fire::V t = world(6 + i * 4 + 3, {0, 1, 0}) - c; back = fminf(back, t.x); far = fmaxf(far, fire::Len(t)); CHECK(t.x < .12f); } printf("24 m per second: longest flame %.2f m\n", far); CHECK(back < -.3f && far < .9f);
    for (int i = 0; i < 20000; i++) { if (i % 300 == 0) s_ballWorld.m[1][3] = (float)(i % 7); s_ballWorld.m[2][3] += i % 50 < 20 ? .5f : 0; if (s_ballWorld.m[2][3] > 20) s_ballWorld.m[2][3] = -20; frame(i % 90 ? -1 : 0); if (i % 10 == 0) for (int j = 0; j < 69; j++) { fire::V t = world(5 + j, {0, 0, 0}) - world(5, {0, 0, 0}); float l = fire::Len(t); if (!(l < 2)) { CHECK(!"a bone far away"); i = 20000; break; } } }
    int r0 = s_lateCalls; unit.n = 1; frame(0); parts[1] = nullptr; frame(0); CHECK(s_lateCalls == r0 + 2);
    ChooseBall(false, 3, "stock"); ChooseBall(true, 1, "stock"); RunWorker(); string st = All(SdDir + "/elsa/state.ini"); CHECK(st.find(string("ball guest 0 = ") + m->id) != string::npos && st.find("ball user 3 = stock") != string::npos && st.find("ball guest 1 = stock") != string::npos); BallState("user 4", "stock"); CHECK(!BallInUse(false, 4)); ChooseBall(false, 4, ""); ChooseBall(true, 1, "");
    printf("balls: %d, first %s with %s\n", count, m->name, m->ball);
}
#include "speed.hpp"
#include "together.hpp"
int main(int c, char** v) {
    setvbuf(stdout, nullptr, _IONBF, 0); SdDir = v[1]; RomDir = v[2]; string out = v[4]; s_repo = v[5]; std::ifstream f(v[3], std::ios::binary); static std::vector<char> ui((std::istreambuf_iterator<char>(f)), {}); g_uiFile = (const u8*)ui.data(); s_out = v[4]; static auto items = Bytes(string(v[3]) + "/../items.bin"), page = Bytes(string(v[3]) + "/../customize.bin"); g_itemsFile = (const u8*)items.data(); g_pageFile = (const u8*)page.data(); s_own = string(v[4]) + "/own"; Offer(-1);
    g_main = (u8*)calloc(1, 0x3800000); s_saved[1][0] = 149; s_saved[0][0] = 12; PutFakePage(); PutFakeItems(); PutFakeEquip(); BeforeRackets(); BeforeHands(); BeforeBalls(); PutFakeSpeed(); BeforeCpus(); ElsaModuleInit();
    Slot<Result (*)(const char*, void*, size_t)>(0x360eb40)("content", nullptr, 0); CHECK(g_ready); RunWorker();
    if (c > 6 && string(v[6]) == "rackets") { TestRackets(); TestItemRackets(out); printf(s_bad ? "%d WRONG\n" : "all checks passed\n", s_bad); return s_bad; }
    if (c > 6 && string(v[6]) == "speed") { TestSpeed(out); printf(s_bad ? "%d WRONG\n" : "all checks passed\n", s_bad); return s_bad; }
    if (c > 6 && string(v[6]) == "balls") { TestBalls(out); TestItemRackets(out, true); printf(s_bad ? "%d WRONG\n" : "all checks passed\n", s_bad); return s_bad; }
    if (c > 6 && string(v[6]) == "together") { if (CourtCount() == 9) TestCourts(out); TestTogether(out, false); TestTogether(out, true); printf(s_bad ? "%d WRONG\n" : "all checks passed\n", s_bad); return s_bad; }
    if (c > 6 && string(v[6]) == "cpus") { TestCpus(out); printf(s_bad ? "%d WRONG\n" : "all checks passed\n", s_bad); return s_bad; }
    if (c > 6 && string(v[6]) == "items") { TestItems(out); At<void*>(0x36a7590) = nullptr; TestHats(); TestGear(); TestTryOn(); printf(s_bad ? "%d WRONG\n" : "all checks passed\n", s_bad); return s_bad; }
    if (c > 7) { MenuOpen(2); for (int i = 0; i < 40; i++) { CourtStep(); MenuFrame(s_canvas); } Picture((out + "/m30-stock").c_str()); s_sleeps = 0; std::ofstream((out + "/m30-stock.rgba"), std::ios::binary).write((char*)s_canvas, sizeof s_canvas); return 0; }
    if (c > 6) { TestCourts(out); printf(s_bad ? "%d WRONG\n" : "all checks passed\n", s_bad); return s_bad; }
    if (!OutfitsActive()) { printf("no outfits\n"); return 1; } TestItems(out);
    using namespace nn::fs; int outfits = 0; std::map<int, int> seen;
    for (int i = 0; i < g_modCount; i++) { Mod& m = g_mods[i]; printf("%-24s type %d on %d active %d wanted %d number %d shared %d clash %d\n", m.name, m.type, m.on, m.active, m.wanted, m.number, m.shared, m.clashFiles); CHECK(!m.clashFiles); if (m.type != Outfit || !m.active) continue; outfits++; CHECK(!seen[m.number]++); CHECK(hk_GetEquipState(2, m.number, 0) == 2);
        FileHandle h; string s = string("content:/") + m.idFile; auto open = Slot<Result (*)(FileHandle*, const char*, int)>(0x360e1b0); CHECK(open(&h, s.c_str(), 1) == 0); u32 id = 0; ReadFile(h, m.idOffset, &id, 4); CloseFile(h); CHECK(id == m.number); CHECK((Result)hk_SizeFind(nullptr, std::vector<const char*>{m.idFile}.data()) == 0);
        s = m.borrow; s = "content:/" + s.substr(0, s.find(' ')); CHECK(open(&h, s.c_str(), 1) == 0); CloseFile(h);
        DirectoryHandle d; CHECK(Slot<Result (*)(DirectoryHandle*, const char*, int)>(0x360e198)(&d, "content:/Parameter/PlayerEquipmentClothesParam", 3) == 0); auto read = Slot<Result (*)(long*, DirectoryEntry*, DirectoryHandle, long)>(0x360e1a0); static DirectoryEntry e[7]; long n; int hit = 0, all = 0; string want = fsys::path(m.idFile).filename().string();
        while (read(&n, e, d, 7) == 0 && n) for (int k = 0; k < n; k++) all++, hit += want == e[k].name; Slot<void (*)(DirectoryHandle)>(0x360e1a8)(d); CHECK(hit == 1); printf("  folder lists %d files\n", all);
        Text2 t{}; CHECK(FindOwnText(nullptr, m.item, &t) && Str(t) == m.name); }
    CHECK(hk_GetEquipState(2, 250, 0) == 0); CHECK(hk_GetEquipState(2, 5, 0) == 1); Text2 t{}; CHECK(FindOwnText(nullptr, "L_Online-T_Title", &t) && Str(t) == "L_Offline-T_Title"); CHECK(FindOwnText(nullptr, "L_Offline-T_Title", &t) && Str(t) == "ELSA - Modloader"); CHECK(!FindOwnText(nullptr, "L_FriendMatch-T_Title", &t));
    struct { u32 count, pad; u8* data; } list = {256, 0, (u8*)calloc(1, 256)}; for (int i = 0; i < 147; i++) list.data[i] = i + 1; AppendAdded(&list); AppendAdded(&list); int n = 0; while (list.data[n]) n++; CHECK(n == 147 + outfits);
    // save protection: guest 0 had number 149 in the save
    s32 guest[2] = {1, 0}, user[2] = {0, 0}; memset(s_mgr + 0x938 + 0x98, 0x5A, 0x5c); hk_LoadProfile(s_mgr, guest); CHECK(MiiSaved(0x5A)); u8* g = s_mgr + 0x938 + 0x80; printf("guest wears %d, save has %d\n", g[2], s_saved[1][0]); CHECK(s_saved[1][0] < 148 && s_saved[1][0]); CHECK(g[2] >= 148);
    hk_LoadProfile(s_mgr, user); u8* u = s_mgr + 0x78 + 0x80; CHECK(u[2] == 12); u8 e[0x74]; memcpy(e, u, 0x74); for (auto& [id, k] : seen) { e[2] = (u8)id; memset(e + 0x18, id, 0x5c); hk_SaveProfile(s_mgr, e, user); CHECK(MiiSaved((u8)id)); CHECK(s_saved[0][0] == 12); CHECK(u[2] == id); u[2] = 0; hk_LoadProfile(s_mgr, user); CHECK(u[2] == id); }
    e[2] = 33; hk_SaveProfile(s_mgr, e, user); CHECK(s_saved[0][0] == 33 && u[2] == 33); RunWorker(); hk_LoadProfile(s_mgr, user); CHECK(u[2] == 33);
    // menu
    { const char* l[] = {"/atmosphere/contents/0100D2F00D5C0000/exefs/main.npdm", "/atmosphere/contents/0100D2F00D5C0000/exefs/subsdk1", "/atmosphere/exefs_patches/ELSA - Modloader/2F6883E890A578CE341BF36530F0883B705C4834.ips"}; for (auto x : l) Put(SdDir + x, "before"); }
    MenuOpen(); Picture((out + "/m1").c_str()); Press(14); Picture((out + "/m2").c_str()); Press(0); Picture((out + "/m3").c_str()); CHECK(RestartNeeded()); Press(2); Picture((out + "/m4").c_str()); Press(1); Press(6); Press(6); Picture((out + "/m5").c_str()); Press(0); RunWorker(); Press(7); Picture((out + "/m6").c_str()); Press(6); Press(0); RunWorker(); Press(6); RunWorker(); Picture((out + "/m7").c_str()); CHECK(g_storeCount >= 1); int before = g_modCount, fresh = -1; for (int i = 0; i < g_storeCount; i++) if (!g_store[i].state) fresh = i; if (fresh >= 0) { StoreGet(fresh); RunWorker(); CHECK(g_store[fresh].state == 1); CHECK(g_modCount == before + 1); CHECK(g_mods[before].on && !g_mods[before].active); } for (int i = 0; i < g_storeCount; i++) if (g_store[i].state == 4) { StoreGet(i); RunWorker(); CHECK(g_store[i].state == 1); } Picture((out + "/m10").c_str()); Press(1); Picture((out + "/m8").c_str()); CHECK(MenuVisible()); CHECK(MenuLight() == 256); Press(0); CHECK(MenuVisible() && MenuLight() < 256); for (int i = 0; i < 25; i++) MenuFrame(s_canvas); CHECK(!MenuVisible() && !MenuLight());
    TestTryOn(); TestPads(); TestOwnUpdate(out); MenuOpen(1); Picture((out + "/m9").c_str()); printf(s_bad ? "%d WRONG\n" : "all checks passed\n", s_bad); return s_bad;
}
