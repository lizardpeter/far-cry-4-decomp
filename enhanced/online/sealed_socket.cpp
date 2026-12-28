// P0174: everything between the game's RendezVous library and our server is sealed (seal.h). The library's own encryption has a key that everybody knows (B0183),
// and the login has the password in it.
#include "external/technology-group/online/rendezvous/onlinecore/core/buffer.h"
#include "online/online.h"
#include "online/seal.h"
#include "runtime/enhanced.h"
#include "runtime/lock.h"

using fc4online::Seal;

struct sockaddr_4 {  // sockaddr_in
    unsigned short family, port;
    unsigned int address;
    char zero[8];
};
extern "C" {
__declspec(dllimport) int sendto(uint64 s, const void* data, int size, int flags, const void* to, int toSize);
__declspec(dllimport) int WSASetEvent(void* event);
__declspec(dllimport) unsigned char SystemFunction036(void* out, unsigned long size);  // RtlGenRandom
__declspec(dllimport) uint64 GetTickCount64();
}

namespace rdv {
class InetAddress {
public:
    sockaddr_4 address;
};
class IOCompletionContext {
public:
    unsigned char* data;     // +00
    unsigned int size;
    unsigned int done;       // +0C: how many bytes
    int error;               // +10
    InetAddress* address;    // +18
    unsigned char state;     // +20: 1 under way, 2 over
    unsigned char kind;      // +21: 2 send, 3 receive
    char unknown[0x26];
    void* event;             // +48
    unsigned int bufferSize; // +50: a WSABUF
    unsigned char* buffer;   // +58
    void* socket;            // +60
};
FC4_OFFSET(IOCompletionContext, event, 0x48);
FC4_OFFSET(IOCompletionContext, socket, 0x60);

class Socket {
public:
    int Send(unsigned char* data, unsigned int size, InetAddress* to, IOCompletionContext* context);
};
class QueuingSocket;
class UDPTransport {
    bool FillPacketQueueFromBuffer(QueuingSocket* socket, Buffer* buffer, const InetAddress* from);
};
}  // namespace rdv

FC4_ORIGINAL(int, OriginalSend, "?Send@Socket@rdv@@QEAAHPEAEIPEAVInetAddress@2@PEAVIOCompletionContext@2@@Z", rdv::Socket*, unsigned char*, unsigned int,
             rdv::InetAddress*, rdv::IOCompletionContext*);
FC4_ORIGINAL(bool, OriginalFill,
             "?FillPacketQueueFromBuffer@UDPTransport@rdv@@AEAA_NPEAVQueuingSocket@2@PEAVBuffer@2@PEBVInetAddress@2@@Z", rdv::UDPTransport*,
             rdv::QueuingSocket*, rdv::Buffer*, const rdv::InetAddress*);

// The library has one connection at a time, to one server.
static struct {
    SRWLOCK lock;
    Seal seal;
    sockaddr_4 server;
    bool isStarted, isUsed;    // used: something but a Syn went out with these keys
    uint64 asked;              // when the last Hello went out
    uint64 opened;             // when the answer came
    int waiting;               // the size of a first packet that waits for the answer
    unsigned char packet[fc4online::kLongestPlain];
} s_way;

const uint64 kAskAgain = 250;  // ms
const uint64 kPatience = 3000;  // for the answer to a sealed Syn: a server that was started again doesn't know the keys

static bool SameAddress(const sockaddr_4& a, const sockaddr_4& b) { return a.address == b.address && a.port == b.port; }

// The library's packets begin with two ports, then the kind in 3 bits; 0 is Syn, the first of a connection.
static bool IsSyn(const unsigned char* data, unsigned int size) { return size > 2 && (data[2] & 7) == 0; }

static void Seal_(uint64 socket, const unsigned char* data, int size) {
    unsigned char sealed[fc4online::kLongestPlain + fc4online::kSealedMore];
    if (int n = s_way.seal.Protect(data, size, sealed))
        sendto(socket, sealed, n, 0, &s_way.server, sizeof(s_way.server));  // what isn't sent is as good as lost, and comes again
}

// A new connection of the library is one of ours. Its repeated Syns aren't.
static void SendSealed(uint64 socket, const unsigned char* data, unsigned int size, const sockaddr_4& to) {
    const uint64 now = GetTickCount64();
    const bool isSyn = IsSyn(data, size);
    if (!s_way.isStarted || !SameAddress(s_way.server, to) || (isSyn && (s_way.isUsed || (s_way.seal.IsOpen() && now - s_way.opened > kPatience)))) {
        fc4online::Key random;
        if (!SystemFunction036(random, sizeof(random)))
            return;
        s_way.seal.Start(Online()->server_key, random);
        __builtin_memset(random, 0, sizeof(random));
        s_way.server = to;
        s_way.isStarted = true;
        s_way.isUsed = false;
        s_way.waiting = 0;
        s_way.asked = now - kAskAgain;
    }
    if (s_way.seal.IsOpen()) {
        s_way.isUsed |= !isSyn;
        Seal_(socket, data, (int)size);
        return;
    }
    if (size <= sizeof(s_way.packet)) {
        __builtin_memcpy(s_way.packet, data, size);
        s_way.waiting = (int)size;
    }
    if (now - s_way.asked >= kAskAgain) {
        s_way.asked = now;
        sendto(socket, s_way.seal.Hello(), fc4online::kHelloSize, 0, &to, sizeof(to));
    }
}

// 1820AD240
int rdv::Socket::Send(unsigned char* data, unsigned int size, InetAddress* to, IOCompletionContext* context) {
    if (!Online())
        return OriginalSend(this, data, size, to, context);
    context->socket = this;
    context->kind = 2;
    context->data = data;
    context->size = size;
    if (data) {
        context->buffer = data;
        context->bufferSize = size;
    }
    context->address = to;
    {
        Lock lock(s_way.lock);
        SendSealed(*(uint64*)((char*)this + 0x90), context->buffer, context->bufferSize, to->address);
    }
    // it is over at once, which the library waits for as if Windows had said so
    context->done = context->bufferSize;
    context->error = 0;
    context->state = 2;
    context->kind = 0;
    WSASetEvent(context->event);
    return 0;
}

// 1820D50F0
bool rdv::UDPTransport::FillPacketQueueFromBuffer(QueuingSocket* socket, Buffer* buffer, const InetAddress* from) {
    if (Online()) {
        Lock lock(s_way.lock);
        if (!s_way.isStarted || !SameAddress(s_way.server, from->address))
            return true;
        const bool wasOpen = s_way.seal.IsOpen();
        const int size = s_way.seal.Take(buffer->m_pData, (int)buffer->GetContentSize());
        if (!wasOpen && s_way.seal.IsOpen()) {
            s_way.opened = GetTickCount64();
            if (s_way.waiting)
                Seal_(*(uint64*)((char*)socket + 0x90), s_way.packet, s_way.waiting);
            s_way.waiting = 0;
        }
        if (!size)
            return true;
        buffer->SetContentSize(size);
    }
    return OriginalFill(this, socket, buffer, from);
}
