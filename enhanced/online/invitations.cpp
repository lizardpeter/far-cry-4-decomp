// The question whether to accept an invitation, when fc4_online.ini names a server. The game keeps what it is invited to
// (CFCXFriendService's cache) and can accept or decline it, but on PC leaves asking to Uplay's overlay. Here the game's own
// message box asks. It does so in the menus only: in a match or the campaign the invitation waits until the player is back
// there, or opens "View invites" on the page of friends.
#include "online/friends.h"
#include "online/online.h"
#include "runtime/enhanced.h"

#define ORIGINAL(ret, alias, decorated, ...) \
    extern "C" __declspec(dllimport) ret alias(__VA_ARGS__) __asm__(decorated)

struct WideText {  // ndStringBase<unsigned short>
    int* counted;
};
struct PlatformId {  // CPlayerPlatformIdWrapper
    void* data[2];
};

class CFCXFriendService {
public:
    static CFCXFriendService* Current() { return ms_currentGameModeInstance; }

private:
    FC4_EXTERN_MEMBER CFCXFriendService* ms_currentGameModeInstance;
};
class CFCXCoopService {  // only in the campaign
public:
    static CFCXCoopService* Current() { return ms_currentGameModeInstance; }
    bool OpenSession(bool isQuiet, bool isForFriends);
    void CancelJoinSession(bool isQuiet);

private:
    FC4_EXTERN_MEMBER CFCXCoopService* ms_currentGameModeInstance;
};
class CFCXPauseServiceMP {  // only in a match
public:
    static CFCXPauseServiceMP* Current() { return ms_currentGameModeInstance; }

private:
    FC4_EXTERN_MEMBER CFCXPauseServiceMP* ms_currentGameModeInstance;
};
class CGameMessageBoxManager {
public:
    static CGameMessageBoxManager* Current() { return ms_instance; }

protected:
    FC4_EXTERN_MEMBER CGameMessageBoxManager* ms_instance;
};

ORIGINAL(void, Widen, "?Char2Wide@ndStringUtils@@YAXAEAV?$ndStringBase@G@@PEBD@Z", WideText* out, const char* text);
ORIGINAL(void, FreeText, "?FrameFree@CMemMng@@SAXPEAX@Z", void* text);
ORIGINAL(PlatformId*, MakeId, "??0CPlayerPlatformIdWrapper@@QEAA@PEBEK@Z", PlatformId* self, const char* id,
         unsigned long size);
ORIGINAL(void, FreeId, "??1CPlayerPlatformIdWrapper@@QEAA@XZ", PlatformId* self);
ORIGINAL(const void*, CachedInvitation,
         "?GetCachedInviteFromUser@CFCXFriendService@@QEAAPEBUSInviteInfo@CFriendService@@AEBVCPlayerPlatformIdWrapper@@"
         "W4EType@23@@Z",
         CFCXFriendService* self, const PlatformId* from, int type);
ORIGINAL(void, InvitationAction,
         "?HandleGameInviteAction@CFCXFriendService@@QEAAXPEAVCFireUiPlayer@@W4EContextMenuAction@1@"
         "AEBVCPlayerPlatformIdWrapper@@@Z",
         CFCXFriendService* self, void* menu, int action, const PlatformId* from);
ORIGINAL(void*, MakeBox,
         "??0CFireGameMessageBoxParam@@QEAA@AEBV?$ndStringBase@G@@0AEBV?$CSimpleCallback2@X$$CBVCStringID@@"
         "W4E_MessageBoxResult@@@@W4EButtonType@CGameMessageBoxParam@@@Z",
         void* self, const WideText* title, const WideText* text, const void* callback, int buttons);
ORIGINAL(void, FreeBox, "??1CFireGameMessageBoxParam@@UEAA@XZ", void* self);
ORIGINAL(void, SetCaption, "?SetButtonCaption@CGameMessageBoxParam@@QEAAXW4EButtonType@1@AEBV?$ndStringBase@G@@@Z",
         void* self, int button, const WideText* text);
ORIGINAL(unsigned int*, PushBox, "?Push@CGameMessageBoxManager@@QEAA?AVCStringID@@AEBVCGameMessageBoxParam@@@Z",
         CGameMessageBoxManager* self, unsigned int* id, const void* box);
ORIGINAL(void, PopBox, "?Pop@CGameMessageBoxManager@@QEAAXAEBVCStringID@@@Z", CGameMessageBoxManager* self,
         const unsigned int* id);

enum { kYes = 1, kNo = 0x10 };        // CGameMessageBoxParam::EButtonType
enum { kInvite = 7, kAccept = 9, kDecline = 10 };  // CFCXFriendService::EContextMenuAction
enum { kToGame = 0 };                 // CFriendService::SInviteInfo::EType

static char g_from[64];      // who invited last
static char g_asked[64];     // whom the box is about
static bool g_isAsking;

class Wide {
public:
    explicit Wide(const char* text) { Widen(&m_text, text); }
    ~Wide() {
        if (m_text.counted && __atomic_sub_fetch(m_text.counted, 1, __ATOMIC_ACQ_REL) == 0)
            FreeText(m_text.counted);
    }
    Wide(const Wide&) = delete;
    operator const WideText*() const { return &m_text; }

private:
    WideText m_text = {};
};

class From {
public:
    explicit From(const char* id) {
        unsigned long size = 0;
        while (id[size])
            ++size;
        MakeId(&m_id, id, size);
    }
    ~From() { FreeId(&m_id); }
    From(const From&) = delete;
    operator const PlatformId*() const { return &m_id; }

private:
    PlatformId m_id;
};

static void Copy(char (&to)[64], const char* from) {
    int i = 0;
    for (; i < 63 && from[i]; ++i)
        to[i] = from[i];
    to[i] = 0;
}

static void OnAnswer(void*, const unsigned int* box, int result) {
    g_isAsking = false;
    PopBox(CGameMessageBoxManager::Current(), box);
    EnhancedLog("online: the answer to an invitation", (uint64)result);
    if (CFCXFriendService* friends = CFCXFriendService::Current())
        InvitationAction(friends, nullptr, result == 0 ? kAccept : kDecline, From(g_asked));
}

static void Ask() {
    CFCXFriendService* friends = CFCXFriendService::Current();
    CGameMessageBoxManager* boxes = CGameMessageBoxManager::Current();
    if (g_isAsking || !g_from[0] || !friends || !boxes)
        return;
    // It may still be asking the server about the session, or whoever invited has left it.
    if (!IsFriendPlaying(g_from) || !CachedInvitation(friends, From(g_from), kToGame))
        return;
    char text[128];
    unsigned int n = 0;
    for (const char* from = FriendName(g_from); *from && n < 64;)
        text[n++] = *from++;
    for (const char* from = " invites you to their game."; (text[n++] = *from++);) {
    }
    Copy(g_asked, g_from);
    g_from[0] = 0;
    struct {
        void* object;
        void (*function)(void*, const unsigned int*, int);
    } callback = {g_asked, OnAnswer};
    alignas(16) char box[0x110];
    MakeBox(box, Wide("INVITATION"), Wide(text), &callback, kYes | kNo);
    SetCaption(box, kYes, Wide("Accept"));
    SetCaption(box, kNo, Wide("Decline"));
    unsigned int id = ~0u;
    PushBox(boxes, &id, box);
    FreeBox(box);
    g_isAsking = id != ~0u;
}

bool InviteFriend(const char* name) {  // CFCXInviteFriendUI::OnRequestInviteToGame, 1812921E0
    const char* id = FriendNamed(name);
    CFCXFriendService* friends = CFCXFriendService::Current();
    if (!id || !friends)
        return false;
    InvitationAction(friends, nullptr, kInvite, From(id));
    if (CFCXCoopService* coop = CFCXCoopService::Current()) {
        coop->CancelJoinSession(true);
        coop->OpenSession(true, true);
    }
    return true;
}

void InvitedBy(const char* id) {
    Copy(g_from, id);
}

void AskAboutInvitation() {
    if (!CFCXCoopService::Current() && !CFCXPauseServiceMP::Current())
        Ask();
}

// --- P0157: "View invites" and the lobby's "Invite player" open Uplay's overlay.
FC4_ORIGINAL(void, OriginalShowInvitations, "?ShowSystemUIForInvites@CGameInviteProvider_UPlayPC@@UEAAXXZ", void* self);
void ShowInvitations(void* self) __asm__("?ShowSystemUIForInvites@CGameInviteProvider_UPlayPC@@UEAAXXZ");
void ShowInvitations(void* self) {
    if (Online())
        Ask();
    else
        OriginalShowInvitations(self);
}
