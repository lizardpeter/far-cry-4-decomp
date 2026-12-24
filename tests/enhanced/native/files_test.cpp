// enhanced/files/widepath.h on a real Windows: names in UTF-8 reach the disk as they are, whatever the ANSI code page is.
// Makes a directory in the current folder and removes it again.
#include "files/widepath.h"

FC4_WINAPI void ExitProcess(uint32 code);
FC4_WINAPI void* GetStdHandle(uint32 which);

static int g_failures;
static void Check(bool ok, const char* what) {
    uint32 written, length = 0;
    while (what[length])
        length++;
    void* out = GetStdHandle(0xFFFFFFF5);
    WriteFile(out, ok ? "ok    " : "FAIL  ", 6, &written, nullptr);
    WriteFile(out, what, length, &written, nullptr);
    WriteFile(out, "\r\n", 2, &written, nullptr);
    g_failures += !ok;
}
static bool Same(const unsigned short* a, const unsigned short* b) {
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

#define FOLDER "fc4 \xC3\xAB \xD0\x96 \xE5\xAD\x97"  // ë, Ж and 字
#define W(text) ((const unsigned short*)L##text)

extern "C" void Main() {
    const unsigned short* folder = W("fc4 \u00EB \u0416 \u5B57");
    Check(Same(WidePath(FOLDER), folder), "UTF-8 becomes UTF-16");
    Check(Same(WidePath("C:/plain.txt"), W("C:/plain.txt")), "ASCII stays");
    Check(WidePath("caf\xE9")[3] != 0 && WidePath("caf\xE9")[4] == 0, "what isn't UTF-8 is read in the ANSI code page");
    char longPath[1100];
    for (char& c : longPath)
        c = 'a';
    longPath[1099] = 0;
    Check(WidePath(longPath)[0] == 0, "a path that doesn't fit is empty");

    CreateDirectoryW(WidePath(FOLDER), nullptr);
    void* file = CreateFileW(WidePath(FOLDER "/save.dat"), kFileWriteData, 0, nullptr, kCreateAlways, kFileAttributeNormal, nullptr);
    Check(file != (void*)kInvalidHandle, "a file is made there");
    CloseHandle(file);
    WIN32_FIND_DATAW data;
    void* find = FindFirstFileW(W("fc4 *"), &data);
    Check(find != (void*)kInvalidHandle && Same(data.cFileName, folder), "the directory on the disk has that name");
    FindClose(find);
    char back[260];
    Check(WideToUtf8(data.cFileName, back) && Same(WidePath(back), folder), "and gives the same UTF-8");
    char small[8];
    Check(!WideToUtf8(folder, small) && !small[0], "a text that doesn't fit is empty");
    int lost = 0;
    char ansi[260];
    WideCharToMultiByte(kAnsi, kNoBestFitChars, W("a\u0416\u5B57"), -1, ansi, sizeof(ansi), nullptr, &lost);
    Check(lost, "Windows tells that a name has no ANSI form");
    Check(DeleteFileW(WidePath(FOLDER "/save.dat")) && RemoveDirectoryW(WidePath(FOLDER)), "and they are removed");
    ExitProcess(g_failures);
}
