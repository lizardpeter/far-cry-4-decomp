// Part of P0005: the campaign's saves without Uplay, as files in the player's own folder.
//
// The PC game keeps its saves with Uplay alone (CFCXStorageDevice_Uplay, 1814980A0 and around): it asks for the list,
// opens a save by its number, reads or writes it whole, names it and closes it, and looks every frame whether the last
// step is over. Without a list the first save crashed it (B0254). Here every step is over when it returns, and a save is
// the file <Documents>\My Games\Far Cry 4\<player>\Saves\<name>, next to the player's GamerProfile.xml. It is written
// beside the old one and takes its place in one step, so that a crash in between leaves the old one.
#include "files/widepath.h"
#include "runtime/enhanced.h"

FC4_WINAPI int MoveFileExW(const unsigned short* from, const unsigned short* to, uint32 flags);

extern "C" const char* UPLAY_USER_GetUsernameUtf8();

namespace {

constexpr uint32 kMostSaves = 64, kRoomForName = 128, kRoom = 512;
constexpr uint32 kOver = 0x5E0EF11E;

// The library's, as far as the game reads them.
struct SaveGame {
    uint32 slot;  // from 1
    const char* name;
    uint32 size;
};
struct SaveList {
    uint32 count;
    SaveGame** entries;
};
// The game only hands it back to the two functions below, so what is in it is ours.
struct Operation {
    uint32 over;
    int result;
};

SaveGame g_saves[kMostSaves];
char g_names[kMostSaves][kRoomForName];
SaveGame* g_entries[kMostSaves];
SaveList g_list = {0, g_entries};

// The one save that is open; the game never opens a second.
struct {
    void* file;
    bool isWriting, isWhole;
    char name[kRoomForName];
} g_open;
constexpr uint32 kHandle = 1;

int Finish(void* operation, bool isGood) {
    if (Operation* o = static_cast<Operation*>(operation)) {
        o->over = kOver;
        o->result = isGood ? 0 : 1;
    }
    return 1;
}

struct Path {
    unsigned short text[kRoom];
    uint32 length = 0;

    Path& Add(const char* utf8) {
        int n = MultiByteToWideChar(kUtf8, 0, utf8, -1, text + length, kRoom - length);
        if (n <= 0)
            length = kRoom;  // too long: every function refuses it
        else
            length += n - 1;
        text[length < kRoom ? length : 0] = 0;
        return *this;
    }
};

// The folder with a \ behind it, made if needed.
bool Folder(Path& path) {
    if (SHGetFolderPathW(nullptr, 5 /* CSIDL_PERSONAL */, nullptr, 0, path.text) != 0)
        return false;
    while (path.text[path.length])
        ++path.length;
    const char* parts[] = {"\\My Games", "\\Far Cry 4", "\\", UPLAY_USER_GetUsernameUtf8(), "\\Saves"};
    for (const char* part : parts) {
        path.Add(part);
        if (part[1])
            CreateDirectoryW(path.text, nullptr);
    }
    path.Add("\\");
    return path.length < kRoom;
}

bool File(Path& path, const char* name, const char* ending = "") {
    return Folder(path) && path.Add(name).Add(ending).length < kRoom;
}

// A name is one file in the folder, never a way out of it.
bool IsName(const char* name) {
    if (!name || !name[0] || name[0] == '.')
        return false;
    uint32 n = 0;
    for (; name[n]; ++n) {
        unsigned char c = name[n];
        if (n + 1 >= kRoomForName || c < 0x20)
            return false;
        for (const char* bad = "\\/:*?\"<>|"; *bad; ++bad)
            if (c == *bad)
                return false;
    }
    return name[n - 1] != '.' && name[n - 1] != ' ';
}

const char kUnfinished[] = ".unfinished";

bool IsUnfinished(const char* name) {
    uint32 n = 0, m = sizeof(kUnfinished) - 1;
    while (name[n])
        ++n;
    for (uint32 i = 0; i < m; ++i)
        if (n < m || name[n - m + i] != kUnfinished[i])
            return false;
    return true;
}

void ReadFolder() {
    g_list.count = 0;
    Path pattern;
    if (!File(pattern, "*"))
        return;
    WIN32_FIND_DATAW found;
    void* find = FindFirstFileW(pattern.text, &found);
    if (find == (void*)~0ull)
        return;
    do {
        uint32 i = g_list.count;
        if (found.dwFileAttributes & 0x10 /* folder */ || found.nFileSizeHigh
            || WideCharToMultiByte(kUtf8, 0, found.cFileName, -1, g_names[i], kRoomForName, nullptr, nullptr) <= 0
            || !IsName(g_names[i]) || IsUnfinished(g_names[i]))
            continue;
        g_saves[i] = {i + 1, g_names[i], found.nFileSizeLow};
        g_entries[i] = &g_saves[i];
        ++g_list.count;
    } while (g_list.count < kMostSaves && FindNextFileW(find, &found));
    FindClose(find);
}

void Copy(char* to, const char* from) {
    while ((*to++ = *from++)) {
    }
}

}  // namespace

extern "C" {

int UPLAY_GetOverlappedOperationResult(void* operation, int* result) {
    const Operation* o = static_cast<const Operation*>(operation);
    if (!o || o->over != kOver)
        return 0;
    if (result)
        *result = o->result;
    return 1;
}
bool UPLAY_HasOverlappedOperationCompleted(void* operation) {
    const Operation* o = static_cast<const Operation*>(operation);
    return o && o->over == kOver;
}

int UPLAY_SAVE_GetSavegames(SaveList** list, void* operation) {
    if (!list)
        return 0;
    ReadFolder();
    *list = &g_list;
    return Finish(operation, true);
}

int UPLAY_SAVE_Open(uint32 slot, uint32 mode, uint32* handle, void* operation) {
    if (!handle || g_open.file || !slot)
        return 0;
    g_open.name[0] = 0;
    g_open.isWriting = mode == 1;
    g_open.isWhole = false;
    if (slot <= g_list.count)
        Copy(g_open.name, g_names[slot - 1]);
    else if (!g_open.isWriting)
        return 0;
    Path path;
    // the name comes after the content, so what is being written has one of its own
    if (!(g_open.isWriting ? File(path, "save", kUnfinished) : File(path, g_open.name)))
        return 0;
    void* file = CreateFileW(path.text, g_open.isWriting ? 0x40000000 : 0x80000000, g_open.isWriting ? 0 : 1, nullptr,
                             g_open.isWriting ? 2 /* CREATE_ALWAYS */ : 3 /* OPEN_EXISTING */, 0x80, nullptr);
    if (file == (void*)~0ull) {
        EnhancedLog("saves: can't open the file, error", GetLastError());
        return 0;
    }
    g_open.file = file;
    *handle = kHandle;
    return Finish(operation, true);
}

int UPLAY_SAVE_Read(uint32 handle, uint32 size, uint32 offset, void** buffer, uint32* read, void* operation) {
    if (handle != kHandle || !g_open.file || g_open.isWriting || !buffer || !*buffer)
        return 0;
    uint32 done = 0;
    bool isGood = SetFilePointerEx(g_open.file, offset, nullptr, 0) && ReadFile(g_open.file, *buffer, size, &done, nullptr)
                  && done == size;
    if (read)
        *read = done;
    return Finish(operation, isGood);
}

int UPLAY_SAVE_Write(uint32 handle, uint32 size, void** buffer, void* operation) {
    if (handle != kHandle || !g_open.file || !g_open.isWriting || !buffer || !*buffer)
        return 0;
    uint32 done = 0;
    g_open.isWhole = WriteFile(g_open.file, *buffer, size, &done, nullptr) && done == size && FlushFileBuffers(g_open.file);
    if (!g_open.isWhole)
        EnhancedLog("saves: can't write, error", GetLastError());
    return Finish(operation, g_open.isWhole);
}

int UPLAY_SAVE_SetName(uint32 handle, const char* name) {
    if (handle != kHandle || !g_open.file || !g_open.isWriting || !IsName(name) || IsUnfinished(name))
        return 0;
    Copy(g_open.name, name);
    return 1;
}

int UPLAY_SAVE_Close(uint32 handle) {
    if (handle != kHandle || !g_open.file)
        return 0;
    CloseHandle(g_open.file);
    g_open.file = nullptr;
    if (!g_open.isWriting)
        return 1;
    Path from, to;
    if (!File(from, "save", kUnfinished))
        return 0;
    if (g_open.isWhole && g_open.name[0] && File(to, g_open.name)
        && MoveFileExW(from.text, to.text, 1 | 8 /* replace, write through */))
        return 1;
    EnhancedLog("saves: not saved, error", GetLastError());
    DeleteFileW(from.text);
    return 0;
}

int UPLAY_SAVE_Remove(uint32 slot, void* operation) {
    Path path;
    if (!slot || slot > g_list.count || !File(path, g_names[slot - 1]))
        return 0;
    return Finish(operation, DeleteFileW(path.text));
}

}  // extern "C"
