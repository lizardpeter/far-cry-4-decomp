// CDynamicType: run-time type names and kind-of tests, without RTTI.
#pragma once
#include "code/core/mem/dunianew.h"
#include "code/core/strings/stringid.h"

#pragma clang diagnostic ignored "-Winvalid-offsetof"  // offsets of classes with a vtable are what we check

class CDynamicType {
public:
    struct SHierarchyInfoBase {
        const char* m_typeName;  // null until the class is first asked for
        uint32 m_hierarchyLevel;  // how many entries m_hierarchy has: 1 for a root
    };
    // Every class from the root down to this one, each by its name's ID.
    struct SHierarchyInfo : SHierarchyInfoBase {
        CStringID m_hierarchy[16];

        __forceinline bool IsAKindOf(const CStringID& typeId) const {
            for (uint32 i = 0; i < m_hierarchyLevel; i++) {
                if (m_hierarchy[i] == typeId)
                    return true;
            }
            return false;
        }
    };
    // A class's own SHierarchyInfo, only as long as it needs. No constructor, so that it can be a plain local static.
    template <uint32 Level> struct SHierarchyInfoDecl : SHierarchyInfoBase {
        struct FakeCStringID {
            uint32 m_value;
        };
        FakeCStringID m_hierarchy[Level];

        __forceinline void InternalInitClassHierarchyInfo(const char* typeName, const SHierarchyInfoBase* parentInfo) {
            this->m_typeName = typeName;
            uint32 level = 0;
            if (parentInfo) {
                const FakeCStringID* parent = static_cast<const SHierarchyInfoDecl*>(parentInfo)->m_hierarchy;
                for (; level < parentInfo->m_hierarchyLevel; level++)
                    m_hierarchy[level] = parent[level];
            }
            this->m_hierarchyLevel = level + 1;
            m_hierarchy[level].m_value = CStringID(typeName).GetUniqueID();
        }
    };

    // The empty statement keeps clang from leaving out the vtable pointer that the original writes here.
    virtual ~CDynamicType() {
        ;
    }
    virtual const SHierarchyInfo* GetHierarchyInfo() const = 0;

    // The original also has these out of line.
    const CStringID& GetObjectTypeId() const {  // line 102
        const SHierarchyInfo* info = GetHierarchyInfo();
        return info->m_hierarchy[info->m_hierarchyLevel - 1];
    }
    const char* GetObjectTypeName() const { return GetHierarchyInfo()->m_typeName; }  // line 106
    bool IsAKindOf(const CStringID& typeId) const { return GetHierarchyInfo()->IsAKindOf(typeId); }  // line 139

    DUNIA_NEW

    enum { eHierarchyLevel = 0 };  // our name
};
FC4_SIZE(CDynamicType, 8);
FC4_SIZE(CDynamicType::SHierarchyInfoDecl<1>, 0x18);
FC4_SIZE(CDynamicType::SHierarchyInfo, 0x50);

// In a class derived from CDynamicType. The macros' names are ours: the original's aren't known. The type info is filled
// in the first time it is asked for, parent first.
#define DECLARE_DYNAMIC_TYPE_(Class, ParentInfo)                                                                       \
public:                                                                                                                \
    static __forceinline const char* GetClassTypeName() { return #Class; }                                             \
    static const CDynamicType::SHierarchyInfo* GetClassHierarchyInfo() {                                               \
        static CDynamicType::SHierarchyInfoDecl<eHierarchyLevel> sm_HierarchyInfo;                                     \
        if (!sm_HierarchyInfo.m_typeName)                                                                              \
            sm_HierarchyInfo.InternalInitClassHierarchyInfo(#Class, ParentInfo);                                       \
        return (const CDynamicType::SHierarchyInfo*)&sm_HierarchyInfo;                                                 \
    }                                                                                                                  \
    static __forceinline const CStringID& GetClassTypeId() {                                                           \
        const CDynamicType::SHierarchyInfo* info = GetClassHierarchyInfo();                                            \
        return info->m_hierarchy[info->m_hierarchyLevel - 1];                                                          \
    }                                                                                                                  \
    const CDynamicType::SHierarchyInfo* GetHierarchyInfo() const override { return GetClassHierarchyInfo(); }

#define DECLARE_DYNAMIC_ROOT_TYPE(Class)                                                                               \
public:                                                                                                                \
    enum { eHierarchyLevel = 1 };                                                                                      \
    DECLARE_DYNAMIC_TYPE_(Class, nullptr)
#define DECLARE_DYNAMIC_TYPE(Class, Parent)                                                                            \
public:                                                                                                                \
    enum { eHierarchyLevel = Parent::eHierarchyLevel + 1 };                                                            \
    DECLARE_DYNAMIC_TYPE_(Class, Parent::GetClassHierarchyInfo())

// Null when `object` is null or not a T. T's level is known at compile time, so one comparison answers.
template <class T> T* DynamicCast(CDynamicType* object) {  // line 348
    if (!object)
        return nullptr;
    const CDynamicType::SHierarchyInfo* wanted = T::GetClassHierarchyInfo();
    const CDynamicType::SHierarchyInfo* info = object->GetHierarchyInfo();
    const uint32 level = T::eHierarchyLevel;
    if (info->m_hierarchyLevel < level || info->m_hierarchy[level - 1] != wanted->m_hierarchy[level - 1])
        return nullptr;
    return static_cast<T*>(object);
}
