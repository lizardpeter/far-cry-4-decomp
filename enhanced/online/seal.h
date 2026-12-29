// The sealed way to our server: Noise_NK_25519_ChaChaPoly_BLAKE2b (noiseprotocol.org, revision 34) with Monocypher's functions. The other end is
// server/server/src/seal.rs, and docs/online.md has the messages. The client knows the server's public key beforehand, so nobody else can answer;
// each connection has new keys, so whoever gets hold of the server's key later can't read what was recorded.
// No Windows and no game in here: tests/online runs it as the game does.
#pragma once
#include "fc4.h"

namespace fc4online {

typedef unsigned char Key[32];

const int kSealedMore = 33;     // what sealing adds to a datagram
const int kHelloSize = 57;      // the first message, and the server's answer
const int kLongestPlain = 1400;

// Which numbers have come: each counts once, and up to 64 late.
class Window {
public:
    bool IsNew(uint64 number) const;
    void Take(uint64 number);

private:
    uint64 m_newest, m_seen;  // the highest number plus 1, 0 for none yet; and which of the 64 up to it came
};

class Seal {
public:
    // A new connection, with 32 random bytes of its own. The message to send is in Hello() until the answer has come.
    void Start(const Key& server, const Key& random);
    const unsigned char* Hello() const { return m_hello; }
    bool IsOpen() const { return m_state == Open; }

    // The sealed `size` bytes at `out`, which has room for kSealedMore more. 0 if it isn't open or they are too many.
    int Protect(const void* data, int size, unsigned char* out);
    // Takes a datagram from the server. The size of what was in it, now at `data`, or 0 if there is nothing for the game: the answer
    // to Hello(), or something that isn't the server's, or was here before.
    int Take(unsigned char* data, int size);

private:
    bool TakeAnswer(const unsigned char* data, int size);

    enum { None, Waiting, Open } m_state;
    unsigned int m_session;
    Key m_ephemeral;             // our secret, until the answer has come
    unsigned char m_hash[64], m_chain[64];
    Key m_send, m_receive;
    uint64 m_sent;               // the next number of ours
    Window m_window;
    unsigned char m_hello[kHelloSize];
};

const int kPairMore = 24;  // what sealing between two players adds

void PublicKey(Key& out, const Key& secret);

// Between two games. Each makes a key pair at its start and never shows the secret half to anybody. The server gives each the other's public half through
// the sealed ways above, and both work out the same keys, one for each direction: X25519, then BLAKE2b over the result, both public keys and both game
// addresses. A packet is its number (8), the text encrypted (ChaCha20-Poly1305) and the tag (16).
class PairSeal {
public:
    // False for a public key that nobody can have made honestly.
    bool Start(const Key& secret, const Key& own, unsigned int ownAddress, const Key& peer, unsigned int peerAddress);
    // `kind` isn't in the packet, but a packet made as one kind opens only as this one. A number must never be used twice; the caller counts.
    void Protect(unsigned char kind, uint64 number, const void* data, int size, unsigned char* out) const;
    // The size of what was in it, now at `out`; -1 if it isn't the peer's or was here before.
    int Take(unsigned char kind, const unsigned char* data, int size, unsigned char* out);

private:
    Key m_send, m_receive;
    Window m_window;
};
}  // namespace fc4online
