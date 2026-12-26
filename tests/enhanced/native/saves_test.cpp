// enhanced/files/saves.cpp on a real Windows: the steps CFCXStorageDevice_Uplay takes to list, write, read and remove a
// save. They go to a folder Saved in the current directory.
#include "fc4_win32_file.h"

FC4_WINAPI int CreateDirectoryW(const unsigned short* name, void* security);
FC4_WINAPI void ExitProcess(uint32 code);
FC4_WINAPI void* GetStdHandle(uint32 which);
struct SaveGame {
    uint32 slot;
    const char* name;
    uint32 size;
};
struct SaveList {
    uint32 count;
    SaveGame** entries;
};
extern "C" {
int UPLAY_GetOverlappedOperationResult(void*, int*);
bool UPLAY_HasOverlappedOperationCompleted(void*);
int UPLAY_SAVE_GetSavegames(SaveList**, void*);
int UPLAY_SAVE_Open(uint32, uint32, uint32*, void*);
int UPLAY_SAVE_Read(uint32, uint32, uint32, void**, uint32*, void*);
int UPLAY_SAVE_Write(uint32, uint32, void**, void*);
int UPLAY_SAVE_SetName(uint32, const char*);
int UPLAY_SAVE_Close(uint32);
int UPLAY_SAVE_Remove(uint32, void*);
const char* UPLAY_USER_GetUsernameUtf8() { return "fc4 saves test \xC3\xAB \xD0\x96"; }
}
const wchar_t* EnhancedFolder() { return L"Saved\\"; }
static int g_failures;
static void Print(const char* text) {
    uint32 written, length = 0;
    while (text[length])
        length++;
    WriteFile(GetStdHandle(0xFFFFFFF5), text, length, &written, nullptr);
}
void EnhancedLog(const char* text) { Print(text), Print("\r\n"); }
void EnhancedLog(const char* text, uint64) { EnhancedLog(text); }
static void Check(bool ok, const char* what) {
    Print(ok ? "ok    " : "FAIL  "), Print(what), Print("\r\n");
    g_failures += !ok;
}
static bool Same(const char* a, const char* b) {
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

static uint64 g_operation[3];
static bool Good() {
    int result = -1;
    return UPLAY_HasOverlappedOperationCompleted(g_operation) && UPLAY_GetOverlappedOperationResult(g_operation, &result)
           && result == 0;
}
static SaveList* List() {
    SaveList* list = nullptr;
    return UPLAY_SAVE_GetSavegames(&list, g_operation) && Good() ? list : nullptr;
}
static const uint32 kSize = 3000000;
static unsigned char g_out[kSize], g_in[kSize];
static bool Save(uint32 slot, const char* name, unsigned char seed, uint32 size) {
    for (uint32 i = 0; i < size; ++i)
        g_out[i] = (unsigned char)(i * 31 + (i >> 9) + seed);
    uint32 handle = 0;
    void* buffer = g_out;
    if (!UPLAY_SAVE_Open(slot, 1, &handle, g_operation) || !Good() || !UPLAY_SAVE_Write(handle, size, &buffer, g_operation) || !Good())
        return false;
    bool isNamed = !name || UPLAY_SAVE_SetName(handle, name);
    return UPLAY_SAVE_Close(handle) && isNamed;
}
static bool Load(uint32 slot, unsigned char seed, uint32 size) {
    uint32 handle = 0, read = 0;
    void* buffer = g_in;
    if (!UPLAY_SAVE_Open(slot, 0, &handle, g_operation) || !Good())
        return false;
    bool ok = UPLAY_SAVE_Read(handle, size, 0, &buffer, &read, g_operation) && Good() && read == size;
    for (uint32 i = 0; ok && i < size; ++i)
        ok = g_in[i] == (unsigned char)(i * 31 + (i >> 9) + seed);
    return UPLAY_SAVE_Close(handle) && ok;
}

extern "C" void Main() {
    CreateDirectoryW((const unsigned short*)L"Saved", nullptr);
    Check(!UPLAY_HasOverlappedOperationCompleted(g_operation), "nothing is over that never began");
    SaveList* list = List();
    Check(list && list->count == 0, "a new player has a list, and nothing in it");
    Check(Save(1, "campaign_1.sav", 7, kSize), "a save of 3 MB");
    list = List();
    Check(list && list->count == 1 && list->entries[0]->slot == 1 && Same(list->entries[0]->name, "campaign_1.sav")
              && list->entries[0]->size == kSize, "is in the list with its name and size");
    Check(Load(1, 7, kSize), "and reads the same");
    Check(Save(1, "campaign_1.sav", 9, 1000) && (list = List()) && list->count == 1 && list->entries[0]->size == 1000 && Load(1, 9, 1000),
          "saving again replaces it");
    Check(Save(2, "auto \xC3\xA9.sav", 3, 0x100) && (list = List()) && list->count == 2, "a second one, with a letter beyond ASCII");

    uint32 handle = 0;
    void* buffer = g_out;
    Check(UPLAY_SAVE_Open(1, 1, &handle, g_operation) && (list = List()) && list->count == 2, "an unfinished save isn't listed");
    Check(!UPLAY_SAVE_Close(handle), "nor kept");
    Check(!Save(3, nullptr, 1, 10) && (list = List()) && list->count == 2, "nor one without a name");
    static const char* const kBad[] = {"..\\up.sav", "a/b", "C:x", "..", "", "nul\n", "end."};
    bool isRefused = UPLAY_SAVE_Open(3, 1, &handle, g_operation) && UPLAY_SAVE_Write(handle, 4, &buffer, g_operation);
    for (const char* bad : kBad)
        isRefused = isRefused && !UPLAY_SAVE_SetName(handle, bad);
    Check(isRefused && !UPLAY_SAVE_Close(handle), "a name can't lead out of the folder");
    Check(!UPLAY_SAVE_Open(9, 0, &handle, g_operation), "a save that isn't there can't be opened");
    Check(UPLAY_SAVE_Remove(2, g_operation) && Good() && UPLAY_SAVE_Remove(1, g_operation) && Good() && (list = List())
              && list->count == 0, "all removed");
    ExitProcess(g_failures);
}
