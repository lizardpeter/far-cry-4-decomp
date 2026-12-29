// Two games' ways to each other (enhanced/online/paths.cpp) through the real server, with this program as the network between
// them: it reads, changes, repeats and holds back what it likes. For players.py.
//     players_test <server's port on 127.0.0.1> <the server's private key>
#include "online/paths.h"
#include <arpa/inet.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <poll.h>
#include <set>
#include <string>
#include <sys/random.h>
#include <sys/socket.h>
#include <vector>
using namespace fc4online;

#define CHECK(what) \
    do { \
        if (!(what)) { \
            printf("line %d: %s\n", __LINE__, #what); \
            exit(1); \
        } \
    } while (0)

typedef std::string Bytes;
struct Packet {
    Endpoint from;
    Bytes data;
};
static Endpoint g_server;
static u32 g_ahead;  // the games' clock can jump
static u32 Now() {
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (u32)(t.tv_sec * 1000 + t.tv_nsec / 1000000) + g_ahead;
}
static bool Random(void* out, int size) { return getrandom(out, size, 0) == size; }

struct Game {
    Paths paths;
    int socket;                 // towards the server
    Endpoint at;                // where the others find it, on the network this program plays
    std::deque<Packet> direct;  // what it sent to anybody but the server
    std::vector<Bytes> sent;    // everything
    std::vector<Bytes> got;

    static void Send(void* self, Endpoint to, const void* data, int size) {
        Game& g = *(Game*)self;
        g.sent.push_back(Bytes((const char*)data, size));
        if (to == g_server)
            send(g.socket, data, size, 0);
        else
            g.direct.push_back({to, g.sent.back()});
    }
    void Start(u32 number, const Key& key) {
        socket = ::socket(AF_INET, SOCK_DGRAM, 0);
        sockaddr_in a = {};
        a.sin_family = AF_INET;
        a.sin_port = htons(g_server.port);
        a.sin_addr.s_addr = htonl(g_server.address);
        CHECK(!connect(socket, (sockaddr*)&a, sizeof a));
        at = {0x0A000000 + number, 9000};
        CHECK(paths.Start(kGameAddresses + number, Random, Send, this));
        paths.SetLocal(at);
        paths.SetServer(g_server, key);
    }
    // The game's part of a packet, or nothing.
    Bytes Take(Endpoint from, const Bytes& packet) {
        u8 buffer[2048];
        memcpy(buffer, packet.data(), packet.size());
        Endpoint sender = {};
        const int n = paths.Receive(from, buffer, (int)packet.size(), Now(), &sender);
        CHECK(n >= 0 && n <= (int)packet.size());
        return Bytes((const char*)buffer, n);
    }
    Bytes FromServer(int wait) {
        pollfd p = {socket, POLLIN, 0};
        char buffer[2048];
        if (poll(&p, 1, wait) <= 0)
            return {};
        const int n = (int)recv(socket, buffer, sizeof buffer, 0);
        return Bytes(buffer, n > 0 ? n : 0);
    }
};

// Everything goes where it should, for a while. Without `open` nothing gets through directly.
static void Play(Game& a, Game& b, int ms, bool open, const char* text = nullptr) {
    const u32 end = Now() + ms;
    u32 next = Now();
    while ((int)(Now() - end) < 0) {
        const u32 now = Now();
        if (text && (int)(now - next) >= 0) {
            a.paths.Send(b.paths.Own(), text, (int)strlen(text), now);
            next += 20;
        }
        for (Game* g : {&a, &b}) {
            Game& other = g == &a ? b : a;
            g->paths.Tick(now);
            for (; !g->direct.empty(); g->direct.pop_front())
                if (open && g->direct.front().from == other.at) {
                    const Bytes in = other.Take(g->at, g->direct.front().data);
                    if (!in.empty())
                        other.got.push_back(in);
                }
            for (Bytes p; !(p = g->FromServer(0)).empty();) {
                const Bytes in = g->Take(g_server, p);
                if (!in.empty())
                    g->got.push_back(in);
            }
        }
        poll(nullptr, 0, 1);
    }
}

static u64 Number(const Bytes& packet, int at) {
    u64 n;
    memcpy(&n, packet.data() + at, 8);
    return n;
}

int main(int, char** argv) {
    g_server = {0x7F000001, (u16)atoi(argv[1])};
    Key secret, key;
    for (int i = 0; i < 32; ++i)
        sscanf(argv[2] + 2 * i, "%2hhx", &secret[i]);
    PublicKey(key, secret);
    static Game a, b;
    a.Start(1, key);
    b.Start(2, key);
    const char* kText = "what the players say to each other";

    // through the server, from the first packet on
    Play(a, b, 300, false);
    Play(a, b, 1000, false, kText);
    Play(a, b, 200, false);
    CHECK(b.got.size() >= 48 && b.got.size() <= 51);
    for (const Bytes& g : b.got)
        CHECK(g == kText);
    Endpoint way;
    CHECK(!b.paths.Direct(a.paths.Own(), Now(), &way));

    // and directly
    b.got.clear();
    Play(a, b, 500, true, kText);
    CHECK(a.paths.Direct(b.paths.Own(), Now(), &way) && way == b.at);
    CHECK(b.got.size() >= 24);

    // nothing readable on either way, and no number twice with the same key
    std::set<u64> numbers;
    std::set<int> kinds;
    for (const Bytes& p : a.sent) {
        CHECK(p.find("players") == Bytes::npos);
        if (p[3] != 'T')
            continue;
        CHECK(p[4] == 3 || p[4] == 7 || p[4] == 8 || p[4] == 9);  // hello and call never in the clear
        kinds.insert(p[4]);
        CHECK(numbers.insert(Number(p, p[4] == 3 ? 13 : 9)).second);
    }
    CHECK(kinds.size() == 4);

    // changed anywhere, cut anywhere, or under another name: nothing. And as it was made: once.
    a.direct.clear();
    a.paths.Send(b.paths.Own(), kText, (int)strlen(kText), Now());
    CHECK(a.direct.size() == 1);
    const Bytes good = a.direct.front().data;
    a.direct.clear();
    for (size_t i = 0; i < good.size(); ++i) {
        for (int bit = 0; bit < 8; ++bit) {
            Bytes bad = good;
            bad[i] ^= (char)(1 << bit);
            CHECK(b.Take(a.at, bad).empty());
            CHECK(b.Take(g_server, bad).empty());
        }
        CHECK(b.Take(a.at, good.substr(0, i)).empty());
    }
    CHECK(b.Take(a.at, good + "x").empty());
    CHECK(a.Take(b.at, good).empty());  // sent back to who made it
    CHECK(b.Take(a.at, good) == kText);
    CHECK(b.Take(a.at, good).empty());
    CHECK(b.direct.empty());  // and none of this was answered

    // a probe that somebody else holds back and repeats is answered once
    a.sent.clear();
    a.direct.clear();
    g_ahead += 1000;
    a.paths.Tick(Now());
    Bytes probe;
    for (const Bytes& p : a.sent)
        if (p[3] == 'T' && p[4] == 7)
            probe = p;
    CHECK(!probe.empty());
    b.direct.clear();
    b.Take({0x0B000001, 1}, probe);
    b.Take({0x0B000001, 1}, probe);
    CHECK(b.direct.size() == 1);
    b.direct.clear();

    // After an hour's pause the old packets are still old, and the numbers go on.
    const u64 before = Number(good, 9);
    g_ahead += 3600 * 1000;
    a.sent.clear();
    b.got.clear();
    CHECK(b.Take(a.at, good).empty());
    Play(a, b, 1500, true, kText);
    CHECK(b.Take(a.at, good).empty());
    CHECK(b.got.size() > 50);
    // Neither do they start again when others have taken the place in the list in between.
    a.sent.clear();
    for (u32 i = 0; i < 100; ++i) {
        ++g_ahead;
        a.paths.Send(kGameAddresses + 1000 + i, "x", 1, Now());
    }
    for (const Bytes& p : a.sent)
        CHECK(p[3] == 'S');  // to those who weren't introduced nothing is sent, and nobody hears of it in the clear
    a.sent.clear();
    Play(a, b, 1500, true, kText);
    int checked = 0;
    for (const Bytes& p : a.sent)
        if (p[3] == 'T') {
            CHECK(Number(p, p[4] == 3 ? 13 : 9) > before);
            ++checked;
        }
    CHECK(checked > 50);
    CHECK(b.got.size() > 100);

    // Somebody who answers for the server without its key brings nobody together.
    static Game c;
    Key wrong;
    CHECK(Random(&wrong, sizeof wrong));
    c.Start(3, wrong);
    const size_t had = a.got.size();
    Play(c, a, 1000, true, kText);
    CHECK(a.got.size() == had);
    for (const Bytes& p : c.sent)
        CHECK(p[3] == 'S' && p[4] == 1);
    // A key that nobody can have made honestly isn't taken.
    PairSeal seal;
    Key nothing = {};
    CHECK(!seal.Start(secret, key, 1, nothing, 2) && seal.Start(secret, key, 1, wrong, 2));
    printf("ok    players\n");
}
