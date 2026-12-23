#include "code/engineservices/nomadobject/member.h"

// 1800BB960  code/engineservices/nomadobject/member.cpp:9
CMemberBase::CMemberBase(const char* propertyName, uint32 propertyFlags) : m_propertyID(propertyName) {
    m_propertyFlags = propertyFlags & ((1 << ePropertyFlagsBits) - 1);
    m_valueType = EValueType_Unknown;
}

// The common types, instantiated here once: lines 31 to 46.
namespace CMemberFactory {
template void Create<GenericTypeHandler>(const char*, unsigned long*, UiGenericType*);     // 1800C9560
template void Create<GenericTypeHandler>(const char*, unsigned char*, UiGenericType*);     // 1800C9610
template void Create<GenericTypeHandler>(const char*, unsigned short*, UiGenericType*);    // 1800C96C0
template void Create<GenericTypeHandler>(const char*, short*, UiGenericType*);             // 1800C9770
template void Create<GenericTypeHandler>(const char*, int*, UiGenericType*);               // 1800C9820
template void Create<GenericTypeHandler>(const char*, long*, UiGenericType*);              // 1800C98D0
template void Create<GenericTypeHandler>(const char*, uint64*, UiGenericType*);            // 1800C9980
template void Create<GenericTypeHandler>(const char*, ndVec_tpl<float, 3>*, UiGenericType*);  // 1800C9A30
template void Create<GenericTypeHandler>(const char*, float*, UiGenericType*);             // 1800C9AE0
template void Create<GenericTypeHandler>(const char*, CStringID*, UiGenericType*);         // 1800C9B90
template void Create<GenericTypeHandler>(const char*, bool*, UiGenericType*);              // 1800C9C40
template void Create<GenericTypeHandler>(const char*, ndStringBase<char>*, UiGenericType*);  // 1800C9CF0
}  // namespace CMemberFactory
