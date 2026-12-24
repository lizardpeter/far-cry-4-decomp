// (partial)
#pragma once
#include "code/core/basic/singleton.h"

class CMissionBlockManager {
    FC4_SINGLETON(CMissionBlockManager)
    uint64 GetDefaultMBlockLayerId() const;
};
