// The Store tab: reads store.ini of github.com/JediSolar1/switch-sports-mods and downloads mods from there.
// store.ini:  "mod = <folder>" starts a mod, then id, name, author, version, category, about, "card = <size> <hash>" and one "file = <size> <hash> <path>" per file.
#include "elsa.hpp"
StoreItem g_store[32]; volatile int g_storeCount; volatile u32 g_storeChange; char g_storeNote[120] = "Loading the mods...";
static char s_index[0x20000]; static long s_size; static const char* s_files[32]; static volatile bool s_want, s_get[32]; static bool s_have; static volatile bool s_busy;
static nn::fs::FileHandle s_out; static long s_at; static u64 s_hash;
static void Note(const char* t) { Copy(g_storeNote, t, sizeof g_storeNote); g_storeChange = g_storeChange + 1; }
static bool ToIndex(const void* p, long n) { if (s_size + n >= (long)sizeof s_index) return false; memcpy(s_index + s_size, p, n); s_size += n; return true; }
static bool ToFile(const void* p, long n) { for (long i = 0; i < n; i++) s_hash = (s_hash ^ ((const u8*)p)[i]) * 0x100000001b3; if (nn::fs::WriteFile(s_out, s_at, p, n, {0})) return false; s_at += n; return true; }
static u64 Hex(const char*& p) { u64 v = 0; for (;; p++) { char c = *p; int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; if (d < 0) return v; v = v << 4 | d; } }
static bool SafePath(const char* p) { if (!*p || *p == '/') return false; for (const char* q = p; *q; q++) { char c = *q; bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_' || c == '/'; if (!ok || (c == '.' && q[1] == '.')) return false; } return true; }
static bool SafeFolder(const char* p) { if (!SafePath(p) || strlen(p) > 60) return false; for (; *p; p++) if (*p == '/') return false; return true; }
static bool Fetch(const char* from, const char* to, long size, u64 hash) {      // downloads one file and checks size and hash
    MakeFolders(to); nn::fs::DeleteFile(to); if (nn::fs::CreateFile(to, size) || nn::fs::OpenFile(&s_out, to, 2)) { Log("could not write ", to); return false; }
    s_at = 0; s_hash = 0xcbf29ce484222325; long n = NetGet(from, ToFile, size); 
    if (n >= 0) nn::fs::WriteFile(s_out, 0, "", 0, {1}); nn::fs::CloseFile(s_out);
    if (n == size && s_hash == hash) return true;
    if (n >= 0) Log("the download is damaged: ", from); nn::fs::DeleteFile(to); return false;
}
static u64 HashFile(const char* path, long size) {
    static u8 b[0x4000]; nn::fs::FileHandle f; long n; if (nn::fs::OpenFile(&f, path, 1)) return 0; u64 h = 0xcbf29ce484222325;
    if (nn::fs::GetFileSize(&n, f) || n != size) h = 0; else for (long at = 0; at < n;) { long k = n - at < (long)sizeof b ? n - at : sizeof b; if (nn::fs::ReadFile(f, at, b, k)) { h = 0; break; } for (long i = 0; i < k; i++) h = (h ^ b[i]) * 0x100000001b3; at += k; }
    nn::fs::CloseFile(f); return h;
}
static struct { long size; u64 hash; } s_card[32];
static void ReadIndex(int base) {                                       // base 1: the first card is ELSA itself
    s_index[s_size] = 0; char *p = s_index, *k, *v; int n = base - 1; bool bad = false;
    while (*p) {
        char* before = p; if (!Ini(p, k, v)) break;
        if (StrEq(k, "mod")) { if (n == 31) break; if (!bad || n < base) n++; bad = false; StoreItem& s = g_store[n]; s = {}; s_files[n] = nullptr; s_card[n] = {}; if (SafeFolder(v)) Copy(s.folder, v, sizeof s.folder); else bad = true; continue; }
        if (n < base || bad) continue; StoreItem& s = g_store[n]; (void)before;
        if (StrEq(k, "id")) Copy(s.id, v, sizeof s.id); else if (StrEq(k, "name")) Copy(s.name, v, sizeof s.name); else if (StrEq(k, "author")) Copy(s.author, v, sizeof s.author); else if (StrEq(k, "version")) Copy(s.version, v, sizeof s.version);
        else if (StrEq(k, "about")) Copy(s.about, v, sizeof s.about); else if (StrEq(k, "category")) s.category = StrEq(v, "customization") ? Custom : StrEq(v, "map") ? Map : Game;
        else if (StrEq(k, "card")) { s_card[n].size = Num(v); const char* q = v; while (*q && *q != ' ') q++; if (*q) { q++; s_card[n].hash = Hex(q); } }
        else if (StrEq(k, "file") && !s_files[n]) s_files[n] = v;       // the lines after it are read when the mod is downloaded
    }
    if (bad && n >= base) n--;
    for (int i = base; i <= n; i++) for (int m = 0; m < g_modCount; m++) if (StrEq(g_mods[m].id, g_store[i].id)) g_store[i].state = StrEq(g_mods[m].version, g_store[i].version) ? 1 : 4;
    g_storeCount = n + 1;
}
static bool Download(StoreItem& s, const char* files) {
    char to[300], from[300], *end; Line(to, sizeof to) << SD "download/" << s.folder; RemoveTree(to); nn::fs::CreateDirectory(SD "download"); nn::fs::CreateDirectory(to); bool ini = false;
    // Ini() ended every line with 0, so the list is walked line by line here
    for (const char* v = files; v;) {
        long size = Num(v); const char* q = v; while (*q && *q != ' ') q++; if (*q) q++; u64 hash = Hex(q); while (*q == ' ') q++;
        if (!SafePath(q) || size > 0x4000000) { Log("bad line in the store list for ", s.name); return false; }
        ini |= StrEq(q, "mod.ini"); Line(from, sizeof from) << "mods/" << s.folder << "/" << q; Line(to, sizeof to) << SD "download/" << s.folder << "/" << q; if (!Fetch(from, to, size, hash)) return false;
        end = (char*)v + strlen(v); v = nullptr; while (end < s_index + s_size && (u8)*end <= ' ') end++;          // next line; it still has its "file" part cut off by Ini()
        if (end < s_index + s_size && StrEq(end, "file")) { char* x = end + 5; while (*x == '=' || *x == ' ' || !*x) x++; v = x; }
    }
    if (!ini) { Log("the store entry has no mod.ini: ", s.name); return false; }
    char a[160], b[160]; Line(a, sizeof a) << SD "download/" << s.folder; Line(b, sizeof b) << SD "mods/" << s.folder;
    for (int i = 0; i < g_modCount; i++) if (StrEq(g_mods[i].id, s.id)) { Line(to, sizeof to) << a << "/ready"; WriteAll(to, g_mods[i].folder, strlen(g_mods[i].folder)); g_updateReady = true; return true; }     // the running game still uses the old files
    RemoveTree(b); if (nn::fs::RenameDirectory(a, b)) { Log("could not move the download of ", s.name); return false; }
    return AddMod(s.folder);
}
// ---------------------------------------------------------------- ELSA's own update: /update/update.ini in github.com/JediSolar1/elsa-modloader
// The game must start whatever happens in between. Only the patch without the plugin would stop it, so the patch goes away first and comes back last.
static const char* const kNew[] = {SD "update/npdm.bin", SD "update/plugin.bin", SD "update/patch.ips"}; static const char* const kOld[] = {SD "old/npdm.bin", SD "old/plugin.bin", SD "old/patch.ips"};
static const char* const kLive[] = {"elsa:/atmosphere/contents/0100D2F00D5C0000/exefs/main.npdm", "elsa:/atmosphere/contents/0100D2F00D5C0000/exefs/subsdk1", "elsa:/atmosphere/exefs_patches/ELSA - Modloader/2F6883E890A578CE341BF36530F0883B705C4834.ips"};
static const char kReady[] = SD "update/ready"; static char s_ownList[0x1000]; static struct { long size; u64 hash; } s_own[3], s_ownCard; static bool s_hasOwn;
static bool There(const char* p) { nn::fs::DirectoryEntryType t; return nn::fs::GetEntryType(&t, p) == 0; }
static bool Move(const char* a, const char* b) { if (There(b)) nn::fs::DeleteFile(b); return nn::fs::RenameFile(a, b) == 0; }
static bool Newer(const char* a, const char* b) { for (int i = 0; i < 3; i++) { int x = Num(a), y = Num(b); if (x != y) return x > y; while (*a && *a++ != '.'); while (*b && *b++ != '.'); } return false; }
static bool Swap() {                                                    // can be called again after it was interrupted: a file that is no longer in update/ is in its place already
    if (There(kNew[2]) && There(kLive[2]) && !Move(kLive[2], kOld[2])) return false;
    for (int i = 0; i < 3; i++) if (There(kNew[i])) { if (There(kLive[i]) && !Move(kLive[i], kOld[i])) return false; MakeFolders(kLive[i]); if (!Move(kNew[i], kLive[i])) return false; }
    nn::fs::DeleteFile(kReady); RemoveTree(SD "update"); return true;
}
static void Undo() {
    bool ok = true; nn::fs::DeleteFile(kReady); if (There(kLive[2]) && There(kOld[2])) ok = nn::fs::DeleteFile(kLive[2]) == 0;
    for (int i = 0; i < 2; i++) if (There(kOld[i])) ok &= Move(kOld[i], kLive[i]);
    if (ok && There(kOld[2])) Move(kOld[2], kLive[2]); Log(ok ? "ELSA was put back to the version before" : "ELSA is not complete, install it again from the zip file"); RemoveTree(SD "update");
}
void FinishOwnUpdate() {                                                 // at the start of the game: the console was switched off during an update
    if (!There(SD "update")) return; if (!There(kReady)) { RemoveTree(SD "update"); return; }
    if (Swap()) { Log("the update of ELSA was finished, start the game once more"); g_updateReady = true; } else Undo();
}
static bool ToOwn(const void* p, long n) { if (s_size + n >= (long)sizeof s_ownList) return false; memcpy(s_ownList + s_size, p, n); s_size += n; return true; }
static bool ReadOwn() {
    s_size = 0; s_hasOwn = false; if (NetGet("/update/update.ini", ToOwn, sizeof s_ownList - 1) <= 0) return false;
    s_ownList[s_size] = 0; char *p = s_ownList, *k, *v; StoreItem& s = g_store[0]; s = {}; for (auto& o : s_own) o = {}; s_ownCard = {}; s_files[0] = nullptr; s_card[0] = {}; int format = 0;
    Copy(s.id, "elsa", sizeof s.id); Copy(s.name, "ELSA - Modloader", sizeof s.name); Copy(s.author, "JediSolar1", sizeof s.author); Copy(s.folder, "elsa-modloader", sizeof s.folder); s.category = Game;
    while (Ini(p, k, v)) {
        if (StrEq(k, "format")) format = Num(v); else if (StrEq(k, "version")) Copy(s.version, v, sizeof s.version); else if (StrEq(k, "about")) Copy(s.about, v, sizeof s.about);
        const char* q = v; while (*q && *q != ' ') q++; if (*q) q++; long size = Num(v);
        if (StrEq(k, "card")) { s_ownCard.size = size; s_ownCard.hash = Hex(q); } for (int i = 0; i < 3; i++) if (StrEq(k, kNew[i] + sizeof SD "update/" - 1)) { s_own[i].size = size; s_own[i].hash = Hex(q); }
    }
    for (auto& o : s_own) if (o.size <= 0 || o.size > 0x1000000) format = 0;
    if (format != 1 || !s.version[0]) { Log("the list of ELSA's update can not be used"); return false; }
    s.state = Newer(s.version, ELSA_VERSION) ? 4 : 1; return s_hasOwn = true;
}
static bool GetOwn() {
    RemoveTree(SD "update"); char from[80];
    for (int i = 0; i < 3; i++) {
        Line(from, sizeof from) << "/update/" << kNew[i] + sizeof SD "update/" - 1; if (!Fetch(from, kNew[i], s_own[i].size, s_own[i].hash)) { RemoveTree(SD "update"); return false; }
        if (HashFile(kNew[i], s_own[i].size) != s_own[i].hash) { Log("the SD card did not keep the file: ", from); RemoveTree(SD "update"); return false; }
    }
    for (int i = 0; i < 2; i++) if (HashFile(kLive[i], s_own[i].size) == s_own[i].hash) nn::fs::DeleteFile(kNew[i]);     // not changed: leave the one that works
    RemoveTree(SD "old"); nn::fs::CreateDirectory(SD "old"); if (!WriteAll(kReady, "1", 1)) { RemoveTree(SD "update"); return false; }
    if (!Swap()) { Undo(); return false; } g_updateReady = true; return true;
}
void StoreOpen() { if (!s_have && !s_want) { s_want = true; Note("Loading the mods..."); } }
void StoreGet(int i) { if (i < g_storeCount && (g_store[i].state == 0 || g_store[i].state >= 4)) { g_store[i].state = 2; s_get[i] = true; g_storeChange = g_storeChange + 1; } }
bool StoreBusy() { if (s_busy || s_want) return true; for (bool g : s_get) if (g) return true; return false; }
void StoreStep() {
    bool any = s_want; for (bool g : s_get) any |= g; if (!any) return;
    s_busy = true;
    if (!NetOpen()) { Note("No internet connection. Your own mods work without it."); for (int i = 0; i < 32; i++) if (s_get[i]) { s_get[i] = false; g_store[i].state = 5; } s_want = false; NetClose(); s_busy = false; g_storeChange = g_storeChange + 1; return; }
    if (s_want) {
        int base = ReadOwn(); s_size = 0; if (NetGet("store.ini", ToIndex, sizeof s_index - 1) > 0) { ReadIndex(base); s_have = true; Note(g_storeCount ? "From github.com/JediSolar1/switch-sports-mods" : "There are no mods in the store yet."); } else Note("The store could not be reached. Try again later.");
        s_want = false; char a[200], b[200];
        if (s_have && s_hasOwn && s_ownCard.size > 0 && s_ownCard.size < 0x80000 && HashFile(SD "store/elsa-modloader.qoi", s_ownCard.size) != s_ownCard.hash) { Fetch("/update/card.qoi", SD "store/elsa-modloader.qoi", s_ownCard.size, s_ownCard.hash); g_storePicture = true; }
        for (int i = 0; i < g_storeCount && s_have; i++) if (s_card[i].size > 0 && s_card[i].size < 0x80000) { Line(a, sizeof a) << "mods/" << g_store[i].folder << "/card.qoi"; Line(b, sizeof b) << SD "store/" << g_store[i].folder << ".qoi"; if (HashFile(b, s_card[i].size) != s_card[i].hash) { Fetch(a, b, s_card[i].size, s_card[i].hash); g_storePicture = true; g_storeChange = g_storeChange + 1; } }
    }
    for (int i = 0; i < g_storeCount; i++) if (s_get[i]) { g_store[i].state = 3; g_storeChange = g_storeChange + 1; bool ok = i == 0 && s_hasOwn ? GetOwn() : s_files[i] && Download(g_store[i], s_files[i]); s_get[i] = false; g_store[i].state = ok ? 1 : 5; Log(ok ? "downloaded " : "download failed: ", g_store[i].name); g_storeChange = g_storeChange + 1; }
    NetClose(); s_busy = false; g_storeChange = g_storeChange + 1;
}
