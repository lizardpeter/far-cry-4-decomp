#include "external/technology-group/online/rendezvous/onlinecore/transport/packet.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(rdv::CompressionAlgorithm::DecompressStatus, OriginalDecompress,
             "?DecompressImpl@ZLibCompression@rdv@@EEAA?AW4DecompressStatus@CompressionAlgorithm@2@AEBVBuffer@2@PEAV52@@Z",
             rdv::ZLibCompression* self, const rdv::Buffer& oIn, rdv::Buffer* pOut);

namespace rdv {
// P0110 (B0182). 1820C4750
// Stored data was copied into a buffer of 1024 bytes whatever its size, and data without even the first byte was taken for
// 4 GB of it.
CompressionAlgorithm::DecompressStatus ZLibCompression::DecompressImpl(const Buffer& oIn, Buffer* pOut) {
    unsigned int uiSize = oIn.GetContentSize();
    if (uiSize == 0)
        return DecompressFailure;
    if (oIn.m_pData[0] == 0 && pOut->GetSize() < uiSize - 1)
        pOut->Resize(uiSize - 1);
    return OriginalDecompress(this, oIn, pOut);
}
}  // namespace rdv
