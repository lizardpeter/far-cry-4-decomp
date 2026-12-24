// CEntityResContainer: everything an entity's components have loaded.
#pragma once
#include "code/engineservices/resources/resourcecontainer.h"

class CEntity;

class CEntityResContainer : public CResourceContainer {
public:
    __forceinline CEntityResContainer(CEntity* owner) : m_owner(owner), m_isNotifyingUnload(false) {}

    static const SHierarchyInfo* GetClassHierarchyInfo();
    const SHierarchyInfo* GetHierarchyInfo() const override;
    void OnIsUnloaded() override;
    void OnIsLoaded() override;

private:
    CEntity* m_owner;
    bool m_isNotifyingUnload;
};
FC4_SIZE(CEntityResContainer, 0x50);
