// The raw input thread on a real Windows: what SendInput injects must arrive in full, in order and at once.
#include "input/raw_input.h"

#define WINAPI_IMPORT extern "C" __declspec(dllimport)
using int64 = long long;
struct INPUT {
    unsigned long type;
    union {
        struct {
            alignas(8) long x;
            long y;
            unsigned long data, flags, time;
            unsigned long long extra;
        } mouse;
        struct {
            alignas(8) unsigned short vkey;
            unsigned short scan;
            unsigned long flags, time;
            unsigned long long extra;
        } key;
    };
};
static_assert(sizeof(INPUT) == 40, "winuser.h's");
WINAPI_IMPORT unsigned int SendInput(unsigned int, INPUT*, int);
WINAPI_IMPORT int QueryPerformanceCounter(int64*);
WINAPI_IMPORT int QueryPerformanceFrequency(int64*);
WINAPI_IMPORT void Sleep(unsigned long);
WINAPI_IMPORT void ExitProcess(unsigned int);
WINAPI_IMPORT void* GetStdHandle(unsigned long);
WINAPI_IMPORT int WriteFile(void*, const void*, unsigned long, unsigned long*, void*);
WINAPI_IMPORT void* CreateThread(void*, unsigned long long, unsigned long (*)(void*), void*, unsigned long, unsigned long*);
WINAPI_IMPORT unsigned long WaitForSingleObject(void*, unsigned long);
WINAPI_IMPORT void* CreateWindowExA(unsigned long, const char*, const char*, unsigned long, int, int, int, int, void*, void*,
                                    void*, void*);
WINAPI_IMPORT int DestroyWindow(void*);
WINAPI_IMPORT int SetForegroundWindow(void*);
WINAPI_IMPORT void* GetForegroundWindow();
WINAPI_IMPORT int SetCursorPos(int, int);
WINAPI_IMPORT int SystemParametersInfoA(unsigned int, unsigned int, void*, unsigned int);
WINAPI_IMPORT int PeekMessageA(void*, void*, unsigned int, unsigned int, unsigned int);
WINAPI_IMPORT int64 DispatchMessageA(const void*);

extern "C" int _fltused = 0;
extern "C" void* memcpy(void* to, const void* from, unsigned long long size) {
    for (unsigned long long i = 0; i < size; ++i)
        static_cast<volatile char*>(to)[i] = static_cast<const char*>(from)[i];
    return to;
}
extern "C" void* memset(void* to, int value, unsigned long long size) {
    for (unsigned long long i = 0; i < size; ++i)
        static_cast<volatile char*>(to)[i] = static_cast<char>(value);
    return to;
}

static void Print(const char* text) {
    unsigned long length = 0, written;
    while (text[length])
        ++length;
    WriteFile(GetStdHandle(-11), text, length, &written, nullptr);
}
static void Print(int64 value) {
    char text[24], *p = text + 23;
    bool isNegative = value < 0;
    unsigned long long v = isNegative ? 0ull - value : value;
    *p = 0;
    do
        *--p = static_cast<char>('0' + v % 10);
    while (v /= 10);
    if (isNegative)
        *--p = '-';
    Print(p);
}
void EnhancedLog(const char* text) {
    Print(text);
    Print("\r\n");
}
void EnhancedLog(const char* text, unsigned long long value) {
    Print(text);
    Print(" ");
    Print(static_cast<int64>(value));
    Print("\r\n");
}

static unsigned int g_failures;
static void Check(bool isRight, const char* what, int64 got, int64 want) {
    Print(isRight ? "ok    " : "FAIL  ");
    Print(what);
    Print(": ");
    Print(got);
    if (!isRight) {
        Print(" instead of ");
        Print(want);
        ++g_failures;
    }
    Print("\r\n");
}

static int64 g_frequency;
static int64 Now() {
    int64 time;
    QueryPerformanceCounter(&time);
    return time;
}
static int64 Microseconds(int64 ticks) { return ticks * 1000000 / g_frequency; }

static void Pump() {  // the window's messages, which have to go somewhere
    alignas(8) char message[48];
    while (PeekMessageA(message, nullptr, 0, 0, 1))
        DispatchMessageA(message);
}
static void Settle() {  // until nothing new has come for a while
    int64 quietSince = Now(), seen = RawInput::GetMotion().time + RawInput::GetEventCount();
    while (Microseconds(Now() - quietSince) < 200000) {
        Pump();
        Sleep(1);
        int64 now = RawInput::GetMotion().time + RawInput::GetEventCount();
        if (now != seen) {
            seen = now;
            quietSince = Now();
        }
    }
}

static INPUT Move(long x, long y) {
    INPUT i = {};
    i.mouse.x = x;
    i.mouse.y = y;
    i.mouse.flags = 1;
    return i;
}
static INPUT Button(unsigned long flags, long data = 0) {
    INPUT i = {};
    i.mouse.flags = flags;
    i.mouse.data = static_cast<unsigned long>(data);
    return i;
}
static INPUT Key(unsigned short code, bool isDown) {  // a DIK code
    INPUT i = {};
    i.type = 1;
    i.key.scan = code & 0x7F;
    i.key.flags = 8u | (code & 0x80 ? 1u : 0) | (isDown ? 0 : 2u);
    return i;
}
static void Send(INPUT input) { SendInput(1, &input, sizeof(input)); }

static unsigned int g_seed = 1;
static long Random(long limit) {  // -limit to limit
    g_seed = g_seed * 1103515245 + 12345;
    return static_cast<long>((g_seed >> 8) % static_cast<unsigned int>(2 * limit + 1)) - limit;
}

// A second consumer, reading as fast as it can while movement comes in.
static bool g_stop;
static int64 g_consumed[2], g_looks;
static unsigned long Consumer(void* start) {
    RawInput::Motion last = *static_cast<const RawInput::Motion*>(start);
    for (bool isLast = false;;) {
        RawInput::Motion now = RawInput::GetMotion();
        g_consumed[0] += now.x - last.x;
        g_consumed[1] += now.y - last.y;
        last = now;
        ++g_looks;
        if (isLast)
            return 0;
        isLast = __atomic_load_n(&g_stop, __ATOMIC_ACQUIRE);
    }
}

static bool ToFront(void* window) {
    for (int i = 0; i < 100 && GetForegroundWindow() != window; ++i) {
        if (i % 10 == 9) {  // Windows gives the front only to the program that had the last input
            Send(Key(0x38, true));
            Send(Key(0x38, false));
        }
        SetForegroundWindow(window);
        Pump();
        Sleep(20);
    }
    return GetForegroundWindow() == window;
}

static void Movement() {
    enum { COUNT = 16000, RATE = 8000 };
    RawInput::Motion before = RawInput::GetMotion();
    void* consumer = CreateThread(nullptr, 0, Consumer, &before, 0, nullptr);
    int64 want[2] = {}, start = Now();
    for (int i = 0; i < COUNT; ++i) {
        long x = Random(i % 100 ? 40 : 30000), y = Random(40);  // now and then a count from a very high DPI
        while (Now() - start < i * g_frequency / RATE)
            __builtin_ia32_pause();
        Send(Move(x, y));
        want[0] += x;
        want[1] += y;
        if (i % 64 == 0)
            Pump();
    }
    int64 took = Microseconds(Now() - start);
    static INPUT burst[500];
    for (INPUT& input : burst) {
        input = Move(Random(1000), Random(1000));
        want[0] += input.mouse.x;
        want[1] += input.mouse.y;
    }
    SendInput(500, burst, sizeof(INPUT));
    Settle();
    __atomic_store_n(&g_stop, true, __ATOMIC_RELEASE);
    WaitForSingleObject(consumer, ~0u);
    RawInput::Motion after = RawInput::GetMotion();
    EnhancedLog("      reports a second:", static_cast<unsigned long long>(COUNT * 1000000ll / took));
    Check(after.x - before.x == want[0], "counts, x", after.x - before.x, want[0]);
    Check(after.y - before.y == want[1], "counts, y", after.y - before.y, want[1]);
    Check(g_consumed[0] == want[0], "counts a second consumer took, x", g_consumed[0], want[0]);
    Check(g_consumed[1] == want[1], "counts a second consumer took, y", g_consumed[1], want[1]);
    EnhancedLog("      in looks:", static_cast<unsigned long long>(g_looks));
}

static void Latency() {
    enum { COUNT = 500 };
    static int64 latency[COUNT];
    int lost = 0;
    for (int64& l : latency) {
        int64 x = RawInput::GetMotion().x, sent = Now();
        Send(Move(1, 0));
        while (RawInput::GetMotion().x == x && Microseconds(Now() - sent) < 1000000)
            __builtin_ia32_pause();
        lost += RawInput::GetMotion().x != x + 1;
        l = Microseconds(Now() - sent);
        Pump();
        Sleep(1);
    }
    for (int i = 1; i < COUNT; ++i)
        for (int k = i; k && latency[k] < latency[k - 1]; --k) {
            int64 swapped = latency[k];
            latency[k] = latency[k - 1];
            latency[k - 1] = swapped;
        }
    Check(!lost, "single counts that didn't come", lost, 0);
    // Sent from another process or thread it is the same path: SendInput, Windows, this thread, the totals.
    Check(latency[COUNT / 2] < 5000, "microseconds from SendInput to the totals, median", latency[COUNT / 2], 5000);
    EnhancedLog("      the slowest of 100:", static_cast<unsigned long long>(latency[COUNT * 99 / 100]));
}

static void Keys() {
    struct Step {
        INPUT input;
        unsigned short code;
        bool isDown;
        int wheel;
    };
    const Step steps[] = {
        {Key(0x11, true), 0x11, true, 0},  // W
        {Button(2), RawInput::BUTTON_LEFT, true, 0},
        {Key(0x11, false), 0x11, false, 0},
        {Button(4), RawInput::BUTTON_LEFT, false, 0},
        {Button(0x800, 120), RawInput::WHEEL, false, 120},
        {Key(0x9D, true), 0x9D, true, 0},  // right Ctrl
        {Button(0x800, -30), RawInput::WHEEL, false, -30},
        {Key(0x9D, false), 0x9D, false, 0},
        {Key(0x2A, true), 0x2A, true, 0},  // both Shift keys
        {Key(0x36, true), 0x36, true, 0},
        {Key(0x2A, false), 0x2A, false, 0},
        {Key(0x36, false), 0x36, false, 0},
        {Button(8), RawInput::BUTTON_RIGHT, true, 0},
        {Button(0x10), RawInput::BUTTON_RIGHT, false, 0},
        {Button(0x80, 1), RawInput::BUTTON_X1, true, 0},
        {Button(0x100, 1), RawInput::BUTTON_X1, false, 0},
    };
    enum { STEPS = sizeof(steps) / sizeof(steps[0]), ROUNDS = 20 };
    int64 first = RawInput::GetEventCount(), start = Now(), wheel = RawInput::GetWheel();
    unsigned int changes = RawInput::GetChanges(0x11);
    const RawInput::Motion before = RawInput::GetMotion();
    for (int round = 0; round < ROUNDS; ++round) {
        INPUT inputs[STEPS + 1] = {Move(round % 4 < 2 ? 3 : -3, 1)};  // each round moves the mouse first
        for (int i = 0; i < STEPS; ++i)
            inputs[i + 1] = steps[i].input;
        if (round % 2)
            SendInput(STEPS + 1, inputs, sizeof(INPUT));  // at once
        else
            for (const INPUT& input : inputs)
                Send(input);
        Pump();
    }
    int64 end = Now();
    Settle();
    Check(RawInput::GetEventCount() - first == STEPS * ROUNDS, "keys, buttons and wheel steps",
          RawInput::GetEventCount() - first, STEPS * ROUNDS);
    int64 wrong = 0, untimely = 0, misplaced = 0, last = start;
    for (int i = 0; i < STEPS * ROUNDS; ++i) {
        RawInput::Event e = {};
        const Step& want = steps[i % STEPS];
        if (!RawInput::GetEvent(first + i, e) || e.code != want.code || e.isDown != want.isDown || e.wheel != want.wheel)
            ++wrong;
        if (e.time < last || Microseconds(e.time - end) > 100000)
            ++untimely;
        last = e.time;
        int round = i / STEPS;
        if (e.x - before.x != (round % 4 == 0 || round % 4 == 2 ? 3 : round % 4 == 1 ? 6 : 0) || e.y - before.y != round + 1)
            ++misplaced;
    }
    Check(!wrong, "of them out of order", wrong, 0);
    Check(!untimely, "with a wrong time", untimely, 0);
    Check(!misplaced, "with the mouse elsewhere", misplaced, 0);
    Check(RawInput::GetWheel() - wheel == 90 * ROUNDS, "wheel", RawInput::GetWheel() - wheel, 90 * ROUNDS);
    Check(RawInput::GetChanges(0x11) - changes == 2 * ROUNDS, "changes of W", RawInput::GetChanges(0x11) - changes, 2 * ROUNDS);
    int64 down = 0;
    for (unsigned int code = 0; code < RawInput::CODE_COUNT; ++code)
        down += RawInput::GetChanges(code) & 1;
    Check(!down, "keys left down", down, 0);
}

extern "C" void Main() {
    QueryPerformanceFrequency(&g_frequency);
    // Windows adds its acceleration to movement from SendInput, which a mouse's own reports never get. Off while this
    // runs, for the session only.
    int acceleration[3] = {}, none[3] = {};
    SystemParametersInfoA(3, 0, acceleration, 0);  // SPI_GETMOUSE
    SystemParametersInfoA(4, 0, none, 0);          // SPI_SETMOUSE
    // WS_EX_TOPMOST; WS_POPUP | WS_VISIBLE | SS_NOTIFY, without which clicks go through the window
    void* window = CreateWindowExA(8, "STATIC", "fc4 raw input test", 0x90000100, 0, 0, 600, 400, nullptr, nullptr, nullptr,
                                   nullptr);
    Check(RawInput::Start(RawInput::MOUSE), "the mouse is registered", 1, 1);
    Check(RawInput::Start(RawInput::KEYBOARD), "the keyboard is registered", 1, 1);
    if (!ToFront(window)) {
        Check(false, "the test's window is in front", 0, 1);
        SystemParametersInfoA(4, 0, acceleration, 0);
        ExitProcess(g_failures);
    }
    Movement();
    Latency();
    SetCursorPos(300, 200);  // the clicks are for this window, wherever the movement took the cursor
    Settle();
    Keys();

    // Without a window in front nothing counts.
    DestroyWindow(window);
    Settle();
    int64 x = RawInput::GetMotion().x;
    for (int i = 0; i < 100; ++i)
        Send(Move(1, 0));
    Settle();
    Check(RawInput::GetMotion().x == x, "counts of another program's mouse", RawInput::GetMotion().x - x, 0);
    SystemParametersInfoA(4, 0, acceleration, 0);
    ExitProcess(g_failures);
}
