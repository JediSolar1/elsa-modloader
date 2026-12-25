// CPU Miis: the computer players of tennis look like Miis that are saved on this console, by chance or chosen. Only the look and the name change.
// A mod with "type = miis" switches it on. The button Y in Match Settings opens the page.
// The game keeps 16 computer characters ready for local matches and picks from them at the start of a match. ELSA puts Miis into these 16 places while
// tennis is chosen, so that names, face pictures and results all agree, and puts the game's own characters back for every other sport and for online play.
// The faces on the page are the game's own pictures: at its start it draws every Mii of the console for the page "Customize" and keeps them while the menu runs.
// The Miis of the console are only read. They stay in memory; state.ini keeps just the numbers of the two that were chosen.
#include "ui.hpp"
using Mii = nn::mii::CharInfoElement; constexpr int kMost = 100, kPlaces = 16, kSame = 0x58;
enum Mode { Normal, Random, Choose }; static const char* const kMode[] = {"Normal", "Random Miis", "Choose"};
static int s_mode; static bool s_on; struct Pick { bool set; u8 id[16]; }; static Pick s_pick[2];      // not set = a random Mii

// ---------------------------------------------------------------- the Miis of the console
static Mii s_list[kMost]; static int s_count;
static bool Fetch(Mii* out, int& n) {
    n = 0; u8* module = At<u8*>(0x3727e40); u8* holder = module ? *(u8**)(module + 0x2c0) : nullptr; if (!holder) return false;
    int got = 0; if (((nn::mii::Database*)(holder + 0x50))->Get(&got, out, kMost, 1)) return false;      // the game reads its own list the same way, but only once at its start
    n = got < 0 ? 0 : got > kMost ? kMost : got; return true;
}
static int Where(const Mii* list, int n, const u8* id) { for (int i = 0; i < n; i++) if (!memcmp(list[i].id, id, 16)) return i; return -1; }
static u32 Dice(u32 n) { static u32 x = 0x2545f491; x ^= (u32)nnosGetSystemTick(); x ^= x << 13; x ^= x >> 17; x ^= x << 5; return (u32)((u64)x * n >> 32); }
static void NameOf(const Mii& m, char* out, int room) {                  // UTF-16 to UTF-8, never half a letter
    int n = 0; for (int i = 0; i < 10 && m.name[i]; i++) {
        u32 c = m.name[i]; if (c >= 0xd800 && c < 0xdc00 && i < 9 && m.name[i + 1] >= 0xdc00 && m.name[i + 1] < 0xe000) c = 0x10000 + ((c - 0xd800) << 10) + (m.name[++i] - 0xdc00); else if (c >= 0xd800 && c < 0xe000) c = '?';
        int k = c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4; if (n + k >= room) break;
        if (k == 1) out[n++] = c; else { out[n++] = (0xf00 >> k & 0xff) | c >> 6 * (k - 1); for (int j = k - 2; j >= 0; j--) out[n++] = 0x80 | (c >> 6 * j & 63); }
    }
    out[n] = 0; if (!n) Copy(out, "Mii", room);
}

// ---------------------------------------------------------------- the 16 places
struct Place { bool changed; u8 equip[0x74]; char name[40]; Mii mii; }; static Place s_place[kPlaces]; static u32 s_lock;
static bool Take() { return !__atomic_exchange_n(&s_lock, 1, __ATOMIC_ACQUIRE); } static void Give() { __atomic_store_n(&s_lock, 0, __ATOMIC_RELEASE); }
static u8* Mgr() { return At<u8*>(0x36a86b0); } static u8* Prof(int i) { return Mgr() + 0x2a08 + i * 0x118; }      // name text at *(+0x20) with room +0x28, face picture +0x70, look +0x80, number +0x100
static bool Ours(int i) { return s_place[i].changed && Prof(i)[0x81] == 7 && !memcmp(Prof(i) + 0x98, &s_place[i].mii, kSame); }      // the game makes new characters after every match
static void NewPicture(u8* p) { if (*(u8**)(Mgr() + 0x50) == p) *(u8**)(Mgr() + 0x50) = nullptr; *(void**)(p + 0x70) = nullptr; }      // a picture that is just being made belongs to the old look; the game throws it away then
static void SetName(u8* p, const char* t) { char* d = *(char**)(p + 0x20); s32 room = *(s32*)(p + 0x28); if (d && room > 1 && room <= 0x100) Copy(d, t, room); }
static void Put(int i, const Mii& m) {
    u8* p = Prof(i); Place& s = s_place[i]; if (!Ours(i)) { memcpy(s.equip, p + 0x80, 0x74); Copy(s.name, *(char**)(p + 0x20) ? *(const char**)(p + 0x20) : "", sizeof s.name); }
    u8 e[0x74]; memcpy(e, s.equip, sizeof e); e[0] = 1; e[1] = 7; memset(e + 3, 0, 6); memcpy(e + 0x18, &m, sizeof m);      // as the game's own Mii list does it: no hair, hat or accessories, the clothes stay
    memcpy(p + 0x80, e, sizeof e); char name[48]; NameOf(m, name, sizeof name); SetName(p, name); s.mii = m; s.changed = true; NewPicture(p);
}
static void Back(int i) { if (Ours(i)) { u8* p = Prof(i); memcpy(p + 0x80, s_place[i].equip, 0x74); SetName(p, s_place[i].name); NewPicture(p); } s_place[i].changed = false; }
static bool Wanted() { return s_on && g_ready && s_mode && At<u32>(0x370e270) == 0 && ((s32 (*)(s32))(g_main + 0x1d26390))(-1) == 5; }      // Play Locally, tennis
static int Held(const Mii& m, int not_ = -1) { for (int i = 0; i < kPlaces; i++) if (i != not_ && Ours(i) && !memcmp(&s_place[i].mii, &m, kSame)) return i; return -1; }
static int Chosen(int k) { return s_mode == Choose && s_pick[k].set ? Where(s_list, s_count, s_pick[k].id) : -1; }
static bool Reserved(int place) { for (int k = 0; k < 2; k++) { int c = Chosen(k); if (c >= 0 && Ours(place) && !memcmp(&s_place[place].mii, &s_list[c], kSame)) return true; } return false; }
static int s_noMiis;
// Brings the places in line with the Miis that are there now. What already fits stays, with its face picture. The face pictures are made in the menu only.
static void Fill() {
    static Mii now[kMost]; int n; if (!Fetch(now, n)) n = 0; memcpy(s_list, now, sizeof now); s_count = n; s_noMiis = !n;
    for (int i = 0; i < kPlaces; i++) if (Ours(i)) { int at = Where(s_list, n, s_place[i].mii.id); if (at < 0 || memcmp(&s_list[at], &s_place[i].mii, kSame)) Back(i); } else s_place[i].changed = false;      // deleted or edited
    for (int k = 0; k < 2; k++) {                                        // the chosen ones; the same Mii twice needs two places, one place for two players means "ghost" to the game
        int c = Chosen(k); if (c < 0) continue; int first = k && Chosen(0) == c ? Held(s_list[c]) : -1; if (Held(s_list[c], first) >= 0) continue;
        int to = -1; for (int i = 0; i < kPlaces && to < 0; i++) if (!Ours(i)) to = i; for (int i = kPlaces - 1; i >= 0 && to < 0; i--) if (!Reserved(i)) to = i; if (to >= 0) Put(to, s_list[c]);
    }
    u8 order[kMost]; for (int i = 0; i < n; i++) order[i] = i; for (int i = n - 1; i > 0; i--) { int k = Dice(i + 1); u8 t = order[i]; order[i] = order[k]; order[k] = t; }
    int next = 0; for (int i = 0; i < kPlaces; i++) if (!Ours(i)) { while (next < n && Held(s_list[order[next]]) >= 0) next++; if (next >= n) break; Put(i, s_list[order[next++]]); }
}
static bool AnyOurs() { for (int i = 0; i < kPlaces; i++) if (s_place[i].changed) return true; return false; }
static int AnyPlace(int not_) {                                          // by chance: a Mii with a face picture, any Mii, the game's own character
    for (int round = 0; round < 3; round++) {
        u8 can[kPlaces]; int n = 0; for (int i = 0; i < kPlaces; i++) if (i != not_ && (round == 2 || (Ours(i) && (round || *(void**)(Prof(i) + 0x70)) && (not_ < 0 || !Ours(not_) || memcmp(&s_place[i].mii, &s_place[not_].mii, kSame)))) && (round < 2 || !Ours(i))) can[n++] = i;
        if (n) return can[Dice(n)];
    }
    return not_ ? 0 : 1;
}
static void Choice(int* out) {                                           // the places of the two computer players
    int c[2] = {Chosen(0), Chosen(1)}; out[0] = c[0] >= 0 ? Held(s_list[c[0]]) : -1; out[1] = c[1] >= 0 ? Held(s_list[c[1]], out[0]) : -1;
    if (out[0] < 0) out[0] = AnyPlace(out[1]); if (out[1] < 0) out[1] = AnyPlace(out[0]);
}

// ---------------------------------------------------------------- the game's side
static void (*o_fill)(u8*, u8*, u32, bool), (*o_assign)(u8*), (*o_one)(void*, void*), (*o_profiles)(u8*); static bool s_steer; static int s_turn, s_new, s_two[2]; static volatile bool s_refill;
static void Draw(const char* when) {                                     // picks the two places for a match
    while (!Take()) nn::os::SleepThread({100000}); Fill(); Choice(s_two); Give();
    static int told; if (told < 20) { told++; char t[80]; Line(t, sizeof t) << "CPU Miis: " << when << ", " << s_count << " Miis, places " << s_two[0] << " and "; Log(t, "", s_two[1]); }
}
static void My_FillInfo(u8* mgr, u8* info, u32 station, bool advance) {  // before a match: the data of one new player. The first computer player draws for both. +8 person, below 0 = computer; +0xc character, below 0 = the game takes one by chance
    if (Mgr() && *(s32*)(info + 8) < 0 && *(s32*)(info + 0xc) < 0 && Wanted()) { if (!(s_new & 1)) Draw("new match"); if (s_count) *(s32*)(info + 0xc) = *(s32*)(Prof(s_two[s_new & 1]) + 0x100); s_new++; }
    o_fill(mgr, info, station, advance);
}
static void My_Assign(u8* mgr) {                                         // "play again": the same players stay, every computer player gets another character
    if (!Mgr() || !Wanted()) { o_assign(mgr); return; } Draw("again");
    s_turn = 0; s_steer = s_count > 0; o_assign(mgr); s_steer = false;
}
static void My_One(void* self, void* player) {                           // for each player. The game takes a random place; all of them give the number that was chosen here
    if (!s_steer) { o_one(self, player); return; } u8* used = Mgr() + 0x84e4; s32 number[kPlaces], want = *(s32*)(Prof(s_two[s_turn & 1]) + 0x100);
    for (int i = 0; i < kPlaces; i++) { number[i] = *(s32*)(Prof(i) + 0x100); *(s32*)(Prof(i) + 0x100) = want; } memset(used, 0, kPlaces); o_one(self, player);
    bool cpu = false; for (int i = 0; i < kPlaces; i++) { cpu |= used[i]; *(s32*)(Prof(i) + 0x100) = number[i]; } memset(used, 0, kPlaces); if (cpu) s_turn++;      // a person takes no place
}
static void My_Profiles(u8* mgr) {                                       // once per frame, before the game makes the next face picture
    static u32 frame; frame++; bool any = AnyOurs();
    if ((any || s_mode) && Mgr() == mgr && Take()) {
        if (any && At<u32>(0x370e270) != 0) { for (int i = 0; i < kPlaces; i++) Back(i); }
        else if (s_refill || frame % 30 == 0) {
            if (!Wanted()) { if (any) for (int i = 0; i < kPlaces; i++) Back(i); }
            else { bool fits = false; for (int i = 0; i < kPlaces; i++) fits |= Ours(i); if (s_refill || (!fits && (!s_noMiis || frame % 600 == 0))) Fill(); }
            s_refill = false;
        }
        Give();
    }
    o_profiles(mgr);
}

// ---------------------------------------------------------------- the game's pictures of the Miis
// EquipScreen (*0x36a7590) has a record of 0x70 bytes for each Mii at +0x63e0: the Mii, +0x60 its picture. The object exists in the menu, not in a match, so ELSA
// keeps small copies. One is fetched at a time: Ask (the game's thread) names a texture, gfx.cpp copies it, FaceTake (the drawing thread) makes it small.
enum { Unknown, Missing, Have }; struct FaceOf { u64 key; volatile int state; }; static FaceOf s_face[kMost]; static bool s_live; static volatile bool s_faceNew; static u32 s_ask; static void* s_askTexture; static int s_askAt; static u64 s_askKey;
static u64 KeyOf(const void* mii) { u64 h = 0xcbf29ce484222325; for (int i = 0; i < kSame; i++) h = (h ^ ((const u8*)mii)[i]) * 0x100000001b3; return h; }
static void Ask() {
    u8* screen = At<u8*>(0x36a7590); int n = screen ? *(s32*)(screen + 0x8fa8) : 0; if (n > kMost) n = kMost; s_live = n > 0; if (n <= 0 || __atomic_load_n(&s_ask, __ATOMIC_ACQUIRE)) return;
    static int next; int best = -1; auto rec = [&](int i) { return screen + 0x63e0 + i * 0x70; }; auto ready = [&](int i) { u8* ref = *(u8**)(rec(i) + 0x60); return ref && *(u8**)(ref + 8); };
    for (int k = 0; k < n; k++) { u64 key = KeyOf(rec(k)); if (s_face[k].key != key) { s_face[k].state = Unknown; s_face[k].key = key; } if (s_face[k].state == Unknown && ready(k)) s_face[k].state = Missing; }
    for (int k = 0; k < 2 && best < 0; k++) if (s_pick[k].set) for (int i = 0; i < n; i++) if (s_face[i].state == Missing && !memcmp(rec(i), s_pick[k].id, 16)) { best = i; break; }      // the chosen ones first
    for (int k = 0; k < n && best < 0; k++) if (s_face[(next + k) % n].state == Missing) best = (next + k) % n; if (best < 0 || !ready(best)) return; next = best + 1;
    u8* model = *(u8**)(*(u8**)(rec(best) + 0x60) + 8); s32 id = *(s32*)(model + 0xb70); u8* list = At<u8*>(0x3718f68); if (id == -1 || !list) return;      // the number of the texture in the game's list
    u32 at = id - *(u16*)(list + 0x402); if (at >= *(u32*)(list + 0x390)) return; s_askTexture = *(void**)(*(u8**)(list + 0x398) + at * 0x20 + 0x18); s_askAt = best; s_askKey = s_face[best].key; if (s_askTexture) __atomic_store_n(&s_ask, 1, __ATOMIC_RELEASE);
}
void* FaceTexture() { return __atomic_load_n(&s_ask, __ATOMIC_ACQUIRE) ? s_askTexture : nullptr; }
constexpr u32 kFaceBack = 0xeaf6f6;
void FaceTake(const u32* px, int w, int h) {                             // the picture has a clear background and its colours are already multiplied with that
    int i = s_askAt; if (s_face[i].key == s_askKey) {
        if (!px) s_face[i].state = Have + 1;                             // a size that ELSA does not know: the simple drawing is used
        else {
            bool made = true; u16* o = FaceRoom(i / kFaces, made); if (made) for (int k = i / kFaces * kFaces; k < (i / kFaces + 1) * kFaces && k < kMost; k++) if (s_face[k].state == Have) s_face[k].state = Missing;      // another page had used the memory
            o += i % kFaces * kFace * kFace; const int back[3] = {kFaceBack >> 16, kFaceBack >> 8 & 255, kFaceBack & 255};
            for (int y = 0; y < kFace; y++) for (int x = 0; x < kFace; x++) {
                int x0 = x * w / kFace, x1 = (x + 1) * w / kFace, y0 = y * h / kFace, y1 = (y + 1) * h / kFace, sum[4] = {}, n = (x1 - x0) * (y1 - y0);
                for (int v = y0; v < y1; v++) for (int u = x0; u < x1; u++) { u32 c = px[v * w + u]; for (int k = 0; k < 4; k++) sum[k] += c >> 8 * k & 255; }
                int c[3]; for (int k = 0; k < 3; k++) { c[k] = (sum[k] + back[k] * (255 * n - sum[3]) / 255) / n; if (c[k] > 255) c[k] = 255; } o[y * kFace + x] = (u16)(c[0] >> 3 << 11 | c[1] >> 2 << 5 | c[2] >> 3);
            }
            s_face[i].state = Have;
        }
    }
    s_faceNew = true; __atomic_store_n(&s_ask, 0, __ATOMIC_RELEASE);
}
bool CpuFresh() {                                                        // every frame of the page: is there a new picture? Pictures whose memory another page has used are fetched again
    for (int b = 0; b < kMost / kFaces; b++) { bool made = false; if (!FaceRoom(b, made)) for (int k = b * kFaces; k < (b + 1) * kFaces; k++) if (s_face[k].state == Have) { s_face[k].state = Missing; s_faceNew = true; } }
    bool f = s_faceNew; s_faceNew = false; return f;
}
static const u16* FaceOfMii(const Mii& m, bool& soon) {
    soon = false; u64 key = KeyOf(&m); for (int i = 0; i < kMost; i++) if (s_face[i].key == key && s_face[i].state) {
        if (s_face[i].state == Have) { bool made = false; if (u16* p = FaceRoom(i / kFaces, made)) return p + i % kFaces * kFace * kFace; s_face[i].state = Missing; } soon = s_face[i].state == Missing && s_live; return nullptr; }
    return nullptr;
}

// ---------------------------------------------------------------- Match Settings: the button Y
static int s_want, s_wait; static bool s_shown; static volatile int s_sound; static void (*o_open)(u8*), (*o_update)(u8*, f32);
template <class T> static T Virtual(void* o, u32 slot) { return (T)(*(void***)o)[slot / 8]; }
static void Sound(u8* page, const char* suffix) { u8* g = *(u8**)(page + 0x1f0); if (u8* b = g ? *(u8**)(g + 0x38) : nullptr) Virtual<void (*)(void*, void*, const char*)>(page, 0x288)(page, b, suffix); }
static void My_Open(u8* page) { o_open(page); s_want = s_new = 0; ChipHide(1); }
static void My_Update(u8* page, f32 dt) {
    u32 layout = *(u32*)(page + 0x1b4); if (!g_ready || !s_on || layout < 3 || layout > 5 || At<u32>(0x370e270) != 0) { o_update(page, dt); return; }
    if (!MenuVisible() || s_shown) Ask();                                // other pages of ELSA use the same memory
    if (int s = s_sound) { s_sound = 0; Sound(page, s == 1 ? "_on" : "_decide"); }
    if (s_want) {                                                        // black screen, the page opens behind it, and the other way round
        if (!s_shown) { if (Covered() || ++s_wait > 90) { s_shown = true; MenuOpen(4); } }
        else if (!MenuVisible()) { s_shown = false; s_want = 0; UncoverScreen(); ((void (*)(void*, bool))(g_main + 0x1b38884))(page, true); }
        return;
    }
    u32** in = At<u32**>(0x36f2248); u32* pad = in ? in[0] : nullptr; auto open = [&] { return page[0x16e] == 2 && (s8)page[0x16d] >= 0 && !CourtsBusy() && !g_covered; };
    if (open() && pad && pad[2] & 0x10 && !(pad[2] & 3)) { s_want = 1; s_wait = 0; s_shown = false; ChipHide(0); ChipHide(1); CourtsPause(); CoverScreen(); Sound(page, "_decide"); return; }      // the menu's own bits: 1 A, 2 B, 8 X, 0x10 Y
    o_update(page, dt); static const char* const kShort[] = {"CPU Miis: Normal", "CPU Miis: Random", "CPU Miis: Chosen"}; if (open()) ChipShow(1, kShort[s_mode], s_mode); else ChipHide(1);
}

// ---------------------------------------------------------------- the page
static int s_row, s_col, s_cell, s_top; static bool s_grid, s_all; static Mii s_see[kMost]; static int s_seen;      // its own copy of the list; s_col: which player
constexpr int kAcross = 7, kDown = 3;
void CpuOpen() { s_row = s_col = 0; s_grid = false; s_all = true; Fetch(s_see, s_seen); }
static int Shown(int k) { return s_pick[k].set ? Where(s_see, s_seen, s_pick[k].id) : -1; }
bool CpuInput(u64 fresh) {                                              // true: close the page. Every change counts at once
    if (s_grid) {
        int n = s_seen + 1; if (fresh & 2) { s_grid = false; s_sound = 2; return false; }
        if (fresh & 1) { Pick& p = s_pick[s_col]; p = {}; if (s_cell) { p.set = true; memcpy(p.id, s_see[s_cell - 1].id, 16); } s_grid = false; s_sound = 2; s_refill = true; SaveStateSoon(); return false; }
        int was = s_cell; if (fresh & 0x1000 && s_cell) s_cell--; else if (fresh & 0x4000 && s_cell + 1 < n) s_cell++; else if (fresh & 0x2000 && s_cell >= kAcross) s_cell -= kAcross; else if (fresh & 0x8000 && s_cell / kAcross < (n - 1) / kAcross) s_cell = s_cell + kAcross < n ? s_cell + kAcross : n - 1;
        if (was != s_cell) s_sound = 1; int row = s_cell / kAcross; if (row < s_top) s_top = row; if (row >= s_top + kDown) s_top = row - kDown + 1; return false;
    }
    if (fresh & 2 || (fresh & 1 && !s_row)) { s_sound = 2; return true; } bool cards = s_mode == Choose && s_seen;
    if (fresh & 1) { int c = Shown(s_col); s_cell = c + 1; s_top = s_cell / kAcross; int last = s_seen / kAcross - kDown + 1; if (s_top > last) s_top = last > 0 ? last : 0; s_grid = true; s_sound = 2; return false; }
    int row = s_row, col = s_col, mode = s_mode; if (fresh & 0x8000 && cards) s_row = 1; else if (fresh & 0x2000) s_row = 0;
    if (s_row != row) {} else if (s_row) { if (fresh & 0x1000) s_col = 0; else if (fresh & 0x4000) s_col = 1; }
    else if (fresh & 0x1000 && s_mode) s_mode--; else if (fresh & 0x4000 && s_mode < Choose) s_mode++;
    if (mode != s_mode) { s_refill = true; SaveStateSoon(); } if (row != s_row || col != s_col || mode != s_mode) s_sound = 1; return false;
}
// Only when the game has no picture, for example for a Mii that was changed while the game runs: a small drawing from the Mii's own colours and main parts.
static constexpr u32 kSkin[] = {0xffd3ad, 0xffb66b, 0xde7942, 0xffaa8c, 0xad5129, 0x632c18, 0xffbe8a, 0xe7a27d, 0x7c3c2e, 0x3f1f17}, kShirt[] = {0xd21e14, 0xff6e19, 0xffd820, 0x78d220, 0x007830, 0x0a48b4, 0x3caade, 0xf55a7d, 0x7328ad, 0x483818, 0xe0e0e0, 0x181814},
    kHair[] = {0x1e1a18, 0x402010, 0x5c180a, 0x7c3a14, 0x787880, 0x4e3e10, 0x885818, 0xd0a04a};
static u32 Common(u8 c) { if (c < 8) return Rgb(kHair[c]); if (c > 99) return Rgb(kHair[0]); const f32* v = &At<f32>(0x2eebc90 + c * 0x64 + 44); u32 o = 0; for (int i = 0; i < 3; i++) { f32 x = v[i] * 190; o |= (x < 0 ? 0 : x > 255 ? 255 : (u32)x) << 8 * i; } return o | 0xff000000; }      // the library's 100 colours
static void Oval(f32 x, f32 y, f32 rx, f32 ry, u32 c, f32 cx, f32 cy, f32 r, f32 above = 1e9f) {      // only inside the round frame cx, cy, r and above a line
    for (int j = (int)(y - ry - 1); j <= y + ry + 1; j++) for (int i = (int)(x - rx - 1); i <= x + rx + 1; i++) {
        f32 px = i + .5f, py = j + .5f, dx = (px - x) / rx, dy = (py - y) / ry, a = (1 - Root(dx * dx + dy * dy)) * (rx < ry ? rx : ry) + .5f, b = r + .5f - Root((px - cx) * (px - cx) + (py - cy) * (py - cy)); if (b < a) a = b; if (above - py + .5f < a) a = above - py + .5f;
        if (a > 0) Dot(i, j, c, a >= 1 ? 255 : (u32)(a * 255)); }
}
static void Face(f32 x, f32 y, f32 r, const Mii* m) {
    Round(x - r - 3, y - r - 3, 2 * r + 6, 2 * r + 6, r + 3, m ? kTeal : Rgb(0x9fb0b5)); Round(x - r, y - r, 2 * r, 2 * r, r, m ? Rgb(0xeaf6f6) : Rgb(0xe3ecee));
    if (!m) { Centre(r > 50 ? X42 : B28, (int)x, (int)(y + (r > 50 ? 16 : 11)), Rgb(0x5f7885), "?", 100); return; }
    bool soon; if (const u16* p = FaceOfMii(*m, soon)) {
        f32 step = kFace / (2 * r); for (int j = (int)(y - r); j < y + r; j++) for (int i = (int)(x - r); i < x + r; i++) {
            f32 dx = i + .5f - x, dy = j + .5f - y, a = r + .5f - Root(dx * dx + dy * dy); if (a <= 0) continue; f32 u = (dx + r) * step - .5f, v = (dy + r) * step - .5f; if (u < 0) u = 0; if (v < 0) v = 0; int iu = (int)u, iv = (int)v; if (iu > kFace - 2) iu = kFace - 2; if (iv > kFace - 2) iv = kFace - 2;
            int fu = (int)((u - iu) * 32), fv = (int)((v - iv) * 32); const u16* q = p + iv * kFace + iu; auto mix = [&](int shift, int mask, int bits) { auto at = [&](int k) { return q[k] >> shift & mask; }; int s = (at(0) * (32 - fu) + at(1) * fu) * (32 - fv) + (at(kFace) * (32 - fu) + at(kFace + 1) * fu) * fv; return (u32)(s * 255 / (((1 << bits) - 1) * 1024)); };
            Dot(i, j, mix(11, 31, 5) | mix(5, 63, 6) << 8 | mix(0, 31, 5) << 16 | 0xff000000, a >= 1 ? 255 : (u32)(a * 255)); }
        return;
    }
    if (soon) return; const u8* b = (const u8*)m; auto lim = [](int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }; f32 k = r / 50; u32 skin = Rgb(kSkin[b[0x2e] < 10 ? b[0x2e] : 0]), hair = Common(b[0x32]), dark = Blend(skin, Rgb(0x000000), .16f); bool girl = b[0x28] == 1, bald = b[0x31] == 30;
    if (girl && !bald) { Oval(x, y + 4 * k, 35 * k, 40 * k, hair, x, y, r); }
    Oval(x, y + 53 * k, 33 * k, 24 * k, Rgb(kShirt[b[0x27] < 12 ? b[0x27] : 0]), x, y, r); Oval(x, y + 28 * k, 9 * k, 11 * k, dark, x, y, r);
    if (!bald) Oval(x, y - 8 * k, 32 * k, 31 * k, hair, x, y, r); Oval(x - 28 * k, y + 3 * k, 5 * k, 7 * k, skin, x, y, r); Oval(x + 28 * k, y + 3 * k, 5 * k, 7 * k, skin, x, y, r); Oval(x, y, 28 * k, 32 * k, skin, x, y, r);
    if (!bald) Oval(x, y - 17 * k, 28.5f * k, 21 * k, hair, x, y, r, y - (girl ? 13 : 15) * k);
    f32 gap = (6 + lim(b[0x39], 0, 12) * 2.2f) * k, ey = y + (lim(b[0x3a], 0, 18) - 12) * 1.7f * k, es = (2.6f + lim(b[0x36], 0, 7) * .32f) * k; u32 iris = Common(b[0x35]);
    for (int s = -1; s <= 1; s += 2) { Oval(x + s * gap, ey, es * 1.25f, es * 1.4f, kWhite, x, y, r); Oval(x + s * gap, ey, es * .85f, es * 1.15f, Blend(iris, Rgb(0x101010), .35f), x, y, r); f32 by = ey - (7 + lim(10 - b[0x41], -4, 5) * .8f) * k; Stroke(x + s * (gap - 4 * k), by, x + s * (gap + 5 * k), by - k, 1.1f * k, Common(b[0x3c])); }
    if (u8 g = b[0x4f]) { (void)g; u32 c = Rgb(0x2a2a2e); for (int s = -1; s <= 1; s += 2) { f32 gx = x + s * gap; for (int i = 0; i < 12; i++) { static const f32 co[] = {1, .866f, .5f, 0, -.5f, -.866f, -1, -.866f, -.5f, 0, .5f, .866f, 1}, si[] = {0, .5f, .866f, 1, .866f, .5f, 0, -.5f, -.866f, -1, -.866f, -.5f, 0}; Stroke(gx + co[i] * 8.5f * k, ey + si[i] * 7 * k, gx + co[i + 1] * 8.5f * k, ey + si[i + 1] * 7 * k, .8f * k, c); } } Stroke(x - gap + 8.5f * k, ey, x + gap - 8.5f * k, ey, .8f * k, c); }
    Stroke(x - 1.5f * k, y + 8 * k, x + 1.5f * k, y + 8 * k, 1.3f * k, dark); f32 my = y + (12 + (lim(b[0x49], 0, 18) - 13) * 1.2f + 5) * k, mw = (4 + lim(b[0x47], 0, 8) * .7f) * k; u32 lip = Blend(skin, Rgb(0x8c1c1c), .6f); Stroke(x - mw, my - k, x, my + k, 1.1f * k, lip); Stroke(x, my + k, x + mw, my - k, 1.1f * k, lip);
    if (b[0x4c]) Stroke(x - 6 * k, my - 5 * k, x + 6 * k, my - 5 * k, 1.8f * k, Common(b[0x4a])); if (b[0x4b]) Oval(x, my + 11 * k, 7 * k, 4 * k, Common(b[0x4a]), x, y, r);
}
static void Label(int i, char* out, int room) {                          // ELSA's letters end at 255, so a name in other letters gets a number
    if (i < 0) { Copy(out, "Random Mii", room); return; } const Mii& m = s_see[i]; bool plain = m.name[0]; for (int k = 0; k < 10 && m.name[k]; k++) plain &= m.name[k] >= 32 && m.name[k] < 256; if (plain) NameOf(m, out, room); else Line(out, room) << "Mii " << i + 1;
}
static void Grid() {
    char t[64]; const u32 ink = Rgb(0x0d3b52); Line(t, sizeof t) << "Choose opponent " << s_col + 1; Print(B28, 120, 200, kTeal, t); int n = s_seen + 1, rows = (n + kAcross - 1) / kAcross; const int w = 146, h = 126, x0 = 129, y0 = 222;
    for (int r = 0; r < kDown; r++) for (int c = 0; c < kAcross; c++) {
        int i = (s_top + r) * kAcross + c; if (i >= n) break; int x = x0 + c * w, y = y0 + r * h; bool here = i == s_cell; if (here) { Round(x + 1, y - 1, w - 2, h - 2, 18, kTeal); Round(x + 5, y + 3, w - 10, h - 10, 14, kWhite); }
        Face(x + w / 2.f, y + 49, 41, i ? &s_see[i - 1] : nullptr); Label(i - 1, t, sizeof t); Centre(R20, x + w / 2, y + 110, here ? kTeal : ink, t, w - 16);
    }
    if (rows > kDown) { f32 track = 366, part = track * kDown / rows; Round(1170, 226, 8, track, 4, Alpha(kNavy, 50)); Round(1170, 226 + (track - part) * s_top / (rows - kDown), 8, part, 4, kTeal); }
}
void CpuDraw() {
    const u32 ink = Rgb(0x0d3b52); static bool pick; bool now = s_grid || s_row; if (s_all || pick != now) { s_all = false; pick = now; Backdrop(); Shade(0, 153, 150, 0); Title(640, 88, "CPU Miis"); Shade(640, 720, 0, 192); int right = Hint(1250, 1, now ? "Choose" : "OK"); right = Hint(right, 2, "Back"); Hint(right, 0, "Select"); }
    Round(73, 150, 1133, 470, 28, kWhite); Round(77, 154, 1125, 462, 25, Rgb(0xe0edee)); if (s_grid) { Grid(); return; }
    int y = 170; bool here = !s_row; if (here) { Fill(107, y, 1066, 76, Rgb(0xf4f9f9)); Fill(107, y + 76, 1066, 4, kTeal); Chevron(103, y + 38, 1, false); } else Fill(107, y + 77, 1066, 1, Rgb(0xa9b9bd));
    Print(B28, 140, y + 48, ink, "Opponents", 300); int x0 = 480, cw = 640 / 3; Round(x0, y + 10, 640, 56, 28, Rgb(0xc3d9d9));
    for (int k = 0; k < 3; k++) { bool on = k == s_mode; if (on) { Round(x0 + k * cw - 2, y + 8, cw + 4, 60, 30, kWhite); Round(x0 + k * cw + 2, y + 12, cw - 4, 52, 26, kTeal); } Centre(B23, x0 + k * cw + cw / 2, y + 46, on ? kWhite : ink, kMode[k], cw - 24); }
    if (here) { if (s_mode) Chevron(x0 - 26, y + 38, .6f, true); if (s_mode < Choose) Chevron(x0 + 666, y + 38, .6f, false); }
    Round(107, 272, 1066, 326, 22, kWhite); char t[80];
    if (!s_seen) { Centre(B28, 640, 420, ink, "There are no Miis on this console", 1000); Centre(R20, 640, 458, kInk, s_mode ? "The game's own characters play until you make some in the System Settings." : "Make some in the System Settings to see them here.", 1000); return; }
    if (s_mode == Choose) {
        for (int k = 0; k < 2; k++) { int x = 132 + k * 516, c = Shown(k); bool at = s_row && s_col == k; if (at) Round(x - 5, 287, 510, 298, 25, kTeal); Round(x, 292, 500, 288, 20, at ? Rgb(0xf4fbfb) : Rgb(0xe6f0f1)); Line(t, sizeof t) << "Opponent " << k + 1; Centre(B23, x + 250, 326, kTeal, t, 460);
            Face(x + 250, 418, 74, c < 0 ? nullptr : &s_see[c]); Label(c, t, sizeof t); Centre(B28, x + 250, 534, ink, t, 460); if (c < 0 && s_pick[k].set) Centre(R17, x + 250, 562, kGrey, "The Mii you chose is not on this console any more.", 470); }
        return;
    }
    Centre(B28, 640, 326, ink, s_mode ? "Two of your Miis, new ones for every match" : "The game picks its own characters", 1000); int n = s_seen < 7 ? s_seen : 7;
    if (s_mode && s_seen == 1) Centre(R20, 640, 360, kInk, "There is only one Mii, so the other opponent is one of the game's characters.", 1000);
    if (s_mode) for (int i = 0; i < n; i++) { int x = 640 + (i * 2 - n + 1) * 72; Face(x, 450, 60, &s_see[i]); Label(i, t, sizeof t); Centre(R20, x, 538, ink, t, 136); }
    if (s_mode && s_seen > n) { Line(t, sizeof t) << "and " << s_seen - n << " more"; Centre(R20, 640, 572, kGrey, t, 400); } if (!s_mode) Centre(R20, 640, 366, kInk, "Go right for random Miis of this console, or to choose who plays.", 1000);
}

// ---------------------------------------------------------------- start and state.ini: "cpu = choose <number of a Mii or -> <the other one>"
void CpuState(const char* v) {
    s_mode = Starts(v, "random") ? Random : Starts(v, "choose") ? Choose : Normal; auto hex = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
    for (auto& p : s_pick) { p = {}; while (*v && *v != ' ') v++; while (*v == ' ') v++; Pick q = {true, {}}; for (int i = 0; i < 32 && q.set; i++) { int h = hex(v[i]); if (h < 0) q.set = false; else q.id[i / 2] |= h << (i & 1 ? 0 : 4); } if (q.set) p = q; }
}
void CpuStateLine(Line& l) {
    if (!s_mode && !s_pick[0].set && !s_pick[1].set) return; l << "cpu = " << (s_mode == Random ? "random" : s_mode ? "choose" : "normal");
    for (auto& p : s_pick) { char t[33]; for (int i = 0; i < 32; i++) t[i] = "0123456789abcdef"[p.id[i / 2] >> (i & 1 ? 0 : 4) & 15]; t[32] = 0; l << " " << (p.set ? t : "-"); } l << "\n";
}
void LoadCpus() { for (int i = 0; i < g_modCount; i++) s_on |= g_mods[i].active && g_mods[i].type == CpuMiis; if (s_on) Log("CPU Miis: ", kMode[s_mode]); }
void HookCpus() {                                                        // after HookCourts: both use the page Match Settings
    auto swap = [](u32 at, auto& old, auto now) { old = At<decltype(now)>(at); At<decltype(now)>(at) = now; };
    swap(0x3580460, o_open, My_Open); swap(0x35805b8, o_update, My_Update); swap(0x3542d60, o_fill, My_FillInfo); swap(0x3542d78, o_assign, My_Assign); swap(0x34e9ce8, o_one, My_One); swap(0x34f7d60, o_profiles, My_Profiles);
}
