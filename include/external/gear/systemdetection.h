// What the game asks systemdetection64.dll about the computer (Gear::SystemDetection, Ubisoft). The layout is read from the
// DLL (version 1.0.0.8, March 2013) and from every caller in FC64.dll; the names in quotes in the DLL are the classes'.
// Members that no caller reads are here so that the others are where they belong.
#pragma once
#include "fc4.h"

namespace Gear {
namespace SystemDetection {

class CPU {
public:
    enum Vendor { Vendor_Unknown = 0, Vendor_AMD = 1, Vendor_Intel = 4 };  // our names; the DLL knows more, long gone ones

    virtual ~CPU() = default;
    virtual const char* GetName() const = 0;

    uint64 m_frequency;  // Hz
    uint32 m_logicalCount;
    uint32 m_coreCount;
    uint32 m_packageCount;
    uint32 m_vendor;
    uint32 m_simd;  // 8: SSE4.2, 7: 4.1, 6: SSSE3, 5: 3, 4: 2, 3: SSE, 2: MMX, 1: none
};

struct Memory {
    uint32 m_type;
    uint64 m_total;  // bytes
    uint64 m_unknown10;
};

struct Network {
    bool m_isConnected;
    uint32 m_speed;  // bits a second
};

struct OS {
    enum Type { Unknown = 0, Windows2000 = 4, WindowsXP = 5, WindowsVista = 6, Windows7 = 7 };  // servers: 0x65 to 0x67

    uint32 m_type;
    uint32 m_servicePack;
    bool m_is64Bit;
    char m_country[9];  // ISO 3166
};

class DisplayMode {
public:
    virtual ~DisplayMode() = default;

    uint32 m_width, m_height;
    uint32 m_bitsPerPixel;
    uint32 m_refreshRate;  // Hz, rounded
};

class Output {
public:
    virtual ~Output() = default;
    virtual DisplayMode* GetDisplayMode(uint32 index) = 0;  // null from the end on
};

class DisplayAdapter {
public:
    virtual ~DisplayAdapter() = default;
    virtual const char* GetName() const = 0;
    virtual void* GetUnknown10(uint32 index) = 0;
    virtual Output* GetOutput(uint32 index) = 0;

    uint32 m_api;
    uint32 m_vendor;  // PCI: 0x10DE, 0x1002, 0x8086
    uint32 m_family;  // found by reading the name, see docs/hardware.md
    uint32 m_model;
    char m_unknown18[0x28];
    uint64 m_memory;  // bytes
};
FC4_OFFSET(DisplayAdapter, m_family, 0x10);
FC4_OFFSET(DisplayAdapter, m_memory, 0x40);

class Graphics {
public:
    virtual ~Graphics() = default;
    virtual DisplayAdapter* GetDisplayAdapter(uint32 index) = 0;  // null from the end on
    virtual uint32 GetMonitorCount() const = 0;
    virtual void GetDesktopSize(uint32& width, uint32& height) const = 0;  // the main monitor's

    uint32 m_directXMajor, m_directXMinor;
    char m_directXLetter;
};

class Hardware {
public:
    virtual ~Hardware() = default;
    virtual CPU* GetCPU() = 0;
    virtual void* GetLogicalDisks() = 0;  // never called
    virtual Memory* GetMemory() = 0;
    virtual Network* GetNetwork() = 0;
    virtual OS* GetOS() = 0;
    virtual Graphics* GetGraphics() = 0;
    virtual void* GetUnknown38() = 0;  // never called
};

FC4_OFFSET(CPU, m_coreCount, 0x14);
FC4_OFFSET(CPU, m_vendor, 0x1C);
FC4_OFFSET(Memory, m_total, 8);
FC4_OFFSET(Network, m_speed, 4);
FC4_OFFSET(OS, m_is64Bit, 8);
FC4_OFFSET(DisplayMode, m_refreshRate, 0x14);
FC4_OFFSET(Graphics, m_directXMajor, 8);

}  // namespace SystemDetection
}  // namespace Gear
