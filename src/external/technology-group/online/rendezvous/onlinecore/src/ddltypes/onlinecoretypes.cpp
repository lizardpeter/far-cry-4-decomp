// OnlineCore/src/DDLTypes/OnlineCoreTypes.cpp
#include "external/technology-group/online/rendezvous/onlinecore/ddltypes.h"

namespace rdv {
template <class T> static __forceinline void AddValue(Message* pMessage, const T& value) {
    pMessage->Append((const unsigned char*)&value, sizeof(T), 1);
}
template <class T> static __forceinline void ExtractValue(Message* pMessage, T* pValue) {
    pMessage->Extract((unsigned char*)pValue, sizeof(T), 1);
}

// 1820A5290  external/technology-group/online/rendezvous/onlinecore/src/ddltypes/onlinecoretypes.cpp:188
void _Type_qresult::Extract(Message* pMessage, qResult* pValue) {
    int iReturnCode;
    ExtractValue(pMessage, &iReturnCode);
    *pValue = qResult(iReturnCode);
}

// 1820A52D0  external/technology-group/online/rendezvous/onlinecore/src/ddltypes/onlinecoretypes.cpp:378
void _Type_quuid::Add(Message* pMessage, const qUUID& oValue) {
    AddValue(pMessage, oValue.m_uiData1);
    AddValue(pMessage, oValue.m_uiData2);
    AddValue(pMessage, oValue.m_uiData3);
    for (int i = 0; i < 4; ++i)
        AddValue(pMessage, oValue.m_auiData4[i]);
}

// 1820A53A0  external/technology-group/online/rendezvous/onlinecore/src/ddltypes/onlinecoretypes.cpp:388
bool _Type_quuid::Extract(Message* pMessage, qUUID* pValue) {
    unsigned int uiData1;
    unsigned short uiData2, uiData3, auiData4[4];
    ExtractValue(pMessage, &uiData1);
    ExtractValue(pMessage, &uiData2);
    ExtractValue(pMessage, &uiData3);
    for (int i = 0; i < 4; ++i)
        ExtractValue(pMessage, &auiData4[i]);
    pValue->SetFromData(uiData1, uiData2, uiData3, auiData4);
    return true;
}
}  // namespace rdv
