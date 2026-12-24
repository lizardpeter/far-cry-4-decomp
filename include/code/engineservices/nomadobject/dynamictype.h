// The run-time types are in code/core/basic/dynamictype.h. Here: a cast for classes declared without
// DECLARE_DYNAMIC_TYPE, whose level the compiler doesn't know.
#pragma once
#include "code/core/basic/dynamictype.h"

// LEVEL: where T is in its own hierarchy, 0 for a root.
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
