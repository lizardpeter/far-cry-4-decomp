#include "online/friends.h"
#include "dev/commands.h"
#include "code/engineservices/timer/timer.h"
#include "runtime/enhanced.h"
#include "runtime/settings.h"

using HANDLE = void*;
extern "C" __declspec(dllimport) HANDLE CreateFileW(const wchar_t*, unsigned long, unsigned long, void*, unsigned long,
                                                    unsigned long, HANDLE);
extern "C" __declspec(dllimport) int ReadFile(HANDLE, void*, unsigned long, unsigned long*, void*);
extern "C" __declspec(dllimport) int CloseHandle(HANDLE);
extern "C" __declspec(dllimport) int DeleteFileW(const wchar_t*);

// --- cutscenes
class CSequence;
class CSequenceManager {
public:
    static CSequenceManager* GetInstance() { return ms_instance; }

protected:
    FC4_EXTERN_MEMBER CSequenceManager* ms_instance;
};
extern "C" void ProcessInternalAction(CSequence* self, int action, float time)
    __asm__("?ProcessInternalAction@CSequence@@IEAAXW4EInternalAction@1@M@Z");

extern "C" __declspec(dllimport) const char g_cinematicSequenceVtable[] __asm__("??_7CCinematicSequence@@6BCNomadObject@@@");

// Every cutscene that plays, as CSequenceManager::SkipCinematicSequenceLocal (1819D5F00) skips one: to its end, with its
// events, so that the mission goes on as if it had been watched.
static unsigned int SkipSequences() {
    char* manager = (char*)CSequenceManager::GetInstance();
    if (!manager)
        return 0;
    CSequence* playing[64];
    unsigned int count = 0;
    CSequence** active = *(CSequence***)(manager + 0x30);
    for (unsigned int i = 0, n = *(unsigned int*)(manager + 0x38); i < n && count < 64; ++i)
        if (active[i] && *(const char**)active[i] == g_cinematicSequenceVtable && *(int*)((char*)active[i] + 0x48) == 1)
            playing[count++] = active[i];  // skipping changes the list
    for (unsigned int i = 0; i < count; ++i)
        ProcessInternalAction(playing[i], 6 /* skip */, 0.0f);
    return count;
}

// --- films
class CFCXVideoPlayer {
public:
    static CFCXVideoPlayer* GetInstance() { return ms_instance; }

protected:
    FC4_EXTERN_MEMBER CFCXVideoPlayer* ms_instance;
};

// Whether a film has been asked for and hasn't shown its first frame. CFCXVideoPlayerEntity::Update (1814B0AE0) tells the
// scripts "Start" there, on which they take away the black picture they put up before. A film stopped earlier leaves it.
static bool IsFilmStarting() {
    char* player = (char*)CFCXVideoPlayer::GetInstance();
    char* films = player ? *(char**)(player + 0x10) : nullptr;
    if (!films)
        return false;
    // a hash map from the film to its status
    char** buckets = *(char***)(films + 0x58);
    for (unsigned int i = 0, n = buckets ? *(unsigned int*)(films + 0x50) : 0; i < n; ++i)
        for (char* node = buckets[i]; node; node = *(char**)node)
            if (node[0x3d] /* to be played, not only loaded */ && *(int*)(node + 0x38) < 5 /* playing */)
                return true;
    return false;
}

// --- Lua
struct lua_State;
int lua_gettop(lua_State* L);
void lua_settop(lua_State* L, int index);
int lua_pcall(lua_State* L, int nargs, int nresults, int errfunc);
const char* lua_tolstring(lua_State* L, int index, uint64* length);
int lua_type(lua_State* L, int index);
int luaL_loadbuffer(lua_State* L, const char* text, uint64 size, const char* name);

class CScriptSystem {
public:
    static CScriptSystem* GetInstance() { return ms_instance; }
    lua_State* GetState() const { return m_state; }

protected:
    FC4_EXTERN_MEMBER CScriptSystem* ms_instance;

private:
    void* unk_0;
    lua_State* m_state;
};

// The error, or what the code returns, goes to the log.
static void RunLua(const char* text, unsigned int size) {
    CScriptSystem* scripts = CScriptSystem::GetInstance();
    lua_State* L = scripts ? scripts->GetState() : nullptr;
    if (!L)
        return EnhancedLog("lua: not started yet");
    int top = lua_gettop(L);
    bool failed = luaL_loadbuffer(L, text, size, "fc4_command") || lua_pcall(L, 0, 1, 0);
    int type = lua_type(L, -1);
    const char* result = type == 3 || type == 4 ? lua_tolstring(L, -1, nullptr)  // a number, a string
                         : type == 1 ? "a boolean" : type <= 0 ? "nothing" : "a value";
    EnhancedLog(failed ? "lua failed:" : "lua returned:");
    EnhancedLog(result ? result : "nothing");
    lua_settop(L, top);
}

// --- skip
static bool g_isSkipWaiting;

static void Skip() {
    bool wait = IsFilmStarting();
    if (wait && !g_isSkipWaiting)
        EnhancedLog("skip: waits for the film to start");
    g_isSkipWaiting = wait;
    if (wait)
        return;
    // The film on the whole screen is the player's "screen" in the scripts.
    static const char stopFilm[] = "local player = GetLocalPlayerId() if player then StopBinkVideo(player) end";
    RunLua(stopFilm, sizeof(stopFilm) - 1);
    EnhancedLog("skip: cutscenes skipped", SkipSequences());
}

// --- co-op
class CSessionManager {
public:
    static CSessionManager* GetInstance() { return ms_instance; }
    bool IsHostingCurrentSession() const;

protected:
    FC4_EXTERN_MEMBER CSessionManager* ms_instance;
};
class CMissionManager {
public:
    static CMissionManager* GetInstance();
    bool IsPlayerInSinglePlayerMission() const;
};
class CFCXCoopService {
public:
    static CFCXCoopService* GetInstance() { return ms_currentGameModeInstance; }
    bool OpenSession(bool isQuiet, bool isForFriends);
    void StartJoinSession(bool isForFriends, bool isQuiet);
    void CancelJoinSession(bool isQuiet);
    void CloseSession(bool isQuiet, bool isForced);
    void AllowCoopPlay(bool isAllowed);
    bool IsOpen() const { return m_isOpen; }
    bool IsAllowed() const { return m_isAllowed; }
    bool IsJoining() const { return m_isJoining; }

private:
    FC4_EXTERN_MEMBER CFCXCoopService* ms_currentGameModeInstance;

    char unk_0[0x130];
    bool m_isOpen;
    bool m_isAllowed;
    bool m_isJoining;
};

class CMatchService {
public:
    static CMatchService* GetInstance() { return ms_currentGameModeInstance; }
    bool FindCoop(unsigned char controller, bool isForFriends) { return CallFindCoop(this, controller, isForFriends); }

private:
    FC4_EXTERN_MEMBER CMatchService* ms_currentGameModeInstance;
    static bool CallFindCoop(CMatchService* self, unsigned char controller, bool isForFriends)
        __asm__("?FindCoopMatch@CMatchService@@UEAA_NE_N@Z");
};

// What the co-op page of the pause menu does (CFCXCoopMenuUI, 1812A7460 and 1812A75B0), without the menu.
static bool Same(const char* text, unsigned int size, const char* word) {
    unsigned int n = 0;
    for (; word[n]; ++n)
        if (n >= size || text[n] != word[n])
            return false;
    return n == size;
}

static void Coop(const char* what, unsigned int size) {
    CMatchService* matches = CMatchService::GetInstance();
    if (matches && Same(what, size, "find"))  // in the main menu
        return EnhancedLog(matches->FindCoop(0, false) ? "coop: searching for a session" : "coop: can't search now");
    CFCXCoopService* coop = CFCXCoopService::GetInstance();
    CSessionManager* sessions = CSessionManager::GetInstance();
    if (!coop || !sessions)
        return EnhancedLog("coop: not in a game");
    if (Same(what, size, "allow"))
        coop->AllowCoopPlay(true);
    else if (Same(what, size, "open"))
        EnhancedLog(coop->OpenSession(false, false) ? "coop: opened" : "coop: the game refuses to open now");
    else if (Same(what, size, "close"))
        coop->CloseSession(false, false);
    else if (Same(what, size, "join"))
        coop->StartJoinSession(false, false);
    else if (Same(what, size, "cancel"))
        coop->CancelJoinSession(false);
    EnhancedLog("coop: allowed", coop->IsAllowed());
    EnhancedLog("coop: open", coop->IsOpen());
    EnhancedLog("coop: searching", coop->IsJoining());
    EnhancedLog("coop: hosting", sessions->IsHostingCurrentSession());
    CMissionManager* missions = CMissionManager::GetInstance();
    EnhancedLog("coop: in a mission for one", missions && missions->IsPlayerInSinglePlayerMission());
}

// --- the file
static bool Is(const char* line, unsigned int size, const char* word, unsigned int& at) {
    unsigned int n = 0;
    for (; word[n]; ++n)
        if (n >= size || line[n] != word[n])
            return false;
    if (n < size && line[n] != ' ')
        return false;
    at = n < size ? n + 1 : n;
    return true;
}

static double Number(const char* s, unsigned int size) {
    double value = 0.0, place = 0.0;
    for (unsigned int i = 0; i < size; ++i) {
        if (s[i] == '.' && place == 0.0) {
            place = 0.1;
        } else if (s[i] >= '0' && s[i] <= '9') {
            value = place != 0.0 ? value + (s[i] - '0') * place : value * 10.0 + (s[i] - '0');
            place *= 0.1;
        } else {
            break;
        }
    }
    return value;
}

static void Run(const char* line, unsigned int size) {
    unsigned int at;
    if (Is(line, size, "skip", at)) {
        Skip();
    } else if (Is(line, size, "lua", at)) {
        RunLua(line + at, size - at);
    } else if (Is(line, size, "coop", at)) {
        Coop(line + at, size - at);
    } else if (Is(line, size, "invite", at)) {
        char name[33] = {};
        for (unsigned int i = 0; i < 32 && at + i < size; ++i)
            name[i] = line[at + i];
        EnhancedLog(InviteFriend(name) ? "invite: sent" : "invite: no such friend");
    } else if (Is(line, size, "maxdt", at)) {
        double seconds = Number(line + at, size - at);
        if (seconds >= 0.001 && seconds <= 10.0)
            CTimer::GetInstance()->SetMaxDeltaTime(seconds);
        EnhancedLog("maxdt");
    } else if (size) {
        EnhancedLog("unknown command in fc4_command.txt");
    }
}

void RunDevCommands() {
    if (!g_settings.commands)
        return;
    if (g_isSkipWaiting)
        Skip();
    static wchar_t path[1040];
    if (!path[0]) {
        wchar_t* p = path;
        for (const wchar_t* from = EnhancedFolder(); *from;)
            *p++ = *from++;
        for (const wchar_t* from = L"fc4_command.txt"; (*p++ = *from++);) {
        }
    }
    HANDLE file = CreateFileW(path, 0x80000000, 0, nullptr, 3 /* OPEN_EXISTING */, 0x80, nullptr);
    if (file == (HANDLE)~0ull)
        return;
    static char text[16 * 1024];
    unsigned long size = 0;
    int isRead = ReadFile(file, text, sizeof(text), &size, nullptr);
    CloseHandle(file);
    DeleteFileW(path);
    if (!isRead)
        return;
    for (unsigned long start = 0, i = 0; i <= size; ++i)
        if (i == size || text[i] == '\n') {
            unsigned long end = i > start && text[i - 1] == '\r' ? i - 1 : i;
            Run(text + start, end - start);
            start = i + 1;
        }
}
