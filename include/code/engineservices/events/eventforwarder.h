// CEventForwarder: one object's event client that hands an event to those of its parts whose definitions take it, through
// a table shared by all objects with the same parts (partial).
#pragma once
#include "code/engineservices/events/eventclient.h"

class CEventForwarderDef;

class CEventForwarder : public CEventClientBase {
public:
    CEventForwarder();
    ~CEventForwarder();
    template <class T> void SetClient(T* client, CEventForwarderDef* def);

private:
    bool OnEventPrivate(const CBaseEvent& event);

    CEventForwarderDef* m_forwarderDef;
    CEventClientDef::UnknownType* m_forwardClient;
    bool m_ownsDef;
};
FC4_SIZE(CEventForwarder, 0x20);
