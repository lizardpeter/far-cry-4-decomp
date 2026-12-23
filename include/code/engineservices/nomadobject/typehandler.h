// Type handlers: how a value of type T is loaded, saved and described, as a set of static functions. A member's class
// has its handler as a template argument.
#pragma once
#include "code/core/basic/dynamictypefactory.h"
#include "code/core/serialization/serializablenode.h"
#include "code/engineservices/nomadobject/nomadobject.h"
#include "code/engineservices/nomadobject/uitype.h"

// The type's name in member descriptions: a nomad class's own, or the original's word for a basic type.
template <class T> struct TypeDescription {  // our name
    static __forceinline const char* GetName() { return T::GetClassTypeName(); }
};
#define NOMAD_TYPE_NAME(Name, ...)                                                                                     \
    template <> struct TypeDescription<__VA_ARGS__> {                                                                  \
        static __forceinline const char* GetName() { return Name; }                                                    \
    };
NOMAD_TYPE_NAME("bool", bool)
NOMAD_TYPE_NAME("unsigned char", unsigned char)
NOMAD_TYPE_NAME("signed short", short)
NOMAD_TYPE_NAME("unsigned short", unsigned short)
NOMAD_TYPE_NAME("signed int", int)
NOMAD_TYPE_NAME("signed long", long)
NOMAD_TYPE_NAME("unsigned long", unsigned long)
NOMAD_TYPE_NAME("unsigned long long", uint64)
NOMAD_TYPE_NAME("float", float)
NOMAD_TYPE_NAME("ndVec2", ndVec_tpl<float, 2>)
NOMAD_TYPE_NAME("ndVec3", ndVec_tpl<float, 3>)
NOMAD_TYPE_NAME("char const*", const char*)
NOMAD_TYPE_NAME("CStringID", CStringID)
NOMAD_TYPE_NAME("CNoCaseStringID", CNoCaseStringID)
NOMAD_TYPE_NAME("CPathID", CPathID)
NOMAD_TYPE_NAME("ndString", ndStringBase<char>)
#undef NOMAD_TYPE_NAME

// A value stored as one attribute, for the types ISerializableNode has getAttr and setAttr for.
template <class T> struct BasicTypeHandler {
    static __forceinline bool Load(const ISerializableNode* node, T& member, const CSerializationID& propertyID) {
        return node->getAttr(propertyID, member);
    }
    static __forceinline void Save(ISerializableNode* node, const T& member, const CSerializationID& propertyID) {
        node->setAttr(propertyID, member);
    }
    static __forceinline bool LoadState(const ISerializableNode* node, T& member, const CSerializationID& propertyID) {
        return Load(node, member, propertyID);
    }
    static __forceinline void SaveState(ISerializableNode* node, const T& member, const CSerializationID& propertyID) {
        Save(node, member, propertyID);
    }
    static void GetUiInfo(const XmlNodeRef& xmlNode, const T&, const CSerializationID& propertyID,
                          UiGenericType* uiWrapper) {  // line 387
        XmlNodeRef memberNode = xmlNode->newChild("Member");
        memberNode->setAttr("Name", propertyID.GetString());
        memberNode->setAttr("Type", TypeDescription<T>::GetName());
        if (uiWrapper)
            uiWrapper->SaveDescription(memberNode);
    }
};

// An enumeration's value, or a number an enumeration's names stand for: stored as an int whatever its size.
template <class T> struct BasicTypeHandlerEnum {
    static __forceinline bool Load(const ISerializableNode* node, T& member, const CSerializationID& propertyID) {
        int value;
        if (!node->getAttr(propertyID, value))
            return false;
        member = (T)value;
        return true;
    }
    static __forceinline void Save(ISerializableNode* node, const T& member, const CSerializationID& propertyID) {
        node->setAttr(propertyID, (int)member);
    }
    static __forceinline bool LoadState(const ISerializableNode* node, T& member, const CSerializationID& propertyID) {
        return Load(node, member, propertyID);
    }
    static __forceinline void SaveState(ISerializableNode* node, const T& member, const CSerializationID& propertyID) {
        Save(node, member, propertyID);
    }
    static void GetUiInfo(const XmlNodeRef& xmlNode, const T&, const CSerializationID& propertyID,
                          UiGenericType* uiWrapper) {
        XmlNodeRef memberNode = xmlNode->newChild("Member");
        memberNode->setAttr("Name", propertyID.GetString());
        memberNode->setAttr("Type", "enum");
        if (uiWrapper)
            uiWrapper->SaveDescription(memberNode);
    }
};

// A nested nomad object, stored as a child node, or in the parent's own node when the property has no name.
template <class T> struct GenericTypeHandler {
    static bool Load(const ISerializableNode* node, T& member, const CSerializationID& propertyID) {  // line 22
        if (propertyID.GetID().IsValid())
            node = node->findChild(propertyID);
        if (node)
            member.Load(node);
        return node != nullptr;
    }
    static void Save(ISerializableNode* node, const T& member, const CSerializationID& propertyID) {  // line 34
        if (propertyID.GetID().IsValid())
            node = node->newChild(propertyID);
        member.Save(node);
    }
    static bool LoadState(const ISerializableNode* node, T& member, const CSerializationID& propertyID) {  // line 41
        if (propertyID.GetID().IsValid())
            node = node->findChild(propertyID);
        if (node)
            member.LoadState(node);
        return node != nullptr;
    }
    static void SaveState(ISerializableNode* node, const T& member, const CSerializationID& propertyID) {  // line 53
        if (propertyID.GetID().IsValid())
            node = node->newChild(propertyID);
        member.SaveState(node);
    }
    static void GetUiInfo(const XmlNodeRef& xmlNode, const T& member, const CSerializationID& propertyID,
                          UiGenericType* uiWrapper) {  // line 61
        XmlNodeRef memberNode = xmlNode;
        if (propertyID.GetID().IsValid()) {
            memberNode = xmlNode->newChild("Member");
            memberNode->setAttr("Name", propertyID.GetString());
            memberNode->setAttr("Type", TypeDescription<T>::GetName());
        }
        member.GetMembersDescription(memberNode);
        if (uiWrapper)
            uiWrapper->SaveDescription(memberNode);
    }
};
#define NOMAD_BASIC_TYPE(...)                                                                                          \
    template <> struct GenericTypeHandler<__VA_ARGS__> : BasicTypeHandler<__VA_ARGS__> {};
NOMAD_BASIC_TYPE(bool)
NOMAD_BASIC_TYPE(unsigned char)
NOMAD_BASIC_TYPE(short)
NOMAD_BASIC_TYPE(unsigned short)
NOMAD_BASIC_TYPE(int)
NOMAD_BASIC_TYPE(long)
NOMAD_BASIC_TYPE(unsigned long)
NOMAD_BASIC_TYPE(uint64)
NOMAD_BASIC_TYPE(float)
NOMAD_BASIC_TYPE(const char*)
NOMAD_BASIC_TYPE(CStringID)
NOMAD_BASIC_TYPE(CNoCaseStringID)
NOMAD_BASIC_TYPE(ndStringBase<char>)
NOMAD_BASIC_TYPE(ndVec_tpl<float, 3>)
#undef NOMAD_BASIC_TYPE

// A container's element: the node it is given is the element's own, so an object goes straight into it.
template <class T, bool IsBasic = __is_base_of(BasicTypeHandler<T>, GenericTypeHandler<T>)>
struct NoChildTypeHandlerBase : BasicTypeHandler<T> {};  // our name
template <class T> struct NoChildTypeHandlerBase<T, false> {
    static __forceinline bool Load(const ISerializableNode* node, T& member, const CSerializationID&) {
        member.Load(node);
        return true;
    }
    static __forceinline void Save(ISerializableNode* node, const T& member, const CSerializationID&) {
        member.Save(node);
    }
    static __forceinline bool LoadState(const ISerializableNode* node, T& member, const CSerializationID&) {
        member.LoadState(node);
        return true;
    }
    static __forceinline void SaveState(ISerializableNode* node, const T& member, const CSerializationID&) {
        member.SaveState(node);
    }
    static __forceinline void GetUiInfo(const XmlNodeRef& xmlNode, const T& member, const CSerializationID&,
                                        UiGenericType*) {
        member.GetMembersDescription(xmlNode);
    }
};
template <class T> struct NoChildTypeHandler : NoChildTypeHandlerBase<T> {};

// A pointer to an object of any class derived from T's: the class's name ID is stored beside its data, and loading
// creates the object through CDynamicTypeFactory. The previous pointer is overwritten, not freed.
template <class T> struct DynamicTypeCreatorTypeHandler;
template <class T> struct DynamicTypeCreatorTypeHandler<T*> {
    static __forceinline CSerializationID ClassNameID() {  // our name
        return CSerializationID(0x25368426, "hid_DTCTH_ClassName");
    }
    static bool LoadState(const ISerializableNode* node, T*& member, const CSerializationID& propertyID) {  // line 722
        member = nullptr;
        if (propertyID.GetID().IsValid())
            node = node->findChild(propertyID);
        if (!node)
            return true;
        CStringID typeID;
        node->getAttr(ClassNameID(), typeID);
        member = static_cast<T*>(CDynamicTypeFactory::GetInstance()->Create(typeID));
        if (!member)
            return false;
        member->LoadState(node);
        return true;
    }
    static void SaveState(ISerializableNode* node, T* member, const CSerializationID& propertyID) {  // line 748
        if (!member)
            return;
        if (propertyID.GetID().IsValid())
            node = node->newChild(propertyID);
        node->setAttr(ClassNameID(), member->GetObjectTypeId());
        member->SaveState(node);
    }
    static bool Load(const ISerializableNode* node, T*& member, const CSerializationID& propertyID) {  // line 761
        member = nullptr;
        if (propertyID.GetID().IsValid())
            node = node->findChild(propertyID);
        if (!node)
            return true;
        CStringID typeID;
        node->getAttr(ClassNameID(), typeID);
        member = static_cast<T*>(CDynamicTypeFactory::GetInstance()->Create(typeID));
        if (!member)
            return false;
        member->Load(node);
        return true;
    }
    static void Save(ISerializableNode* node, T* member, const CSerializationID& propertyID) {  // line 786
        if (!member)
            return;
        if (propertyID.GetID().IsValid())
            node = node->newChild(propertyID);
        node->setAttr(ClassNameID(), member->GetObjectTypeId());
        member->Save(node);
    }
    static void GetUiInfo(const XmlNodeRef& xmlNode, T* const& member, const CSerializationID& propertyID,
                          UiGenericType* uiWrapper) {  // line 800
        XmlNodeRef memberNode = xmlNode;
        if (propertyID.GetID().IsValid()) {
            memberNode = xmlNode->newChild("Member");
            memberNode->setAttr("Name", propertyID.GetString());
            memberNode->setAttr("Type", TypeDescription<T>::GetName());
        }
        if (member)
            member->GetMembersDescription(memberNode);
        if (uiWrapper)
            uiWrapper->SaveDescription(memberNode);
    }
};
