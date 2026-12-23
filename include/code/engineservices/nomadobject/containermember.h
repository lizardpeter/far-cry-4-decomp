// CContainerMember: a member that is a container.
#pragma once
#include "code/engineservices/nomadobject/containertypehandler.h"
#include "code/engineservices/nomadobject/member.h"

// With OwnNode the elements are in a child node named after the member; without, in the object's own.
template <class Class, class Container, class Handler, uint32 PropertyFlags, int OwnNode>
class CContainerMember : public CMemberBase {
public:
    CContainerMember(Container Class::*memberPtr, const char* propertyName, const char* elementName,
                     const char* valueName, const char* idName, UiGenericType* uiWrapper)  // line 38
        : CMemberBase(propertyName, PropertyFlags), m_memberPtr(memberPtr), m_uiWrapper(uiWrapper),
          m_handler(elementName, valueName, idName) {}

    void Load(CNomadObject* parent, const ISerializableNode* node) override {  // line 41
        if constexpr (PropertyFlags & ePropertyLoad) {
            if constexpr (OwnNode)
                node = node->findChild(m_propertyID);
            if (!OwnNode || node)
                m_handler.Load(node, (Class*)parent, GetMember(parent));
        }
    }
    void Save(const CNomadObject* parent, ISerializableNode* node) override {  // line 62
        if constexpr (PropertyFlags & ePropertySave) {
            if constexpr (OwnNode)
                node = node->newChild(m_propertyID);
            m_handler.Save(node, (Class*)parent, GetMember(parent));
        }
    }
    void LoadState(CNomadObject* parent, const ISerializableNode* node) override {  // line 80
        if constexpr (PropertyFlags & ePropertyLoadState) {
            if constexpr (OwnNode)
                node = node->findChild(m_propertyID);
            if (!OwnNode || node)
                m_handler.LoadState(node, (Class*)parent, GetMember(parent));
        }
    }
    void SaveState(const CNomadObject* parent, ISerializableNode* node) override {  // line 101
        if constexpr (PropertyFlags & ePropertySaveState) {
            if constexpr (OwnNode)
                node = node->newChild(m_propertyID);
            m_handler.SaveState(node, (Class*)parent, GetMember(parent));
        }
    }
    void GetUiInfo(const CNomadObject* parent, const XmlNodeRef& xmlNode) override {  // line 119
        if constexpr (PropertyFlags & ePropertyUiInfo) {
            XmlNodeRef containerNode;
            containerNode = xmlNode->newChild("Member");
            containerNode->setAttr("Name", m_propertyID.GetString());
            if (m_uiWrapper)
                m_uiWrapper->SaveDescription(containerNode);
            m_handler.GetUiInfo(containerNode, (const Class*)parent, GetMember(parent), m_propertyID, m_uiWrapper);
        }
    }
    UiGenericType* GetUiWrapper() override { return m_uiWrapper; }

private:
    __forceinline Container& GetMember(const CNomadObject* parent) const { return ((Class*)parent)->*m_memberPtr; }

    Container Class::*m_memberPtr;  // 4 bytes
    UiGenericType* m_uiWrapper;
    Handler m_handler;
};

template <template <class, template <class> class> class ContainerHandler, template <class, class> class Provider,
          template <class> class ElementHandler, uint32 PropertyFlags, int OwnNode>
class CContainerMemberFactory {
public:
    template <class Class, class Container>
    static void Create(Container Class::*memberPtr, const char* propertyName, const char* elementName,
                       const char* valueName, const char* idName, UiGenericType* uiWrapper) {  // line 157
        CNomadObjectDescriptor::PushBackMember(
            new CContainerMember<Class, Container, ContainerHandler<Provider<Class, Container>, ElementHandler>,
                                 PropertyFlags, OwnNode>(memberPtr, propertyName, elementName, valueName, idName,
                                                         uiWrapper));
    }
};
