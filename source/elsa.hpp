#pragma once
#include "nn.hpp"
#ifndef ELSA_VERSION
#define ELSA_VERSION "0.3.0"
#endif
#define SD "elsa:/elsa/"
constexpr int kMaxMods = 64, kMaxFiles = 4096, kFirstAddedId = 148;
enum Category : u8 { Game, Map, Custom, kCategories };
enum Type : u8 { Files, Outfit, Patch, Controls, Courts, TennisRacket, Piece, TennisBall, Headwear, TennisSpeed, CpuMiis };      // Piece = an added hat or mask
struct Mod {
    char folder[64], id[64], name[48], author[32], version[16], about[320], item[40], idFile[128], borrow[192];
    char16_t name16[48];
    s32 idOffset;           // where the outfit number is in idFile
    u32 idAt;               // offset of the wanted number
    Category category; Type type;
    bool on, active;        // on = chosen in the menu, active = was on when the game started
    bool shared;            // another active outfit was made with the same number
    u8 wanted, number;      // outfit number the maker chose, and the one ELSA gave it
    s8 tab;                 // tab of the Custom Items page, -1 = none
    u8 part, stock;         // the game's category of the piece (0 = nothing to wear), and the stock piece that the mod changes
    bool hatHair, flatNose; // while this is worn: a Mii shows its hair for hats, a Mii shows its flat nose for masks
    char racket[2][48], shader[48];      // tennis racket: model for the racket hand and the other hand, stock model whose shaders both use
    char ball[48];          // tennis ball: its model (shader[] as above)
    bool moves;             // tennis racket: brings own arm movements, moves.bin
    bool noOutline;         // tennis ball: without the disc that the game draws around a flying ball
    s16 clashFiles;         // files that an earlier mod also changes; the earlier one wins
};
struct Pack { u8* base; };
extern Mod g_mods[kMaxMods]; extern int g_modCount;
extern u8* g_main;          // start of the game's main module
template <class T> inline T& At(u64 off) { return *reinterpret_cast<T*>(g_main + off); }
inline bool Numbered(const Mod& m) { return m.type == Outfit || m.type == Piece; }        // gets its own number from ELSA
inline bool Online() { u32 m = At<u32>(0x370e270); return m == 1 || m == 2; }

// text.cpp
bool StrEq(const char*, const char*); void Copy(char* d, const char* s, size_t n); bool Starts(const char* s, const char* p);
struct Line { char* p; char* e; Line(char* b, size_t n) : p(b), e(b + n - 1) { *b = 0; } Line& operator<<(const char*); Line& operator<<(long); Line& operator<<(int v) { return *this << (long)v; } };
u64 Hash(const char* s); void Utf16(char16_t* d, const char* s, int n); s32 Num(const char*); bool Ini(char*& p, char*& key, char*& val);

// core.cpp
void Log(const char* a, const char* b = "", long n = -1); long ReadAll(const char* path, void* buf, long room); bool WriteAll(const char* path, const void* buf, long n); void MakeFolders(const char* path);
void Toggle(Mod&); bool RestartNeeded(); void SaveStateSoon(); extern bool g_ready; bool LoadMod(const char* folder, Mod& m);
bool RemoveTree(const char* path); int OutfitsActive(); void CoverScreen(); bool Covered(); void UncoverScreen(); extern bool g_covered;      // the game's own black fader

// rackets.cpp
bool RacketPlayer(s32 profile, bool& guest, u32& id); const Mod* RacketInUse(bool guest, u32 id); bool RacketReady(const Mod& m);
bool Served(const char* game); void HookRackets(); void AddRacket(Mod& m, bool (*borrow)(const char* game, const char* own));
const char* RacketChoice(bool guest, u32 id); void ChooseRacket(bool guest, u32 id, const char* mod); void RacketState(const char* who, const char* mod);      // mod: id of a racket mod, "stock", or "" = the first one that is on

extern "C" void SettleWear();      // core.cpp: remembers a look once it is really worn, not only tried on
// gear.cpp: the game's own hats, glasses and masks on Miis
void LoadGear(const Mod& m); bool GearOn(); bool GearFits(u32 category, u8 id); u32 GearFlags(const u8* equip); const u8* GearFit(u32 category, u8 id); void GearSeen(u8* playerEquip); void GearTabs(u8* part);

// hands.cpp: own arm movements for two things in two hands
const u8* LoadMoves(const Mod& m); void HandsStart(u8* actor, void* body, const u8* moves); void HookHands();

// balls.cpp, the same for tennis balls
void HookBalls(); void AddBall(Mod& m, bool (*borrow)(const char* game, const char* own)); const Mod* BallInUse(bool guest, u32 id); bool BallReady(const Mod& m);
const char* BallChoice(bool guest, u32 id); void ChooseBall(bool guest, u32 id, const char* mod); void BallState(const char* who, const char* mod); s32 BallModels(const char* actor, const char** fmdb, const char** bone, s32 have, s32 room);

// menu.cpp + gfx.cpp
void MenuOpen(int what = 0); bool PickerOpen(); bool MenuVisible(); int MenuLight(); bool MenuFrame(u32* canvas); void MenuInput(u64 buttons, s32 lx, s32 ly, int slot = 0); extern bool g_menuWanted;
void* GfxBootstrap(const char* name); void HookInput();

// pad.cpp
extern bool g_padOn; void HookPads(); void PadStep(bool first = false); int PadStates(nn::hid::NpadState* out, int room, u32 id);

// courts.cpp
constexpr int kMaxCourts = 48, kThumbLines = 96; struct ThumbLine { int x, y, w, h; u32 at; }; extern char g_courtKey[100];
void HookCourts(); void LoadCourts(bool (*hasScene)(const char* path)); int CourtCount(); void CourtStep(); int CourtThumb(u32* out, int w, int h, ThumbLine* line, bool& fresh);
void PickOpen(); bool PickBusy(); bool PickFresh(); bool PickInput(u64 fresh); void PickDraw(bool closing);
bool CourtsBusy(); void CourtsPause();                                    // its page is open or opening; hide the small picture

// cpus.cpp: computer players of tennis as Miis of the console
void HookCpus(); void LoadCpus(); void CpuState(const char* v); void CpuStateLine(Line& l); void CpuOpen(); bool CpuInput(u64 fresh); void CpuDraw(); bool CpuFresh();

// speed.cpp: Super Speed for tennis
void HookSpeed(); void LoadSpeed(); void SpeedState(const char* v); const int* SpeedOptions(); void SpeedOpen(); bool SpeedInput(u64 fresh); void SpeedDraw();

// items.cpp
struct ItemsArea { int x, y, w, h; u32 at; };                            // the part of the screen that is drawn, and where its picture starts, in pixels
bool ItemKind(const char* v, Mod& m); void HookItems(); void ItemsStart(bool (*replace)(const char* game, const char* real)); const char16_t* ItemsText(const char* label);
bool ItemsOpen(); void ItemsInput(u32 slot, u64 buttons, s32 lx, s32 ly); bool ItemsVisible(); int ItemsParts(u32* canvas, int w, int h, ThumbLine* line, int room, bool& fresh, ItemsArea& area);

// chip.cpp: extra buttons beside OK in Match Settings; side 0 right (X, Super Speed), 1 left (Y, CPU Miis)
void ChipShow(int side, const char* text, bool on); void ChipHide(int side); bool ChipsOpen(); int ChipParts(int side, u32* canvas, int w, int h, ThumbLine* line, bool& fresh, ItemsArea& area); extern u32 g_presents;

// hats.cpp
const Mod* AddedItem(u32 category, u8 number); void HookHats(); void LoadFits();         // the running mod that has this number, or nothing

// store.cpp
struct StoreItem { char id[64], name[48], author[32], version[16], about[320], folder[64]; Category category; u8 state; };      // state: 0 not installed, 1 installed, 2 waiting, 3 loading, 4 newer version, 5 failed
extern StoreItem g_store[32]; extern volatile int g_storeCount; extern volatile u32 g_storeChange; extern char g_storeNote[120];
void StoreOpen(); void FinishOwnUpdate(); void StoreStep(); void StoreGet(int i); bool StoreBusy(); extern volatile bool g_storePicture, g_updateReady; bool AddMod(const char* folder);
// net.cpp
extern u8 g_netPool[0x600000]; bool NetOpen(); void NetClose(); long NetGet(const char* path, bool (*sink)(const void*, long), long most);
