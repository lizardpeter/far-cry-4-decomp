// The way from this game to the others, over any routers and without the player's help. No Windows here: tunnel.cpp
// connects it to the game's socket, tests/online/nat.py runs it on Linux behind real address translation.
//
// Every game has an address of its own making in 240.0.0.0/4, which no real network uses. The game knows only those. What
// it sends to one goes straight to the other player's router as soon as a way is found, and until then, or if there is
// none, through our server. The server tells two games where the other is; both send at once, which opens both routers.
//
// Nobody on the way can read or change any of it: what is said to the server goes through a Seal, and what goes to another
// player through a PairSeal, which the server can't open either when it passes a packet on (seal.h).
// The messages are described in docs/online.md, "From player to player"; server/server/src/tunnel.rs is the other end.
#pragma once
#include "online/seal.h"

namespace fc4online {

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long long u64;

const u32 kGameAddresses = 0xF0000000u;  // 240.0.0.0/4
inline bool IsGameAddress(u32 address) { return address >= kGameAddresses && address != 0xFFFFFFFFu; }

struct Endpoint {  // host byte order
    u32 address;
    u16 port;
    bool operator==(const Endpoint& o) const { return address == o.address && port == o.port; }
};

typedef void (*SendPacket)(void* context, Endpoint to, const void* data, int size);
typedef bool (*RandomBytes)(void* out, int size);

const int kLongest = 1500;  // of the game's packets; Storm's are shorter

class Paths {
public:
    /// False if there are no random bytes for the keys; then nothing is ever sent.
    bool Start(u32 own, RandomBytes random, SendPacket send, void* context);
    void SetServer(Endpoint server, const Key& key);
    void SetLocal(Endpoint local) { m_local = local; }

    u32 Own() const { return m_own; }
    /// Milliseconds since the server last answered, or since `Start`.
    u32 Silence(u32 now) const { return now - m_welcomed; }

    void Send(u32 peer, const void* data, int size, u32 now);
    /// The game's part of a packet, moved to the start of `data`, and who sent it; 0 if it has none.
    int Receive(Endpoint from, u8* data, int size, u32 now, Endpoint* sender);
    void Tick(u32 now);

    /// The endpoint in use, false while the server passes the packets on.
    bool Direct(u32 peer, u32 now, Endpoint* path) const;
    /// For the log: a peer whose way has changed since the last call.
    bool News(u32 now, u32* peer, bool* direct);

private:
    enum { kPeers = 64, kCandidates = 4, kHeld = 8 };
    // An entry stays when the peer is gone, asleep: with the same keys again no number may come twice, neither sent nor taken.
    struct Peer {
        u32 address;  // 0: free
        bool known;   // the server has introduced us, so there are keys
        bool heard;   // something came that only the peer can have sent
        Key key;      // its public one
        PairSeal seal;
        u64 sent;     // the number of the next packet
        Endpoint candidates[kCandidates];
        int count;
        Endpoint path;                // where to send to
        bool hasPath;
        u32 confirmed;                // the last answer on `path`
        u32 introduced, used;         // when the server named it; when either side last sent
        u32 nextCall, nextProbe;
        u8 told;                      // for News: 0 nothing yet, 1 through the server, 2 direct
    };

    struct Held {  // a packet to a player who hasn't been introduced yet
        u32 peer;     // 0: free
        u32 at;
        u16 size;
        u8 data[kLongest];
    };

    Peer* Find(u32 address);
    Peer* Get(u32 address, u32 now);
    void Wake(Peer& p, u32 now);
    bool Works(const Peer& p, u32 now) const;
    void AddCandidate(Peer& p, Endpoint e);
    void NewSeal(u32 now);
    void ToServer(const u8* data, int size);
    void Hello(u32 now);
    void FromServer(const u8* data, int size, u32 now);
    void Call(Peer& p, u32 now);
    void Probe(Peer& p, Endpoint to, u8 kind, u32 stamp);
    void SendNow(Peer& p, const u8* data, int size, u32 now);
    void Out(Endpoint to, const void* data, int size) { m_send(m_context, to, data, size); }

    Peer m_peers[kPeers];
    Held m_held[kHeld];
    int m_heldNext;
    Endpoint m_server, m_local;
    Seal m_seal;           // to the server
    Key m_serverKey, m_private, m_public;
    u64 m_mostSent;        // by entries that others have taken over
    u32 m_own, m_nextHello, m_welcomed;
    int m_unanswered;      // how many hellos in this seal
    bool m_ready;          // there are keys
    u64 m_secret;
    RandomBytes m_random;
    SendPacket m_send;
    void* m_context;
};

}  // namespace fc4online
