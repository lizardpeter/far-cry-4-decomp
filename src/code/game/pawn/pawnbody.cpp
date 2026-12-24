// code/game/pawn/pawnbody.cpp (partial)
#include "code/game/pawn/pawn.h"

// 180BD11E0  pawnbody.cpp:431
ndVec_tpl<float, 3> CPawnBody::GetCachedCameraPartPos() const { return m_cachedCameraPartPos; }

// 180BCDDB0  pawnbody.cpp:439
Gear::Quaternion4<float> CPawnBody::GetCachedCameraPartRot() const { return m_cachedCameraPartRot; }
