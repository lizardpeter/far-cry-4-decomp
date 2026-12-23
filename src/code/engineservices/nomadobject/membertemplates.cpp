// Instantiations of the member templates that stand for the hundreds of others: the original has them where each class
// registers its members. Not a file of the original.
#include "code/engineservices/nomadobject/containermember.h"
#include "code/engineservices/nomadobject/groupmember.h"
#include "code/engineservices/nomadobject/offsetmember.h"
#include "code/engineservices/nomadobject/serializationevent.h"
#include "code/engineservices/nomadobject/virtualmember.h"

// Only named: a member pointer into a class with one base is an offset, whatever the class holds.
class __single_inheritance CPhysicQualityConfig;
class __single_inheritance CVehicleWheeledPhysComponent;
class __multiple_inheritance CTrackingService;

// Elements of an array: 18083DF40, 18083E430, 18083E460, 1808AB470
template void COffsetMemberFactory<GenericTypeHandler, 19>::Create(const char*,
                                                                    unsigned long (CPhysicQualityConfig::*)[2], uint32,
                                                                    UiGenericType*);

// A vector of floats: 1808B4360, 1808AB5C0, 1803B05D0, 1808C3DA0, 1808EAD60, 1808F3AE0 and its handler's
// 1803AC990, 180386FE0, 1808E68D0, 1808F1060
template void CContainerMemberFactory<GenericContainerHandler, NomadVectorProvider, NoChildTypeHandler, 31, 1>::Create(
    ndVector<float> CVehicleWheeledPhysComponent::*, const char*, const char*, const char*, const char*,
    UiGenericType*);
using FloatsHandler =
    GenericContainerHandler<NomadVectorProvider<CVehicleWheeledPhysComponent, ndVector<float>>, NoChildTypeHandler>;
template void FloatsHandler::LoadState(const ISerializableNode*, CVehicleWheeledPhysComponent*, ndVector<float>&);
template void FloatsHandler::Save(ISerializableNode*, CVehicleWheeledPhysComponent*, ndVector<float>&);
template void FloatsHandler::SaveState(ISerializableNode*, CVehicleWheeledPhysComponent*, ndVector<float>&);
template CContainerMember<CVehicleWheeledPhysComponent, ndVector<float>, FloatsHandler, 31, 1>::CContainerMember(
    ndVector<float> CVehicleWheeledPhysComponent::*, const char*, const char*, const char*, const char*,
    UiGenericType*);

// Groups, created by 180D388F0, 1801D9250, 18080AED0, 1800EABF0 and 1809D4FC0: 1801D83D0, 1809D2520, 180806DF0, 1809D2590, 1800E8B50, 180D23290 and without a node of their own
// 18045BFE0, 18045C040, 180A2FE30, 180B68090, 18045C0A0
template CGroupMember<1, 1>* CGroupMember<1, 1>::Create(const char*);
template CGroupMember<1, 3>* CGroupMember<1, 3>::Create(const char*);
template CGroupMember<1, 15>* CGroupMember<1, 15>::Create(const char*);
template CGroupMember<1, 19>* CGroupMember<1, 19>::Create(const char*);
template CGroupMember<1, 31>* CGroupMember<1, 31>::Create(const char*);
template void CGroupMember<0, 31>::Load(CNomadObject*, const ISerializableNode*);
template void CGroupMember<0, 31>::Save(const CNomadObject*, ISerializableNode*);
template void CGroupMember<0, 31>::LoadState(CNomadObject*, const ISerializableNode*);
template void CGroupMember<0, 31>::SaveState(const CNomadObject*, ISerializableNode*);
template void CGroupMember<0, 31>::GetUiInfo(const CNomadObject*, const XmlNodeRef&);
