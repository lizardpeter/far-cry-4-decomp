#include "code/engine/entity/baseentity.h"
#include "code/engine/entity/entitysystem.h"
#include "code/engineservices/nomadobject/member.h"
#include "code/engineservices/nomadobject/virtualmember.h"

// Instantiated elsewhere: the original's are used until its type handlers for IDs are reconstructed.
template <> template <>
void CVirtualMemberFactory<GenericTypeHandler, ePropertyLoad | ePropertySave>::Create<CBaseEntity, EntityId>(
    const char* propertyName, void (CBaseEntity::*Set)(EntityId), EntityId (CBaseEntity::*Get)() const,
    UiGenericType* uiWrapper);
template <> template <>
void CVirtualMemberFactory<GenericTypeHandler, ePropertySave>::Create<CBaseEntity, const CStringID&>(
    const char* propertyName, void (CBaseEntity::*Set)(const CStringID&), const CStringID& (CBaseEntity::*Get)() const,
    UiGenericType* uiWrapper);

// 180723FA0, 1807233F0  code/engine/entity/baseentity.cpp:13
BEGIN_NOMAD_PROPERTIES(CBaseEntity)
    CMemberFactory::Create<GenericTypeHandler>(g_kAttrName_EntityName, NOMAD_MEMBER(CBaseEntity, m_name, 3), nullptr);
    CVirtualMemberFactory<GenericTypeHandler, 3>::Create<CBaseEntity, EntityId>(
        g_kAttrName_EntityId, &CBaseEntity::SetSerializationId, &CBaseEntity::GetSerializationId, nullptr);
    CVirtualMemberFactory<GenericTypeHandler, 2>::Create<CBaseEntity, const CStringID&>(
        g_kAttrName_EntityClassId, &CBaseEntity::SetObjectTypeIdThis, &CBaseEntity::GetObjectTypeIdThis, nullptr);
END_NOMAD_PROPERTIES

// 1814F19E0  code/engine/entity/baseentity.cpp  The class is given when the entity is made; its line isn't known.
void CBaseEntity::SetObjectTypeIdThis(const CStringID&) {}

// 1806FC4C0  code/engine/entity/baseentity.cpp:47
const CStringID& CBaseEntity::GetObjectTypeIdThis() const { return GetObjectTypeId(); }

// 1806FB480  code/engine/entity/baseentity.cpp:57
EntityId CBaseEntity::GetSerializationId() const { return m_ID; }

// 1807222C0  code/engine/entity/baseentity.cpp:62
void CBaseEntity::SetSerializationId(EntityId id) {
    if (!CEntitySystem::GetInstance()->GetIDGenerator()->IsTemporary(id))
        CEntitySystem::GetInstance()->ChangeGenericEntityID(m_handle, id);
}
