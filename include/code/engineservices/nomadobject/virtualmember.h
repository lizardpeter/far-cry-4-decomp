// CVirtualMember: a member reached through a pair of functions, rather than at an offset.
#pragma once
#include "code/engineservices/nomadobject/member.h"

template <class T> struct NomadRemoveReference {  // our name
    using Type = T;
};
template <class T> struct NomadRemoveReference<const T&> {
    using Type = T;
};

template <class Class, class T, class TypeHandler, uint32 PropertyFlags> class CVirtualMember : public CMemberBase {
public:
    using SetFunction = void (Class::*)(T);
    using GetFunction = T (Class::*)() const;
    using Value = typename NomadRemoveReference<T>::Type;

    __forceinline CVirtualMember(SetFunction set, GetFunction get, const char* propertyName, UiGenericType* uiWrapper)
        : CMemberBase(propertyName, PropertyFlags), m_uiWrapper(uiWrapper), Set(set), Get(get) {
        m_valueType = ValueTypeResolver<T>::Get();
    }

    // The five are at one line, 117: a macro's.
    void Load(CNomadObject* parent, const ISerializableNode* node) override {
        if constexpr (PropertyFlags & ePropertyLoad) {
            Value member;
            if (TypeHandler::Load(node, member, m_propertyID))
                (static_cast<Class*>(parent)->*Set)(member);
        }
    }
    void Save(const CNomadObject* parent, ISerializableNode* node) override {
        if constexpr (PropertyFlags & ePropertySave)
            TypeHandler::Save(node, (static_cast<const Class*>(parent)->*Get)(), m_propertyID);
    }
    void LoadState(CNomadObject* parent, const ISerializableNode* node) override {
        if constexpr (PropertyFlags & ePropertyLoadState) {
            Value member;
            if (TypeHandler::LoadState(node, member, m_propertyID))
                (static_cast<Class*>(parent)->*Set)(member);
        }
    }
    void SaveState(const CNomadObject* parent, ISerializableNode* node) override {
        if constexpr (PropertyFlags & ePropertySaveState)
            TypeHandler::SaveState(node, (static_cast<const Class*>(parent)->*Get)(), m_propertyID);
    }
    void GetUiInfo(const CNomadObject* parent, const XmlNodeRef& xmlNode) override {
        if constexpr (PropertyFlags & ePropertyUiInfo)
            TypeHandler::GetUiInfo(xmlNode, (static_cast<const Class*>(parent)->*Get)(), m_propertyID, m_uiWrapper);
    }
    void SetValue(const CNomadObject* parent, const void* value) override {  // line 123
        ((Class*)static_cast<const Class*>(parent)->*Set)(*(const Value*)value);
    }
    void GetValue(const CNomadObject* parent, void* value) override {  // line 128
        *(Value*)value = (static_cast<const Class*>(parent)->*Get)();
    }
    using CMemberBase::GetValue;
    UiGenericType* GetUiWrapper() override { return m_uiWrapper; }

private:
    UiGenericType* m_uiWrapper;
    SetFunction Set;  // 8 bytes for a class with single inheritance, 16 with multiple
    GetFunction Get;
};

template <template <class> class TypeHandler, uint32 PropertyFlags> class CVirtualMemberFactory {
public:
    template <class Class, class T>
    static void Create(const char* propertyName, void (Class::*Set)(T), T (Class::*Get)() const,
                       UiGenericType* uiWrapper) {  // line 220
        CNomadObjectDescriptor::PushBackMember(
            new CVirtualMember<Class, T, TypeHandler<T>, PropertyFlags>(Set, Get, propertyName, uiWrapper));
    }
};
