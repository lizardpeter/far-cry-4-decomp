// RegisterProperties isn't here yet: it also registers the class with Lua.
#include "code/engine/entity/component/entitycomponent.h"
#include "code/engine/entity/entityupdatemanager.h"
#include "code/engineservices/events/eventclient.h"

CNomadObjectDescriptorBSS CEntityComponent::ms_descriptor;

// 180673040  code/engine/entity/component/entitycomponent.cpp:7
bool CEntityComponent::IsAScriptKindOf(int scriptTag) { return ms_descriptor.GetScriptTag() == scriptTag; }

// 18069A6F0  code/engine/entity/component/entitycomponent.cpp:7
const CNomadObjectDescriptor& CEntityComponent::GetDescriptor() const {
    RegisterProperties();
    return ms_descriptor.Get();
}

// 180673050  code/engine/entity/component/entitycomponent.cpp:20
void CEntityComponent::s_CreateEventClientDef(CEventClientDef* def) {
    if (!def || def == &ms_eventDef)
        ms_eventDefInitiated = true;
}

// 180674370  code/engine/entity/component/entitycomponent.cpp:34
CEntityComponent::CEntityComponent() : m_dynamic(true), m_hasBeenInjected(false), m_updateFlags(EEntityUpdateFlags_None) {}

// 1806743D0  code/engine/entity/component/entitycomponent.cpp:41
CEntityComponent::~CEntityComponent() {}

// 18134FC70  code/engine/entity/component/entitycomponent.cpp:48
const char* CEntityComponent::GetAliasName() const { return ""; }

// 180673070  code/engine/entity/component/entitycomponent.cpp:57
const char* CEntityComponent::GetObjectTypeNameThis() const { return GetObjectTypeName(); }

// 180673080  code/engine/entity/component/entitycomponent.cpp:67
bool CEntityComponent::GetHasAliasName() const {
    const char *alias = GetAliasName(), *none = "";
    while (*alias && *alias == *none)
        alias++, none++;
    return *alias != *none;
}

// 180674410  code/engine/entity/component/entitycomponent.cpp:77
void CEntityComponent::SetUpdateFlags(unsigned int updateFlags) {
    if (GetUpdateFlags() == updateFlags)
        return;
    const bool hasEntity = m_entity.IsValid();
    if (hasEntity && GetUpdateFlags() != EEntityUpdateFlags_None)
        CEntityUpdateManager::GetInstance()->UnregisterForUpdate(this);
    m_updateFlags = updateFlags;
    if (hasEntity && updateFlags != EEntityUpdateFlags_None)
        CEntityUpdateManager::GetInstance()->RegisterForUpdate(this);
}
