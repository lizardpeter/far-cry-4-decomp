#include "code/engineservices/nomaddb/nomaddbobjectnamed.h"
#include "code/engineservices/nomaddb/nomaddb.h"
#include "code/engineservices/nomadobject/member.h"
#include "code/engineservices/nomadobject/serializationevent.h"
#include "code/engineservices/nomadobject/virtualmember.h"

// 1800D33D0, 1800CE680  code/engineservices/nomaddb/nomaddbobjectnamed.cpp:8
BEGIN_NOMAD_PROPERTIES(CNomadDbObjectNamed)
    CMemberFactory::Create<GenericTypeHandler>("hidName", NOMAD_MEMBER(CNomadDbObjectNamed, m_nameStr, 3), nullptr);
    CVirtualMemberFactory<GenericTypeHandler, 2>::Create("hidKey", &CNomadDbObjectNamed::SetKey,
                                                         &CNomadDbObjectNamed::GetKey, nullptr);
    CNomadObjectDescriptor::PushBackMember(
        new CSerializationEvent<CNomadDbObjectNamed, 1>(&CNomadDbObjectNamed::PostLoad_LegacyDataConversion));
END_NOMAD_PROPERTIES

// 1800BB930  code/engineservices/nomaddb/nomaddbobjectnamed.cpp:19
uint64 CNomadDbObjectNamed::GenerateKeyFromName(CStringID name) const { return name.GetUniqueID(); }

// 1800BDEF0  code/engineservices/nomaddb/nomaddbobjectnamed.cpp:29
void CNomadDbObjectNamed::PostLoad_LegacyDataConversion() { m_name.SetContent(m_nameStr.c_str()); }

// 1800BB940  code/engineservices/nomaddb/nomaddbobjectnamed.cpp:38  A name, once there, isn't changed.
void CNomadDbObjectNamed::SetKey(uint64 key) {
    if (!m_name.IsValid())
        m_name = CStringID(GetKey32FromKey(key));
}

// 1800D33F0  code/engineservices/nomaddb/nomaddbobjectnamed.cpp:55
void CNomadDbObjectNamed::SetName(const char* name) {
    CStringID nameId(name);
    if (m_name.IsValid() && nameId.IsValid() && m_name != nameId) {
        uint64 oldKey = GetKey();
        uint64 newKey = GenerateKeyFromName(nameId);
        if (oldKey != newKey)
            CNomadDb::GetInstance()->MoveLibraryObject(m_type, oldKey, newKey);
    }
    m_nameStr = name;
    m_name.SetContent(m_nameStr.c_str());
}
