// P0005: the Uplay R1 SDK entry points, with no Uplay client, no IPC and no network.
//
// FC64.dll imports these 35 functions from uplay_r1_loader64.dll and calls them through its import thunks
// (18240EE06..18240EED2). Replacing the thunks keeps the shipped loader DLL from ever being called. UPLAY_Startup
// succeeds, which is what RunGame -> InitializeUplayAndSteam -> COnlineServicesManagerImp_UplayPC::InitializeUplay
// waits for; a fixed user is reported as connected and owning everything; every other call reports nothing or does
// nothing, so the overlay, friends, party and achievements stay unavailable. Saves are files: files/saves.cpp.

extern "C" {

// ---- startup / lifetime
int UPLAY_Startup(unsigned long productId, unsigned long options, const void* gameName) {
    (void)productId;
    (void)options;
    (void)gameName;
    return 0;  // success
}
void UPLAY_Update() {}
void UPLAY_Quit() {}
void UPLAY_Release() {}
bool UPLAY_GetNextEvent(void* event) {
    (void)event;
    return false;  // nothing queued
}
void UPLAY_GetLastError(char* error) {
    if (error)
        error[0] = 0;
}

// ---- user
bool UPLAY_USER_IsConnected() { return true; }
bool UPLAY_USER_IsOwned(unsigned long productOrDlcId) {
    (void)productOrDlcId;
    return true;
}
const char* UPLAY_USER_GetAccountIdUtf8() { return "00000000-0000-0000-0000-000000000001"; }
const char* UPLAY_USER_GetUsernameUtf8() { return "Player"; }
const char* UPLAY_USER_GetTicketUtf8() { return "0"; }
void UPLAY_USER_SetGameSession(unsigned long long session) { (void)session; }
void UPLAY_USER_ClearGameSession() {}

// ---- overlay / friends / party
// What the two calls below fill in. The game reads it whatever they return, and nothing else ever sets it.
struct UplayList {
    unsigned int count;
    void** entries;
};
static int NoEntries(UplayList* list) {
    if (list) {
        list->count = 0;
        list->entries = nullptr;
    }
    return 1;  // success: an empty list
}
int UPLAY_OVERLAY_Show(unsigned long page, void* callback) {
    (void)page;
    (void)callback;
    return 0;
}
int UPLAY_FRIENDS_Init(unsigned long flags) {
    (void)flags;
    return 0;
}
int UPLAY_FRIENDS_GetFriendList(unsigned long maxCount, UplayList* list) {
    (void)maxCount;
    return NoEntries(list);
}
int UPLAY_PARTY_Init(unsigned long flags) {
    (void)flags;
    return 0;
}
int UPLAY_PARTY_InvitePartyToGame(void* arg) {
    (void)arg;
    return 0;
}
int UPLAY_PARTY_GetFullMemberList(UplayList* list) {
    return NoEntries(list);
}
int UPLAY_PARTY_SetUserData(void* arg) {
    (void)arg;
    return 0;
}
int UPLAY_PARTY_ShowGameInviteOverlayUI(unsigned long id) {
    (void)id;
    return 0;
}
int UPLAY_PARTY_SetGuest(void* arg) {
    (void)arg;
    return 0;
}
int UPLAY_PARTY_InviteToParty(void* arg) {
    (void)arg;
    return 0;
}
bool UPLAY_PARTY_IsPartyLeader(unsigned long long memberId) {
    (void)memberId;
    return true;
}

// ---- achievements. Saves, and the two functions that say when something is over: files/saves.cpp
int UPLAY_ACH_GetAchievements(void* out) {
    (void)out;
    return 0;
}
int UPLAY_ACH_EarnAchievement(unsigned long id) {
    (void)id;
    return 0;
}

}  // extern "C"
