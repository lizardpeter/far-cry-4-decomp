#include "input/key_batch.h"
#include "input/raw_input.h"

// Uses Windows only, so that tests/enhanced/native can run it without the game.
void EnhancedLog(const char* text);
void EnhancedLog(const char* text, unsigned long long hex);

#define WINAPI_IMPORT extern "C" __declspec(dllimport)
using HANDLE = void*;
struct HWND__;
using HWND = HWND__*;
struct tagMSG {
    HWND window;
    unsigned int message;
    unsigned long long wParam;
    long long lParam;
    unsigned long time;
    long x, y;
};
struct RAWINPUTDEVICE {
    unsigned short usagePage, usage;
    unsigned long flags;
    HWND target;
};
struct RAWMOUSE {
    unsigned short flags;
    alignas(4) unsigned short buttonFlags;
    unsigned short buttonData;
    unsigned long rawButtons;
    long lastX, lastY;
    unsigned long extraInformation;
};
struct RAWKEYBOARD {
    unsigned short makeCode, flags, reserved, vkey;
    unsigned int message;
    unsigned long extraInformation;
};
struct RAWINPUT {
    unsigned long type, size;
    HANDLE device;
    unsigned long long wParam;
    union {
        RAWMOUSE mouse;
        RAWKEYBOARD keyboard;
    };
};
static_assert(sizeof(RAWMOUSE) == 24 && sizeof(RAWKEYBOARD) == 16 && sizeof(RAWINPUT) == 48 &&
              __builtin_offsetof(RAWMOUSE, buttonFlags) == 4 && __builtin_offsetof(RAWMOUSE, lastX) == 12, "winuser.h's");

WINAPI_IMPORT int QueryPerformanceCounter(long long* count);
WINAPI_IMPORT HANDLE CreateThread(void*, unsigned long long, unsigned long (*)(void*), void*, unsigned long, unsigned long*);
WINAPI_IMPORT HANDLE GetCurrentThread();
WINAPI_IMPORT int SetThreadPriority(HANDLE, int);
WINAPI_IMPORT HANDLE CreateEventA(void*, int manualReset, int initial, const char*);
WINAPI_IMPORT int SetEvent(HANDLE);
WINAPI_IMPORT unsigned long WaitForSingleObject(HANDLE, unsigned long);
WINAPI_IMPORT int CloseHandle(HANDLE);
WINAPI_IMPORT unsigned long GetLastError();
WINAPI_IMPORT unsigned long GetCurrentProcessId();
WINAPI_IMPORT unsigned long GetWindowThreadProcessId(HWND, unsigned long* process);
WINAPI_IMPORT HWND GetForegroundWindow();
WINAPI_IMPORT HWND CreateWindowExA(unsigned long, const char*, const char*, unsigned long, int, int, int, int, HWND, void*,
                                   void*, void*);
WINAPI_IMPORT int GetMessageA(tagMSG*, HWND, unsigned int, unsigned int);
WINAPI_IMPORT long long DefWindowProcA(HWND, unsigned int, unsigned long long, long long);
WINAPI_IMPORT long long DispatchMessageA(const tagMSG*);
WINAPI_IMPORT int PostMessageA(HWND, unsigned int, unsigned long long, long long);
WINAPI_IMPORT int RegisterRawInputDevices(const RAWINPUTDEVICE*, unsigned int, unsigned int);
WINAPI_IMPORT unsigned int GetRawInputData(HANDLE, unsigned int, void*, unsigned int* size, unsigned int headerSize);
WINAPI_IMPORT unsigned int GetRawInputBuffer(RAWINPUT*, unsigned int* size, unsigned int headerSize);
WINAPI_IMPORT short GetAsyncKeyState(int);
WINAPI_IMPORT unsigned int MapVirtualKeyA(unsigned int, unsigned int);
WINAPI_IMPORT int GetSystemMetrics(int);

namespace RawInput {
enum : unsigned int { WM_INPUT_DEVICE_CHANGE = 0xFE, WM_INPUT = 0xFF, WM_REGISTER = 0x8000, WM_RESYNC };
enum { HEADER_SIZE = 24 };

// --- What the thread publishes. It is the only writer.
static struct {
    unsigned int sequence;  // odd while the values change
    Motion value;
} s_motion, s_taken;  // s_taken's writer is the game's thread
static bool s_isTaking;
static long long s_firstEvent, s_nextFirstEvent;  // the game's thread's
static long long s_wheel;
static unsigned int s_changes[CODE_COUNT];
static Event s_events[EVENT_CAPACITY];
static long long s_eventCount;
enum { MOVE_CAPACITY = 4096 };  // half a second of 8,000 reports
static Motion s_moves[MOVE_CAPACITY];  // s_motion's last values, by their number
static long long s_moveCount;

template <class T> static T Load(const T& from) { return __atomic_load_n(&from, __ATOMIC_ACQUIRE); }
template <class T> static void Store(T& to, T value) { __atomic_store_n(&to, value, __ATOMIC_RELEASE); }

template <class T> static Motion LoadMotion(const T& from) {
    for (;;) {
        unsigned int before = Load(from.sequence);
        Motion m = {__atomic_load_n(&from.value.x, __ATOMIC_ACQUIRE), __atomic_load_n(&from.value.y, __ATOMIC_ACQUIRE),
                    __atomic_load_n(&from.value.time, __ATOMIC_ACQUIRE)};
        if (!(before & 1) && Load(from.sequence) == before)
            return m;
        __builtin_ia32_pause();
    }
}
template <class T> static void StoreMotion(T& to, const Motion& m) {
    unsigned int sequence = to.sequence;
    __atomic_exchange_n(&to.sequence, sequence + 1, __ATOMIC_SEQ_CST);
    Store(to.value.x, m.x);
    Store(to.value.y, m.y);
    Store(to.value.time, m.time);
    Store(to.sequence, sequence + 2);
}

Motion GetMotion() { return LoadMotion(s_motion); }
long long GetWheel() { return Load(s_wheel); }
unsigned int GetChanges(unsigned int code) { return code < CODE_COUNT ? Load(s_changes[code]) : 0; }

long long GetEventCount() { return Load(s_eventCount); }

// --- up to a moment. All of it the game's thread's.
static struct {
    bool isLimited;
    Motion motion;
    long long moves, events, wheel;  // so many of each
    unsigned int changes[CODE_COUNT];
} s_seen;

// All there is
static void SeeEvents() {
    do {
        s_seen.events = GetEventCount();
        s_seen.wheel = GetWheel();
        for (unsigned int code = 0; code < CODE_COUNT; ++code)
            s_seen.changes[code] = GetChanges(code);
    } while (s_seen.events != GetEventCount());
}
static void SeeMotion() {
    s_seen.moves = Load(s_moveCount);
    s_seen.motion = GetMotion();
}

void SeeUntil(long long time) {
    const bool wasLimited = s_seen.isLimited;
    s_seen.isLimited = time != EVERYTHING;
    if (!s_seen.isLimited)
        return;
    if (!wasLimited) {
        SeeEvents();
        SeeMotion();
        return;
    }
    const long long moves = Load(s_moveCount);
    if (moves - s_seen.moves >= MOVE_CAPACITY / 2) {
        SeeMotion();
    } else {
        for (; s_seen.moves < moves; ++s_seen.moves) {
            const Motion& next = s_moves[s_seen.moves % MOVE_CAPACITY];  // half the ring away from the writer
            if (next.time > time)
                break;
            s_seen.motion = next;
        }
    }
    const long long events = GetEventCount();
    for (Event event; s_seen.events < events; ++s_seen.events) {
        if (!GetEvent(s_seen.events, event))
            return SeeEvents();
        if (event.time > time)
            break;
        if (event.code == WHEEL)
            s_seen.wheel += event.wheel;
        else if ((s_seen.changes[event.code] & 1) != (event.isDown ? 1u : 0u))
            ++s_seen.changes[event.code];
    }
}

Motion GetSeenMotion() { return s_seen.isLimited ? s_seen.motion : GetMotion(); }
long long GetSeenWheel() { return s_seen.isLimited ? s_seen.wheel : GetWheel(); }
long long GetSeenEventCount() { return s_seen.isLimited ? s_seen.events : GetEventCount(); }
unsigned int GetSeenChanges(unsigned int code) {
    return !s_seen.isLimited ? GetChanges(code) : code < CODE_COUNT ? s_seen.changes[code] : 0;
}
bool GetSeenEvent(long long number, Event& out) { return number < GetSeenEventCount() && GetEvent(number, out); }

void ReadKeyboard(Switch* history, unsigned char* keys) {
    AdvanceKeys(history, s_seen.isLimited ? s_seen.changes : s_changes, keys);
}

GameMotion GetGameMotion() {
    bool isTaking = Load(s_isTaking);  // first: once it is set, `taken` is of the same turn
    return {LoadMotion(s_taken), isTaking};
}
void SetGameMotion(const GameMotion& motion) {
    StoreMotion(s_taken, motion.taken);
    Store(s_isTaking, motion.isTaking);
    s_firstEvent = s_nextFirstEvent;
    s_nextFirstEvent = GetSeenEventCount();
}
long long GetFirstEventOfFrame() { return s_firstEvent; }

bool GetEvent(long long number, Event& out) {
    long long count = Load(s_eventCount);
    if (number < 0 || number >= count)
        return false;
    out = s_events[number % EVENT_CAPACITY];
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    // The thread may be writing number `count`, in the place of the one EVENT_CAPACITY before it.
    return number > Load(s_eventCount) - EVENT_CAPACITY;
}

// --- The thread
static unsigned short s_virtualKeys[CODE_COUNT];  // of keys that are down

static void Push(const Event& event) {
    s_events[s_eventCount % EVENT_CAPACITY] = event;
    Store(s_eventCount, s_eventCount + 1);
}

// `x` and `y`: the counts so far.
static void Change(unsigned int code, bool isDown, unsigned short virtualKey, long long time, long long x, long long y) {
    if ((s_changes[code] & 1) == (isDown ? 1u : 0u))
        return;  // a key that repeats, or was pressed while another program was in front
    s_virtualKeys[code] = virtualKey;
    Push({time, (unsigned short)code, isDown, 0, x, y});
    Store(s_changes[code], s_changes[code] + 1);
}

// The last position of each device that reports positions instead of movement: tablets, remote desktops, virtual
// machines. In pixels, as Windows moves the cursor by them.
static struct Position {
    HANDLE device;
    long x, y;
    bool isKnown;
} s_positions[8];
static unsigned int s_nextPosition;

static void ToMovement(const RAWINPUT& input, long& x, long& y) {
    bool isVirtualDesktop = input.mouse.flags & 2;  // MOUSE_VIRTUAL_DESKTOP: all monitors, not only the primary one
    // 0 to 65535 across the screen. Whole pixels, so that the differences add up to where the pointer went.
    x = (long)((long long)input.mouse.lastX * GetSystemMetrics(isVirtualDesktop ? 78 : 0) >> 16);
    y = (long)((long long)input.mouse.lastY * GetSystemMetrics(isVirtualDesktop ? 79 : 1) >> 16);
    Position* p = nullptr;
    for (Position& known : s_positions)
        if (known.isKnown && known.device == input.device)
            p = &known;
    Position now = {input.device, x, y, true};
    if (p) {
        x -= p->x;
        y -= p->y;
    } else {
        p = &s_positions[s_nextPosition++ % 8];
        x = y = 0;
    }
    *p = now;
}

static unsigned int KeyCode(const RAWKEYBOARD& key) {  // 0 for none
    // Keyboards send some keys as sequences with made-up parts, which Windows marks with this virtual key.
    if (key.vkey == 0xFF || key.makeCode == 0xFF)
        return 0;
    unsigned int code = key.makeCode;
    bool isExtended = key.flags & 2;
    if (!code) {  // sent by a program without a scan code
        code = MapVirtualKeyA(key.vkey, 4 /* MAPVK_VK_TO_VSC_EX */);
        isExtended = code >> 8 == 0xE0;
        code &= 0xFF;
    }
    if (code > 0x7F)
        return 0;
    if (key.flags & 4)  // RI_KEY_E1: only Pause
        return code == 0x1D ? 0xC5 : 0;
    if (code == 0x54)  // Print Screen with Alt
        return 0xB7;
    if (isExtended && code == 0x46)  // Pause with Ctrl
        return 0xC5;
    return code && isExtended ? code | 0x80 : code;
}

// Takes a run of RAWINPUT blocks as GetRawInputBuffer returns them. Without focus, movement, wheel and presses are
// dropped; releases aren't, so that no key stays down.
void Process(const RAWINPUT* input, unsigned int count, long long time, bool hasFocus) {
    long long x0 = s_motion.value.x, y0 = s_motion.value.y, dx = 0, dy = 0;
    for (; count; --count, input = (const RAWINPUT*)((const char*)input + ((input->size + 7ull) & ~7ull))) {
        if (input->type == 1) {
            if (unsigned int code = KeyCode(input->keyboard)) {
                bool isDown = !(input->keyboard.flags & 1);
                if (hasFocus || !isDown)
                    Change(code, isDown, input->keyboard.vkey, time, x0 + dx, y0 + dy);
            }
            continue;
        }
        if (input->type != 0)
            continue;
        const RAWMOUSE& mouse = input->mouse;
        long x = mouse.lastX, y = mouse.lastY;
        if (mouse.flags & 1)  // MOUSE_MOVE_ABSOLUTE
            ToMovement(*input, x, y);
        if (hasFocus) {
            dx += x;
            dy += y;
        }
        // RI_MOUSE_...: a down and an up bit for each button in turn. Both can be set: then it was a click.
        static const unsigned short virtualKeys[5] = {1, 2, 4, 5, 6};
        for (unsigned int b = 0; b < 5; ++b) {
            if (mouse.buttonFlags & 1 << 2 * b && hasFocus)
                Change(BUTTON_LEFT + b, true, virtualKeys[b], time, x0 + dx, y0 + dy);
            if (mouse.buttonFlags & 2 << 2 * b)
                Change(BUTTON_LEFT + b, false, 0, time, x0 + dx, y0 + dy);
        }
        if (mouse.buttonFlags & 0x400 && hasFocus) {
            short turn = (short)mouse.buttonData;
            Push({time, WHEEL, false, turn, x0 + dx, y0 + dy});
            Store(s_wheel, s_wheel + turn);
        }
    }
    if (dx | dy) {
        const Motion motion = {x0 + dx, y0 + dy, time};
        StoreMotion(s_motion, motion);
        s_moves[s_moveCount % MOVE_CAPACITY] = motion;
        Store(s_moveCount, s_moveCount + 1);
    }
}

static long long Now() {
    long long time;
    QueryPerformanceCounter(&time);
    return time;
}

static bool HasFocus() {
    unsigned long process = 0;
    HWND window = GetForegroundWindow();
    return window && GetWindowThreadProcessId(window, &process) && process == GetCurrentProcessId();
}

static void ReleaseKeys(bool all) {
    long long time = Now();
    for (unsigned int code = 0; code < CODE_COUNT; ++code)
        if (s_changes[code] & 1 && (all || GetAsyncKeyState(s_virtualKeys[code]) >= 0))
            Change(code, false, 0, time, s_motion.value.x, s_motion.value.y);
}

static HWND s_window;
static HANDLE s_answered;
static unsigned long s_error[2];
static bool s_isRegistered[2];

static void Register(Device device) {
    // The window is never in front, hence RIDEV_INPUTSINK. RIDEV_DEVNOTIFY tells when a device is unplugged.
    // RIDEV_NOHOTKEYS keeps the Windows key from leaving the game, as the original asked of DirectInput
    // (DISCL_NOWINKEY); Alt+Tab still works. Windows' own messages stay on: menus and typing need them.
    RAWINPUTDEVICE what = {1, (unsigned short)(device == MOUSE ? 2 : 6), 0x100u | 0x2000u | (device == MOUSE ? 0 : 0x200u),
                           s_window};
    s_isRegistered[device] = RegisterRawInputDevices(&what, 1, sizeof(what));
    s_error[device] = GetLastError();
}

alignas(8) static unsigned char s_buffer[64 * 1024];

// One message, and with it all raw input that has come. GetMessage hands out the oldest first and only then is the rest
// read as one run, so the order is kept.
static void Handle(const tagMSG& message) {
    switch (message.message) {
    case WM_INPUT: {
        RAWINPUT input;
        unsigned int size = sizeof(input);
        if (GetRawInputData((HANDLE)message.lParam, 0x10000003 /* RID_INPUT */, &input, &size, HEADER_SIZE) + 1 > 1)
            Process(&input, 1, Now(), HasFocus());
        DefWindowProcA(message.window, message.message, message.wParam, message.lParam);  // frees it
        for (;;) {
            size = sizeof(s_buffer);
            unsigned int count = GetRawInputBuffer((RAWINPUT*)s_buffer, &size, HEADER_SIZE);
            if (!count || count == ~0u)
                break;
            Process((const RAWINPUT*)s_buffer, count, Now(), HasFocus());
        }
        break;
    }
    case WM_INPUT_DEVICE_CHANGE:
        if (message.wParam == 2)  // GIDC_REMOVAL: its keys won't be released any more
            ReleaseKeys(true);
        break;
    case WM_REGISTER:
        Register((Device)message.wParam);
        SetEvent(s_answered);
        break;
    case WM_RESYNC:
        ReleaseKeys(false);
        break;
    default:
        DispatchMessageA(&message);
    }
}

static unsigned long Thread(void*) {
    SetThreadPriority(GetCurrentThread(), 15);  // THREAD_PRIORITY_TIME_CRITICAL: it sleeps but for microseconds
    s_window = CreateWindowExA(0, "STATIC", "fc4 raw input", 0, 0, 0, 0, 0, (HWND)-3ll /* HWND_MESSAGE */, nullptr, nullptr,
                               nullptr);
    if (!s_window)
        s_error[MOUSE] = s_error[KEYBOARD] = GetLastError();
    SetEvent(s_answered);
    tagMSG message;
    while (s_window && GetMessageA(&message, nullptr, 0, 0) > 0)
        Handle(message);
    return 0;
}

bool Start(Device device) {
    static bool s_wasTried, s_wasTriedDevice[2];
    if (!s_wasTried) {
        s_wasTried = true;
        s_answered = CreateEventA(nullptr, 0, 0, nullptr);
        if (HANDLE thread = s_answered ? CreateThread(nullptr, 0, Thread, nullptr, 0, nullptr) : nullptr) {
            CloseHandle(thread);
            WaitForSingleObject(s_answered, ~0u);
        }
    }
    if (!s_wasTriedDevice[device]) {
        s_wasTriedDevice[device] = true;
        if (s_window && PostMessageA(s_window, WM_REGISTER, device, 0))
            WaitForSingleObject(s_answered, ~0u);
        if (!s_isRegistered[device])
            EnhancedLog(device == MOUSE ? "raw input: the mouse can't be registered, so it does nothing. Error:"
                                        : "raw input: the keyboard can't be registered, so it does nothing. Error:",
                        s_error[device]);
        else
            EnhancedLog(device == MOUSE ? "raw input: mouse" : "raw input: keyboard");
    }
    return s_isRegistered[device];
}

void Resync() {
    if (s_window)
        PostMessageA(s_window, WM_RESYNC, 0, 0);
}
}  // namespace RawInput
