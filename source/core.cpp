// ELSA core: finds the mods, gives every outfit its own number, serves the mods' files to the game and keeps added outfits out of the save.
#include "elsa.hpp"
using namespace nn::fs;
Mod g_mods[kMaxMods]; int g_modCount; u8* g_main; bool g_ready;
extern "C" { u64 g_back[16];
#ifndef ELSA_HOST
extern u8 __module_start[];
#endif
}

// ---------------------------------------------------------------- SD card
static char s_log[0x4000]; static long s_logSize;
void Log(const char* a, const char* b, long n) {
    char t[400]; Line l(t, sizeof t); l << a << b; if (n != -1) l << " " << n; l << "\n"; long k = l.p - t;
    if (s_logSize + k > (long)sizeof s_log) return;
    memcpy(s_log + s_logSize, t, k); FileHandle f;
    if (OpenFile(&f, SD "log.txt", 6) == 0) { WriteFile(f, s_logSize, t, k, {1}); CloseFile(f); }
    s_logSize += k;
}
long ReadAll(const char* path, void* buf, long room) {
    FileHandle f; if (OpenFile(&f, path, 1)) return -1;
    long n = 0; if (GetFileSize(&n, f) || n > room || (n && ReadFile(f, 0, buf, n))) n = -1;
    CloseFile(f); return n;
}
bool WriteAll(const char* path, const void* buf, long n) {
    DeleteFile(path); if (CreateFile(path, n)) return false;
    FileHandle f; if (OpenFile(&f, path, 2)) return false;
    bool ok = !n || WriteFile(f, 0, buf, n, {1}) == 0; CloseFile(f); return ok;
}
void MakeFolders(const char* path) {                                    // all folders in front of the last "/"
    char t[300]; Copy(t, path, sizeof t);
    for (char* p = t + 6; *p; p++) if (*p == '/') { *p = 0; CreateDirectory(t); *p = '/'; }
}
static bool Exists(const char* p) { DirectoryEntryType t; return GetEntryType(&t, p) == 0; }

// ---------------------------------------------------------------- mods/<folder>/mod.ini
bool LoadMod(const char* folder, Mod& m) {
    static char buf[0x2000]; char path[160]; Line(path, sizeof path) << SD "mods/" << folder << "/mod.ini";
    long n = ReadAll(path, buf, sizeof buf - 1); if (n < 0) return false;
    buf[n] = 0; m = {}; Copy(m.folder, folder, sizeof m.folder); m.category = Game; m.idAt = 0;
    char *p = buf, *k, *v; int format = 0;
    while (Ini(p, k, v)) {
        if (StrEq(k, "format")) format = Num(v); else if (StrEq(k, "id")) Copy(m.id, v, sizeof m.id); else if (StrEq(k, "name")) Copy(m.name, v, sizeof m.name);
        else if (StrEq(k, "author")) Copy(m.author, v, sizeof m.author); else if (StrEq(k, "version")) Copy(m.version, v, sizeof m.version);
        else if (StrEq(k, "about")) Copy(m.about, v, sizeof m.about); else if (StrEq(k, "item")) Copy(m.item, v, sizeof m.item);
        else if (StrEq(k, "category")) m.category = StrEq(v, "customization") ? Custom : StrEq(v, "map") ? Map : Game;
        else if (StrEq(k, "type")) m.type = StrEq(v, "outfit") ? Outfit : StrEq(v, "patch") ? Patch : StrEq(v, "controls") ? Controls : Files;
        else if (StrEq(k, "outfit_id")) m.wanted = Num(v); else if (StrEq(k, "id_file")) Copy(m.idFile, v, sizeof m.idFile);
        else if (StrEq(k, "id_offset")) m.idOffset = Num(v); else if (StrEq(k, "borrow")) Copy(m.borrow, v, sizeof m.borrow);
    }
    if (format != 1 || !m.id[0] || !m.name[0] || (m.type == Outfit && (!m.item[0] || !m.idFile[0]))) { Log("not a mod for this ELSA version: ", folder); return false; }
    Utf16(m.name16, m.name, 48); return true;
}
struct Remember { char id[64]; u8 number; s8 on; };
static Remember s_known[128]; static int s_knownCount;
struct Wear { char mod[64]; u8 stock; }; static Wear s_wear[2][30];     // [guest][number of the profile]
static Remember* Known(const char* id, bool add) {
    for (int i = 0; i < s_knownCount; i++) if (StrEq(s_known[i].id, id)) return &s_known[i];
    if (!add || s_knownCount == 128) return nullptr;
    Remember& r = s_known[s_knownCount++]; r = {}; Copy(r.id, id, 64); r.on = -1; return &r;
}
static char s_state[0x6000];
static void LoadState() {
    long n = ReadAll(SD "state.ini", s_state, sizeof s_state - 1); if (n < 0) n = ReadAll(SD "state.new", s_state, sizeof s_state - 1);
    if (n < 0) return;
    s_state[n] = 0; char *p = s_state, *k, *v;
    while (Ini(p, k, v)) {
        if (Starts(k, "on ") || Starts(k, "number ")) { bool on = k[0] == 'o'; if (auto* r = Known(k + (on ? 3 : 7), true)) { if (on) r->on = Num(v); else r->number = Num(v); } }
        else if (Starts(k, "user ") || Starts(k, "guest ")) { bool g = k[0] == 'g'; u32 i = Num(k + (g ? 6 : 5)); if (i < 30) { Wear& w = s_wear[g][i]; w.stock = Num(v); while (*v && *v != ' ') v++; if (*v) Copy(w.mod, v + 1, 64); } }
    }
}
static volatile bool s_saveWanted;
void SaveStateSoon() { s_saveWanted = true; }
static void SaveState() {
    Line l(s_state, sizeof s_state); l << "# Written by ELSA. Which mods are on, the number each outfit got, and who wears what.\n";
    for (int i = 0; i < s_knownCount; i++) { Remember& r = s_known[i]; if (r.on >= 0) l << "on " << r.id << " = " << r.on << "\n"; if (r.number) l << "number " << r.id << " = " << r.number << "\n"; }
    for (int g = 0; g < 2; g++) for (int i = 0; i < 30; i++) if (s_wear[g][i].stock) { l << (g ? "guest " : "user ") << i << " = " << s_wear[g][i].stock; if (s_wear[g][i].mod[0]) l << " " << s_wear[g][i].mod; l << "\n"; }
    if (WriteAll(SD "state.new", s_state, l.p - s_state)) { DeleteFile(SD "state.ini"); RenameFile(SD "state.new", SD "state.ini"); }
}

// ---------------------------------------------------------------- files that replace or add to the game's files
struct Entry { u64 hash, folder; const char* game; const char* real; bool added; };
static Entry s_files[kMaxFiles]; static int s_fileCount; static u16 s_map[kMaxFiles * 2]; static char s_names[0x80000]; static long s_namesUsed;
static const char* Keep(const char* s) { long n = strlen(s) + 1; if (s_namesUsed + n > (long)sizeof s_names) return nullptr; char* d = s_names + s_namesUsed; memcpy(d, s, n); s_namesUsed += n; return d; }
static Entry* Find(u64 h) { for (u32 i = h % (kMaxFiles * 2);; i = (i + 1) % (kMaxFiles * 2)) { if (!s_map[i]) return nullptr; if (s_files[s_map[i] - 1].hash == h) return &s_files[s_map[i] - 1]; } }
static const char* InGame(const char* path) { if (!path || !Starts(path, "content:/")) return nullptr; path += 9; while (*path == '/') path++; return path; }
static u64 FolderHash(const char* game) { char t[256]; Copy(t, game, sizeof t); char* cut = t; for (char* p = t; *p; p++) if (*p == '/') cut = p; *cut = 0; return Hash(t); }
static void AddFile(const char* game, const char* real, Mod& m) {
    u64 h = Hash(game); if (m.type == Outfit && StrEq(game, m.idFile) && Find(h)) return;      // its settings file with the new number is already there
    if (Find(h)) { m.clashFiles++; Log("two mods change the same file, the first one wins: ", game); return; }
    if (s_fileCount == kMaxFiles - 1) return;
    Entry& e = s_files[s_fileCount]; e.hash = h; e.game = Keep(game); e.real = Keep(real); if (!e.game || !e.real) return;
    e.folder = FolderHash(game); char t[300]; Line(t, sizeof t) << "content:/" << game; e.added = !Exists(t);
    u32 i = h % (kMaxFiles * 2); while (s_map[i]) i = (i + 1) % (kMaxFiles * 2);
    s_map[i] = ++s_fileCount;
}
static DirectoryEntry s_dir[8];
static void Scan(char* path, char* rel, Mod& m, int depth) {            // path = "elsa:/elsa/mods/x/romfs/...", rel points at the part after romfs/
    char* end = path + strlen(path); DirectoryHandle d; if (depth > 12 || OpenDirectory(&d, path, 3)) return;
    long n; DirectoryEntry& e = s_dir[0];
    while (ReadDirectory(&n, &e, d, 1) == 0 && n == 1) {
        char* p = end; *p++ = '/';
        bool folder = e.type == DirectoryEntryType_Directory; Copy(p, e.name, 280 - (p - path));
        if (folder) Scan(path, rel, m, depth + 1); else AddFile(rel, path, m);
        *end = 0;
    }
    CloseDirectory(d);
}
bool RemoveTree(const char* path) {                                     // only used below elsa/ and for ELSA's own patch folders
    if (!Starts(path, SD) && !Starts(path, "elsa:/atmosphere/exefs_patches/ELSA ")) return false;
    char t[300]; long n;
    for (int guard = 0; guard < 5000; guard++) {
        DirectoryHandle d; static DirectoryEntry e; if (OpenDirectory(&d, path, 3)) return false;
        bool any = ReadDirectory(&n, &e, d, 1) == 0 && n == 1; CloseDirectory(d);
        if (!any) break;
        Line(t, sizeof t) << path << "/" << e.name; if (e.type == DirectoryEntryType_Directory ? !RemoveTree(t) : DeleteFile(t) != 0) return false;
    }
    return DeleteDirectory(path) == 0;
}

// ---------------------------------------------------------------- code patches: Atmosphere reads them from its own folder when the game starts
#define BUILD "2F6883E890A578CE341BF36530F0883B705C4834.ips"
static u8 s_buf[0x10000], s_buf2[0x10000];
static void PatchPath(const Mod& m, char* t, bool file) { Line l(t, 200); l << "elsa:/atmosphere/exefs_patches/ELSA " << m.id; if (file) l << "/" BUILD; }
static bool PatchInstalled(const Mod& m, bool update) {
    char a[200], b[200]; PatchPath(m, a, true); Line(b, 200) << SD "mods/" << m.folder << "/patch/" BUILD;
    long x = ReadAll(a, s_buf, sizeof s_buf); if (x < 0) return false;
    long y = ReadAll(b, s_buf2, sizeof s_buf2); if (x == y && !memcmp(s_buf, s_buf2, x)) return true;
    if (update && y > 0) WriteAll(a, s_buf2, y);
    return true;                                                        // an older version of the patch is running
}
static void SetPatch(const Mod& m) {
    char a[200], b[200]; PatchPath(m, a, true); Line(b, 200) << SD "mods/" << m.folder << "/patch/" BUILD;
    if (m.on) { long n = ReadAll(b, s_buf, sizeof s_buf); if (n > 0) { MakeFolders(a); if (!WriteAll(a, s_buf, n)) Log("could not install the patch of ", m.name); } }
    else if (Exists(a)) { PatchPath(m, a, false); RemoveTree(a); }
}
static void RemoveLostPatches() {                                       // the mod was deleted from the SD card, but its patch is still there
    static char lost[16][100]; int count = 0; DirectoryHandle d; long n; static DirectoryEntry e;
    if (OpenDirectory(&d, "elsa:/atmosphere/exefs_patches", 1)) return;
    while (count < 16 && ReadDirectory(&n, &e, d, 1) == 0 && n == 1) if (Starts(e.name, "ELSA ") && !StrEq(e.name, "ELSA - Modloader")) {
        bool known = false; for (int i = 0; i < g_modCount; i++) known |= g_mods[i].type == Patch && StrEq(g_mods[i].id, e.name + 5);
        if (!known) Copy(lost[count++], e.name, 100);
    }
    CloseDirectory(d);
    for (int i = 0; i < count; i++) { char t[200]; Line(t, sizeof t) << "elsa:/atmosphere/exefs_patches/" << lost[i]; Log("removing the patch of a deleted mod: ", lost[i]); RemoveTree(t); }
}
static volatile bool s_patchWanted[kMaxMods];
void Toggle(Mod& m) { m.on = !m.on; if (auto* r = Known(m.id, true)) r->on = m.on; if (m.type == Patch) s_patchWanted[&m - g_mods] = true; SaveStateSoon(); }
volatile bool g_storePicture, g_updateReady;
bool RestartNeeded() { if (g_updateReady) return true; for (int i = 0; i < g_modCount; i++) if (g_mods[i].on != g_mods[i].active) return true; return false; }
int OutfitsActive() { int n = 0; for (int i = 0; i < g_modCount; i++) n += g_mods[i].active && g_mods[i].type == Outfit; return n; }

// ---------------------------------------------------------------- start
static nn::os::ThreadType s_thread; alignas(0x1000) static u8 s_stack[0x10000];
static void Worker(void*) {
    for (;;) {
        nn::os::SleepThread({100000000});
        for (int i = 0; i < g_modCount; i++) if (s_patchWanted[i]) { s_patchWanted[i] = false; SetPatch(g_mods[i]); }
        if (s_saveWanted) { nn::os::SleepThread({300000000}); s_saveWanted = false; SaveState(); }
        StoreStep(); PadStep();
    }
}
static void GiveNumbers() {
    bool used[256] = {};
    for (int i = 0; i < s_knownCount; i++) if (s_known[i].number >= kFirstAddedId) { bool twice = used[s_known[i].number]; used[s_known[i].number] = true; if (twice) s_known[i].number = 0; }
    for (int i = 0; i < g_modCount; i++) {
        Mod& m = g_mods[i]; if (m.type != Outfit || !m.active) continue;
        Remember* r = Known(m.id, true); int n = r ? r->number : 0;
        if (n < kFirstAddedId) { n = m.wanted >= kFirstAddedId && !used[m.wanted] ? m.wanted : 0; for (int k = kFirstAddedId; !n && k < 256; k++) if (!used[k]) n = k; }
        if (!n) { m.active = false; Log("no free outfit number left for ", m.name); continue; }
        used[n] = true; m.number = n; if (r) r->number = n;
        for (int k = 0; k < i; k++) if (g_mods[k].active && g_mods[k].type == Outfit && g_mods[k].wanted == m.wanted) m.shared = g_mods[k].shared = true;
        // the settings file with the number that ELSA chose
        char a[300], b[200]; Line(a, sizeof a) << SD "mods/" << m.folder << "/romfs/" << m.idFile; Line(b, sizeof b) << SD "cache/" << m.item << ".bgyml";
        long size = ReadAll(a, s_buf, sizeof s_buf); u32 v = n;
        if (size < 0 || m.idOffset <= 0 || m.idOffset + 4 > size) { m.active = false; m.number = 0; Log("the outfit settings are damaged: ", m.name); continue; }
        memcpy(s_buf + m.idOffset, &v, 4);
        if (ReadAll(b, s_buf2, sizeof s_buf2) != size || memcmp(s_buf, s_buf2, size)) WriteAll(b, s_buf, size);
        AddFile(m.idFile, b, m); Log("outfit number ", m.name, n);
    }
}
static void LongerOutfitList() {                                        // the outfits page has room for 150 entries; the game itself has 147
    int n = OutfitsActive(); if (n < 4) return;
    static const char kFile[] = "Parameter/UIScreenCharEditSlideListParam/CharEditEdit.elsa__component__UIScreenCharEditSlideListParam.bgyml"; u32 v = 0;
    long size = ReadAll("content:/Parameter/UIScreenCharEditSlideListParam/CharEditEdit.elsa__component__UIScreenCharEditSlideListParam.bgyml", s_buf, sizeof s_buf);
    if (size == 316) memcpy(&v, s_buf + 0x110, 4); if (v != 150) { Log("the outfits page could not be made longer"); return; }
    v = 147 + n > 250 ? 250 : 147 + n; memcpy(s_buf + 0x110, &v, 4); static Mod own; if (WriteAll(SD "cache/list.bgyml", s_buf, size)) { AddFile(kFile, SD "cache/list.bgyml", own); Log("outfits page has room for", "", v); }
}
static void Borrow(Mod& m) {                                            // "new file < file of the game": uses a file of the game under a second name
    char t[256]; Copy(t, m.borrow, sizeof t); char* p = t; while (*p && *p != '<') p++; if (!*p) return;
    char *b = p + 1, *e = p; while (*b == ' ') b++; while (e > t && e[-1] == ' ') e--; *e = 0; char real[280]; Line(real, sizeof real) << "content:/" << b;
    if (Exists(real)) AddFile(t, real, m); else Log("the game has no file ", real);
}
bool AddMod(const char* folder) {                                        // a mod that was just downloaded: it starts with the next start of the game
    if (g_modCount == kMaxMods) return false;
    Mod& m = g_mods[g_modCount]; if (!LoadMod(folder, m)) return false;
    m.on = true; if (auto* r = Known(m.id, true)) r->on = 1; if (m.type == Patch) s_patchWanted[g_modCount] = true; g_modCount = g_modCount + 1; SaveStateSoon(); return true;
}
static void FinishUpdates() {                                           // new versions that were downloaded while the old ones were in use
    static char names[16][64]; int count = 0; DirectoryHandle d; long n; if (OpenDirectory(&d, SD "download", 1)) return;
    while (count < 16 && ReadDirectory(&n, &s_dir[0], d, 1) == 0 && n == 1) Copy(names[count++], s_dir[0].name, 64);
    CloseDirectory(d);
    for (int i = 0; i < count; i++) {
        char a[200], b[200], old[64]; Line(a, sizeof a) << SD "download/" << names[i] << "/ready"; n = ReadAll(a, old, 63); Line(a, sizeof a) << SD "download/" << names[i];
        if (n <= 0) { RemoveTree(a); continue; }                        // a download that was not finished
        old[n] = 0; for (char* p = old; *p; p++) if (*p == '/' || (*p == '.' && p[1] == '.')) *p = '_';
        Line(b, sizeof b) << SD "mods/" << old; RemoveTree(b); Line(b, sizeof b) << SD "mods/" << names[i]; Log(RenameDirectory(a, b) ? "update failed: " : "updated: ", names[i]);
    }
}
static void Start() {
    if (MountSdCardForDebug("elsa")) return;
    CreateDirectory("elsa:/elsa"); CreateDirectory(SD "mods"); CreateDirectory(SD "cache"); WriteAll(SD "log.txt", "", 0); Log("ELSA - Modloader " ELSA_VERSION);
    LoadState(); FinishOwnUpdate(); FinishUpdates(); DirectoryHandle d; long n;
    if (OpenDirectory(&d, SD "mods", 1) == 0) {
        while (g_modCount < kMaxMods && ReadDirectory(&n, &s_dir[1], d, 1) == 0 && n == 1) {
            Mod& m = g_mods[g_modCount]; if (!LoadMod(s_dir[1].name, m)) continue;
            bool twice = false; for (int i = 0; i < g_modCount; i++) twice |= StrEq(g_mods[i].id, m.id);
            if (twice) { Log("this mod is installed twice: ", m.id); continue; }
            Remember* r = Known(m.id, true); m.on = !r || r->on != 0; if (r) r->on = m.on; m.active = m.on; g_modCount++;
        }
        CloseDirectory(d);
    }
    for (int i = 1; i < g_modCount; i++) for (int k = i; k && strcmp(g_mods[k - 1].name, g_mods[k].name) > 0; k--) { static Mod t; t = g_mods[k]; g_mods[k] = g_mods[k - 1]; g_mods[k - 1] = t; }
    GiveNumbers(); LongerOutfitList();
    for (int i = 0; i < g_modCount; i++) {
        Mod& m = g_mods[i];
        if (m.type == Patch) { m.active = PatchInstalled(m, m.on); if (m.active != m.on) s_patchWanted[i] = true; Log(m.active ? "patch running: " : "patch not running: ", m.name); continue; }
        if (!m.active) { Log("off: ", m.name); continue; }
        if (m.type == Controls) g_padOn = true;
        char path[300]; Line l(path, sizeof path); l << SD "mods/" << m.folder << "/romfs"; int before = s_fileCount;
        char* rel = l.p + 1; Scan(path, rel, m, 0);
        if (m.borrow[0]) Borrow(m);
        Log("on: ", m.name, s_fileCount - before);
    }
    PadStep(true); RemoveLostPatches(); SaveStateSoon(); g_ready = true;
    if (nn::os::CreateThread(&s_thread, Worker, nullptr, s_stack, sizeof s_stack, 20) == 0) nn::os::StartThread(&s_thread);
}

// ---------------------------------------------------------------- the game's calls to the SDK, taken over in its import table
static Result My_MountRom(const char* name, void* cache, size_t size) { Result r = MountRom(name, cache, size); static bool done; if (r == 0 && !done && StrEq(name, "content")) { done = true; Start(); } return r; }
static Result My_OpenFile(FileHandle* f, const char* path, int mode) {
    if (g_ready && mode == 1) if (auto* g = InGame(path)) if (Entry* e = Find(Hash(g))) { if (OpenFile(f, e->real, mode) == 0) return 0; Log("could not open ", e->real); }
    return OpenFile(f, path, mode);
}
static Result My_GetEntryType(DirectoryEntryType* t, const char* path) { if (g_ready) if (auto* g = InGame(path)) if (Find(Hash(g))) { *t = DirectoryEntryType_File; return 0; } return GetEntryType(t, path); }
struct OpenDir { void* h; u64 folder; int next; }; static OpenDir s_open[16]; static u32 s_lock;
static void Take() { while (__atomic_exchange_n(&s_lock, 1, __ATOMIC_ACQUIRE)) nn::os::SleepThread({10000}); } static void Give() { __atomic_store_n(&s_lock, 0, __ATOMIC_RELEASE); }
static Result My_OpenDirectory(DirectoryHandle* d, const char* path, int mode) {
    Result r = OpenDirectory(d, path, mode); const char* g = g_ready && r == 0 && (mode & 2) ? InGame(path) : nullptr;
    if (g) { char t[256]; Copy(t, g, sizeof t); long n = strlen(t); while (n && t[n - 1] == '/') t[--n] = 0; u64 h = Hash(t);
        for (int i = 0; i < s_fileCount; i++) if (s_files[i].added && s_files[i].folder == h) { Take(); for (auto& o : s_open) if (!o.h) { o = {d->h, h, i}; break; } Give(); break; } }
    return r;
}
static Result My_ReadDirectory(long* out, DirectoryEntry* e, DirectoryHandle d, long room) {
    Result r = ReadDirectory(out, e, d, room); if (r || *out || !g_ready) return r;
    Take();
    for (auto& o : s_open) if (o.h == d.h) for (; *out < room && o.next < s_fileCount; o.next++) {
        Entry& f = s_files[o.next]; if (!f.added || f.folder != o.folder) continue;
        DirectoryEntry& x = e[(*out)++]; memset(&x, 0, sizeof x); const char* n = f.game; for (const char* p = n; *p; p++) if (*p == '/') n = p + 1;
        Copy(x.name, n, sizeof x.name); x.type = DirectoryEntryType_File;
    }
    Give(); return r;
}
static void My_CloseDirectory(DirectoryHandle d) { Take(); for (auto& o : s_open) if (o.h == d.h) o = {}; Give(); CloseDirectory(d); }

// ---------------------------------------------------------------- places in the game code, reached through the patch
extern "C" {
u32 orig_GetEquipState(u32, u8, s32); void orig_SetEquipState(u32, u8, s32, u32); void orig_MoveToFront(void*, const u8*, s32, u32); u32 orig_SizeFind(void*, const char* const*);
void orig_LoadProfile(u8*, const s32*); void orig_SaveProfile(u8*, const u8*, const s32*);
struct Text { const char16_t* text; s32 length, index; u32 file, pad; }; void CallFindText(Text*, const void*, const char*);

// Added outfits belong to everybody offline and to nobody online. They never reach the lists in the save.
u32 hk_GetEquipState(u32 cat, u8 id, s32 player) { if (cat == 2 && id >= kFirstAddedId) { if (Online()) return 0; for (int i = 0; i < g_modCount; i++) if (g_mods[i].active && g_mods[i].number == id) return 2; return 0; } return orig_GetEquipState(cat, id, player); }
void hk_SetEquipState(u32 cat, u8 id, s32 player, u32 state) { if (cat == 2 && id >= kFirstAddedId) return; orig_SetEquipState(cat, id, player, state); }
void hk_MoveToFront(void* list, const u8* id, s32 player, u32 member) {
    if (*id >= kFirstAddedId) return;       // no category has so many stock items
    orig_MoveToFront(list, id, player, member);
}
struct IdList { u32 count, pad; u8* data; };
void AppendAdded(IdList* l) {
    if (Online()) return;
    for (int i = 0; i < g_modCount; i++) {
        if (!g_mods[i].active || !g_mods[i].number) continue;
        u32 k = 0; while (k < l->count && l->data[k] && l->data[k] != g_mods[i].number) k++;
        if (k < l->count) l->data[k] = g_mods[i].number;
    }
}
// The size table only knows the game's own files. 0 makes the game measure the file itself.
u32 hk_SizeFind(void* table, const char* const* path) {
    if (g_ready && s_fileCount) { char t[300]; Line l(t, sizeof t); l << *path; if (Find(Hash(t))) return 0; l << ".zs"; if (Find(Hash(t))) return 0; }
    return orig_SizeFind(table, path);
}
struct Equip { u8 body, head, clothes, rest[0x71]; }; static_assert(sizeof(Equip) == 0x74);
static Equip* Profile(u8* mgr, const s32* who, bool& guest, u32& id) { guest = *(const u8*)who; id = who[1]; if (id >= (guest ? 30u : 8u)) return nullptr; return (Equip*)(mgr + (guest ? 0x938 : 0x78) + id * 0x118 + 0x80); }
// The game only queues the write of the Mii data and reads it through the pointer later. So the copy must stay in memory, never on the stack.
static void SaveClean(u8* mgr, const Equip* e, u8 clothes, bool guest, u32 id, const s32* who) {
    static Equip s_clean[2][30]; Equip& c = s_clean[guest][id]; c = *e; c.clothes = clothes; orig_SaveProfile(mgr, (const u8*)&c, who);
}
void hk_SaveProfile(u8* mgr, const Equip* e, const s32* who) {
    bool guest; u32 id; Equip* p = Profile(mgr, who, guest, id); if (!p || !g_ready) { orig_SaveProfile(mgr, (const u8*)e, who); return; }
    Wear& w = s_wear[guest][id]; Mod* worn = nullptr;
    for (int i = 0; i < g_modCount; i++) if (g_mods[i].active && g_mods[i].number && g_mods[i].number == e->clothes) worn = &g_mods[i];
    if (e->clothes < kFirstAddedId) { if (w.stock != e->clothes || w.mod[0]) { w.stock = e->clothes; w.mod[0] = 0; SaveStateSoon(); } orig_SaveProfile(mgr, (const u8*)e, who); return; }
    if (!w.stock) w.stock = p->clothes && p->clothes < kFirstAddedId ? p->clothes : 1;
    if (worn && !StrEq(w.mod, worn->id)) { Copy(w.mod, worn->id, 64); SaveStateSoon(); }
    SaveClean(mgr, e, w.stock, guest, id, who);                                                      // the save holds a stock outfit
    if (worn) p->clothes = worn->number;                                                              // the game goes on with the added one
}
void hk_LoadProfile(u8* mgr, const s32* who) {
    orig_LoadProfile(mgr, who); bool guest; u32 id; Equip* p = Profile(mgr, who, guest, id); if (!p || !g_ready) return;
    Wear& w = s_wear[guest][id];
    if (p->clothes >= kFirstAddedId) {                                  // an older mod left its number in the save: put a stock outfit there
        for (int i = 0; i < g_modCount; i++) if (g_mods[i].active && g_mods[i].type == Outfit && g_mods[i].wanted == p->clothes && !w.mod[0]) Copy(w.mod, g_mods[i].id, 64);
        if (!w.stock) w.stock = 1; Log(guest ? "removed an old outfit number from guest" : "removed an old outfit number from user", "", id); SaveClean(mgr, p, w.stock, guest, id, who); SaveStateSoon();
    }
    if (w.mod[0]) for (int i = 0; i < g_modCount; i++) if (g_mods[i].active && g_mods[i].number && StrEq(g_mods[i].id, w.mod)) p->clothes = g_mods[i].number;
}
// Texts: the names of added outfits, and the three buttons of the title menu.
static char16_t s_mods16[40];
static bool OwnText(const void* file, const char* label, Text* out) {
    if (!g_ready || !label) return false;
    if (label[0] == 'C' && Starts(label, "Clothes")) { for (int i = 0; i < g_modCount; i++) if (g_mods[i].active && g_mods[i].type == Outfit && StrEq(label, g_mods[i].item)) { CallFindText(out, file, "Clothes19"); out->text = g_mods[i].name16; s32 n = 0; while (out->text[n]) n++; out->length = n; return true; } return false; }
    if (label[0] != 'L' || label[2] != 'O') return false;
    struct { const char *label, *take; } kSwap[] = {{"L_Online-T_Title", "L_Offline-T_Title"}, {"L_Online-T_Explain", "L_Offline-T_Explain"}, {"L_Online-T_Explain_00", "L_Offline-T_Num"}};
    for (auto& s : kSwap) if (StrEq(label, s.label)) { CallFindText(out, file, s.take); return out->text != nullptr; }
    const char16_t* t = nullptr;
    if (StrEq(label, "L_Offline-T_Title")) t = u"ELSA - Modloader";
    if (StrEq(label, "L_Offline-T_Explain")) t = u"Turn your mods on and off!";
    if (StrEq(label, "L_Offline-T_Num")) { char a[24]; int n = 0; for (int i = 0; i < g_modCount; i++) n += g_mods[i].on; Line(a, sizeof a) << n << " on"; Utf16(s_mods16, a, 40); t = s_mods16; }
    if (!t) return false;
    CallFindText(out, file, label); if (!out->text) return false;
    out->text = t; s32 n = 0; while (t[n]) n++; out->length = n; return true;
}
bool FindOwnText(const void* file, const char* label, Text* out) { return OwnText(file, label, out); }
}

// ---------------------------------------------------------------- title menu: big button = offline, second button = ELSA
using ButtonFn = void (*)(void* page, u8* event); static ButtonFn s_decide, s_cursor;
static void WithName(ButtonFn f, void* page, u8* event, const char* name) { auto& n = *(const char**)(event + 0x18); const char* old = n; n = name; f(page, event); n = old; }
// The game covers the screen with its own fader, ELSA opens behind it and fades in and out itself, then the game uncovers the title page.
static int s_openWanted, s_openWait;
static void OpenBehindFade(int what) { if (s_openWanted) return; s_openWanted = what; s_openWait = 0; u32 black = 1; if (void* f = At<void*>(0x36f20f0)) ((void (*)(void*, u32*, bool))(g_main + 0x1882810))(f, &black, true); }
static bool Covered() { void* f = At<void*>(0x36f20f0); return !f || ((bool (*)(void*))(g_main + 0x18824ec))(f); }
static void Uncover() { if (void* f = At<void*>(0x36f20f0)) ((void (*)(void*, bool))(g_main + 0x1882af0))(f, true); }
// The page remembers "offline" as its second button. That is ELSA's place now, so while the page sets its cursor both names mean the big button.
static bool s_oneName;
static bool OneName(bool on) { bool was = s_oneName; const char** n = At<const char**>(0x370a410); if (!n || !g_ready) return was; static const char* second; if (!second) second = n[1]; n[1] = on ? n[0] : second; s_oneName = on; return was; }
static void My_OnDecide(void* page, u8* event) {
    const char* n = *(const char**)(event + 0x18);
    if (g_ready && n) {
        if (StrEq(n, "L_Offline")) { OpenBehindFade(1); return; }
        if (StrEq(n, "L_Online")) { bool was = OneName(false); WithName(s_decide, page, event, "L_Offline"); OneName(was); return; }
        if (StrEq(n, "L_FriendMatch")) { bool any = false; for (int i = 0; i < g_modCount; i++) any |= g_mods[i].active; if (any) { OpenBehindFade(2); return; } }
    }
    bool was = OneName(false); s_decide(page, event); OneName(was);
}
static void OnCursor(void* page, u8* event) {
    const char* n = *(const char**)(event + 0x18);
    if (g_ready && n && StrEq(n, "L_Online")) { WithName(s_cursor, page, event, "L_Offline"); return; }
    if (g_ready && n && StrEq(n, "L_Offline")) { WithName(s_cursor, page, event, "L_Online"); return; }
    s_cursor(page, event);
}
static void My_OnCursor(void* page, u8* event) { bool was = OneName(false); OnCursor(page, event); OneName(was); }
// A pressed button stays pressed and blocks the others until the game leaves the page. ELSA keeps the page, so it uses the game's own reset.
static void (*s_update)(void* page); static bool s_pressed;
static void My_OnUpdate(void* page) {
    if (s_openWanted && (Covered() || ++s_openWait > 90)) { MenuOpen(s_openWanted - 1); s_openWanted = 0; }
    if (MenuVisible()) s_pressed = true; else if (s_pressed) { s_pressed = false; Uncover(); ((void (*)(void*, bool))(g_main + 0x1b38884))(page, true); }
    bool was = OneName(true); s_update(page); OneName(was);
}
static void (*s_opened)(void* page); static void My_OnOpen(void* page) { bool was = OneName(true); s_opened(page); OneName(was); }

// ---------------------------------------------------------------- called by the loader before the game starts
#ifndef MAIN_DISTANCE
#error build with tools/build.py
#endif
extern "C" void ElsaModuleInit() {
#ifndef ELSA_HOST
    u8* self = __module_start; asm("" : "+r"(self)); g_main = self - MAIN_DISTANCE;
#endif
    static const u32 kBack[] = {0x83c228, 0x83d5d8, 0x845428, 0x844184, 0x844c18, 0x217d2c4, 0x229e678, 0xf2d538, 0xf2f880, 0x229e858};
    for (int i = 0; i < 10; i++) g_back[i] = (u64)g_main + kBack[i];
    At<void*>(0x360eb40) = (void*)My_MountRom; At<void*>(0x360e1b0) = (void*)My_OpenFile; At<void*>(0x360e178) = (void*)My_GetEntryType;
    At<void*>(0x360e198) = (void*)My_OpenDirectory; At<void*>(0x360e1a0) = (void*)My_ReadDirectory; At<void*>(0x360e1a8) = (void*)My_CloseDirectory;
    At<void*>(0x360eb88) = (void*)GfxBootstrap; HookInput(); HookPads();
    s_decide = At<ButtonFn>(0x359ff68); At<ButtonFn>(0x359ff68) = My_OnDecide; s_cursor = At<ButtonFn>(0x359ff40); At<ButtonFn>(0x359ff40) = My_OnCursor; s_update = At<decltype(s_update)>(0x35a01f0); At<decltype(s_update)>(0x35a01f0) = My_OnUpdate; s_opened = At<decltype(s_opened)>(0x35a0098); At<decltype(s_opened)>(0x35a0098) = My_OnOpen;
}
