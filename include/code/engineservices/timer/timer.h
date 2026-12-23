// code/engineservices/timer/timer.h (partial)
#pragma once
#include "fc4.h"

class CTimer {
public:
    static __forceinline CTimer* GetInstance() { return ms_instance; }
    // The length of this frame in game time, seconds.
    float GetFrameGameTime() const;

protected:
    FC4_EXTERN_MEMBER CTimer* ms_instance;
};
