// HTTPS through the game's SDK. The network is only used while the Store tab is open, and is given back before the menu closes.
#include "elsa.hpp"
struct Host { char* name; char** aliases; int type, length; char** list; };
struct Address { u8 len, family; u16 port; u8 ip[4]; u8 zero[8]; };
struct sockaddr;
extern "C" { Host* nnsocketGetHostByName(const char*); }
namespace nn::nifm { Result Initialize(); void SubmitNetworkRequestAndWait(); bool IsNetworkAvailable(); void CancelNetworkRequest(); }
namespace nn::socket { bool IsInitialized(); Result Initialize(void*, size_t, size_t, int); Result Finalize(); int Socket(int, int, int); int Connect(int, const sockaddr*, u32); int Close(int); int SetSockOpt(int, int, int, const void*, u32); }
namespace nn::ssl {
Result Initialize(); Result Finalize();
class Context { u64 b[8]; public: enum SslVersion { Auto = 1 }; Context(); ~Context(); Result Create(SslVersion); Result Destroy(); };
class Connection { u64 b[16]; public: Connection(); ~Connection(); Result Create(Context*); Result Destroy(); Result SetSocketDescriptor(int); Result SetHostName(const char*, u32); Result DoHandshake(); int Read(char*, u32); int Write(const char*, u32); };
}
#define HOST "raw.githubusercontent.com"
alignas(0x1000) u8 g_netPool[0x600000]; alignas(16) static u8 s_ctx[sizeof(nn::ssl::Context)], s_con[sizeof(nn::ssl::Connection)];
static bool s_up, s_linked; static char s_in[0x4000]; static int s_have, s_from;
inline void* operator new(size_t, void* p) noexcept { return p; }
static nn::ssl::Context& Ctx() { return *(nn::ssl::Context*)s_ctx; } static nn::ssl::Connection& Con() { return *(nn::ssl::Connection*)s_con; }
static void Unlink() { if (s_linked) { Con().Destroy(); Con().~Connection(); s_linked = false; } s_have = s_from = 0; }
bool NetOpen() {
    if (s_up) return true;
    if (nn::socket::IsInitialized()) { Log("the game is using the network already"); return false; }
    Result r = nn::nifm::Initialize(); if (r) { Log("nifm", "", r); return false; }
    nn::nifm::SubmitNetworkRequestAndWait(); if (!nn::nifm::IsNetworkAvailable()) { nn::nifm::CancelNetworkRequest(); Log("no internet connection"); return false; }
    if ((r = nn::socket::Initialize(g_netPool, sizeof g_netPool, 0x20000, 4))) { Log("socket", "", r); nn::nifm::CancelNetworkRequest(); return false; }
    r = nn::ssl::Initialize(); new (s_ctx) nn::ssl::Context; if (!r) r = Ctx().Create(nn::ssl::Context::Auto);
    if (r) { Log("ssl", "", r); nn::socket::Finalize(); nn::nifm::CancelNetworkRequest(); return false; }
    s_up = true; return true;
}
void NetClose() { if (!s_up) return; Unlink(); Ctx().Destroy(); Ctx().~Context(); nn::ssl::Finalize(); nn::socket::Finalize(); nn::nifm::CancelNetworkRequest(); s_up = false; }
static bool LinkUp() {
    if (s_linked) return true;
    Host* h = nnsocketGetHostByName(HOST); if (!h || h->length != 4 || !h->list[0]) { Log("address of " HOST " not found"); return false; }
    int s = nn::socket::Socket(2, 1, 6); if (s < 0) { Log("no socket"); return false; }
    struct { s64 sec, us; } wait = {15, 0}; nn::socket::SetSockOpt(s, 0xffff, 0x1005, &wait, sizeof wait); nn::socket::SetSockOpt(s, 0xffff, 0x1006, &wait, sizeof wait);
    Address a = {16, 2, (443 & 255) << 8 | 443 >> 8, {}, {}}; memcpy(a.ip, h->list[0], 4);
    if (nn::socket::Connect(s, (const sockaddr*)&a, sizeof a) < 0) { nn::socket::Close(s); Log("could not connect to " HOST); return false; }
    new (s_con) nn::ssl::Connection; Result r = Con().Create(&Ctx()); if (r) { Con().~Connection(); nn::socket::Close(s); Log("ssl connection", "", r); return false; }
    if ((r = Con().SetSocketDescriptor(s))) { Con().Destroy(); Con().~Connection(); nn::socket::Close(s); Log("ssl socket", "", r); return false; }
    s_linked = true;                                                    // from here on the connection owns the socket
    if (!(r = Con().SetHostName(HOST, sizeof HOST - 1))) r = Con().DoHandshake();      // the console checks the certificate and the name
    if (r) { Log("secure connection refused", "", r); Unlink(); return false; }
    return true;
}
static int Fill() { if (s_from == s_have) { s_from = 0; s_have = Con().Read(s_in, sizeof s_in); if (s_have < 0) s_have = 0; } return s_have - s_from; }
static int Header(char* t, int n) { int k = 0; for (;;) { if (Fill() <= 0) return -1; char c = s_in[s_from++]; if (c == '\n') { t[k] = 0; return k; } if (c != '\r' && k + 1 < n) t[k++] = c; } }
static bool Same(const char* a, const char* b) { while (*b) { char c = *a++; if (c >= 'A' && c <= 'Z') c += 32; if (c != *b++) return false; } return true; }
// Gets one file of the mod repository (or, with a "/" in front, of the repository of ELSA) and hands it to sink in pieces. Returns its size, or -1.
long NetGet(const char* path, bool (*sink)(const void*, long), long most) {
    for (int attempt = 0; attempt < 2; attempt++) {
        bool old = s_linked; if (!LinkUp()) return -1;
        char t[600]; Line l(t, sizeof t); l << "GET /JediSolar1/" << (*path == '/' ? "elsa-modloader/main" : "switch-sports-mods/main/") << path << " HTTP/1.1\r\nHost: " HOST "\r\nUser-Agent: ELSA/" ELSA_VERSION "\r\nAccept: */*\r\n\r\n";
        int n = l.p - t; if (Con().Write(t, n) != n || Header(t, sizeof t) < 0) { Unlink(); if (old) continue; Log("no answer for ", path); return -1; }      // the server closed a kept connection: once more
        int status = Num(t + 9); long size = -1; bool close = false;
        for (;;) { int k = Header(t, sizeof t); if (k < 0) { Unlink(); return -1; } if (!k) break; if (Same(t, "content-length:")) { char* v = t + 15; while (*v == ' ') v++; size = Num(v); } if (Same(t, "connection: close")) close = true; }
        if (status != 200 || size < 0 || size > most) { Unlink(); Log("download refused: ", path, status); return -1; }
        long left = size; while (left) { int have = Fill(); if (have <= 0) { Unlink(); Log("download stopped: ", path); return -1; } if (have > left) have = left; if (!sink(s_in + s_from, have)) { Unlink(); return -1; } s_from += have; left -= have; }
        if (close) Unlink(); return size;
    }
    return -1;
}
