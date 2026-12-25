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

const int kHead = 5, kDataHead = 7, kRelayHead = 15, kRelayedHead = 11;

// Little endian, whatever the machine.
struct Writer {
    u8 bytes[64];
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

void Paths::Start(u32 own, u64 secret, SendPacket send, void* context) {
    for (Peer& p : m_peers)
        p.address = 0;
    m_server = m_local = {0, 0};
    m_own = own;
    m_secret = secret;
    m_nextHello = m_welcomed = 0;
    m_send = send;
    m_context = context;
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
    *oldest = Peer();
    oldest->address = address;
    oldest->used = oldest->nextCall = oldest->nextProbe = now;
    return oldest;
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
        if (!p.address || !p.key || now - p.used > kDead)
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

void Paths::Call(Peer& p, u32 now) {
    Writer w(kCall);
    w.Put(m_own, 4).Put(m_secret, 8).Put(p.address, 4);
    Out(m_server, w.bytes, w.size);
    p.nextCall = now + (p.key ? kCallAnew : kCallEvery);
}

void Paths::Probe(Peer& p, Endpoint to, u8 kind, u32 stamp) {
    Writer w((Kind)kind);
    w.Put(m_own, 4).Put(p.key, 8).Put(stamp, 4);
    Out(to, w.bytes, w.size);
}

void Paths::Send(u32 peer, const void* data, int size, u32 now) {
    if (size <= 0 || size > kLongest || peer == m_own)
        return;
    Peer& p = *Get(peer, now);
    p.used = now;
    u8 packet[kLongest + kRelayHead];
    bool direct = Works(p, now);
    Writer head(direct ? kData : kRelay);
    if (!direct)
        head.Put(m_own, 4).Put(peer, 4);
    head.Put(m_local.port, 2);
    for (int i = 0; i < head.size; ++i)
        packet[i] = head.bytes[i];
    for (int i = 0; i < size; ++i)
        packet[head.size + i] = ((const u8*)data)[i];
    if (direct || m_server.address)
        Out(direct ? p.path : m_server, packet, head.size + size);
}

static int Payload(u8* data, int size, int head) {
    for (int i = head; i < size; ++i)
        data[i - head] = data[i];
    return size - head;
}

int Paths::Receive(Endpoint from, u8* data, int size, u32 now, Endpoint* sender) {
    if (size < kHead || data[0] != 'F' || data[1] != 'C' || data[2] != '4' || data[3] != 'T')
        return 0;
    const u8* body = data + kHead;
    const int left = size - kHead;
    const bool server = m_server.address && from == m_server;
    switch (data[4]) {
    case kWelcome:
        if (server && left >= 4 && fc4online::Get(body, 4) == m_own) {
            m_welcomed = now;
            if (!m_answers)
                m_nextHello = (now + kHelloEvery) | 1;
            m_answers = true;
        }
        return 0;
    case kPeer:
        if (server && left >= 24) {
            u32 address = (u32)fc4online::Get(body, 4);
            if (!IsGameAddress(address) || address == m_own)
                return 0;
            Peer& p = *Get(address, now);
            u64 key = fc4online::Get(body + 4, 8);
            Endpoint seen = GetEndpoint(body + 12), local = GetEndpoint(body + 18);
            bool same = p.key == key && p.count >= 1 && p.candidates[0] == seen;
            p.used = now;
            if (!same) {
                p.key = key;
                p.count = 0;
                AddCandidate(p, seen);
                AddCandidate(p, local);
                p.introduced = p.nextProbe = now;
            }
            p.nextCall = now + kCallAnew;
        }
        return 0;
    case kRelayed:
        if (server && left >= 6) {
            *sender = GetEndpoint(body);
            if (!IsGameAddress(sender->address))
                return 0;
            Get(sender->address, now)->used = now;
            return Payload(data, size, kRelayedHead);
        }
        return 0;
    case kProbe:
    case kProbeAnswer: {
        if (left < 16)
            return 0;
        Peer* p = Find((u32)fc4online::Get(body, 4));
        if (!p || !p->key || fc4online::Get(body + 4, 8) != p->key)
            return 0;  // only the server and the peer know the key
        u32 stamp = (u32)fc4online::Get(body + 12, 4);
        if (data[4] == kProbe) {
            bool heard = false;
            for (Endpoint& e : p->heard)
                heard |= e == from;
            if (!heard)
                p->heard[p->heardNext++ % kCandidates] = from;
            Probe(*p, from, kProbeAnswer, stamp);
            int known = p->count;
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
    case kData:
        if (left < 2)
            return 0;
        for (Peer& p : m_peers) {
            bool known = p.hasPath && p.path == from;
            for (Endpoint& e : p.heard)
                known |= e == from;
            if (p.address && known) {
                *sender = {p.address, (u16)fc4online::Get(body, 2)};
                p.used = now;
                return Payload(data, size, kDataHead);
            }
        }
        return 0;
    }
    return 0;
}

void Paths::Tick(u32 now) {
    if (!m_server.address)
        return;
    if (!m_nextHello) {
        m_welcomed = m_started = now;
        m_answers = false;
    }
    if (!m_nextHello || Due(now, m_nextHello)) {
        Writer w(kHello);
        w.Put(m_own, 4).Put(m_secret, 8).Put(m_local);
        Out(m_server, w.bytes, w.size);
        m_nextHello = (now + (!m_answers && now - m_started < kHelloFastFor ? kHelloAgain : kHelloEvery)) | 1;
    }
    for (Peer& p : m_peers) {
        if (!p.address)
            continue;
        if (now - p.used > kForget) {
            p.address = 0;
            continue;
        }
        bool works = Works(p, now);
        if (!works && Due(now, p.nextCall))
            Call(p, now);
        if (!p.key || !Due(now, p.nextProbe))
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
