// What the engine found out about the processor. The file has no line information; its place in the tree is ours.
#pragma once
#include "fc4.h"

namespace Private {
// The answers to CPUID that CHardwareInfoCPU looks at. Member names are ours.
struct CPUInfo {
    CPUInfo();
    __forceinline bool HasHyperThreading() const { return m_features[1] >> 28 & 1; }  // more than one APIC id
    // Of the package, as leaf 1 gives them; 1 without hyper-threading.
    __forceinline uint32 GetLogicalCount() const { return HasHyperThreading() ? m_brandAndCount >> 16 & 0xFF : 1; }
    __forceinline uint32 GetCoreCount() const { return HasHyperThreading() ? (m_cache >> 26) + 1 : 1; }
    __forceinline unsigned char GetApicId() const { return (unsigned char)(m_brandAndCount >> 24); }

    uint32 m_maxLeaf;
    uint32 m_signature;
    uint32 m_brandAndCount;
    uint32 m_features[2];
    uint32 m_cache;  // leaf 4, or 0
    uint32 m_vendor[4];
    uint32 m_brand[12];
};
FC4_SIZE(CPUInfo, 0x58);

uint32 FindMaskWidth(uint32 count);
bool CPUCount(uint32* logical, uint32* cores, uint32* packages);
bool AMDCPUCount(uint32* logical, uint32* cores, uint32* packages);
}  // namespace Private
