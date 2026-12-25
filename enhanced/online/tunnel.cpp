// The game's packets to other players, when fc4_online.ini names a server: paths.cpp finds the way to them, directly
// between the routers or through the server. The game sees one address for each player that never changes, its own
// included, and does nothing about the network itself.
#include "online/online.h"
#include "online/paths.h"
#include "runtime/enhanced.h"

using namespace fc4online;

// --- P0094: with a punch client, Storm asks Ubisoft's punch server for the way to another player and sends nothing before
// the answer. Without one a link starts at once (Link::OnUpdateStateResolving, 1822020E0), which the game's own -host and
// -client do. It is called once, by CEngine::NetworkStartup, which then gives Storm what is at +20. Null is "none".
FC4_ORIGINAL(void, OriginalInitPunchClient, "?InitPunchClient@CStormCore@@QEAAXXZ", void* self);
void InitPunchClient(void* self) __asm__("?InitPunchClient@CStormCore@@QEAAXXZ");
void InitPunchClient(void* self) {
    if (Online())
        *(void**)((char*)self + 0x20) = nullptr;
    else
        OriginalInitPunchClient(self);
}

struct in_sockaddr {  // sockaddr_in
    u16 family;
    u16 port;     // both in network byte order
    u32 address;
    char zero[8];
};
struct addrinfo {
    int flags, family, socktype, protocol;
    uint64 addrlen;
    char* canonname;
    in_sockaddr* addr;
    addrinfo* next;
};
struct SRWLOCK {
    void* p;
};
extern "C" {
__declspec(dllimport) uint64 socket(int family, int type, int protocol);
__declspec(dllimport) int connect(uint64 s, const in_sockaddr* name, int size);
__declspec(dllimport) int getsockname(uint64 s, in_sockaddr* name, int* size);
__declspec(dllimport) int closesocket(uint64 s);
__declspec(dllimport) int sendto(uint64 s, const void* data, int size, int flags, const in_sockaddr* to, int toSize);
__declspec(dllimport) int recvfrom(uint64 s, void* data, int size, int flags, in_sockaddr* from, int* fromSize);
__declspec(dllimport) int WSAGetLastError();
__declspec(dllimport) int getaddrinfo(const char* node, const char* service, const addrinfo* hints, addrinfo** result);
__declspec(dllimport) void freeaddrinfo(addrinfo* list);
__declspec(dllimport) unsigned char SystemFunction036(void* out, unsigned long size);  // RtlGenRandom
__declspec(dllimport) uint64 GetTickCount64();
__declspec(dllimport) void AcquireSRWLockExclusive(SRWLOCK*);
__declspec(dllimport) void ReleaseSRWLockExclusive(SRWLOCK*);
__declspec(dllimport) void* CreateThread(void*, uint64, unsigned long (*)(void*), void*, unsigned long, unsigned long*);
__declspec(dllimport) int CloseHandle(void*);
__declspec(dllimport) void Sleep(unsigned long);
}
const int kInet = 2, kDatagram = 2;

static u16 Swap(u16 v) { return (u16)(v << 8 | v >> 8); }
static u32 Swap(u32 v) { return __builtin_bswap32(v); }
static in_sockaddr ToSockaddr(Endpoint e) { return {(u16)kInet, Swap(e.port), Swap(e.address), {}}; }
static Endpoint ToEndpoint(const in_sockaddr& a) { return {Swap(a.address), Swap(a.port)}; }

static SRWLOCK g_lock;  // for everything below; the game sends and receives on more than one thread
static Paths g_paths;
static void* g_mainSocket;  // the storm::Socket of all games' packets
static uint64 g_socket;
static u16 g_port;
static bool g_started, g_running, g_resolving;
static u32 g_resolved;  // when

struct Lock {
    Lock() { AcquireSRWLockExclusive(&g_lock); }
    ~Lock() { ReleaseSRWLockExclusive(&g_lock); }
};

static u32 Now() { return (u32)GetTickCount64(); }

static void SendRaw(void*, Endpoint to, const void* data, int size) {
    in_sockaddr address = ToSockaddr(to);
    sendto(g_socket, data, size, 0, &address, sizeof(address));  // what isn't sent is as good as lost on the way
}

// This process's own address: made once, because the game keeps it.
static void Start() {
    if (g_started)
        return;
    struct {
        u64 secret;
        u32 address;
    } random = {};
    SystemFunction036(&random, sizeof(random));
    u32 own = kGameAddresses | (random.address & 0x0FFFFFFF);
    if (!(own & 0xFF) || (own & 0xFF) == 0xFF)  // these look like a network's and a broadcast address
        own ^= 0x55;
    g_paths.Start(own, random.secret, SendRaw, nullptr);
    g_started = true;
}

// The address this machine uses towards the server, for players in the same network. Connecting a UDP socket picks it,
// and sends nothing.
static u32 AddressTowards(Endpoint server) {
    in_sockaddr to = ToSockaddr(server), own = {};
    uint64 s = socket(kInet, kDatagram, 0);
    if (s == ~0ull)
        return 0;
    int size = sizeof(own);
    bool known = connect(s, &to, sizeof(to)) == 0 && getsockname(s, &own, &size) == 0;
    closesocket(s);
    return known ? Swap(own.address) : 0;
}

// On a thread of its own, because a name can take many seconds.
static unsigned long Resolve(void*) {
    const OnlineSettings* online = Online();
    addrinfo hints = {0, kInet, kDatagram, 0, 0, nullptr, nullptr, nullptr}, *found = nullptr;
    Endpoint server = {0, 0};
    if (getaddrinfo(online->address, nullptr, &hints, &found) == 0 && found) {
        server = {Swap(found->addr->address), online->port};
        freeaddrinfo(found);
    }
    u32 own = server.address ? AddressTowards(server) : 0;
    Lock lock;
    if (server.address) {
        g_paths.SetLocal({own, g_port});
        g_paths.SetServer(server);
    }
    g_resolved = Now();
    g_resolving = false;
    return 0;
}

// Also asked again when the server is silent: a server at home gets a new address now and then.
static void KeepServer(u32 now) {
    const u32 kSilent = 30000;
    if (g_resolving || (g_resolved && (now - g_resolved < kSilent || g_paths.Silence(now) < kSilent)))
        return;
    g_resolving = true;
    if (void* thread = CreateThread(nullptr, 0, Resolve, nullptr, 0, nullptr))
        CloseHandle(thread);
    else
        g_resolving = false;
}

static void Tick() {
    Lock lock;
    u32 now = Now(), peer;
    bool direct;
    KeepServer(now);
    g_paths.Tick(now);
    while (g_paths.News(now, &peer, &direct))
        EnhancedLog(direct ? "online: a direct way to player" : "online: through the server to player", peer);
}

// A thread of its own, so that the routers stay open and other games get their answers while this one loads a level. The
// game doesn't call ReceiveFrom regularly either: it looks first whether something is there.
static unsigned long KeepWays(void*) {
    for (;;) {
        Tick();
        Sleep(50);
    }
}

// --- P0096: the socket that all games' packets go through is made here.
FC4_ORIGINAL(void*, OriginalMainSocketInit,
             "?Init@CMainSocket@echo@storm@@QEAA?AVEResult@3@PEAVCoreImpl@3@PEAVEchoImplInitParams@23@PEAVEchoImplStartupParams@23@PEAVSocketStats@3@@Z",
             void* self, void* result, void* core, void* init, void* startup, void* stats);
void* MainSocketInit(void* self, void* result, void* core, void* init, void* startup, void* stats) __asm__(
    "?Init@CMainSocket@echo@storm@@QEAA?AVEResult@3@PEAVCoreImpl@3@PEAVEchoImplInitParams@23@PEAVEchoImplStartupParams@23@PEAVSocketStats@3@@Z");
void* MainSocketInit(void* self, void* result, void* core, void* init, void* startup, void* stats) {
    OriginalMainSocketInit(self, result, core, init, startup, stats);
    if (!Online() || *(int*)result != 1)
        return result;
    Lock lock;
    Start();
    g_mainSocket = *(void**)self;
    g_socket = (uint64)*(int*)((char*)g_mainSocket + 8);
    in_sockaddr bound = {};
    int size = sizeof(bound);
    if (getsockname(g_socket, &bound, &size) == 0)
        g_port = Swap(bound.port);
    g_resolved = 0;  // the way to the server has to be told the new socket
    if (!g_running)
        if (void* thread = CreateThread(nullptr, 0, KeepWays, nullptr, 0, nullptr)) {
            CloseHandle(thread);
            g_running = true;
        }
    EnhancedLog("online: this game's address", g_paths.Own());
    return result;
}

// --- P0096, sending. The socket address is at +0C of the parameter, which is a storm::IPAddress.
FC4_ORIGINAL(int, OriginalSendTo, "?SendTo@Socket@storm@@UEAAHAEBVSendParam@12@PEADK@Z", void* self, const char* to,
             char* data, unsigned long size);
int SocketSendTo(void* self, const char* to, char* data, unsigned long size)
    __asm__("?SendTo@Socket@storm@@UEAAHAEBVSendParam@12@PEADK@Z");
int SocketSendTo(void* self, const char* to, char* data, unsigned long size) {
    const in_sockaddr* address = (const in_sockaddr*)(to + 0xC);
    if (!g_mainSocket || self != g_mainSocket || address->family != kInet || !IsGameAddress(Swap(address->address)))
        return OriginalSendTo(self, to, data, size);
    Lock lock;
    g_paths.Send(Swap(address->address), data, (int)size, Now());
    return (int)size;
}

extern "C" __declspec(dllimport) void SetSockAddr(void* self, const in_sockaddr* address)
    __asm__("?SetSockAddr@IPAddress@storm@@QEAAXPEBUsockaddr@@@Z");

// --- P0096, receiving.
FC4_ORIGINAL(int, OriginalReceiveFrom, "?ReceiveFrom@Socket@storm@@UEAAHAEAVReceiveParam@12@PEADK@Z", void* self, void* from,
             char* data, unsigned long size);
int SocketReceiveFrom(void* self, void* from, char* data, unsigned long size)
    __asm__("?ReceiveFrom@Socket@storm@@UEAAHAEAVReceiveParam@12@PEADK@Z");
int SocketReceiveFrom(void* self, void* from, char* data, unsigned long size) {
    if (!g_mainSocket || self != g_mainSocket)
        return OriginalReceiveFrom(self, from, data, size);
    Lock lock;
    u32 now = Now();
    static u8 packet[2048];
    for (int i = 0; i < 256; ++i) {  // whatever is sent at us, the game's frame goes on
        in_sockaddr address = {};
        int addressSize = sizeof(address);
        int got = recvfrom(g_socket, packet, sizeof(packet), 0, &address, &addressSize);
        if (got < 0) {
            int error = WSAGetLastError();
            // 10054: an earlier packet of ours reached nobody; 10040: one longer than any of ours, cut
            if (error == 10054 || error == 10040)
                continue;
            if (error != 10035)  // nothing there
                *(int*)((char*)self + 0x10) = error;
            return error == 10035 ? 0 : -1;
        }
        Endpoint sender;
        int left = g_paths.Receive(ToEndpoint(address), packet, got, now, &sender);
        if (left > 0 && left <= (int)size) {
            for (int k = 0; k < left; ++k)
                data[k] = (char)packet[k];
            address = ToSockaddr(sender);
            SetSockAddr(from, &address);
            return left;
        }
    }
    return 0;
}

extern "C" __declspec(dllimport) void SetAddrIn(void* self, unsigned long address)
    __asm__("?SetAddrIn@IPAddress@storm@@QEAAXK@Z");

// --- P0095: what the game takes for its own address, signs its packets with, and registers at the server.
FC4_ORIGINAL(void*, OriginalGetFirstValidLocalAddress, "?GetFirstValidLocalAddress@IPAddress@storm@@SA?BV12@XZ", void* result);
void* GetFirstValidLocalAddress(void* result) __asm__("?GetFirstValidLocalAddress@IPAddress@storm@@SA?BV12@XZ");
void* GetFirstValidLocalAddress(void* result) {
    OriginalGetFirstValidLocalAddress(result);
    if (Online()) {
        Lock lock;
        Start();
        SetAddrIn(result, Swap(g_paths.Own()));
    }
    return result;
}
