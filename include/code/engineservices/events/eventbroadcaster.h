// CEventBroadcaster: passes events on to any number of clients.
#pragma once
#include "code/engineservices/events/eventclient.h"

class CEventBroadcaster : public CEventClientBase {
public:
    CEventBroadcaster();
    __forceinline ~CEventBroadcaster() {}

    void RegisterClient(CEventClientBase* client);
    void UnregisterClient(CEventClientBase* client);
    __forceinline uint32 ClientCount() const { return m_clients.Size(); }

    DUNIA_NEW

private:
    bool OnEventPrivate(const CBaseEvent& event);

    ndVector<CEventClientBase*> m_clients;  // a sorted ndVectorSet in the original
};
FC4_SIZE(CEventBroadcaster, 0x18);
