// OnlineCore/src/Transport/UDP: Packet.h, PacketIn.h, PacketOut.h, and the settings of a stream they use
#pragma once
#include "external/technology-group/online/rendezvous/onlinecore/core/bytestream.h"
#include "external/technology-group/online/rendezvous/onlinecore/core/encryption.h"

namespace rdv {
class CompressionAlgorithm : public RootObject {
public:
    enum CompressStatus { CompressSuccess };
    enum DecompressStatus { DecompressSuccess, DecompressFailure };  // the second is our name
    virtual ~CompressionAlgorithm();
    CompressStatus Compress(const Buffer& oIn, Buffer* pOut);
    DecompressStatus Decompress(Buffer* pBuffer);

private:
    virtual CompressStatus CompressImpl(const Buffer& oIn, Buffer* pOut) = 0;
    virtual DecompressStatus DecompressImpl(const Buffer& oIn, Buffer* pOut) = 0;

    unsigned int m_uiBytesIn;  // our names
    unsigned int m_uiBytesOut;
    CriticalSection m_oCriticalSection;
    char unk_38[0x90];
};
FC4_SIZE(CompressionAlgorithm, 0xC8);

// The first byte of the compressed data is how many times larger the data was, rounded up, or 0 if it is stored as it was.
class ZLibCompression : public CompressionAlgorithm {
public:
    virtual ~ZLibCompression();

private:
    virtual CompressStatus CompressImpl(const Buffer& oIn, Buffer* pOut);
    virtual DecompressStatus DecompressImpl(const Buffer& oIn, Buffer* pOut);

    class Impl;
    Impl* m_pImpl;
};
FC4_SIZE(ZLibCompression, 0xD0);

class StreamSettings {
public:
    unsigned int m_uiChecksumOffset;  // the checksum of the access key
    CompressionAlgorithm* m_pCompressionAlgorithm;
    EncryptionAlgorithm* m_pEncryptionAlgorithm;
    uint64 unk_18;
    bool m_bBundling;  // of StreamBundling, at +18
};
FC4_OFFSET(StreamSettings, m_bBundling, 0x20);

class Stream {
public:
    enum Type { NbTypes = 9 };
    static StreamSettings& GetSettings(Type eType);
};

// One packet of the reliable protocol. m_byTypeAndFlags: the type in the low 3 bits, then the flags.
class Packet : public RefCountedObject {
public:
    enum Type { Syn, Connect, Data, Disconnect, Ping, User, Raw = 7 };
    enum Flag { FlagAck = 0x08, FlagReliable = 0x10, FlagNeedAck = 0x20, FlagHasSize = 0x40 };

    __forceinline Type GetType() const { return (Type)(m_byTypeAndFlags & 7); }
    __forceinline Stream::Type GetStreamType() const { return (Stream::Type)(m_bySource >> 4); }

    void* unk_10[2];
    unsigned char m_bySource;       // stream type << 4 | port
    unsigned char m_byDestination;
    unsigned char m_byTypeAndFlags;
    unsigned char m_bySessionID;
    unsigned int m_uiSignature;
    unsigned short m_uiSequence;
    unsigned int m_uiConnectionSignature;
    unsigned char m_byFragment;
    Buffer* m_pPayload;
    char m_oAddress[0x80];
    char unk_c0[0x20];
    Buffer* m_pKey;                 // for one packet alone; null: the algorithm's
};
FC4_OFFSET(Packet, m_bySource, 0x20);
FC4_OFFSET(Packet, m_uiSignature, 0x24);
FC4_OFFSET(Packet, m_uiSequence, 0x28);
FC4_OFFSET(Packet, m_uiConnectionSignature, 0x2C);
FC4_OFFSET(Packet, m_byFragment, 0x30);
FC4_OFFSET(Packet, m_pPayload, 0x38);
FC4_OFFSET(Packet, m_pKey, 0xE0);

class PacketIn : public Packet {
public:
    bool Unpack(ByteStream* pStream, unsigned int* puiSize, bool bLeaveEncrypted);
    bool Decrypt();

    bool m_bEncrypted;
};
FC4_OFFSET(PacketIn, m_bEncrypted, 0xE8);

class PacketOut : public Packet {
public:
    bool Pack(ByteStream* pStream);
    bool IsBundlable();
};
}  // namespace rdv
