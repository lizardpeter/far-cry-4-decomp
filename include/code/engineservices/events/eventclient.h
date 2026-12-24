// Who receives events: a CEventClientBase is a function, chosen by its class, that OnEvent calls.
#pragma once
#include "code/core/containers/vectormap.h"
#include "code/engineservices/engineevent.h"

class CEventClientBase {
public:
    typedef bool (CEventClientBase::*EventFunction)(const CBaseEvent& event);  // our name

    __forceinline bool OnEvent(const CBaseEvent& event) { return (this->*m_eventFunc)(event); }

protected:
    __forceinline CEventClientBase(EventFunction eventFunc) : m_eventFunc(eventFunc) {}

    EventFunction m_eventFunc;
};
FC4_SIZE(CEventClientBase, 8);

// Which function of a class takes which event (partial).
class CEventClientDef {
public:
    class UnknownType {};
    struct DispatchEntry {
        bool (UnknownType::*m_receiver)(const CBaseEvent& event);  // our names
        const CDynamicType::SHierarchyInfo* m_eventType;
    };

    ndVector<Pair<CStringID, DispatchEntry>> m_table;  // sorted by event ID
};
FC4_SIZE(CEventClientDef, 0x10);

// One object, through its class's definition.
class CEventClient : public CEventClientBase {
public:
    CEventClient();
    ~CEventClient();
    bool OnEventPrivate(const CBaseEvent& event);
    // An empty definition of its own when `def` is null.
    __forceinline void SetClient(CEventClientDef::UnknownType* client, CEventClientDef* def) {  // our name
        ReleaseDef();
        m_client = client;
        m_ownsDef = def == nullptr;
        m_clientDef = def ? def : new (CMemMng::NMalloc(sizeof(CEventClientDef), 0)) CEventClientDef;
    }

private:
    __forceinline void ReleaseDef() {  // our name
        if (m_clientDef && m_ownsDef) {
            m_clientDef->m_table.ClearAndFree();
            CMemMng::NFree(m_clientDef);
            m_clientDef = nullptr;
            m_ownsDef = false;
        }
    }

    CEventClientDef* m_clientDef;
    CEventClientDef::UnknownType* m_client;
    bool m_ownsDef;
};
FC4_SIZE(CEventClient, 0x20);
