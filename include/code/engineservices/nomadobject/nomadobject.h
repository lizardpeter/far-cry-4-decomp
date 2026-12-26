// CNomadObject: the base of every class whose data is described by registered members. A class's CNomadObjectDescriptor
// lists them; loading and saving an object is loading and saving each member in turn. See docs/nomad-objects.md.
#pragma once
#include "code/core/basic/dynamictype.h"
#include "code/core/containers/vector.h"
#include "code/core/xml/ixml.h"

class CMemberBase;
class CNomadObject;
class ISerializableNode;

class CNomadObjectDescriptor {
public:
    void Load(CNomadObject* parent, const ISerializableNode* node) const;
    void Save(const CNomadObject* parent, ISerializableNode* node) const;
    void LoadState(CNomadObject* parent, const ISerializableNode* node) const;
    void SaveState(const CNomadObject* parent, ISerializableNode* node) const;
    void GetMembersDescription(const CNomadObject* parent, const XmlNodeRef& xmlNode) const;

    // The list that members registered by this thread are added to. Returns the previous one.
    static ndVector<CMemberBase*>* SetActiveContainer(ndVector<CMemberBase*>* container);
    static __forceinline ndVector<CMemberBase*>* GetActiveContainer();
    static void PushBackMember(CMemberBase* memberToAdd);
    static void PushBackMembers(const ndVector<CMemberBase*>& membersToAdd);

    ndVector<CMemberBase*> ms_members;  // the parent class's first
    bool ms_isInitialized;
};
FC4_OFFSET(CNomadObjectDescriptor, ms_isInitialized, 0x10);
FC4_SIZE(CNomadObjectDescriptor, 0x18);

// Raw storage for a class's static descriptor: zeroed memory is an empty one, so no constructor has to run first. The
// original frees the list at exit.
class CNomadObjectDescriptorBSS {
public:
    __forceinline ~CNomadObjectDescriptorBSS() { Get().ms_members.ClearAndFree(); }
    __forceinline CNomadObjectDescriptor& Get() { return *(CNomadObjectDescriptor*)m_data; }
    __forceinline const CNomadObjectDescriptor& Get() const { return *(const CNomadObjectDescriptor*)m_data; }
    __forceinline int GetScriptTag() const { return m_scriptTag; }

    uint64 m_data[3] = {};
    bool m_initialized = false;  // unused in the PC build
    int m_scriptTag = -1;  // the class for Lua, when it has registered it
};
FC4_SIZE(CNomadObjectDescriptorBSS, 0x20);

class __declspec(novtable) CNomadObject : public CDynamicType {
    DECLARE_DYNAMIC_ROOT_TYPE(CNomadObject)

    FC4_EMIT virtual void LoadFromXML_Legacy(const XmlConstNodeRef&) {}
    virtual const CNomadObjectDescriptor& GetDescriptor() const = 0;

    void LoadFromXML(const XmlConstNodeRef& xmlNode);
    void SaveToXML(const XmlNodeRef& xmlNode) const;
    void Load(const ISerializableNode* node);
    void Save(ISerializableNode* node) const;
    FC4_EMIT void LoadState(const ISerializableNode* node) { GetDescriptor().LoadState(this, node); }         // line 98
    FC4_EMIT void SaveState(ISerializableNode* node) const { GetDescriptor().SaveState(this, node); }          // line 102
    __forceinline void GetMembersDescription(const XmlNodeRef& xmlNode) const {
        GetDescriptor().GetMembersDescription(this, xmlNode);
    }

    FC4_EMIT static void RegisterProperties() {}
    // True the first time only: the caller then registers the class's own members. The parent's come first.
    FC4_EMIT static bool BeginRegisterProperties(void (*RegisterParentPropertiesFnc)(), CNomadObjectDescriptor& objectDescriptor,
                                        CNomadObjectDescriptor& parentObjectDescriptor) {  // line 119
        if (objectDescriptor.ms_isInitialized)
            return false;
        RegisterParentPropertiesFnc();
        CNomadObjectDescriptor::SetActiveContainer(&objectDescriptor.ms_members);
        CNomadObjectDescriptor::PushBackMembers(parentObjectDescriptor.ms_members);
        objectDescriptor.ms_isInitialized = true;
        return true;
    }
    FC4_EMIT static bool BeginRegisterProperties(CNomadObjectDescriptor& objectDescriptor) {  // line 135
        if (objectDescriptor.ms_isInitialized)
            return false;
        CNomadObjectDescriptor::SetActiveContainer(&objectDescriptor.ms_members);
        objectDescriptor.ms_isInitialized = true;
        return true;
    }

protected:
    __forceinline CNomadObject() {}
    FC4_EXTERN_MEMBER CNomadObjectDescriptorBSS ms_descriptor;
};
FC4_SIZE(CNomadObject, 8);

// In a class derived from CNomadObject (macro names are ours).
#define DECLARE_NOMAD_OBJECT(Class, Parent)                                                                            \
    DECLARE_DYNAMIC_TYPE(Class, Parent)                                                                                \
    DECLARE_NOMAD_PROPERTIES(Class, Parent)
// Only the members' part, for a class template.
#define DECLARE_NOMAD_PROPERTIES(Class, Parent)                                                                        \
    static void RegisterProperties();                                                                                  \
    const CNomadObjectDescriptor& GetDescriptor() const override;                                                      \
    static __forceinline bool BeginRegisterProperties() {                                                              \
        return CNomadObject::BeginRegisterProperties(&Parent::RegisterProperties, ms_descriptor.Get(),                 \
                                                     Parent::ms_descriptor.Get());                                     \
    }                                                                                                                  \
                                                                                                                       \
protected:                                                                                                             \
    static CNomadObjectDescriptorBSS ms_descriptor;                                                                    \
                                                                                                                       \
public:

// In its .cpp, followed by the body of RegisterProperties, which registers the members in the order they are loaded.
#define BEGIN_NOMAD_PROPERTIES(Class)                                                                                  \
    CNomadObjectDescriptorBSS Class::ms_descriptor;                                                                    \
    const CNomadObjectDescriptor& Class::GetDescriptor() const {                                                       \
        RegisterProperties();                                                                                          \
        return ms_descriptor.Get();                                                                                    \
    }                                                                                                                  \
    void Class::RegisterProperties() {                                                                                 \
        if (!BeginRegisterProperties())                                                                                \
            return;
#define END_NOMAD_PROPERTIES }
