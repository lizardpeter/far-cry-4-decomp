#include "external/technology-group/online/rendezvous/onlinecore/core/bytestream.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(bool, OriginalExtractRaw, "?ExtractRaw@ByteStream@rdv@@QEAA_NPEAEI@Z", rdv::ByteStream* self,
             unsigned char* pData, unsigned int uiSize);

namespace rdv {
// P0121 (B0184)
// The readers of single values don't look at the result, so a message that ends early gave them whatever was on the stack.
// Now it gives 0. Longer data is left alone: its reader may count on nothing being written when there isn't enough.
bool ByteStream::ExtractRaw(unsigned char* pData, unsigned int uiSize) {
    unsigned int uiContentSize = m_pBuffer->GetContentSize();  // the position can be behind it, which the original takes for room
    bool bFits = m_uiPosition <= uiContentSize && uiContentSize - m_uiPosition >= uiSize;
    if (OriginalExtractRaw(this, pData, uiSize) && bFits)
        return true;
    if (uiSize <= 8)
        memset(pData, 0, uiSize);
    return false;
}
}  // namespace rdv
