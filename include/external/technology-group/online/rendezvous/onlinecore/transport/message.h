// OnlineCore/src/Transport/Interface/Message.h
#pragma once
#include "external/technology-group/online/rendezvous/onlinecore/core/bytestream.h"

namespace rdv {
// A ByteStream that starts with the size, in 32 bits, of what follows it.
class Message : public ByteStream {
public:
    Buffer* GetBuffer();
    unsigned int GetPayloadSize() const;
    void SetSize();
    void AddDataFromMessage(const Message& oMessage);

    static const unsigned int c_uiHeaderSize = 4;
    char unk_20[0x40];
};
FC4_SIZE(Message, 0x60);
}  // namespace rdv
