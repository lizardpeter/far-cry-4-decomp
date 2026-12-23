#include "code/engineservices/nomaddb/nomaddbobjectgenid.h"
#include "code/engineservices/nomadobject/member.h"

// 1800D3370, 1800CE630  code/engineservices/nomaddb/nomaddbobjectgenid.cpp:4
BEGIN_NOMAD_PROPERTIES(CNomadDbObjectGenId)
    CMemberFactory::Create<GenericTypeHandler>("hidGenKey", NOMAD_MEMBER(CNomadDbObjectGenId, m_id, 19), nullptr);
    CMemberFactory::Create<GenericTypeHandler>("hidName", NOMAD_MEMBER(CNomadDbObjectGenId, m_name, 19), nullptr);
END_NOMAD_PROPERTIES
