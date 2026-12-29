// A game without the game: enhanced/online/paths.cpp over a Linux socket. Sends its peer 50 numbered packets a second and
// prints what came from there. For nat.py.
//     nat_peer <own number> <server> <the server's private key> <seconds> <peer's number>...
#include "online/paths.h"
#include <arpa/inet.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <unistd.h>
using namespace fc4online;

static int g_socket;
static sockaddr_in To(Endpoint e) {
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(e.port);
    a.sin_addr.s_addr = htonl(e.address);
    return a;
}
static void Send(void*, Endpoint to, const void* data, int size) {
    sockaddr_in a = To(to);
    sendto(g_socket, data, size, 0, (sockaddr*)&a, sizeof a);
}
static u32 Now() {
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (u32)(t.tv_sec * 1000 + t.tv_nsec / 1000000);
}

int main(int argc, char** argv) {
    u32 own = kGameAddresses + atoi(argv[1]), start = Now(), next = start + 500;
    Endpoint server = {ntohl(inet_addr(argv[2])), 21000};
    int peers = argc - 5;
    g_socket = socket(AF_INET, SOCK_DGRAM, 0);
    sockaddr_in a = To({0, 9000});
    if (bind(g_socket, (sockaddr*)&a, sizeof a))
        return 1;
    fcntl(g_socket, F_SETFL, O_NONBLOCK);
    int probe = socket(AF_INET, SOCK_DGRAM, 0);  // the own address, as in the game
    a = To(server);
    socklen_t length = sizeof a;
    connect(probe, (sockaddr*)&a, sizeof a);
    getsockname(probe, (sockaddr*)&a, &length);
    static Paths paths;
    Key secret, key;
    for (int i = 0; i < 32; ++i)
        sscanf(argv[3] + 2 * i, "%2hhx", &secret[i]);
    PublicKey(key, secret);
    if (!paths.Start(own, [](void* out, int size) { return getrandom(out, size, 0) == size; }, Send, nullptr))
        return 1;
    paths.SetLocal({ntohl(a.sin_addr.s_addr), 9000});
    paths.SetServer(server, key);
    u32 sent = 0, got[32] = {}, wrong = 0, last = 0, gap = 0;
    while (Now() - start < (u32)atoi(argv[4]) * 1000) {
        u32 now = Now();
        paths.Tick(now);
        if ((int)(now - next) >= 0) {
            next += 20;
            ++sent;
            u8 packet[1200];
            memset(packet, (int)own, sizeof packet);
            for (int i = 0; i < peers; ++i)
                paths.Send(kGameAddresses + atoi(argv[5 + i]), packet, 300 + sent % 900, now);
        }
        u8 packet[2048];
        a = {};
        length = sizeof a;
        int n = (int)recvfrom(g_socket, packet, sizeof packet, 0, (sockaddr*)&a, &length);
        if (n < 0) {
            usleep(1000);
            continue;
        }
        Endpoint sender;
        n = paths.Receive({ntohl(a.sin_addr.s_addr), ntohs(a.sin_port)}, packet, n, now, &sender);
        if (n <= 0)
            continue;
        bool right = false;
        for (int i = 0; i < peers; ++i)
            if (sender.address == kGameAddresses + atoi(argv[5 + i]) && packet[0] == (u8)sender.address && packet[n - 1] == packet[0]) {
                ++got[i];
                right = true;
            }
        wrong += !right;
        if (last && now - last > gap)
            gap = now - last;
        last = now;
    }
    for (int i = 0; i < peers; ++i) {
        Endpoint way = {};
        bool direct = paths.Direct(kGameAddresses + atoi(argv[5 + i]), Now(), &way);
        in_addr in = {htonl(way.address)};
        printf("%s sent %u got %u wrong %u gap %u %s:%u\n", direct ? "direct" : "server", sent, got[i], wrong, gap, inet_ntoa(in), way.port);
    }
}
