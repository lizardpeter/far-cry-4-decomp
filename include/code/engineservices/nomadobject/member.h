// CMemberBase: one registered member of a CNomadObject class, and CGenericMember, a member that lies at an offset.
#pragma once
#include "code/core/mem/dunianew.h"
#include "code/core/serialization/serializablenode.h"
#include "code/engineservices/nomadobject/nomadobject.h"
#include "code/engineservices/nomadobject/typehandler.h"
#include "code/engineservices/nomadobject/uitype.h"
#include "code/engineservices/nomadobject/valuetype.h"

// What a member takes part in (our names). The usual sets are 1, 2, 3 (data), 4, 8, 12 (state), 15 (both), 19 (data and
// editor) and 31 (all).
enum EPropertyFlags {
    ePropertyLoad = 1,
    ePropertySave = 2,
    ePropertyLoadState = 4,   // saved games
    ePropertySaveState = 8,
    ePropertyUiInfo = 0x10,
    ePropertyFlagsBits = 6,
};

class CMemberBase {
public:
    CMemberBase(const char* propertyName, uint32 propertyFlags);

    virtual void Load(CNomadObject* parent, const ISerializableNode* node) = 0;
    virtual void Save(const CNomadObject* parent, ISerializableNode* node) = 0;
    virtual void LoadState(CNomadObject* parent, const ISerializableNode* node) = 0;
    virtual void SaveState(const CNomadObject* parent, ISerializableNode* node) = 0;
    virtual void GetUiInfo(const CNomadObject* parent, const XmlNodeRef& xmlNode) = 0;
    virtual UiGenericType* GetUiWrapper() { return nullptr; }
    virtual void SetValue(const CNomadObject*, const void*) {}
    virtual void GetValue(const CNomadObject*, void*) {}
    virtual void* GetValue(const CNomadObject*) { return nullptr; }
    virtual CNomadObject* GetNomadObject(const CNomadObject*) { return nullptr; }

    __forceinline const CSerializationID& GetID() const { return m_propertyID; }
    __forceinline uint32 GetPropertyFlags() const { return m_propertyFlags; }
    __forceinline unsigned char GetValueType() const { return m_valueType; }

    DUNIA_NEW

protected:
    CSerializationID m_propertyID;  // the name in data files. The string isn't copied: it has to be a literal
    unsigned char m_propertyFlags;
    unsigned char m_valueType;  // an EValueType
};
FC4_SIZE(CMemberBase, 0x20);

template <class T, class TypeHandler> class CGenericMember : public CMemberBase {
public:
    __forceinline CGenericMember(const char* propertyName, uint32 memberOffset, uint32 propertyFlags,
                                 UiGenericType* uiWrapper)
        : CMemberBase(propertyName, propertyFlags), m_memberOffset(memberOffset), m_uiWrapper(uiWrapper) {
        m_valueType = ValueTypeResolver<T>::Get();
    }
    __forceinline T* GetMemberAddr(const CNomadObject* parent) const { return (T*)((char*)parent + m_memberOffset); }

    void Load(CNomadObject* parent, const ISerializableNode* node) override {  // line 128
        if (m_propertyFlags & ePropertyLoad)
            TypeHandler::Load(node, *GetMemberAddr(parent), m_propertyID);
    }
    void Save(const CNomadObject* parent, ISerializableNode* node) override {  // line 136
        if (m_propertyFlags & ePropertySave)
            TypeHandler::Save(node, *GetMemberAddr(parent), m_propertyID);
    }
    void LoadState(CNomadObject* parent, const ISerializableNode* node) override {  // line 144
        if (m_propertyFlags & ePropertyLoadState)
            TypeHandler::LoadState(node, *GetMemberAddr(parent), m_propertyID);
    }
    void SaveState(const CNomadObject* parent, ISerializableNode* node) override {  // line 152
        if (m_propertyFlags & ePropertySaveState)
            TypeHandler::SaveState(node, *GetMemberAddr(parent), m_propertyID);
    }
    void GetUiInfo(const CNomadObject* parent, const XmlNodeRef& xmlNode) override {  // line 160
        if (m_propertyFlags & ePropertyUiInfo)
            TypeHandler::GetUiInfo(xmlNode, *GetMemberAddr(parent), m_propertyID, m_uiWrapper);
    }
    UiGenericType* GetUiWrapper() override { return m_uiWrapper; }
    void SetValue(const CNomadObject* parent, const void* value) override {  // line 171
        *GetMemberAddr(parent) = *(const T*)value;
    }
    void GetValue(const CNomadObject* parent, void* value) override { *(T*)value = *GetMemberAddr(parent); }  // line 176
    void* GetValue(const CNomadObject* parent) override { return GetMemberAddr(parent); }                    // line 181
    CNomadObject* GetNomadObject(const CNomadObject* parent) override {                                     // line 186
        if constexpr (__is_base_of(CNomadObject, T))
            return (CNomadObject*)GetValue(parent);
        else
            return nullptr;
    }

private:
    uint32 m_memberOffset;
    UiGenericType* m_uiWrapper;
};
using CGenericMember_uint32 = CGenericMember<uint32, GenericTypeHandler<uint32>>;  // for the check
FC4_SIZE(CGenericMember_uint32, 0x30);

// Offset and flags travel in one pointer, whose type says the member's: T is deduced, and a call stays short.
template <class T> __forceinline T* CombineOffsetAndPropertyFlags(uint64 offset, uint32 propertyFlags) {  // our name
    return (T*)(offset << ePropertyFlagsBits | propertyFlags);
}
#define NOMAD_MEMBER(Class, Member, Flags)                                                                             \
    CombineOffsetAndPropertyFlags<decltype(Class::Member)>(__builtin_offsetof(Class, Member), Flags)

namespace CMemberFactory {
template <template <class> class TypeHandler, class T>
void Create(const char* propertyName, T* combined_Offset_and_PropertyFlags, UiGenericType* uiWrapper) {  // line 238
    uint32 combined = (uint32)(uint64)combined_Offset_and_PropertyFlags;
    CNomadObjectDescriptor::PushBackMember(new CGenericMember<T, TypeHandler<T>>(
        propertyName, combined >> ePropertyFlagsBits, combined, uiWrapper));
}
}  // namespace CMemberFactory
