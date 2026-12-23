// The type of a member's value, for code that reads and writes members without knowing their class.
#pragma once
#include "code/core/containers/string.h"
#include "code/core/containers/vector.h"
#include "code/core/strings/pathid.h"
#include "code/core/strings/stringid.h"

template <class T> class ndColor;
template <typename F, int N> class ndVec_tpl;
namespace Gear {
template <class F> class Quaternion4;
}
class CNomadObject;
class EntityId;

enum EValueType : unsigned char {
    EValueType_Unknown = 0,  // no value type: nested objects, 64-bit integers, vectors
    EValueType_Boolean = 1,
    EValueType_Integer8 = 2,
    EValueType_Integer16 = 3,
    EValueType_Integer32 = 4,
    EValueType_Float = 5,
    EValueType_StringId = 6,
    EValueType_String = 7,
    EValueType_Vec2 = 8,
    EValueType_Vec3 = 9,
    EValueType_Vec4 = 10,
    EValueType_Quat = 11,
    EValueType_Color3 = 12,
    EValueType_Color4 = 13,
    EValueType_PathId = 14,
    EValueType_EntityId = 15,
    EValueType_Group = 16,  // our name: a CGroupMember
    EValueType_StringIdNoCase = 17,
    EValueType_Object = 18,  // our name: a pointer to a nomad object
};

template <class T> struct ValueTypeResolver {
    static __forceinline unsigned char Get() { return EValueType_Unknown; }
};
template <class T> struct ValueTypeResolver<T*> {
    static __forceinline unsigned char Get() { return EValueType_Object; }
};
#define NOMAD_VALUE_TYPE(ValueType, ...)                                                                               \
    template <> struct ValueTypeResolver<__VA_ARGS__> {                                                                        \
        static __forceinline unsigned char Get() { return ValueType; }                                                 \
    };
NOMAD_VALUE_TYPE(EValueType_Boolean, bool)
NOMAD_VALUE_TYPE(EValueType_Integer8, unsigned char)
NOMAD_VALUE_TYPE(EValueType_Integer16, short)
NOMAD_VALUE_TYPE(EValueType_Integer16, unsigned short)
NOMAD_VALUE_TYPE(EValueType_Integer32, int)
NOMAD_VALUE_TYPE(EValueType_Integer32, long)
NOMAD_VALUE_TYPE(EValueType_Integer32, unsigned long)
NOMAD_VALUE_TYPE(EValueType_Float, float)
NOMAD_VALUE_TYPE(EValueType_StringId, CStringID)
NOMAD_VALUE_TYPE(EValueType_String, ndStringBase<char>)
NOMAD_VALUE_TYPE(EValueType_Vec2, ndVec_tpl<float, 2>)
NOMAD_VALUE_TYPE(EValueType_Vec3, ndVec_tpl<float, 3>)
NOMAD_VALUE_TYPE(EValueType_Vec4, ndVec_tpl<float, 4>)
NOMAD_VALUE_TYPE(EValueType_Quat, Gear::Quaternion4<float>)
NOMAD_VALUE_TYPE(EValueType_Color3, ndColor<ndVec_tpl<float, 3>>)
NOMAD_VALUE_TYPE(EValueType_Color4, ndColor<ndVec_tpl<float, 4>>)
NOMAD_VALUE_TYPE(EValueType_PathId, CPathID)
NOMAD_VALUE_TYPE(EValueType_EntityId, EntityId)
NOMAD_VALUE_TYPE(EValueType_StringIdNoCase, CNoCaseStringID)
#undef NOMAD_VALUE_TYPE
