#include "runtime/settings.h"
#include "fc4.h"

extern "C" __declspec(dllimport) unsigned long GetPrivateProfileStringW(const wchar_t* section, const wchar_t* key,
                                                                        const wchar_t* initial, wchar_t* out,
                                                                        unsigned long size, const wchar_t* file);
extern "C" __declspec(dllimport) void* CreateFileW(const wchar_t*, unsigned long, unsigned long, void*, unsigned long,
                                                   unsigned long, void*);
extern "C" __declspec(dllimport) int WriteFile(void*, const void*, unsigned long, unsigned long*, void*);
extern "C" __declspec(dllimport) int CloseHandle(void*);

EnhancedSettings g_settings = {
#define X(type, name, initial, lowest, highest, text) initial,
    ENHANCED_SETTINGS(X)
#undef X
};

// A plain decimal number, whatever the system's language uses for the point. False if there is anything else.
static bool Parse(const wchar_t* s, double& value) {
    bool negative = *s == '-', digits = false;
    if (negative)
        ++s;
    value = 0.0;
    double place = 0.0;
    for (; *s && *s != ' ' && *s != '\t' && *s != ';'; ++s) {
        if (*s >= '0' && *s <= '9') {
            digits = true;
            value = place != 0.0 ? value + (*s - '0') * place : value * 10.0 + (*s - '0');
            place *= 0.1;
        } else if ((*s == '.' || *s == ',') && place == 0.0) {
            place = 0.1;
        } else {
            return false;
        }
    }
    if (negative)
        value = -value;
    return digits;
}

static void WriteDefaults(const wchar_t* path) {
    void* file = CreateFileW(path, 0x40000000, 1, nullptr, 1 /* only if it is new */, 0x80, nullptr);
    if (file == (void*)~0ull)
        return;
    static const char text[] =
        "; Far Cry 4 enhanced build. Delete a line, or the file, to go back to the default.\r\n[settings]\r\n"
#define X(type, name, initial, lowest, highest, text) "; " text " (" #lowest " to " #highest ", default " #initial ")\r\n;" #name "=\r\n"
        ENHANCED_SETTINGS(X)
#undef X
        ;
    unsigned long written;
    WriteFile(file, text, sizeof(text) - 1, &written, nullptr);
    CloseHandle(file);
}

void LoadEnhancedSettings(const wchar_t* path) {
    WriteDefaults(path);
    wchar_t text[64];
    double value;
#define X(type, name, initial, lowest, highest, description)                                        \
    GetPrivateProfileStringW(L"settings", L## #name, L"", text, 64, path);                          \
    if (Parse(text, value))                                                                         \
        g_settings.name = (type)(value < lowest ? lowest : value > highest ? highest : value);
    ENHANCED_SETTINGS(X)
#undef X
}
