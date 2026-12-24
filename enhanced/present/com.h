// What presenting needs of DXGI and Direct3D 11 beyond include/external/d3d11/d3d11.h: methods by their vtable slot, so
// that no SDK header is needed. Slots, values and identifiers are the published ones.
#pragma once
#include "external/d3d11/d3d11.h"

template <int Slot, class Result, class... Arguments> __forceinline Result ComCall(void* object, Arguments... arguments) {
    using Method = Result(void*, Arguments...);
    return (*static_cast<Method***>(object))[Slot](object, arguments...);
}

constexpr GUID kDXGIFactory5 = {0x7632e1f5, 0xee65, 0x4dca, {0x87, 0xfd, 0x84, 0xcd, 0x75, 0xf8, 0x83, 0x8d}};
constexpr GUID kDXGISwapChain2 = {0xa8be2ac4, 0x199f, 0x4946, {0xb3, 0x31, 0x79, 0x59, 0x9f, 0xb9, 0x8d, 0xe7}};
constexpr GUID kDXGIDevice1 = {0x77db970f, 0x6276, 0x48ba, {0xba, 0x28, 0x07, 0x01, 0x43, 0xb4, 0x39, 0x2c}};
constexpr GUID kD3D11Device5 = {0x8ffde202, 0xa0e7, 0x45df, {0x9e, 0x01, 0xe8, 0x37, 0x80, 0x1b, 0x5e, 0xa0}};
constexpr GUID kD3D11DeviceContext4 = {0x917600da, 0xf58c, 0x4c33, {0x98, 0xd8, 0x3e, 0x15, 0xb3, 0x90, 0xfa, 0x24}};
constexpr GUID kD3D11Fence = {0xaffde9d1, 0x1df7, 0x4bb7, {0x8a, 0x34, 0x0f, 0x46, 0x25, 0x1d, 0xab, 0x80}};

namespace Slot {
enum {
    Factory5_CheckFeatureSupport = 28,           // (feature, data, size)
    SwapChain2_SetMaximumFrameLatency = 31,      // (count)
    SwapChain2_GetMaximumFrameLatency = 32,      // (count*)
    SwapChain2_GetFrameLatencyWaitableObject = 33,  // a handle that the caller closes
    Device1_SetMaximumFrameLatency = 12,         // (count)
    Output_GetDisplayModeList = 8,               // (format, flags, count*, modes*)
    Device5_CreateFence = 68,                    // (value, flags, iid, fence**)
    Context4_Signal = 147,                       // (fence, value)
    Fence_GetCompletedValue = 8,
    Fence_SetEventOnCompletion = 9,              // (value, event)
};
}

enum : unsigned int {
    kChainWaitable = 0x40,  // DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT: 8.1, not in exclusive full screen
    kChainTearing = 0x800,  // DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING
    kPresentTearing = 0x200,  // DXGI_PRESENT_ALLOW_TEARING: only with interval 0, not in exclusive full screen
};
constexpr HRESULT kInvalidCall = HRESULT(0x887A0001), kDeviceHung = HRESULT(0x887A0006),
                  kNotCurrentlyAvailable = HRESULT(0x887A0022), kDriverInternalError = HRESULT(0x887A0020),
                  kModeChangeInProgress = HRESULT(0x087A0008);
