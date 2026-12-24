#include "code/core/hardwareinfocpu.h"
#include "external/gear/system/system.h"
#include "fc4_win32.h"

FC4_WINAPI void* GetCurrentThread();
FC4_WINAPI void Sleep(uint32 milliseconds);

namespace Private {
static __forceinline void Cpuid(uint32* out, uint32 leaf) {
    __asm__("cpuid" : "=a"(out[0]), "=b"(out[1]), "=c"(out[2]), "=d"(out[3]) : "a"(leaf), "c"(0));
}

// 180001410
CPUInfo::CPUInfo() {
    memset(this, 0, sizeof(*this));
    uint32 r[4];
    Cpuid(r, 0);
    m_maxLeaf = r[0];
    m_vendor[0] = r[1];
    m_vendor[1] = r[3];
    m_vendor[2] = r[2];
    Cpuid(r, 1);
    m_signature = r[0];
    m_brandAndCount = r[1];
    m_features[0] = r[2];
    m_features[1] = r[3];
    Cpuid(r, 0x80000000);
    if (r[0] > 0x80000004) {
        Cpuid(m_brand, 0x80000002);
        Cpuid(m_brand + 4, 0x80000003);
        Cpuid(m_brand + 8, 0x80000004);
    }
    if (m_maxLeaf >= 4) {
        Cpuid(r, 4);
        m_cache = r[0];
    }
}

// 180001510
uint32 FindMaskWidth(uint32 count) {
    uint32 width = 0;
    for (count--; count; count >>= 1)
        width++;
    return width;
}

// Runs on each processor in turn and counts the different ids. 180001520
bool CPUCount(uint32* logical, uint32* cores, uint32* packages) {
    CPUInfo info;
    *packages = 1;
    *cores = info.GetCoreCount();
    *logical = info.GetLogicalCount();

    uint64 processMask, systemMask;
    GetProcessAffinityMask(GetCurrentProcess(), &processMask, &systemMask);
    if (processMask != systemMask)
        return false;

    unsigned char id[256];
    unsigned char packageIds[256];
    unsigned char coreIds[256];
    uint32 masks[256];  // which processors share an id; nothing reads them
    const uint32 threadsPerCore = info.GetLogicalCount() / info.GetCoreCount();
    void* thread = GetCurrentThread();
    uint32 count = 0;
    uint32 i = 0;
    // The mask rotates: with 32 processors or more it never passes the system's, and `i` runs off the arrays.
    for (uint32 mask = 1; mask && mask <= systemMask; mask = mask << 1 | mask >> 31, i++) {
        if (!SetThreadAffinityMask(thread, mask))
            continue;
        Sleep(0);
        CPUInfo here;
        unsigned char apicId = here.GetApicId();
        uint32 threadWidth = FindMaskWidth(threadsPerCore) & 0xFF;
        uint32 coreWidth = 0;
        for (uint32 n = here.GetCoreCount() - 1; n; n >>= 1)
            coreWidth++;
        // Shifts of a byte count modulo 32.
        coreIds[i] = (unsigned char)((0xFFu << (threadWidth + coreWidth & 31)) ^ (0xFFu << (threadWidth & 31))) & apicId;
        uint32 packageWidth = 0;
        for (uint32 n = here.GetLogicalCount() - 1; n; n >>= 1)
            packageWidth++;
        count++;
        packageIds[i] = (unsigned char)(0xFFu << (packageWidth & 31)) & apicId;
    }
    SetThreadAffinityMask(thread, processMask);
    Sleep(0);
    *logical = count;

    id[0] = coreIds[0] | packageIds[0];
    masks[0] = 1;
    *cores = 1;
    uint32 bit = 1;
    for (uint32 k = 1; k < count; k++) {
        bit += bit;
        unsigned char wanted = packageIds[k] | coreIds[k];
        uint32 n = 0;
        for (; n < *cores; n++) {
            if (id[n] == wanted) {
                masks[n] |= bit;
                break;
            }
        }
        if (n == *cores) {
            masks[n] = bit;
            id[n] = wanted;
            ++*cores;
        }
    }

    id[0] = packageIds[0];
    masks[0] = 1;
    bit = 1;
    for (uint32 k = 1; k < count; k++) {
        bit += bit;
        uint32 n = 0;
        for (; n < *packages; n++) {
            if (id[n] == packageIds[k]) {
                masks[n] |= bit;
                break;
            }
        }
        if (n == *packages) {
            masks[n] = bit;
            id[n] = packageIds[k];
            ++*packages;
        }
    }
    return true;
}
}  // namespace Private
