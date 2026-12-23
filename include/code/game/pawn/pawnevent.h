// code/game/pawn/pawnevent.h (partial)
#pragma once
#include "code/core/containers/string.h"
#include "code/engine/entity/component/cameracomponent.h"

class CPawnEvent : public CBaseEvent {
public:
    enum EventType { EVENT_CAMERA_UPDATED = 0x29 };  // our name

    CPawnEvent(const char* name, EventType type);

    EntityId m_targetEntityId;
    EventType m_type;
    ndStringBase<char> m_arguments[6];
    char unk_58[0x28];
};
FC4_OFFSET(CPawnEvent, m_arguments, 0x28);
