// How two games reach each other, when fc4_online.ini names a server.
//
// With a punch client, Storm asks a punch server for the way to another player and sends nothing before the answer. There
// is no such server any more, and ours isn't one. Without the client a link starts at the player's address at once
// (Link::OnUpdateStateResolving, 1822020E0), which the game's own -host and -client do. The address is the one our server
// gives, so this works in one network or over a VPN.
//
// A game also signs its packets with its address, and an answer signed with another than the one that was asked is thrown
// away. So the address a game takes for its own must be the one the others know, which the server saw (server/, `reachable`).
#include "online/online.h"
#include "runtime/enhanced.h"

// --- P0094: called once, by CEngine::NetworkStartup, which then gives Storm what is at +20. Null is "none".
FC4_ORIGINAL(void, OriginalInitPunchClient, "?InitPunchClient@CStormCore@@QEAAXXZ", void* self);
void InitPunchClient(void* self) __asm__("?InitPunchClient@CStormCore@@QEAAXXZ");
void InitPunchClient(void* self) {
    if (Online())
        *(void**)((char*)self + 0x20) = nullptr;
    else
        OriginalInitPunchClient(self);
}

struct in_sockaddr {  // sockaddr_in
    unsigned short family;
    unsigned short port;
    unsigned int address;  // network byte order, as everywhere here
    char zero[8];
};
struct addrinfo {
    int flags, family, socktype, protocol;
    uint64 addrlen;
    char* canonname;
    in_sockaddr* addr;
    addrinfo* next;
};
extern "C" {
__declspec(dllimport) uint64 socket(int family, int type, int protocol);
__declspec(dllimport) int connect(uint64 s, const in_sockaddr* name, int size);
__declspec(dllimport) int getsockname(uint64 s, in_sockaddr* name, int* size);
__declspec(dllimport) int closesocket(uint64 s);
__declspec(dllimport) int getaddrinfo(const char* node, const char* service, const addrinfo* hints, addrinfo** result);
__declspec(dllimport) void freeaddrinfo(addrinfo* list);
}

// The address this machine uses towards the server. Connecting a UDP socket picks it, and sends nothing. 0 if unknown.
static unsigned int AddressTowards(const char* server) {
    const int inet = 2, datagram = 2;
    addrinfo hints = {0, inet, datagram, 0, 0, nullptr, nullptr, nullptr}, *found = nullptr;
    if (getaddrinfo(server, nullptr, &hints, &found) || !found)
        return 0;
    in_sockaddr to = *found->addr, own = {};
    freeaddrinfo(found);
    to.port = 0x0900;  // any port will do, but not 0
    uint64 s = socket(inet, datagram, 0);
    if (s == ~0ull)
        return 0;
    int size = sizeof(own);
    bool known = connect(s, &to, sizeof(to)) == 0 && getsockname(s, &own, &size) == 0;
    closesocket(s);
    return known ? own.address : 0;
}

extern "C" __declspec(dllimport) void SetAddrIn(void* self, unsigned long address)
    __asm__("?SetAddrIn@IPAddress@storm@@QEAAXK@Z");

// --- P0095: the original looks up the machine's name and takes the first address that isn't the loopback or a
// self-assigned one. With several networks, a VPN being one, that can be one the other players aren't in.
FC4_ORIGINAL(void*, OriginalGetFirstValidLocalAddress, "?GetFirstValidLocalAddress@IPAddress@storm@@SA?BV12@XZ", void* result);
void* GetFirstValidLocalAddress(void* result) __asm__("?GetFirstValidLocalAddress@IPAddress@storm@@SA?BV12@XZ");
void* GetFirstValidLocalAddress(void* result) {
    OriginalGetFirstValidLocalAddress(result);
    if (const OnlineSettings* online = Online())
        if (unsigned int address = AddressTowards(online->address))
            SetAddrIn(result, address);
    return result;
}
