#include "online/paths.h"

namespace fc4online {

enum Kind : u8 { kHello = 1, kCall, kRelay, kWelcome, kPeer, kRelayed, kProbe, kProbeAnswer, kData };

const u32 kHelloEvery = 10000;      // keeps the router's way to the server open; most close it after 30 s
const u32 kHelloAgain = 250;        // while the server hasn't answered, for a while; then as usual
const u32 kHelloFastFor = 10000;
const u32 kCallEvery = 1000;        // while the server hasn't named the peer
const u32 kCallAnew = 15000;        // and while there is no direct way: its router may have changed the port
const u32 kProbeFast = 200, kFastFor = 10000;
const u32 kProbeSlow = 2000;        // while there is no way
const u32 kProbeAlive = 1000;       // on the way in use, which also keeps the routers open
const u32 kDead = 4000;             // without an answer for this long the server passes the packets on again
const u32 kForget = 60000;
const int kAnswersMissed = 8;       // after so many a server that was started again gets a new seal
const u32 kHoldFor = 2000;

const int kHead = 5;                // the magic and the kind
const int kFromHead = kHead + 4;    // and whose packet it is
const int kPort = 2;                // the sender's port, in front of the game's packet

// Little endian, whatever the machine.
struct Writer {
    u8 bytes[96];
    int size;
    explicit Writer(Kind kind) : size(0) {
        const char magic[] = {'F', 'C', '4', 'T'};
        for (char c : magic)
            bytes[size++] = (u8)c;
        bytes[size++] = kind;
    }
    Writer& Put(u64 value, int width) {
        for (int i = 0; i < width; ++i)
            bytes[size++] = (u8)(value >> (8 * i));
        return *this;
    }
    Writer& Put(const Key& key) {
        for (u8 b : key)
            bytes[size++] = b;
        return *this;
    }
    Writer& Put(Endpoint e) { return Put(e.address, 4).Put(e.port, 2); }
};

static u64 Get(const u8* at, int width) {
    u64 value = 0;
    for (int i = 0; i < width; ++i)
        value |= (u64)at[i] << (8 * i);
    return value;
}
static Endpoint GetEndpoint(const u8* at) { return {(u32)Get(at, 4), (u16)Get(at + 4, 2)}; }
static bool Due(u32 now, u32 at) { return (int)(now - at) >= 0; }  // over the clock's turn after 49 days, too

bool Paths::Start(u32 own, RandomBytes random, SendPacket send, void* context) {
    __builtin_memset(this, 0, sizeof(*this));
    m_own = own;
    m_random = random;
    m_send = send;
    m_context = context;
    m_ready = random(&m_private, sizeof(m_private)) && random(&m_secret, sizeof(m_secret));
    if (m_ready)
        PublicKey(m_public, m_private);
    return m_ready;
}

void Paths::SetServer(Endpoint server, const Key& key) {
    m_server = server;
    __builtin_memcpy(m_serverKey, key, sizeof(m_serverKey));
    m_nextHello = 0;
}

Paths::Peer* Paths::Find(u32 address) {
    for (Peer& p : m_peers)
        if (address && p.address == address)
            return &p;
    return nullptr;
}

// The peer's entry; a new one takes the place of the one unused for the longest time.
Paths::Peer* Paths::Get(u32 address, u32 now) {
    if (Peer* p = Find(address))
        return p;
    Peer* oldest = &m_peers[0];
    for (Peer& p : m_peers) {
        if (!p.address) {
            oldest = &p;
            break;
        }
        if (now - p.used > now - oldest->used)
            oldest = &p;
    }
    if (oldest->address && oldest->sent > m_mostSent)
        m_mostSent = oldest->sent;
    *oldest = Peer();
    oldest->address = address;
    oldest->sent = m_mostSent;  // it may be one who was here before, and then it has the same keys
    oldest->used = oldest->introduced = oldest->nextCall = oldest->nextProbe = now;
    return oldest;
}

void Paths::Wake(Peer& p, u32 now) {
    if (now - p.used > kForget)
        p.introduced = p.nextCall = p.nextProbe = now;
    p.used = now;
}

bool Paths::Works(const Peer& p, u32 now) const { return p.hasPath && now - p.confirmed < kDead; }

bool Paths::Direct(u32 peer, u32 now, Endpoint* path) const {
    for (const Peer& p : m_peers)
        if (peer && p.address == peer && Works(p, now)) {
            *path = p.path;
            return true;
        }
    return false;
}

bool Paths::News(u32 now, u32* peer, bool* direct) {
    const u32 kPatience = 3000;  // a direct way is usually there before
    for (Peer& p : m_peers) {
        if (!p.address || !p.known || now - p.used > kDead)
            continue;
        u8 state = Works(p, now) ? 2 : 1;
        if (state == p.told || (state == 1 && now - p.introduced < kPatience))
            continue;
        p.told = state;
        *peer = p.address;
        *direct = state == 2;
        return true;
    }
    return false;
}

void Paths::AddCandidate(Peer& p, Endpoint e) {
    if (!e.address || !e.port || IsGameAddress(e.address) || e == m_server)
        return;
    for (int i = 0; i < p.count; ++i)
        if (p.candidates[i] == e)
            return;
    if (p.count == kCandidates) {  // the first two are the server's; the last is the newest we heard from
        p.candidates[kCandidates - 1] = e;
        return;
    }
    p.candidates[p.count++] = e;
}

void Paths::NewSeal(u32 now) {
    Key random;
    if (!m_random(&random, sizeof(random)))
        return;
    m_seal.Start(m_serverKey, random);
    __builtin_memset(random, 0, sizeof(random));
    m_unanswered = 0;
    m_nextHello = (now - 1) | 1;  // due
}

void Paths::ToServer(const u8* data, int size) {
    u8 sealed[sizeof(Writer::bytes) + kSealedMore];
    if (int n = m_seal.Protect(data, size, sealed))
        Out(m_server, sealed, n);
}

// Until the seal is open its own hello goes out in the place of ours.
void Paths::Hello(u32 now) {
    if (m_unanswered >= kAnswersMissed)
        NewSeal(now);
    if (m_seal.IsOpen()) {
        Writer w(kHello);
        w.Put(m_own, 4).Put(m_secret, 8).Put(m_local).Put(m_public);
        ToServer(w.bytes, w.size);
        ++m_unanswered;
    } else {
        Out(m_server, m_seal.Hello(), kHelloSize);
    }
    m_nextHello = (now + (now - m_welcomed < kHelloEvery + kHelloFastFor ? kHelloAgain : kHelloEvery)) | 1;
}

void Paths::Call(Peer& p, u32 now) {
    if (!m_seal.IsOpen())
        return;
    Writer w(kCall);
    w.Put(m_own, 4).Put(p.address, 4);
    ToServer(w.bytes, w.size);
    p.nextCall = now + (p.known && p.heard ? kCallAnew : kCallEvery);
}

void Paths::Probe(Peer& p, Endpoint to, u8 kind, u32 stamp) {
    Writer w((Kind)kind);
    w.Put(m_own, 4);
    u8 text[4];
    for (int i = 0; i < 4; ++i)
        text[i] = (u8)(stamp >> (8 * i));
    p.seal.Protect(kind, p.sent++, text, sizeof(text), w.bytes + w.size);
    Out(to, w.bytes, w.size + sizeof(text) + kPairMore);
}

void Paths::SendNow(Peer& p, const u8* data, int size, u32 now) {
    const bool direct = Works(p, now);
    if (!direct && !m_server.address)
        return;
    u8 text[kPort + kLongest], packet[kFromHead + 4 + sizeof(text) + kPairMore];
    text[0] = (u8)m_local.port;
    text[1] = (u8)(m_local.port >> 8);
    __builtin_memcpy(text + kPort, data, size);
    Writer head(direct ? kData : kRelay);
    head.Put(m_own, 4);
    if (!direct)
        head.Put(p.address, 4);
    __builtin_memcpy(packet, head.bytes, head.size);
    p.seal.Protect(kData, p.sent++, text, kPort + size, packet + head.size);  // the server changes the head on the way
    Out(direct ? p.path : m_server, packet, head.size + kPort + size + kPairMore);
}

void Paths::Send(u32 peer, const void* data, int size, u32 now) {
    if (!m_ready || size <= 0 || size > kLongest || peer == m_own)
        return;
    Peer& p = *Get(peer, now);
    Wake(p, now);
    if (p.known)
        return SendNow(p, (const u8*)data, size, now);
    // Without the other's key there is nothing to seal it with. The answer takes as long as a packet to the server and back.
    Held& h = m_held[m_heldNext++ % kHeld];
    h.peer = peer;
    h.at = now;
    h.size = (u16)size;
    __builtin_memcpy(h.data, data, size);
    if (Due(now, p.nextCall))
        Call(p, now);
}

// What came through the seal.
void Paths::FromServer(const u8* data, int size, u32 now) {
    if (size < kHead || data[0] != 'F' || data[1] != 'C' || data[2] != '4' || data[3] != 'T')
        return;
    const u8* body = data + kHead;
    const int left = size - kHead;
    if (data[4] == kWelcome && left >= 4 && fc4online::Get(body, 4) == m_own) {
        m_welcomed = now;
        m_unanswered = 0;
        m_nextHello = (now + kHelloEvery) | 1;
    } else if (data[4] == kPeer && left >= 48) {
        const u32 address = (u32)fc4online::Get(body, 4);
        if (!IsGameAddress(address) || address == m_own)
            return;
        const Endpoint seen = GetEndpoint(body + 4), local = GetEndpoint(body + 10);
        Key key;
        __builtin_memcpy(key, body + 16, sizeof(key));
        Peer& p = *Get(address, now);
        const bool sameKey = p.known && !__builtin_memcmp(p.key, key, sizeof(key));
        const bool same = sameKey && p.count >= 1 && p.candidates[0] == seen;
        Wake(p, now);
        if (!sameKey) {
            p.hasPath = p.heard = false;
            __builtin_memcpy(p.key, key, sizeof(key));
            p.known = p.seal.Start(m_private, m_public, m_own, key, address);
        }
        if (!same) {
            p.count = 0;
            AddCandidate(p, seen);
            AddCandidate(p, local);
            p.introduced = p.nextProbe = now;
        }
        p.nextCall = now + (p.heard ? kCallAnew : kCallEvery);
        for (int i = 0; i < kHeld; ++i) {  // in the order they came
            Held& h = m_held[(m_heldNext + i) % kHeld];
            if (h.peer != address)
                continue;
            if (p.known && now - h.at < kHoldFor)
                SendNow(p, h.data, h.size, now);
            h.peer = 0;
        }
    }
}

int Paths::Receive(Endpoint from, u8* data, int size, u32 now, Endpoint* sender) {
    if (!m_ready || size < kFromHead || data[0] != 'F' || data[1] != 'C' || data[2] != '4')
        return 0;
    const bool server = m_server.address && from == m_server;
    if (data[3] == 'S') {
        if (!server)
            return 0;
        const bool wasOpen = m_seal.IsOpen();
        if (int n = m_seal.Take(data, size))
            FromServer(data, n, now);
        else if (!wasOpen && m_seal.IsOpen())
            Hello(now);
        return 0;
    }
    const u8 kind = data[4];
    if (data[3] != 'T' || !(kind == kRelayed ? server : kind == kProbe || kind == kProbeAnswer || kind == kData))
        return 0;
    // Whatever is said in front, it only counts if the player it names has sealed it.
    Peer* p = Find((u32)fc4online::Get(data + kHead, 4));
    u8 text[kPort + kLongest];
    if (!p || !p->known || size - kFromHead > (int)sizeof(text) + kPairMore)
        return 0;
    const int n = p->seal.Take(kind == kRelayed ? (u8)kData : kind, data + kFromHead, size - kFromHead, text);
    if (n < 0)
        return 0;
    if (!p->heard)
        p->nextCall = now + kCallAnew;
    p->heard = true;
    if (kind == kData || kind == kRelayed) {
        if (n <= kPort)
            return 0;
        Wake(*p, now);
        *sender = {p->address, (u16)fc4online::Get(text, kPort)};
        __builtin_memcpy(data, text + kPort, n - kPort);
        return n - kPort;
    }
    if (n < 4)
        return 0;
    const u32 stamp = (u32)fc4online::Get(text, 4);
    if (kind == kProbe) {
        Probe(*p, from, kProbeAnswer, stamp);
        const int known = p->count;
        AddCandidate(*p, from);  // a router may use another port towards us than towards the server
        if (p->count > known)
            p->nextProbe = now;
    } else if (now - stamp < kDead) {
        // The first way that answers is the fastest. Another one only takes over when it is dead.
        if (!Works(*p, now)) {
            p->path = from;
            p->hasPath = true;
        }
        if (p->path == from)
            p->confirmed = now;
    }
    return 0;
}

void Paths::Tick(u32 now) {
    if (!m_ready || !m_server.address)
        return;
    if (!m_nextHello) {
        m_welcomed = now;
        NewSeal(now);
    }
    if (m_nextHello && Due(now, m_nextHello))
        Hello(now);
    for (Peer& p : m_peers) {
        if (!p.address || now - p.used > kForget)
            continue;
        bool works = Works(p, now);
        if (!works && Due(now, p.nextCall))
            Call(p, now);
        if (!p.known || !Due(now, p.nextProbe))
            continue;
        if (works) {
            Probe(p, p.path, kProbe, now);
            p.nextProbe = now + kProbeAlive;
        } else {
            for (int i = 0; i < p.count; ++i)
                Probe(p, p.candidates[i], kProbe, now);
            p.nextProbe = now + (now - p.introduced < kFastFor ? kProbeFast : kProbeSlow);
        }
    }
}

}  // namespace fc4online
