// The functions of code/engineservices/entity/entityhandle.h that the original has out of line for CEntity.
#include "code/engine/entity/entity.h"

// 1805E0840  code/engineservices/entity/entityhandle.h:79
template <typename T> bool TEntityHandle<T>::IsReady() const { return GetPtr() && GetPtr()->IsOkToUpdate(); }

template bool TEntityHandle<CEntity>::IsReady() const;
// 1805E0870  code/engineservices/entity/entityhandle.h:62
template bool TEntityHandle<CEntity>::operator!=<CEntity>(const TEntityHandle<CEntity>&) const;
// 1805EC400  code/engineservices/entity/entityhandle.h:92
template TEntityHandle<CEntity> TEntityHandle<CEntity>::DynamicCast<CBaseEntity>(const TEntityHandle<CBaseEntity>&);
