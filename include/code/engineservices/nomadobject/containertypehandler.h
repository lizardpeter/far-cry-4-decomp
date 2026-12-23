// How a container's elements are loaded and saved: a provider hides the container, a handler loads each element.
#pragma once
#include "code/engineservices/nomadobject/typehandler.h"

// A node's children with a given name, or all of them, in order.
class ConstSerializableNodeIt {
public:
    __forceinline ConstSerializableNodeIt(const ISerializableNode* node) : m_index(0), m_node(node) {}
    __forceinline const ISerializableNode* next(const CSerializationID& tag) {
        if (m_node) {
            while (m_index < m_node->getChildCount()) {
                const ISerializableNode* child = m_node->getChild(m_index++);
                if (child->isTag(tag))
                    return child;
            }
        }
        return nullptr;
    }

private:
    uint32 m_index;
    const ISerializableNode* m_node;
};

template <class Parent, class Container> class NomadVectorProvider {
public:
    using Element = typename Container::value_type;

    __forceinline NomadVectorProvider(Parent* parent, Container& container, uint32 elementCount)
        : m_parent(parent), m_container(container) {
        if (elementCount)
            m_container.Reserve(elementCount);
    }
    __forceinline Element* GetFirstElement() {
        m_currentIterator = m_container.Begin();
        return GetCurrentElement();
    }
    __forceinline Element* GetNextElement() {
        ++m_currentIterator;
        return GetCurrentElement();
    }
    __forceinline Element* GetCurrentElement() {
        return m_currentIterator != m_container.End() ? m_currentIterator : nullptr;
    }
    __forceinline Element& AddElement() { return m_container.PushBackEmpty(); }
    __forceinline void CheckElement(const Element&) {}

protected:
    Parent* m_parent;
    Container& m_container;
    Element* m_currentIterator;
};

class GenericContainerHandlerBase {
public:
    __forceinline GenericContainerHandlerBase(const char* elementName, const char* valueName)
        : m_elementID(elementName), m_valueID(valueName) {}

protected:
    uint32 GetChildrenCount(const ISerializableNode* node) const;

    CSerializationID m_elementID;  // the name of each element's node
    CSerializationID m_valueID;    // in it, the attribute that holds the element when that is a basic type
};
FC4_SIZE(GenericContainerHandlerBase, 0x20);

__declspec(noinline) inline uint32 GenericContainerHandlerBase::GetChildrenCount(const ISerializableNode* node) const {  // line 275
    uint32 count = 0;
    ConstSerializableNodeIt it(node);
    while (it.next(m_elementID))
        count++;
    return count;
}

template <class Provider, template <class> class ElementHandler>
class GenericContainerHandler : public GenericContainerHandlerBase {};
template <template <class, class> class Provider, class Parent, class Container, template <class> class ElementHandler>
class GenericContainerHandler<Provider<Parent, Container>, ElementHandler> : public GenericContainerHandlerBase {
    using Elements = Provider<Parent, Container>;
    using Element = typename Container::value_type;
    using Handler = ElementHandler<Element>;

public:
    __forceinline GenericContainerHandler(const char* elementName, const char* valueName, const char* /* idName: for maps */)
        : GenericContainerHandlerBase(elementName, valueName) {}

    // What the container held is lost.
    void Load(const ISerializableNode* node, Parent* parent, Container& container) {  // line 313
        container.ClearAndFree();
        uint32 count = GetChildrenCount(node);
        container.Reserve(count);
        Elements elements(parent, container, 0);
        ConstSerializableNodeIt it(node);
        while (const ISerializableNode* elementNode = it.next(m_elementID)) {
            Element& element = elements.AddElement();
            Handler::Load(elementNode, element, m_valueID);
            elements.CheckElement(element);
        }
    }
    void Save(ISerializableNode* node, Parent* parent, Container& container) {  // line 333
        Elements elements(parent, container, 0);
        for (Element* element = elements.GetFirstElement(); element; element = elements.GetNextElement())
            Handler::Save(node->newChild(m_elementID), *element, m_valueID);
    }
    void LoadState(const ISerializableNode* node, Parent* parent, Container& container) {  // line 346
        container.ClearAndFree();
        Elements elements(parent, container, 0);
        ConstSerializableNodeIt it(node);
        while (const ISerializableNode* elementNode = it.next(m_elementID)) {
            Element& element = elements.AddElement();
            Handler::LoadState(elementNode, element, m_valueID);
            elements.CheckElement(element);
        }
    }
    void SaveState(ISerializableNode* node, Parent* parent, Container& container) {  // line 359
        Elements elements(parent, container, 0);
        for (Element* element = elements.GetFirstElement(); element; element = elements.GetNextElement())
            Handler::SaveState(node->newChild(m_elementID), *element, m_valueID);
    }
    void GetUiInfo(const XmlNodeRef& xmlNode, const Parent* parent, const Container& container, const CSerializationID&,
                   UiGenericType* uiWrapper) {  // line 373
        Elements elements((Parent*)parent, (Container&)container, 0);
        for (Element* element = elements.GetFirstElement(); element; element = elements.GetNextElement()) {
            XmlNodeRef elementNode = xmlNode->newChild("Member");
            elementNode->setAttr("Name", m_elementID.GetString());
            elementNode->setAttr("ContainerElement", true);
            Handler::GetUiInfo(elementNode, *element, m_valueID, uiWrapper);
            if (uiWrapper)
                uiWrapper->SaveDescription(elementNode);
        }
    }
};
