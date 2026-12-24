// DirectInput 8 (partial). Our file: declared by hand, so that no DirectX SDK is needed.
#pragma once
#include "external/microsoft/win32.h"

constexpr HRESULT DIERR_NOTINITIALIZED = 0x80070015;
constexpr HRESULT DIERR_INPUTLOST = 0x8007001E;
constexpr HRESULT DIERR_NOTACQUIRED = 0x8007000C;
constexpr HRESULT DIERR_OTHERAPPHASPRIO = 0x80070005;
constexpr HRESULT E_PENDING = 0x8000000A;

constexpr uint32 DISCL_NONEXCLUSIVE = 0x02;
constexpr uint32 DISCL_FOREGROUND = 0x04;
constexpr uint32 DISCL_BACKGROUND = 0x08;
constexpr uint32 DISCL_NOWINKEY = 0x10;

constexpr uint32 DIPH_BYOFFSET = 1;
constexpr uint32 DIEDFL_ATTACHEDONLY = 1;

struct DIPROPHEADER {
    uint32 dwSize, dwHeaderSize, dwObj, dwHow;
};
struct DIPROPDWORD {
    DIPROPHEADER diph;
    uint32 dwData;
};
struct DIPROPGUIDANDPATH {
    DIPROPHEADER diph;
    _GUID guidClass;
    WCHAR wszPath[260];
};
FC4_SIZE(DIPROPGUIDANDPATH, 0x228);
enum : uint64 { DIPROP_GUIDANDPATH = 12, DIPROP_VIDPID = 24 };  // passed where a GUID's address is expected

constexpr unsigned char DI8DEVTYPE_MOUSE = 0x12;
constexpr unsigned char DI8DEVTYPE_KEYBOARD = 0x13;
constexpr unsigned char DI8DEVTYPE_JOYSTICK = 0x14;
constexpr unsigned char DI8DEVTYPE_GAMEPAD = 0x15;
constexpr unsigned char DI8DEVTYPE_DRIVING = 0x16;
constexpr unsigned char DI8DEVTYPE_FLIGHT = 0x17;
constexpr unsigned char DI8DEVTYPE_1STPERSON = 0x18;
constexpr unsigned char DI8DEVTYPE_SCREENPOINTER = 0x1A;
constexpr unsigned char DI8DEVTYPE_SUPPLEMENTAL = 0x1C;

constexpr int DIENUM_STOP = 0;
constexpr int DIENUM_CONTINUE = 1;

constexpr unsigned char DIK_RETURN = 0x1C;
constexpr unsigned char DIK_LCONTROL = 0x1D;
constexpr unsigned char DIK_LSHIFT = 0x2A;
constexpr unsigned char DIK_BACKSLASH = 0x2B;
constexpr unsigned char DIK_RSHIFT = 0x36;
constexpr unsigned char DIK_LMENU = 0x38;
constexpr unsigned char DIK_TAB = 0x0F;
constexpr unsigned char DIK_F2 = 0x3C;
constexpr unsigned char DIK_OEM_102 = 0x56;
constexpr unsigned char DIK_NUMPADENTER = 0x9C;
constexpr unsigned char DIK_RCONTROL = 0x9D;
constexpr unsigned char DIK_RMENU = 0xB8;

struct DIMOUSESTATE2 {
    long lX, lY, lZ;
    unsigned char rgbButtons[8];
};
struct DIJOYSTATE {
    long lX, lY, lZ, lRx, lRy, lRz;
    long rglSlider[2];
    uint32 rgdwPOV[4];
    unsigned char rgbButtons[32];
};
FC4_SIZE(DIMOUSESTATE2, 0x14);
FC4_SIZE(DIJOYSTATE, 0x50);

struct DIDEVICEOBJECTINSTANCEW {
    uint32 dwSize;
    _GUID guidType;
    uint32 dwOfs, dwType, dwFlags;
    WCHAR tszName[260];
    uint32 dwFFMaxForce, dwFFForceResolution;
    unsigned short wCollectionNumber, wDesignatorIndex, wUsagePage, wUsage;
    uint32 dwDimension;
    unsigned short wExponent, wReportId;
};
FC4_SIZE(DIDEVICEOBJECTINSTANCEW, 0x240);

struct DIDEVICEINSTANCEW {
    uint32 dwSize;
    _GUID guidInstance, guidProduct;
    uint32 dwDevType;
    WCHAR tszInstanceName[260], tszProductName[260];
    _GUID guidFFDriver;
    unsigned short wUsagePage, wUsage;
};
FC4_SIZE(DIDEVICEINSTANCEW, 0x44C);

struct _DIDATAFORMAT;
extern "C" __declspec(dllimport) const _DIDATAFORMAT c_dfDIKeyboard;  // from dinput8.lib
extern "C" __declspec(dllimport) const _DIDATAFORMAT c_dfDIMouse2;
extern "C" __declspec(dllimport) const _DIDATAFORMAT c_dfDIJoystick;

struct IDirectInputDevice8W {
    virtual HRESULT QueryInterface(const _GUID& riid, void** out) = 0;
    virtual uint32 AddRef() = 0;
    virtual uint32 Release() = 0;
    virtual HRESULT GetCapabilities(void* caps) = 0;
    virtual HRESULT EnumObjects(void* callback, void* ref, uint32 flags) = 0;
    virtual HRESULT GetProperty(const _GUID& property, void* header) = 0;
    virtual HRESULT SetProperty(const _GUID& property, const void* header) = 0;
    virtual HRESULT Acquire() = 0;
    virtual HRESULT Unacquire() = 0;
    virtual HRESULT GetDeviceState(uint32 size, void* data) = 0;
    virtual HRESULT GetDeviceData(uint32 size, void* data, uint32* count, uint32 flags) = 0;
    virtual HRESULT SetDataFormat(const _DIDATAFORMAT* format) = 0;
    virtual HRESULT SetEventNotification(HANDLE event) = 0;
    virtual HRESULT SetCooperativeLevel(HWND window, uint32 flags) = 0;
    virtual HRESULT GetObjectInfo(DIDEVICEOBJECTINSTANCEW* info, uint32 object, uint32 how) = 0;
    virtual HRESULT GetDeviceInfo(DIDEVICEINSTANCEW* info) = 0;
    virtual HRESULT RunControlPanel(HWND owner, uint32 flags) = 0;
    virtual HRESULT Initialize(void* instance, uint32 version, const _GUID& guid) = 0;
    virtual HRESULT CreateEffect(const _GUID& guid, const void* effect, void** out, void* outer) = 0;
    virtual HRESULT EnumEffects(void* callback, void* ref, uint32 type) = 0;
    virtual HRESULT GetEffectInfo(void* info, const _GUID& guid) = 0;
    virtual HRESULT GetForceFeedbackState(uint32* state) = 0;
    virtual HRESULT SendForceFeedbackCommand(uint32 flags) = 0;
    virtual HRESULT EnumCreatedEffectObjects(void* callback, void* ref, uint32 flags) = 0;
    virtual HRESULT Escape(void* escape) = 0;
    virtual HRESULT Poll() = 0;
};

struct IDirectInput8W {
    virtual HRESULT QueryInterface(const _GUID& riid, void** out) = 0;
    virtual uint32 AddRef() = 0;
    virtual uint32 Release() = 0;
    virtual HRESULT CreateDevice(const _GUID& guid, IDirectInputDevice8W** device, void* outer) = 0;
    virtual HRESULT EnumDevices(uint32 deviceClass, int (*callback)(const DIDEVICEINSTANCEW* instance, void* ref),
                                void* ref, uint32 flags) = 0;
};
