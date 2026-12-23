#include "code/engineservices/nomaddb/nomaddbobject.h"
#include "code/engineservices/nomadobject/virtualmember.h"

// 1800CE5A0, 1800C9430  code/engineservices/nomaddb/nomaddbobject.cpp:6
BEGIN_NOMAD_PROPERTIES(CNomadDbObject)
    CVirtualMemberFactory<GenericTypeHandler, 3>::Create(
        "hidSingleObject", &CNomadDbObject::SetSingleObject, &CNomadDbObject::GetSingleObject, nullptr);
    CVirtualMemberFactory<GenericTypeHandler, 3>::Create(
        "bCanBeShared", &CNomadDbObject::SetCanBeShared, &CNomadDbObject::GetCanBeShared, nullptr);
END_NOMAD_PROPERTIES

// 1800CE610  code/engineservices/nomaddb/nomaddbobject.cpp:11
CNomadObjectDescriptorBSS CNomadDbObject32::ms_descriptor;
void CNomadDbObject32::RegisterProperties() {
    CNomadObject::BeginRegisterProperties(&CNomadDbObject::RegisterProperties, ms_descriptor.Get(),
                                          CNomadDbObject::ms_descriptor.Get());
}
