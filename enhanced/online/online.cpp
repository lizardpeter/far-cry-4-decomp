#include "online/online.h"
#include "runtime/enhanced.h"

extern "C" __declspec(dllimport) unsigned int GetPrivateProfileIntW(const wchar_t*, const wchar_t*, int, const wchar_t*);
extern "C" __declspec(dllimport) unsigned long GetPrivateProfileStringW(const wchar_t* section, const wchar_t* key,
                                                                        const wchar_t* initial, wchar_t* out,
                                                                        unsigned long size, const wchar_t* file);

static OnlineSettings g_online;
static enum { NotRead, Off, On } g_state;

// Printable ASCII only, all of it: a cut or changed password would only show as a refused login.
template <int N> static bool Read(char (&out)[N], const wchar_t* section, const wchar_t* key, const wchar_t* initial,
                                  const wchar_t* path) {
    wchar_t text[N + 1];
    unsigned long n = GetPrivateProfileStringW(section, key, initial, text, N + 1, path);
    if (n >= N)
        return false;
    for (unsigned long i = 0; i < n; ++i) {
        if (text[i] < 0x20 || text[i] > 0x7E)
            return false;
        out[i] = (char)text[i];
    }
    out[n] = 0;
    return true;
}

static bool ReadKey(unsigned char (&key)[32], const wchar_t* path) {
    char text[66] = {};
    if (!Read(text, L"server", L"key", L"", path) || text[63] == 0 || text[64])
        return false;
    for (int i = 0; i < 64; ++i) {
        int c = text[i], letter = (c | 0x20) - 'a';
        if ((c < '0' || c > '9') && (letter < 0 || letter > 5))
            return false;
        key[i / 2] = (unsigned char)(key[i / 2] << 4 | (letter >= 0 ? letter + 10 : c - '0'));
    }
    return true;
}

static bool Load() {
    wchar_t path[1040];
    wchar_t* end = path;
    for (const wchar_t* from = EnhancedFolder(); *from;)
        *end++ = *from++;
    for (const wchar_t* file = L"fc4_online.ini"; (*end++ = *file++);) {
    }
    if (!Read(g_online.address, L"server", L"address", L"", path) || !g_online.address[0])
        return false;
    // Online play is for copies that Uplay or Steam has checked, so not together with the patches that leave that out.
    static const wchar_t* const kUnchecked[] = {L"P0003", L"P0004", L"P0005"};
    for (const wchar_t* patch : kUnchecked) {
        if (EnhancedPatchOn(patch)) {
            EnhancedLog("online: off, because P0003, P0004 or P0005 is on in fc4_enhanced.ini");
            return false;
        }
    }
    unsigned int port = GetPrivateProfileIntW(L"server", L"port", 21000, path);
    if (port - 1 > 0xFFFE || !Read(g_online.access_key, L"server", L"access_key", L"fc4-community", path)
        || !Read(g_online.name, L"player", L"name", L"", path) || !g_online.name[0]
        || !Read(g_online.password, L"player", L"password", L"", path)) {
        EnhancedLog("online: fc4_online.ini has an address, but its port, access_key, name or password can't be used");
        return false;
    }
    if (!ReadKey(g_online.server_key, path)) {
        EnhancedLog("online: off, because fc4_online.ini has no key under [server]. Whoever runs the server has it: fc4-server prints it");
        return false;
    }
    g_online.port = (unsigned short)port;
    EnhancedLog("online: playing on the server of fc4_online.ini");
    return true;
}

const OnlineSettings* Online() {
    if (g_state == NotRead)
        g_state = Load() ? On : Off;
    return g_state == On ? &g_online : nullptr;
}
