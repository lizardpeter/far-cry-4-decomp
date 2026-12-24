// OnlineCore/src/DDLTypes/OnlineCoreTypes.h: how the basic types go into a Message
#pragma once
#include "external/technology-group/online/rendezvous/onlinecore/transport/message.h"

namespace rdv {
class qUUID : public RootObject {
public:
    void SetFromData(unsigned int uiData1, unsigned short uiData2, unsigned short uiData3,
                     const unsigned short (&auiData4)[4]);
    unsigned int m_uiData1;
    unsigned short m_uiData2;
    unsigned short m_uiData3;
    unsigned short m_auiData4[4];
};
FC4_SIZE(qUUID, 0x10);

class qResult : public RootObject {
public:
    explicit qResult(const int& iReturnCode);
    qResult& operator=(const qResult& other);
    int m_iReturnCode;
    const char* m_szFile;
    int m_iLine;
};
FC4_SIZE(qResult, 0x18);

class _Type_quuid {
public:
    static void Add(Message* pMessage, const qUUID& oValue);
    static bool Extract(Message* pMessage, qUUID* pValue);
};
class _Type_qresult {
public:
    static void Extract(Message* pMessage, qResult* pValue);
};
}  // namespace rdv
