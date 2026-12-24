// CBaseEvent: what entities and components tell each other. An event is found by its ID, the CRC of its class's name or
// of the name given to it.
#pragma once
#include "code/engineservices/nomadobject/nomadobject.h"

class CResourceContainer;

class CBaseEvent : public CNomadObject {
    DECLARE_NOMAD_OBJECT(CBaseEvent, CNomadObject)

    enum SerializationState { SerializationState_None, SerializationState_Saving, SerializationState_Loading };

    __forceinline CBaseEvent()
        : m_eventNameId(0), m_serializationState(SerializationState_None), m_supportDualComp(false), m_filterFlags(1) {}
    __forceinline CBaseEvent(const char* name)
        : m_serializationState(SerializationState_None), m_supportDualComp(false), m_filterFlags(1) {
        SetEventName(name);
    }

    virtual XmlNodeRef GetParamsType();
    virtual CBaseEvent* Clone() const = 0;
    virtual bool AlwaysTrigger() const;
    virtual bool AddResourcesToContainer(CResourceContainer* container);
    virtual void SetLength(float length);
    virtual float GetLength();
    virtual void Send() = 0;

    const ndStringBase<char>& GetEventName() const;
    void SetEventName(const char* name);
    unsigned short GetFilterFlags() const;
    __forceinline bool IsDualComponentSupported() const { return m_supportDualComp; }

private:
    virtual CStringID PrivateGetEventID() const;

protected:
    uint32 m_eventNameId;  // in the bank of names
    CStringID m_eventID;   // not set until the event is sent
    SerializationState m_serializationState;
    bool m_supportDualComp;
    unsigned short m_filterFlags;  // the game modes it counts in

    static __forceinline void CheckLayout() {
        FC4_OFFSET(CBaseEvent, m_eventID, 0xC);
        FC4_OFFSET(CBaseEvent, m_filterFlags, 0x16);
    }
};
FC4_SIZE(CBaseEvent, 0x18);
