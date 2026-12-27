#include "code/engineservices/input/hid/hidxinputdriver.h"
#include "code/engineservices/input/hid/hidinputmanager.h"
#include "input/moments.h"
#include "input/pad_thread.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(float, OriginalGetInputValue, "?GetInputValue@XInputDriver@HID@@AEAAMKEW4FrameIndex@InputDriver@2@@Z",
             HID::XInputDriver* self, uint32 deviceId, unsigned char inputIndex, HID::InputDriver::FrameIndex frame);

extern "C" __declspec(dllimport) int QueryPerformanceCounter(long long*);
extern "C" __declspec(dllimport) int QueryPerformanceFrequency(long long*);

namespace HID {
// An empty slot is looked at once in this time, one slot after the other, so that a pad that is plugged in is there after
// a second at most and no frame pays for more than one.
constexpr int SLOT_LOOKS_PER_SECOND = 4;

// P0117 (B0204). 1800A5D70  hidxinputdriver.cpp:121
// For a slot without a pad, Windows searches for one at every XInputGetState, which can take far longer than reading a pad.
// The rest is as in src/: the calls that are to go are in the middle of the function.
void XInputDriver::Update(float deltaTime, EventHandler*) {
    if (!InputManager::Get()->HasFocus()) {
        m_Rumble.Update(0.0f, m_Device[m_currentDevice].m_IdleTime, m_Device[m_currentDevice].m_IsConnected);
        UpdateRumbleInternal();
        for (CXInputDeviceInfo& device : m_Device) {
            if (device.m_IsConnected) {
                device.m_CurrentStateIndex ^= 1;
                memset(&device.m_State[device.m_CurrentStateIndex], 0, sizeof(device.m_State[0]));
            }
        }
        return;
    }

    static long long s_nextLook;  // 0 at first: then all slots are looked at
    static uint32 s_nextSlot;
    long long now, frequency;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&frequency);
    uint32 looked = 0;  // a bit for each empty slot that is due
    if (!s_nextLook) {
        looked = (1 << MAX_DEVICES) - 1;
        s_nextLook = now + frequency / SLOT_LOOKS_PER_SECOND;
    } else if (now >= s_nextLook) {
        looked = 1 << s_nextSlot;
        s_nextSlot = (s_nextSlot + 1) % MAX_DEVICES;
        s_nextLook = now + frequency / SLOT_LOOKS_PER_SECOND;
    }

    uint32 used = m_currentDevice;
    for (unsigned short i = MAX_DEVICES; i-- != 0;) {
        CXInputDeviceInfo& device = m_Device[i];
        if (!device.m_IsConnected && !(looked & 1 << i))
            continue;  // left as it was when nothing answered: cleared
        uint32 next = device.m_CurrentStateIndex ^ 1;
        _XINPUT_STATE& state = device.m_State[next];
        if (XInputGetState(i, &state) != 0) {
            device.m_IsConnected = false;
            memset(device.m_State, 0, sizeof(device.m_State));  // both: this slot isn't written again every frame
            device.m_IdleTime = 0.0f;
            continue;
        }
        device.m_CurrentStateIndex = next;
        if (!device.m_IsConnected) {
            if (XInputGetCapabilities(i, 0, &device.m_Capabilities) == 0) {
                device.m_State[next ^ 1] = state;
                device.m_IsConnected = true;
                device.m_IdleTime = 0.0f;
            }
        } else if (IsDeviceIdle(state)) {
            device.m_IdleTime += deltaTime;
        } else {
            device.m_IdleTime = 0.0f;
            used = i;
        }
    }
    if (used != m_currentDevice) {
        SwitchOffRumble(m_currentDevice);
        m_currentDevice = used;
        SwitchOnRumble(used);
    }
    PadThread::Use(m_Device[used].m_IsConnected ? (int)used : PadThread::NO_PAD);
    NoteInputMoments();
    m_Rumble.Update(deltaTime, m_Device[m_currentDevice].m_IdleTime, m_Device[m_currentDevice].m_IsConnected);
    UpdateRumbleInternal();
}

// P0023. 18009F7B0  hidxinputdriver.cpp:588
// The sticks of XInput pads work over their whole range, as in the Xbox 360 build. The original has a dead zone of 32767,
// so that only a stick pushed past that circle counted. The action map's own dead zones still apply.
float XInputDriver::GetInputValue(uint32 deviceId, unsigned char inputIndex, FrameIndex frame) {
    const CXInputDeviceInfo* device = GetInputDeviceInfo();
    const _XINPUT_GAMEPAD* shown = device ? GetShownPad() : nullptr;
    if (shown) {  // P0158: as it was at a moment of the frame
        _XINPUT_GAMEPAD& current = const_cast<CXInputDeviceInfo*>(device)->m_State[device->m_CurrentStateIndex].Gamepad;
        const _XINPUT_GAMEPAD real = current;
        current = *shown;
        ShowInputOfFrame();
        const float value = GetInputValue(deviceId, inputIndex, FI_CURRENT_FRAME);
        current = real;
        ShowInputAgain();
        return value;
    }
    if (!device || inputIndex < LEFT_STICK_X || inputIndex > RIGHT_STICK_Y)
        return OriginalGetInputValue(this, deviceId, inputIndex, frame);
    uint32 state = device->m_CurrentStateIndex ^ (frame != FI_CURRENT_FRAME ? 1 : 0);
    int value = (&device->m_State[state].Gamepad.sThumbLX)[inputIndex - LEFT_STICK_X];
    return NormalizeSignedInput(value, 0, 0x7fff);
}
}  // namespace HID
