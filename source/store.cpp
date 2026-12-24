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
static void ReadIndex() {
    s_index[s_size] = 0; char *p = s_index, *k, *v; int n = -1; bool bad = false;
    while (*p) {
        char* before = p; if (!Ini(p, k, v)) break;
        if (StrEq(k, "mod")) { if (n == 31) break; if (!bad || n < 0) n++; bad = false; StoreItem& s = g_store[n]; s = {}; s_files[n] = nullptr; s_card[n] = {}; if (SafeFolder(v)) Copy(s.folder, v, sizeof s.folder); else bad = true; continue; }
        if (n < 0 || bad) continue; StoreItem& s = g_store[n]; (void)before;
        if (StrEq(k, "id")) Copy(s.id, v, sizeof s.id); else if (StrEq(k, "name")) Copy(s.name, v, sizeof s.name); else if (StrEq(k, "author")) Copy(s.author, v, sizeof s.author); else if (StrEq(k, "version")) Copy(s.version, v, sizeof s.version);
        else if (StrEq(k, "about")) Copy(s.about, v, sizeof s.about); else if (StrEq(k, "category")) s.category = StrEq(v, "customization") ? Custom : StrEq(v, "map") ? Map : Game;
        else if (StrEq(k, "card")) { s_card[n].size = Num(v); const char* q = v; while (*q && *q != ' ') q++; if (*q) { q++; s_card[n].hash = Hex(q); } }
        else if (StrEq(k, "file") && !s_files[n]) s_files[n] = v;       // the lines after it are read when the mod is downloaded
    }
    if (bad) n--;
    for (int i = 0; i <= n; i++) for (int m = 0; m < g_modCount; m++) if (StrEq(g_mods[m].id, g_store[i].id)) g_store[i].state = StrEq(g_mods[m].version, g_store[i].version) ? 1 : 4;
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
void StoreOpen() { if (!s_have && !s_want) { s_want = true; Note("Loading the mods..."); } }
void StoreGet(int i) { if (i < g_storeCount && (g_store[i].state == 0 || g_store[i].state >= 4)) { g_store[i].state = 2; s_get[i] = true; g_storeChange = g_storeChange + 1; } }
bool StoreBusy() { if (s_busy || s_want) return true; for (bool g : s_get) if (g) return true; return false; }
void StoreStep() {
    bool any = s_want; for (bool g : s_get) any |= g; if (!any) return;
    s_busy = true;
    if (!NetOpen()) { Note("No internet connection. Your own mods work without it."); for (int i = 0; i < 32; i++) if (s_get[i]) { s_get[i] = false; g_store[i].state = 5; } s_want = false; NetClose(); s_busy = false; g_storeChange = g_storeChange + 1; return; }
    if (s_want) {
        s_size = 0; if (NetGet("store.ini", ToIndex, sizeof s_index - 1) > 0) { ReadIndex(); s_have = true; Note(g_storeCount ? "From github.com/JediSolar1/switch-sports-mods" : "There are no mods in the store yet."); } else Note("The store could not be reached. Try again later.");
        s_want = false; char a[200], b[200];
        for (int i = 0; i < g_storeCount && s_have; i++) if (s_card[i].size > 0 && s_card[i].size < 0x80000) { Line(a, sizeof a) << "mods/" << g_store[i].folder << "/card.qoi"; Line(b, sizeof b) << SD "store/" << g_store[i].folder << ".qoi"; if (HashFile(b, s_card[i].size) != s_card[i].hash) { Fetch(a, b, s_card[i].size, s_card[i].hash); g_storePicture = true; g_storeChange = g_storeChange + 1; } }
    }
    for (int i = 0; i < g_storeCount; i++) if (s_get[i]) { g_store[i].state = 3; g_storeChange = g_storeChange + 1; bool ok = s_files[i] && Download(g_store[i], s_files[i]); s_get[i] = false; g_store[i].state = ok ? 1 : 5; Log(ok ? "downloaded " : "download failed: ", g_store[i].name); g_storeChange = g_storeChange + 1; }
    NetClose(); s_busy = false; g_storeChange = g_storeChange + 1;
}
