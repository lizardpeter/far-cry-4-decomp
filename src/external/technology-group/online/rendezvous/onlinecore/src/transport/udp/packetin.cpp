// OnlineCore/src/Transport/UDP/PacketIn.cpp
#include "external/technology-group/online/rendezvous/onlinecore/transport/packet.h"

namespace rdv {
// 1820CD900  external/technology-group/online/rendezvous/onlinecore/src/transport/udp/packetin.cpp:54
// Takes the first packet from a datagram. `puiSize` receives how much of the datagram it was.
bool PacketIn::Unpack(ByteStream* pStream, unsigned int* puiSize, bool bLeaveEncrypted) {
    if (pStream->m_pBuffer->GetContentSize() == 0)
        return false;
    if (!pStream->ExtractRaw(&m_bySource, 1) || !pStream->ExtractRaw(&m_byDestination, 1)
        || !pStream->ExtractRaw(&m_byTypeAndFlags, 1) || !pStream->ExtractRaw(&m_bySessionID, 1)
        || !pStream->ExtractRaw((unsigned char*)&m_uiSignature, sizeof(m_uiSignature)))
        return false;
    unsigned short uiSequence = 0;
    if (!pStream->ExtractRaw((unsigned char*)&uiSequence, sizeof(uiSequence)))
        return false;
    m_uiSequence = uiSequence;
    if ((GetType() == Syn || GetType() == Connect)
        && !pStream->ExtractRaw((unsigned char*)&m_uiConnectionSignature, sizeof(m_uiConnectionSignature)))
        return false;
    if (GetType() == Data && !pStream->ExtractRaw(&m_byFragment, 1))
        return false;

    Buffer* pBuffer = pStream->m_pBuffer;
    unsigned int uiDatagramSize = pBuffer->GetContentSize();
    unsigned int uiCheckSumPosition, uiPacketSize;
    if (m_byTypeAndFlags & FlagHasSize) {
        unsigned short uiPayloadSize = 0;
        if (!pStream->ExtractRaw((unsigned char*)&uiPayloadSize, sizeof(uiPayloadSize)))
            return false;
        uiCheckSumPosition = pStream->m_uiPosition + uiPayloadSize;
        uiPacketSize = uiCheckSumPosition + 4;
        if (uiPacketSize > uiDatagramSize)
            return false;
    } else {
        uiPacketSize = pBuffer->GetContentSize();
        uiCheckSumPosition = uiPacketSize - 4;
    }

    pBuffer->m_uiContentSize = uiPacketSize;
    if (GetStreamType() >= Stream::NbTypes)
        return false;
    unsigned int uiPayloadPosition = pStream->m_uiPosition;
    unsigned int uiCheckSum = 0;
    pStream->SetPosition(uiCheckSumPosition);
    if (!pStream->ExtractRaw((unsigned char*)&uiCheckSum, sizeof(uiCheckSum)))
        return false;
    bool bValid = pBuffer->IsCheckSumValid(uiCheckSum, Stream::GetSettings(GetStreamType()).m_uiChecksumOffset);
    pStream->SetPosition(uiPayloadPosition);
    if (bValid) {
        pBuffer->m_uiContentSize = pBuffer->GetContentSize() - 4;
        m_pPayload->Clear();
        if (pBuffer->GetContentSize() < pStream->m_uiPosition)
            return false;
        bValid = m_pPayload->AppendData(pBuffer->m_pData + pStream->m_uiPosition,
                                        pBuffer->m_uiContentSize - pStream->m_uiPosition, Buffer::c_uiAtEnd);
        if (bValid) {
            if (m_pPayload->GetContentSize() != 0 && bLeaveEncrypted) {
                m_bEncrypted = true;
            } else if (m_pPayload->GetContentSize() != 0) {
                m_bEncrypted = false;
                bValid = Decrypt();
            }
        }
    }
    pBuffer->m_uiContentSize = uiDatagramSize;
    if (puiSize)
        *puiSize = uiPacketSize;
    return bValid;
}

// 1820C8BF0  external/technology-group/online/rendezvous/onlinecore/src/transport/udp/packetin.cpp:241
bool PacketIn::Decrypt() {
    EncryptionAlgorithm* pEncryption = Stream::GetSettings(GetStreamType()).m_pEncryptionAlgorithm;
    if (pEncryption) {
        if (m_bEncrypted) {
            if (!m_pKey)
                return false;
            pEncryption->SetKey(m_pKey->m_pData, m_pKey->GetContentSize());
        }
        if (pEncryption->Decrypt(m_pPayload) != 0)
            return false;
    }
    CompressionAlgorithm* pCompression = Stream::GetSettings(GetStreamType()).m_pCompressionAlgorithm;
    if (pCompression)
        return pCompression->Decompress(m_pPayload) == CompressionAlgorithm::DecompressSuccess;
    return true;
}
}  // namespace rdv
