// The engine's run-time types (partial).
#pragma once
#include "code/core/strings/stringid.h"

class CDynamicType {
public:
    struct SHierarchyInfo {
        const char* m_typeName;
        uint32 m_hierarchyLevel;  // how many of m_hierarchy are used
        uint32 unk_0C;
        CStringID m_hierarchy[16];  // from CDynamicType's first descendant down to the type itself
    };

    virtual ~CDynamicType();
    virtual const SHierarchyInfo* GetHierarchyInfo() const;
};

// LEVEL: where T is in its own hierarchy.
template <typename T, int LEVEL>
__forceinline T* DynamicCast(CDynamicType* object) {
    if (!object)
        return nullptr;
    const CStringID& type = T::GetClassHierarchyInfo()->m_hierarchy[LEVEL];
    const CDynamicType::SHierarchyInfo* info = object->GetHierarchyInfo();
    return info->m_hierarchyLevel > uint32(LEVEL) && info->m_hierarchy[LEVEL].m_value == type.m_value
               ? static_cast<T*>(object)
               : nullptr;
}
