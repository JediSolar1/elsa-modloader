#pragma once
#include "nn.hpp"
#ifndef ELSA_VERSION
#define ELSA_VERSION "0.1.4"
#endif
#define SD "elsa:/elsa/"
constexpr int kMaxMods = 64, kMaxFiles = 4096, kFirstAddedId = 148;
enum Category : u8 { Game, Map, Custom, kCategories };
enum Type : u8 { Files, Outfit, Patch, Controls };
struct Mod {
    char folder[64], id[64], name[48], author[32], version[16], about[320], item[40], idFile[128], borrow[192];
    char16_t name16[48];
    s32 idOffset;           // where the outfit number is in idFile
    u32 idAt;               // offset of the wanted number
    Category category; Type type;
    bool on, active;        // on = chosen in the menu, active = was on when the game started
    bool shared;            // another active outfit was made with the same number
    u8 wanted, number;      // outfit number the maker chose, and the one ELSA gave it
    s16 clashFiles;         // files that an earlier mod also changes; the earlier one wins
};
struct Pack { u8* base; };
extern Mod g_mods[kMaxMods]; extern int g_modCount;
extern u8* g_main;          // start of the game's main module
template <class T> inline T& At(u64 off) { return *reinterpret_cast<T*>(g_main + off); }
inline bool Online() { u32 m = At<u32>(0x370e270); return m == 1 || m == 2; }

// text.cpp
bool StrEq(const char*, const char*); void Copy(char* d, const char* s, size_t n); bool Starts(const char* s, const char* p);
struct Line { char* p; char* e; Line(char* b, size_t n) : p(b), e(b + n - 1) { *b = 0; } Line& operator<<(const char*); Line& operator<<(long); Line& operator<<(int v) { return *this << (long)v; } };
u64 Hash(const char* s); void Utf16(char16_t* d, const char* s, int n); s32 Num(const char*); bool Ini(char*& p, char*& key, char*& val);

// core.cpp
void Log(const char* a, const char* b = "", long n = -1); long ReadAll(const char* path, void* buf, long room); bool WriteAll(const char* path, const void* buf, long n); void MakeFolders(const char* path);
void Toggle(Mod&); bool RestartNeeded(); void SaveStateSoon(); extern bool g_ready; bool LoadMod(const char* folder, Mod& m);
bool RemoveTree(const char* path); int OutfitsActive();

// menu.cpp + gfx.cpp
void MenuOpen(int notice = 0); bool MenuVisible(); int MenuLight(); bool MenuFrame(u32* canvas); void MenuInput(u64 buttons, s32 lx, s32 ly); extern bool g_menuWanted;
void* GfxBootstrap(const char* name); void HookInput();

// pad.cpp
extern bool g_padOn; void HookPads(); void PadStep(bool first = false); int PadStates(nn::hid::NpadState* out, int room, u32 id);

// store.cpp
struct StoreItem { char id[64], name[48], author[32], version[16], about[320], folder[64]; Category category; u8 state; };      // state: 0 not installed, 1 installed, 2 waiting, 3 loading, 4 newer version, 5 failed
extern StoreItem g_store[32]; extern volatile int g_storeCount; extern volatile u32 g_storeChange; extern char g_storeNote[120];
void StoreOpen(); void FinishOwnUpdate(); void StoreStep(); void StoreGet(int i); bool StoreBusy(); extern volatile bool g_storePicture, g_updateReady; bool AddMod(const char* folder);
// net.cpp
extern u8 g_netPool[0x600000]; bool NetOpen(); void NetClose(); long NetGet(const char* path, bool (*sink)(const void*, long), long most);
