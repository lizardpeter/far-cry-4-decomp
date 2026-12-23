#include "code/engineservices/nomaddb/nomaddbobjectsequentialid.h"
#include "code/engineservices/nomadobject/member.h"

// 1800D08C0, 1800D0920 and 1800CC330, 1800CC380  code/engineservices/nomaddb/nomaddbobjectsequentialid.cpp:4
template <class Id> CNomadObjectDescriptorBSS CNomadDbObjectSeqId<Id>::ms_descriptor;
template <class Id> const CNomadObjectDescriptor& CNomadDbObjectSeqId<Id>::GetDescriptor() const {
    RegisterProperties();
    return ms_descriptor.Get();
}
template <class Id> void CNomadDbObjectSeqId<Id>::RegisterProperties() {
    if (!BeginRegisterProperties())
        return;
    CMemberFactory::Create<GenericTypeHandler>("hidName", NOMAD_MEMBER(CNomadDbObjectSeqId, m_name, 3), nullptr);
    CMemberFactory::Create<GenericTypeHandler>("disId", NOMAD_MEMBER(CNomadDbObjectSeqId, m_id, 3), nullptr);
}

template const CNomadObjectDescriptor& CNomadDbObjectSeqId<unsigned char>::GetDescriptor() const;
template void CNomadDbObjectSeqId<unsigned char>::RegisterProperties();
template const CDynamicType::SHierarchyInfo* CNomadDbObjectSeqId<unsigned char>::GetHierarchyInfo() const;
template ndStringBase<char> CNomadDbObjectSeqId<unsigned char>::GetName() const;
template void CNomadDbObjectSeqId<unsigned char>::SetName(const char*);
template uint64 CNomadDbObjectSeqId<unsigned char>::GetKey() const;
template void CNomadDbObjectSeqId<unsigned char>::SetKey(uint64);
template bool CNomadDbObjectSeqId<unsigned char>::IsValid() const;
template const CNomadObjectDescriptor& CNomadDbObjectSeqId<unsigned short>::GetDescriptor() const;
template void CNomadDbObjectSeqId<unsigned short>::RegisterProperties();
template const CDynamicType::SHierarchyInfo* CNomadDbObjectSeqId<unsigned short>::GetHierarchyInfo() const;
template ndStringBase<char> CNomadDbObjectSeqId<unsigned short>::GetName() const;
template void CNomadDbObjectSeqId<unsigned short>::SetName(const char*);
template uint64 CNomadDbObjectSeqId<unsigned short>::GetKey() const;
template void CNomadDbObjectSeqId<unsigned short>::SetKey(uint64);
template bool CNomadDbObjectSeqId<unsigned short>::IsValid() const;
