// CLoadingInProgressComponent: stands in for the mission component while the entity's own are being loaded.
#pragma once
#include "code/engine/entity/component/entitycomponent.h"

struct CLayerId {  // our names for the two
    uint64 m_layerId;
    CStringID m_categoryId;
};
FC4_SIZE(CLayerId, 0x10);

class CLoadingInProgressComponent : public CEntityComponent {
    DECLARE_NOMAD_OBJECT(CLoadingInProgressComponent, CEntityComponent)

    __forceinline const CLayerId& GetLayerID() const { return m_layerID; }
    __forceinline int GetSectorIndex() const { return m_sectorIndex; }

private:
    CLayerId m_layerID;
    int m_sectorIndex;
};
FC4_SIZE(CLoadingInProgressComponent, 0x30);
