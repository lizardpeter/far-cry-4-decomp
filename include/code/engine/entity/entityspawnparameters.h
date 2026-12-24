// CEntitySpawnInfo: an entity that has been asked for and isn't there yet (partial).
#pragma once
#include "code/engineservices/entity/entityproxy.h"

class CEntitySpawnInfo {
public:
    ~CEntitySpawnInfo();
    void DoSpawnAndDelete();

    EntityId m_entityId;  // the ID it will have
};
