// OnlineCore/src/Transport/UDP/PacketOut.cpp
#include "external/technology-group/online/rendezvous/onlinecore/transport/packet.h"

namespace rdv {
// 1820CDD60  external/technology-group/online/rendezvous/onlinecore/src/transport/udp/packetout.cpp:76
bool PacketOut::Pack(ByteStream* pStream) {
    if (GetType() == Raw) {
        pStream->AppendRaw(m_pPayload->m_pData, m_pPayload->GetContentSize());
        return true;
    }
    if (IsBundlable())
        m_byTypeAndFlags |= FlagHasSize;
    if (!pStream->AppendRaw(&m_bySource, 1) || !pStream->AppendRaw(&m_byDestination, 1)
        || !pStream->AppendRaw(&m_byTypeAndFlags, 1) || !pStream->AppendRaw(&m_bySessionID, 1)
        || !pStream->AppendRaw((unsigned char*)&m_uiSignature, sizeof(m_uiSignature)))
        return false;
    pStream->AppendRaw((unsigned char*)&m_uiSequence, sizeof(m_uiSequence));
    if (GetType() == Syn || GetType() == Connect)
        pStream->AppendRaw((unsigned char*)&m_uiConnectionSignature, sizeof(m_uiConnectionSignature));
    if (GetType() == Data)
        pStream->AppendRaw(&m_byFragment, 1);

    Buffer* pPacket = pStream->m_pBuffer;
    Stream::Type eStream = GetStreamType();
    if (m_pPayload) {
        CompressionAlgorithm* pCompression = Stream::GetSettings(eStream).m_pCompressionAlgorithm;
        Buffer oCompressed(m_pPayload->GetContentSize() + 0x40);
        const Buffer* pPayload = m_pPayload;
        if (pCompression) {
            pCompression->Compress(*m_pPayload, &oCompressed);
            pPayload = &oCompressed;
        }
        EncryptionAlgorithm* pEncryption = Stream::GetSettings(eStream).m_pEncryptionAlgorithm;
        if (m_pKey)
            pEncryption->SetKey(m_pKey->m_pData, m_pKey->GetContentSize());
        Buffer oEncrypted(pPayload->GetContentSize());
        if (pEncryption) {
            pEncryption->Encrypt(*pPayload, &oEncrypted);
            pPayload = &oEncrypted;
        }
        if (m_byTypeAndFlags & FlagHasSize) {
            unsigned short uiSize = (unsigned short)pPayload->GetContentSize();
            pStream->AppendRaw((unsigned char*)&uiSize, sizeof(uiSize));
        }
        pStream->AppendRaw(pPayload->m_pData, pPayload->GetContentSize());
    } else if (m_byTypeAndFlags & FlagHasSize) {
        unsigned short uiSize = 0;
        pStream->AppendRaw((unsigned char*)&uiSize, sizeof(uiSize));
    }

    unsigned int uiOffset = Stream::GetSettings(eStream).m_uiChecksumOffset;
    unsigned int uiCheckSum = pPacket->ComputeCheckSum(pPacket->GetContentSize(), uiOffset);
    pStream->AppendRaw((unsigned char*)&uiCheckSum, sizeof(uiCheckSum));
    return true;
}

// 1820C8D10  external/technology-group/online/rendezvous/onlinecore/src/transport/udp/packetout.cpp:192
bool PacketOut::IsBundlable() {
    if (GetType() == Raw)
        return false;
    return Stream::GetSettings(GetStreamType()).m_bBundling;
}
}  // namespace rdv
