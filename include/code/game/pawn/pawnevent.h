// code/game/pawn/pawnevent.h (partial)
#pragma once
#include "code/core/containers/string.h"
#include "code/engine/entity/entityevent.h"
#include "code/core/math/angle3.h"

class CPawnEvent : public CEntityEvent {
    DECLARE_NOMAD_OBJECT(CPawnEvent, CEntityEvent)

    enum EventType { EVENT_CAMERA_UPDATED = 0x29 };  // our name

    CPawnEvent(const char* name, EventType type);
    ~CPawnEvent() override;
    bool AlwaysTrigger() const override;

    EventType m_type;
    ndStringBase<char> m_arguments[6];
    char unk_58[0x28];
};
FC4_OFFSET(CPawnEvent, m_arguments, 0x28);
