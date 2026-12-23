// CEnumMember: names for the values of an enumeration, for the editor. It holds no value and is never loaded or saved.
#pragma once
#include "code/engineservices/nomadobject/member.h"
#include "external/gear/container/pair.h"

class CEnumMember : public CMemberBase {
public:
    struct SEnumValue {
        __forceinline SEnumValue(const char* valueName) : m_valueName(valueName), m_hasCustomValue(false) {}
        __forceinline SEnumValue(const char* valueName, long customValue)
            : m_valueName(valueName), m_hasCustomValue(true), m_customValue(customValue) {}

        const char* m_valueName;
        bool m_hasCustomValue;  // otherwise the value is its position
        long m_customValue;
    };
    using RemoteContainer = ndVector<Gear::SacPair<const char*, long>>;  // our name

    CEnumMember(const char* enumName);

    void Load(CNomadObject*, const ISerializableNode*) override {}
    void Save(const CNomadObject*, ISerializableNode*) override {}
    void LoadState(CNomadObject*, const ISerializableNode*) override {}
    void SaveState(const CNomadObject*, ISerializableNode*) override {}
    void GetUiInfo(const CNomadObject* parent, const XmlNodeRef& xmlNode) override;

    // Takes the values from elsewhere, in place of the member's own. AddValue then does nothing.
    __forceinline void SpecifySourceContainer(const RemoteContainer* container) { m_remoteContainerPtr = container; }
    void AddValue(const char* value);
    void AddValue(const char* value, long customValue);
    __forceinline const ndVector<SEnumValue>& GetValues() const { return m_localContainer; }

    static CEnumMember* Create(const char* name) {  // line 123
        CEnumMember* member = new CEnumMember(name);
        CNomadObjectDescriptor::PushBackMember(member);
        return member;
    }

private:
    ndVector<SEnumValue> m_localContainer;
    const RemoteContainer* m_remoteContainerPtr;
};
FC4_SIZE(CEnumMember::SEnumValue, 0x10);
FC4_SIZE(CEnumMember, 0x38);
