// Runs ELSA's mod loading, number giving, file serving, save protection and menu on a PC, with folders in place of the SD card and the game's files.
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
int main(int c, char** v) {
    setvbuf(stdout, nullptr, _IONBF, 0); SdDir = v[1]; RomDir = v[2]; string out = v[4]; s_repo = v[5]; std::ifstream f(v[3], std::ios::binary); static std::vector<char> ui((std::istreambuf_iterator<char>(f)), {}); g_uiFile = (const u8*)ui.data(); s_own = string(v[4]) + "/own"; Offer(-1);
    g_main = (u8*)calloc(1, 0x3800000); s_saved[1][0] = 149; s_saved[0][0] = 12; ElsaModuleInit();
    Slot<Result (*)(const char*, void*, size_t)>(0x360eb40)("content", nullptr, 0); CHECK(g_ready); RunWorker();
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
    TestPads(); TestOwnUpdate(out); MenuOpen(1); Picture((out + "/m9").c_str()); printf(s_bad ? "%d WRONG\n" : "all checks passed\n", s_bad); return s_bad;
}
