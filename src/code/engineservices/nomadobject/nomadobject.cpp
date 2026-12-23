#include "code/engineservices/nomadobject/nomadobject.h"
#include "code/core/serialization/textnode.h"
#include "code/engineservices/nomadobject/member.h"
#include "fc4_tls.h"

// The original's `thread_local ndVector<CMemberBase*>* g_activeContainer`.
FC4_THREAD(ndVector<CMemberBase*>*, ActiveContainer, 0x18)
#define g_activeContainer ActiveContainer()

// 1800C0640  code/engineservices/nomadobject/nomadobject.cpp:12
void CNomadObjectDescriptor::Load(CNomadObject* parent, const ISerializableNode* node) const {
    for (CMemberBase *const *i = ms_members.Begin(), *const *end = ms_members.End(); i != end; ++i)
        (*i)->Load(parent, node);
}

// 1800C06A0  code/engineservices/nomadobject/nomadobject.cpp:23
void CNomadObjectDescriptor::Save(const CNomadObject* parent, ISerializableNode* node) const {
    for (CMemberBase *const *i = ms_members.Begin(), *const *end = ms_members.End(); i != end; ++i)
        (*i)->Save(parent, node);
}

// 1800C0700  code/engineservices/nomadobject/nomadobject.cpp:34
void CNomadObjectDescriptor::LoadState(CNomadObject* parent, const ISerializableNode* node) const {
    for (CMemberBase *const *i = ms_members.Begin(), *const *end = ms_members.End(); i != end; ++i)
        (*i)->LoadState(parent, node);
}

// 1800C0760  code/engineservices/nomadobject/nomadobject.cpp:45
void CNomadObjectDescriptor::SaveState(const CNomadObject* parent, ISerializableNode* node) const {
    for (CMemberBase *const *i = ms_members.Begin(), *const *end = ms_members.End(); i != end; ++i)
        (*i)->SaveState(parent, node);
}

// 1800C07C0  code/engineservices/nomadobject/nomadobject.cpp:57
void CNomadObjectDescriptor::GetMembersDescription(const CNomadObject* parent, const XmlNodeRef& xmlNode) const {
    for (CMemberBase *const *i = ms_members.Begin(), *const *end = ms_members.End(); i != end; ++i)
        (*i)->GetUiInfo(parent, xmlNode);
}

// 1800BAC50  code/engineservices/nomadobject/nomadobject.cpp:75
ndVector<CMemberBase*>* CNomadObjectDescriptor::SetActiveContainer(ndVector<CMemberBase*>* container) {
    ndVector<CMemberBase*>* previous = g_activeContainer;
    g_activeContainer = container;
    return previous;
}

__forceinline ndVector<CMemberBase*>* CNomadObjectDescriptor::GetActiveContainer() { return g_activeContainer; }

// 1800C63A0  code/engineservices/nomadobject/nomadobject.cpp:82
void CNomadObjectDescriptor::PushBackMember(CMemberBase* memberToAdd) { *GetActiveContainer()->Append(1) = memberToAdd; }

// 1800C63F0  code/engineservices/nomadobject/nomadobject.cpp:87
void CNomadObjectDescriptor::PushBackMembers(const ndVector<CMemberBase*>& membersToAdd) {
    CMemberBase* const* begin = membersToAdd.Begin();
    CMemberBase* const* end = membersToAdd.End();
    Memory::Copy(begin, end, GetActiveContainer()->Append(end - begin));
}

// 1800CE760  code/engineservices/nomadobject/nomadobject.cpp:92
void CNomadObject::LoadFromXML(const XmlConstNodeRef& xmlNode) {
    CTextNode node(xmlNode);
    Load(&node);
}

// 1800CE850  code/engineservices/nomadobject/nomadobject.cpp:99
void CNomadObject::SaveToXML(const XmlNodeRef& xmlNode) const {
    CTextNode node(xmlNode);
    Save(&node);
}

// 1800C0820  code/engineservices/nomadobject/nomadobject.cpp:105
void CNomadObject::Load(const ISerializableNode* node) {
    GetDescriptor().Load(this, node);
    XmlConstNodeRef xmlNode = node->GetLegacyXML();
    if (xmlNode)
        LoadFromXML_Legacy(xmlNode);
}

// 1800C08B0  code/engineservices/nomadobject/nomadobject.cpp:121
void CNomadObject::Save(ISerializableNode* node) const { GetDescriptor().Save(this, node); }
