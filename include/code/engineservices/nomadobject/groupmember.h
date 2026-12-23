// CGroupMember: several of an object's members under one name. While its members are registered, the group's list is the
// active container.
#pragma once
#include "code/engineservices/nomadobject/member.h"

// With OwnNode the group's members are in a child node named after it; without, among the object's own.
template <int OwnNode, uint32 PropertyFlags> class CGroupMember : public CMemberBase {
public:
    __forceinline CGroupMember(const char* groupName, UiGenericType* uiWrapper)
        : CMemberBase(groupName, PropertyFlags), m_uiWrapper(uiWrapper) {
        m_valueType = EValueType_Group;
    }
    __forceinline ndVector<CMemberBase*>& GetMembers() { return ms_members; }

    static CGroupMember* Create(const char* groupName) {  // line 43
        CGroupMember* group = new CGroupMember(groupName, nullptr);
        CNomadObjectDescriptor::PushBackMember(group);
        return group;
    }

    void Load(CNomadObject* parent, const ISerializableNode* node) override {  // line 56
        if constexpr (PropertyFlags & ePropertyLoad) {
            if constexpr (OwnNode)
                node = node->findChild(m_propertyID);
            if (!node)
                return;
            for (CMemberBase **i = ms_members.Begin(), **end = ms_members.End(); i != end; ++i)
                (*i)->Load(parent, node);
        }
    }
    void Save(const CNomadObject* parent, ISerializableNode* node) override {  // line 82
        if constexpr (PropertyFlags & ePropertySave) {
            if constexpr (OwnNode)
                node = node->newChild(m_propertyID);
            for (CMemberBase **i = ms_members.Begin(), **end = ms_members.End(); i != end; ++i)
                (*i)->Save(parent, node);
        }
    }
    void LoadState(CNomadObject* parent, const ISerializableNode* node) override {  // line 105
        if constexpr (PropertyFlags & ePropertyLoadState) {
            if constexpr (OwnNode)
                node = node->findChild(m_propertyID);
            if (!node)
                return;
            for (CMemberBase **i = ms_members.Begin(), **end = ms_members.End(); i != end; ++i)
                (*i)->LoadState(parent, node);
        }
    }
    void SaveState(const CNomadObject* parent, ISerializableNode* node) override {  // line 131
        if constexpr (PropertyFlags & ePropertySaveState) {
            if constexpr (OwnNode)
                node = node->newChild(m_propertyID);
            for (CMemberBase **i = ms_members.Begin(), **end = ms_members.End(); i != end; ++i)
                (*i)->SaveState(parent, node);
        }
    }
    // A group without ePropertyUiInfo is still described when one of its members has it.
    void GetUiInfo(const CNomadObject* parent, const XmlNodeRef& xmlNode) override {  // line 154
        bool needUiInfo = (PropertyFlags & ePropertyUiInfo) != 0;
        for (CMemberBase **i = ms_members.Begin(), **end = ms_members.End(); i != end && !needUiInfo; ++i)
            needUiInfo = ((*i)->GetPropertyFlags() & ePropertyUiInfo) != 0;
        if (!needUiInfo)
            return;
        XmlNodeRef groupNode;
        if constexpr (OwnNode) {
            groupNode = xmlNode->newChild("Member");
            groupNode->setAttr("Name", m_propertyID.GetString());
        } else {
            groupNode = xmlNode;
        }
        if (m_uiWrapper)
            m_uiWrapper->SaveDescription(groupNode);
        for (CMemberBase **i = ms_members.Begin(), **end = ms_members.End(); i != end; ++i)
            (*i)->GetUiInfo(parent, groupNode);
    }

private:
    ndVector<CMemberBase*> ms_members;
    UiGenericType* m_uiWrapper;
};
using CGroupMember_1_19 = CGroupMember<1, 19>;  // for the check
FC4_SIZE(CGroupMember_1_19, 0x38);

// A group that takes part only while a function of the object gives the expected answer.
template <class Class, int OwnNode, uint32 PropertyFlags>
class CConditionalGroupMember : public CGroupMember<OwnNode, PropertyFlags> {
    using Group = CGroupMember<OwnNode, PropertyFlags>;

public:
    using Condition = bool (Class::*)() const;

    __forceinline CConditionalGroupMember(const char* groupName, Condition condition, bool conditionResultTest)
        : Group(groupName, nullptr), m_condition(condition), m_conditionResultTest(conditionResultTest) {}

    void Load(CNomadObject* parent, const ISerializableNode* node) override {  // line 247
        if constexpr (PropertyFlags & ePropertyLoad) {
            if (Test(parent))
                Group::Load(parent, node);
        }
    }
    void Save(const CNomadObject* parent, ISerializableNode* node) override {  // line 255
        if constexpr (PropertyFlags & ePropertySave) {
            if (Test(parent))
                Group::Save(parent, node);
        }
    }
    void LoadState(CNomadObject* parent, const ISerializableNode* node) override {  // line 263
        if constexpr (PropertyFlags & ePropertyLoadState) {
            if (Test(parent))
                Group::LoadState(parent, node);
        }
    }
    void SaveState(const CNomadObject* parent, ISerializableNode* node) override {  // line 271
        if constexpr (PropertyFlags & ePropertySaveState) {
            if (Test(parent))
                Group::SaveState(parent, node);
        }
    }
    void GetUiInfo(const CNomadObject* parent, const XmlNodeRef& xmlNode) override {  // line 279
        if constexpr (PropertyFlags & ePropertyUiInfo) {
            if (Test(parent))
                Group::GetUiInfo(parent, xmlNode);
        }
    }

private:
    __forceinline bool Test(const CNomadObject* parent) const {  // our name
        return (((const Class*)parent)->*m_condition)() == m_conditionResultTest;
    }

    Condition m_condition;
    bool m_conditionResultTest;
};
