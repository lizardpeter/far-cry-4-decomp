#include "online/seal.h"
#include "external/monocypher/src/monocypher.h"

namespace fc4online {
namespace {
const char kProtocol[] = "Noise_NK_25519_ChaChaPoly_BLAKE2b";
const char kPrologue[] = "FC4S1";
const unsigned char kMagic[4] = {'F', 'C', '4', 'S'};
enum { kHelloKind = 1, kAnswerKind = 2, kDataKind = 3 };
const int kHash = 64, kBlock = 128, kTag = 16;

void Copy(void* to, const void* from, int size) { __builtin_memcpy(to, from, size); }

void MixHash(unsigned char* hash, const void* data, int size) {
    crypto_blake2b_ctx c;
    crypto_blake2b_init(&c, kHash);
    crypto_blake2b_update(&c, hash, kHash);
    crypto_blake2b_update(&c, (const unsigned char*)data, size);
    crypto_blake2b_final(&c, hash);
}

// HMAC (RFC 2104), which Noise asks for, not BLAKE2b's own way of having a key.
void Hmac(unsigned char* out, const unsigned char* key, const unsigned char* data, int size) {
    unsigned char pad[kBlock], inner[kHash];
    for (int i = 0; i < kBlock; ++i)
        pad[i] = (i < kHash ? key[i] : 0) ^ 0x36;
    crypto_blake2b_ctx c;
    crypto_blake2b_init(&c, kHash);
    crypto_blake2b_update(&c, pad, kBlock);
    crypto_blake2b_update(&c, data, size);
    crypto_blake2b_final(&c, inner);
    for (int i = 0; i < kBlock; ++i)
        pad[i] ^= 0x36 ^ 0x5C;
    crypto_blake2b_init(&c, kHash);
    crypto_blake2b_update(&c, pad, kBlock);
    crypto_blake2b_update(&c, inner, kHash);
    crypto_blake2b_final(&c, out);
    crypto_wipe(pad, sizeof(pad));
    crypto_wipe(inner, sizeof(inner));
}

// Noise's HKDF with two outputs.
void Derive(const unsigned char* chain, const unsigned char* input, int size, unsigned char* first, unsigned char* second) {
    unsigned char key[kHash], text[kHash + 1];
    Hmac(key, chain, input, size);
    const unsigned char one = 1;
    Hmac(text, key, &one, 1);
    text[kHash] = 2;
    unsigned char last[kHash];
    Hmac(last, key, text, sizeof(text));
    Copy(first, text, kHash);
    Copy(second, last, kHash);
    crypto_wipe(key, sizeof(key));
    crypto_wipe(text, sizeof(text));
    crypto_wipe(last, sizeof(last));
}

void Nonce(unsigned char (&nonce)[12], uint64 number) {
    __builtin_memset(nonce, 0, 4);
    Copy(nonce + 4, &number, 8);
}

// `out` gets the text and then its tag.
void Encrypt(const unsigned char* key, uint64 number, const unsigned char* more, int moreSize, const unsigned char* text, int size,
             unsigned char* out) {
    unsigned char nonce[12];
    Nonce(nonce, number);
    crypto_aead_ctx c;
    crypto_aead_init_ietf(&c, key, nonce);
    crypto_aead_write(&c, out, out + size, more, moreSize, text, size);
    crypto_wipe(&c, sizeof(c));
}

bool Decrypt(const unsigned char* key, uint64 number, const unsigned char* more, int moreSize, const unsigned char* sealed, int size,
             unsigned char* out) {
    unsigned char nonce[12];
    Nonce(nonce, number);
    crypto_aead_ctx c;
    crypto_aead_init_ietf(&c, key, nonce);
    const bool good = crypto_aead_read(&c, out, sealed + size - kTag, more, moreSize, sealed, size - kTag) == 0;
    crypto_wipe(&c, sizeof(c));
    return good;
}
}  // namespace

bool Window::IsNew(uint64 number) const {
    const uint64 at = number + 1, behind = m_newest - at;
    return at && (at > m_newest || (behind < 64 && !(m_seen >> behind & 1)));
}

void Window::Take(uint64 number) {
    const uint64 at = number + 1;
    if (at > m_newest) {
        const uint64 ahead = at - m_newest;
        m_seen = ahead < 64 ? m_seen << ahead | 1 : 1;
        m_newest = at;
    } else {
        m_seen |= 1ull << (m_newest - at);
    }
}

void Seal::Start(const Key& server, const Key& random) {
    crypto_wipe(this, sizeof(*this));
    Copy(m_ephemeral, random, 32);
    Copy(m_hash, kProtocol, sizeof(kProtocol) - 1);  // shorter than a hash, so it is one with zeros behind it
    Copy(m_chain, m_hash, kHash);
    MixHash(m_hash, kPrologue, sizeof(kPrologue) - 1);
    MixHash(m_hash, server, 32);

    // -> e, es
    Copy(m_hello, kMagic, 4);
    m_hello[4] = kHelloKind;
    unsigned char* e = m_hello + 5;
    crypto_x25519_public_key(e, m_ephemeral);
    MixHash(m_hash, e, 32);
    unsigned char shared[32], key[kHash];
    crypto_x25519(shared, m_ephemeral, server);
    Derive(m_chain, shared, 32, m_chain, key);
    Encrypt(key, 0, m_hash, kHash, nullptr, 0, e + 32);
    MixHash(m_hash, e + 32, kTag);
    crypto_wipe(shared, sizeof(shared));
    crypto_wipe(key, sizeof(key));
    m_state = Waiting;  // the last 4 bytes stay 0: no answer may be longer than what it answers
}

// <- e, ee
bool Seal::TakeAnswer(const unsigned char* data, int size) {
    if (m_state != Waiting || size != kHelloSize)
        return false;
    const unsigned char* e = data + 9;
    unsigned char hash[kHash], chain[kHash], key[kHash], shared[32], nothing;
    Copy(hash, m_hash, kHash);  // a wrong answer changes nothing, the right one can still come
    MixHash(hash, e, 32);
    crypto_x25519(shared, m_ephemeral, e);
    Derive(m_chain, shared, 32, chain, key);
    const bool good = Decrypt(key, 0, hash, kHash, e + 32, kTag, &nothing);
    if (good) {
        unsigned char send[kHash], receive[kHash];
        Derive(chain, nullptr, 0, send, receive);
        Copy(m_send, send, 32);
        Copy(m_receive, receive, 32);
        crypto_wipe(send, sizeof(send));
        crypto_wipe(receive, sizeof(receive));
        crypto_wipe(m_ephemeral, sizeof(m_ephemeral));
        crypto_wipe(m_chain, sizeof(m_chain));
        Copy(&m_session, data + 5, 4);
        m_state = Open;
    }
    crypto_wipe(shared, sizeof(shared));
    crypto_wipe(chain, sizeof(chain));
    crypto_wipe(key, sizeof(key));
    return good;
}

int Seal::Protect(const void* data, int size, unsigned char* out) {
    if (m_state != Open || size <= 0 || size > kLongestPlain)
        return 0;
    Copy(out, kMagic, 4);
    out[4] = kDataKind;
    Copy(out + 5, &m_session, 4);
    Copy(out + 9, &m_sent, 8);
    Encrypt(m_send, m_sent, nullptr, 0, (const unsigned char*)data, size, out + 17);
    ++m_sent;
    return size + kSealedMore;
}

int Seal::Take(unsigned char* data, int size) {
    if (size < kSealedMore || __builtin_memcmp(data, kMagic, 4))
        return 0;
    if (data[4] == kAnswerKind) {
        TakeAnswer(data, size);
        return 0;
    }
    if (data[4] != kDataKind || m_state != Open || size == kSealedMore || size > kLongestPlain + kSealedMore
        || __builtin_memcmp(data + 5, &m_session, 4))
        return 0;
    uint64 number;
    Copy(&number, data + 9, 8);
    if (!m_window.IsNew(number))
        return 0;
    unsigned char plain[kLongestPlain];
    const int left = size - kSealedMore;
    if (!Decrypt(m_receive, number, nullptr, 0, data + 17, left + kTag, plain))
        return 0;
    m_window.Take(number);
    Copy(data, plain, left);
    return left;
}

void PublicKey(Key& out, const Key& secret) { crypto_x25519_public_key(out, secret); }

bool PairSeal::Start(const Key& secret, const Key& own, unsigned int ownAddress, const Key& peer, unsigned int peerAddress) {
    crypto_wipe(this, sizeof(*this));
    unsigned char shared[32], keys[kHash], any = 0;
    crypto_x25519(shared, secret, peer);
    for (unsigned char byte : shared)
        any |= byte;
    const bool first = ownAddress < peerAddress;  // both have to name them in the same order
    const char label[] = "FC4 player to player 1";
    crypto_blake2b_ctx c;
    crypto_blake2b_init(&c, kHash);
    crypto_blake2b_update(&c, (const unsigned char*)label, sizeof(label));
    crypto_blake2b_update(&c, shared, 32);
    crypto_blake2b_update(&c, first ? own : peer, 32);
    crypto_blake2b_update(&c, first ? peer : own, 32);
    crypto_blake2b_update(&c, (const unsigned char*)(first ? &ownAddress : &peerAddress), 4);
    crypto_blake2b_update(&c, (const unsigned char*)(first ? &peerAddress : &ownAddress), 4);
    crypto_blake2b_final(&c, keys);
    Copy(m_send, keys + (first ? 0 : 32), 32);
    Copy(m_receive, keys + (first ? 32 : 0), 32);
    crypto_wipe(shared, sizeof(shared));
    crypto_wipe(keys, sizeof(keys));
    return any != 0;
}

void PairSeal::Protect(unsigned char kind, uint64 number, const void* data, int size, unsigned char* out) const {
    Copy(out, &number, 8);
    Encrypt(m_send, number, &kind, 1, (const unsigned char*)data, size, out + 8);
}

int PairSeal::Take(unsigned char kind, const unsigned char* data, int size, unsigned char* out) {
    if (size < kPairMore)
        return -1;
    uint64 number;
    Copy(&number, data, 8);
    if (!m_window.IsNew(number) || !Decrypt(m_receive, number, &kind, 1, data + 8, size - 8, out))
        return -1;
    m_window.Take(number);
    return size - kPairMore;
}
}  // namespace fc4online
