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
    uint64 m_newest, m_window;   // the highest number received, and which of the 64 up to it were
    unsigned char m_hello[kHelloSize];
};
}  // namespace fc4online
