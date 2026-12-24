// code/physics/physworld.cpp (partial): the times of the last step
#include "code/physics/physworld.h"
#include "code/physics/private/physworldimpl.h"

// 1804A57F0  code/physics/physworld.cpp:1142
float CPhysWorld::GetTotalPhysDeltaTime() const { return m_impl->GetTotalPhysDeltaTime(); }

// 1804A5800  code/physics/physworld.cpp:1148
float CPhysWorld::GetTimeStepRest() const { return m_impl->GetTimeStepRest(); }

// 1804A5810  code/physics/physworld.cpp:1160
float CPhysWorld::GetFixedStepTime() const { return m_impl->GetFixedStepTime(); }
