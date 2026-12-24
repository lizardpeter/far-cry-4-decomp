// OnlineCore/src/Transport/Interface/Message.cpp
#include "external/technology-group/online/rendezvous/onlinecore/transport/message.h"

namespace rdv {
// 1820CF2E0  external/technology-group/online/rendezvous/onlinecore/src/transport/interface/message.cpp:116
Buffer* Message::GetBuffer() {
    SetSize();
    return m_pBuffer;
}

// 1820CAD00  external/technology-group/online/rendezvous/onlinecore/src/transport/interface/message.cpp:128
void Message::SetSize() {
    unsigned int uiSize = m_pBuffer->GetContentSize();
    m_pBuffer->Clear();
    unsigned int uiPayloadSize = uiSize - c_uiHeaderSize;
    m_pBuffer->AppendData(&uiPayloadSize, sizeof(uiPayloadSize), Buffer::c_uiAtEnd);
    m_pBuffer->SetContentSize(uiSize);
}

// 1820AE1C0  external/technology-group/online/rendezvous/onlinecore/src/transport/interface/message.cpp:149
unsigned int Message::GetPayloadSize() const {
    return m_pBuffer->GetContentSize() - c_uiHeaderSize;
}

// 1820C81A0  external/technology-group/online/rendezvous/onlinecore/src/transport/interface/message.cpp:163
void Message::AddDataFromMessage(const Message& oMessage) {
    unsigned int uiSize = oMessage.GetPayloadSize();
    AppendRaw(oMessage.m_pBuffer->m_pData + c_uiHeaderSize, uiSize);
}
}  // namespace rdv
