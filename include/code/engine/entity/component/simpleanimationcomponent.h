// (partial)
#pragma once
#include "code/engine/entity/component/entitycomponent.h"

class CSimpleAnimationComponent : public CEntityComponent {
public:
    static const SHierarchyInfo* GetClassHierarchyInfo();  // the fourth level

    // The copy that is drawn in the other view, bound to `parent`.
    CSimpleAnimationComponent* CreateDualComponent(TEntityHandle<CEntity> parent);
};
