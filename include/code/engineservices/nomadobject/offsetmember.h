// COffsetMember: one element of a member that is an array or a vector, as a property of its own.
#pragma once
#include "code/engineservices/nomadobject/member.h"

template <class T> struct NomadElement {  // our name
    using Type = typename T::value_type;
};
template <class T, uint64 N> struct NomadElement<T[N]> {
    using Type = T;
};

template <class Class, class Member, template <class> class TypeHandler, uint32 PropertyFlags>
class COffsetMember : public CMemberBase {
public:
    using Element = typename NomadElement<Member>::Type;
    using Handler = TypeHandler<Element>;

    __forceinline COffsetMember(Member Class::*memberPtr, uint32 offset, const char* propertyName,
                                UiGenericType* uiWrapper)
        : CMemberBase(propertyName, PropertyFlags), m_memberPtr(memberPtr), m_offset(offset), m_uiWrapper(uiWrapper) {}
    __forceinline Element& GetMember(const CNomadObject* parent) const {
        return (((Class*)parent)->*m_memberPtr)[m_offset];
    }

    void Load(CNomadObject* parent, const ISerializableNode* node) override {  // line 35
        if constexpr (PropertyFlags & ePropertyLoad)
            Handler::Load(node, GetMember(parent), m_propertyID);
    }
    void Save(const CNomadObject* parent, ISerializableNode* node) override {  // line 43
        if constexpr (PropertyFlags & ePropertySave)
            Handler::Save(node, GetMember(parent), m_propertyID);
    }
    void LoadState(CNomadObject* parent, const ISerializableNode* node) override {  // line 51
        if constexpr (PropertyFlags & ePropertyLoadState)
            Handler::LoadState(node, GetMember(parent), m_propertyID);
    }
    void SaveState(const CNomadObject* parent, ISerializableNode* node) override {  // line 59
        if constexpr (PropertyFlags & ePropertySaveState)
            Handler::SaveState(node, GetMember(parent), m_propertyID);
    }
    void GetUiInfo(const CNomadObject* parent, const XmlNodeRef& xmlNode) override {  // line 67
        if constexpr (PropertyFlags & ePropertyUiInfo)
            Handler::GetUiInfo(xmlNode, GetMember(parent), m_propertyID, m_uiWrapper);
    }

private:
    Member Class::*m_memberPtr;  // 4 bytes
    uint32 m_offset;             // the element's index
    UiGenericType* m_uiWrapper;
};

template <template <class> class TypeHandler, uint32 PropertyFlags> class COffsetMemberFactory {
public:
    template <class Class, class Member>
    static void Create(const char* propertyName, Member Class::*memberPtr, uint32 offset,
                       UiGenericType* uiWrapper) {  // line 88
        CNomadObjectDescriptor::PushBackMember(
            new COffsetMember<Class, Member, TypeHandler, PropertyFlags>(memberPtr, offset, propertyName, uiWrapper));
    }
};
