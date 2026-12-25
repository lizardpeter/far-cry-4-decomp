// P0140: the hardware's description comes from Windows (hardware/hardware.h), so systemdetection64.dll isn't loaded.
#include "code/graphicstoolbox/config/systemdetectionhelper.h"
#include "hardware/hardware.h"
#include "runtime/lock.h"

static SRWLOCK s_lock;
static uint32 s_queries;
static unsigned long s_direct3DMajor;  // 0 until there is a device

// 1800F36B0
void CSystemDetectionHelper::BeginQuery() {
    Lock lock(s_lock);
    if (s_queries++ == 0)
        HardwareForget();
}

// 1800E0C50
void CSystemDetectionHelper::EndQuery() {
    Lock lock(s_lock);
    if (s_queries)
        s_queries--;
}

// 1800E0CA0
Gear::SystemDetection::Hardware* CSystemDetectionHelper::GetHardwareInfo() { return HardwareGet(); }

// 1800E0CB0
void CSystemDetectionHelper::UpdateDxFutureLevel(unsigned long major, unsigned long) { s_direct3DMajor = major; }

// 1800E5450
float CSystemDetectionHelper::GetCPUScore() { return float(HardwareGet()->GetCPU()->m_coreCount); }

// 1800E5400. The original goes by the number in the card's name: a GeForce RTX 4090 is a GeForce 4 of 2002 to it (1.0).
float CSystemDetectionHelper::GetGPUScore() {
    if (s_direct3DMajor && s_direct3DMajor < 11)
        return 0.0f;
    return HardwareScoreGpu(HardwareGet()->GetGraphics()->GetDisplayAdapter(0)->m_memory);
}
