// enhanced/audio/stream.cpp on a real Windows or Wine: a tone to the speaker, and what the microphone hears of it.
//     sound_test.exe              whatever there is, also no device at all: the pace of the calls
//     sound_test.exe loop         the default microphone hears the default speaker (a monitor of it): the tone comes back
//     sound_test.exe watch <s>    plays for some seconds, while somebody changes the devices, and says how long it stood still
#include "audio/stream.h"
#include "runtime/enhanced.h"

extern "C" {
__declspec(dllimport) void* GetStdHandle(unsigned long);
__declspec(dllimport) int WriteFile(void*, const void*, unsigned long, unsigned long*, void*);
__declspec(dllimport) int wsprintfA(char*, const char*, ...);
__declspec(dllimport) void Sleep(unsigned long);
__declspec(dllimport) uint64 GetTickCount64();
__declspec(dllimport) const char* GetCommandLineA();
__declspec(dllimport) void ExitProcess(unsigned int);
__declspec(dllimport) double sin(double);
__declspec(dllimport) double sqrt(double);
}

static void Print(const char* text) {
    unsigned long n = 0, size = 0;
    while (text[size])
        ++size;
    WriteFile(GetStdHandle(-11), text, size, &n, nullptr);
}
void EnhancedLog(const char* text) {
    Print("   ");
    Print(text);
    Print("\n");
}
void EnhancedLog(const char* text, uint64 value) {
    char s[200];
    wsprintfA(s, "   %s %d\n", text, (int)value);
    Print(s);
}

extern "C" int _fltused;
int _fltused = 0;  // for the linker: this program has floating point
static const double kTone = 2 * 3.14159265358979 * 1000 / kSoundRate;

struct Test : StreamUser {
    int played = 0, channels = 0, heard = 0, tooMany = 0;
    uint64 first = 0, last = 0, longest = 0;
    float record[4 * kSoundRate];
    void Render(float* to, int frames, int n) override {
        uint64 now = GetTickCount64();
        if (last && now - last > longest)
            longest = now - last;
        last = now;
        if (!first)
            first = now;  // opening a device can take a while
        tooMany += frames > kSoundBlock;
        channels = n;
        for (int i = 0; i < frames; ++i, ++played)
            for (int c = 0; c < n; ++c)
                to[i * n + c] = c < 2 ? 0.25f * (float)sin(kTone * played) : 0;
    }
    void Capture(const float* from, int frames) override {
        tooMany += frames > kSoundBlock;
        for (int i = 0; i < frames; ++i, ++heard)
            if (heard < 4 * kSoundRate)
                record[heard] = from[i];
    }
};
alignas(16) static unsigned char g_memory[sizeof(Test)];
inline void* operator new(size_t, void* at) { return at; }

static bool Has(const char* text, const char* word) {
    for (; *text; ++text) {
        int i = 0;
        while (word[i] && text[i] == word[i])
            ++i;
        if (!word[i])
            return true;
    }
    return false;
}

extern "C" void Main() {
    const char* arguments = GetCommandLineA();
    Test& t = *new (g_memory) Test;
    AudioStream speaker, microphone;
    int failed = 0;
    char s[200];
    int seconds = Has(arguments, "watch") ? 20 : 3;
    speaker.Start(AudioStream::kSpeaker, &t, nullptr, 6, "the test's speaker");
    if (!Has(arguments, "watch"))
        microphone.Start(AudioStream::kMicrophone, &t, nullptr, 1, "the test's microphone");
    Sleep(seconds * 1000);
    microphone.Stop();
    speaker.Stop();
    int expected = (int)((t.last - t.first) * kSoundRate / 1000);
    bool pace = t.played > expected * 85 / 100 && t.played < expected * 110 / 100 && !t.tooMany;
    failed += !pace && !Has(arguments, "watch");
    wsprintfA(s, "%s  played %d of %d frames in %d channels, longest pause %d ms\n", pace ? "ok  " : "FAIL", t.played, expected, t.channels,
              (int)t.longest);
    Print(s);
    if (Has(arguments, "loop")) {
        // the middle second, against a sine of 1000 Hz of any phase
        int n = kSoundRate, at = t.heard - n - n / 4;
        double a = 0, b = 0, all = 0;
        for (int i = 0; at > 0 && i < n; ++i) {
            double v = t.record[at + i];
            a += v * sin(kTone * i);
            b += v * sin(kTone * i + 1.5707963267949);
            all += v * v;
        }
        double tone = 2 * (a * a + b * b) / n, rest = all - tone;
        int level = (int)(1000 * sqrt(2 * tone / n)), noise = (int)(1000 * sqrt(2 * (rest > 0 ? rest : 0) / n));
        bool good = level > 150 && noise < level / 10;
        failed += !good;
        wsprintfA(s, "%s  heard %d frames: the tone at %d of 250, everything else %d\n", good ? "ok  " : "FAIL", t.heard, level, noise);
        Print(s);
    }
    ExitProcess(failed);
}
