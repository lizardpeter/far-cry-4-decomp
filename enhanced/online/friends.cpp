// Friends and invitations, when fc4_online.ini names a server. Whoever is on that server is a friend: the server says who
// comes, goes, and is in which match or campaign (server/server/src/social.rs). The game takes its friends from Uplay, as a
// list and as events; here both are answered with the server's. What the menus make of them is the game's own: the page of
// friends, "Join" and "Invite". An invitation goes through RendezVous, as the library has it, not through Uplay's overlay.
#include "online/friends.h"
#include "online/online.h"
#include "runtime/enhanced.h"

#define ORIGINAL(ret, alias, decorated, ...) \
    extern "C" __declspec(dllimport) ret alias(__VA_ARGS__) __asm__(decorated)

extern "C" __declspec(dllimport) void* GetModuleHandleW(const wchar_t* name);
extern "C" __declspec(dllimport) void* GetProcAddress(void* module, const char* name);

struct RdvString {  // rdv::String
    char* text;
};
struct NotificationEvent {  // rdv::NotificationEvent
    void* vtable;
    unsigned char player[16];  // rdv::qUUID
    RdvString text;
};

ORIGINAL(RdvString*, UuidText, "?GetStringValue@qUUID@rdv@@QEBA?AVString@2@XZ", const void* uuid, RdvString* out);
ORIGINAL(void, FreeString, "??1String@rdv@@QEAA@XZ", RdvString* self);

// What the Uplay R1 SDK gives, as far as the game reads it (CGameFriendProvider_UPlayPC).
struct UplayGameSession {
    uint64 id;
    void* unused;
    int closed;  // 0: friends may join
};
struct UplayPresence {
    int state;  // 0 and 1: on Uplay
    int unused[3];
    uint64 flags;  // 1: in this game
    UplayGameSession* session;
};
struct UplayFriend {
    const char* id;
    const char* name;
    int relationship;  // 1: a friend, not a request to be one
    UplayPresence* presence;
};
struct UplayList {
    unsigned int count;
    UplayFriend** entries;
};
struct UplayEvent {
    int type;
    void* data;
};
struct UplayFriendUpdated {
    UplayFriend* before;
    UplayFriend* now;
};
enum { kFriendListUpdated = 10000, kFriendUpdated = 10001, kFriendGameInviteAccepted = 10002 };

struct Presence {
    bool here;
    unsigned int session;
    bool operator==(const Presence& o) const { return here == o.here && session == o.session; }
};

// One side of a friend for the game: the SDK's structures point at each other.
struct Face {
    UplayGameSession session;
    UplayPresence presence;
    UplayFriend entry;
};

struct Friend {
    char id[64];
    char name[33];
    enum { New, Listed, Added } told;  // the game is told in two steps, see NextNews
    Presence shown;  // what it was told
    Presence known;  // what the server says; the only thing here that the library's thread changes
    Face before, now;
};

constexpr unsigned int kMost = 255;  // as many as the game asks for
static Friend g_friends[kMost];
static UplayFriend* g_entries[kMost];
static volatile unsigned int g_count;
static UplayFriendUpdated g_updated;

static struct Lock {
    volatile char taken;
    void Take() {
        while (__atomic_exchange_n(&taken, 1, __ATOMIC_ACQUIRE))
            __builtin_ia32_pause();
    }
    void Leave() { __atomic_store_n(&taken, 0, __ATOMIC_RELEASE); }
} g_lock;

static void Fill(Friend& f, Face& face, const Presence& p, int relationship = 1) {
    face.session = {p.session, nullptr, 0};
    face.presence = {p.here ? 0 : 2, {}, p.here ? 1u : 0u, p.here && p.session ? &face.session : nullptr};
    face.entry = {f.id, f.name, relationship, &face.presence};
}

static bool Starts(const char*& text, const char* with) {
    const char* t = text;
    while (*with)
        if (*t++ != *with++)
            return false;
    text = t;
    return true;
}

template <int N> static void Copy(char (&out)[N], const char* from) {
    int i = 0;
    for (; i < N - 1 && from[i]; ++i)
        out[i] = from[i];
    out[i] = 0;
}

static bool Same(const char* a, const char* b) {
    while (*a && *a == *b)
        ++a, ++b;
    return *a == *b;
}

// With the lock. Somebody who is gone stays, offline, until their place is needed.
static void Learn(const char* id, const char* name, Presence p) {
    unsigned int count = g_count;
    Friend* place = nullptr;
    for (unsigned int i = 0; i < count; ++i) {
        if (Same(g_friends[i].id, id)) {
            g_friends[i].known = p;
            return;
        }
    }
    if (!p.here || count == kMost)
        return;
    place = &g_friends[count];
    Copy(place->id, id);
    Copy(place->name, name);
    place->known = p;
    Fill(*place, place->now, Presence());
    g_entries[count] = &place->now.entry;
    g_count = count + 1;
}

// What the server says of the player `id`: "friend <session> <name>", "gone", or before the first of all "nobody".
// False if it is something else.
static bool FromServer(const char* id, const char* text) {
    if (Starts(text, "friend ")) {
        unsigned int session = 0;
        while (*text >= '0' && *text <= '9')
            session = session * 10 + (*text++ - '0');
        if (*text++ != ' ')
            return false;
        g_lock.Take();
        Learn(id, text, {true, session});
        g_lock.Leave();
        return true;
    }
    if (Same(text, "gone")) {
        g_lock.Take();
        Learn(id, "", {});
        g_lock.Leave();
        return true;
    }
    if (!Same(text, "nobody"))
        return false;
    g_lock.Take();
    for (unsigned int i = 0; i < g_count; ++i)
        g_friends[i].known = {};
    g_lock.Leave();
    return true;
}

static const Friend* Find(const char* id) {
    for (unsigned int i = 0; i < g_count; ++i)
        if (Same(g_friends[i].id, id))
            return &g_friends[i];
    return nullptr;
}

const char* FriendName(const char* id) {
    const Friend* f = Find(id);
    return f ? f->name : "Somebody";
}

const char* FriendNamed(const char* name) {
    for (unsigned int i = 0; i < g_count; ++i)
        if (Same(g_friends[i].name, name))
            return g_friends[i].id;
    return nullptr;
}

bool IsFriendPlaying(const char* id) {
    const Friend* f = Find(id);
    return f && f->shown.here && f->shown.session;
}

// Whether `text` is the server's notification of an invitation that the player has got; the original handles it.
static bool IsInvitation(const char* text) {
    return Starts(text, "{\"facility\":\"GameSession\",\"code\":3,\"params\":{\"minortype\":5,");
}

static char g_inviter[64];  // set by the library's thread, with the lock

static void TakeInvitation() {
    char inviter[64];
    g_lock.Take();
    Copy(inviter, g_inviter);
    g_inviter[0] = 0;
    g_lock.Leave();
    if (inviter[0])
        InvitedBy(inviter);
    AskAboutInvitation();
}

class CSessionManager {
public:
    static CSessionManager* Current() { return ms_instance; }

protected:
    FC4_EXTERN_MEMBER CSessionManager* ms_instance;
};

ORIGINAL(bool, IsReadyForFriendUpdates, "?IsReadyForFriendUpdates@CSessionManager@@QEAA_NXZ", CSessionManager* self);

// The next thing that the game should hear, one friend at a time. "The list has changed" makes it notice who is gone from
// the list; that somebody is new it only takes from a change to being a friend (HandleFriendUpdatedEvent, 180DA9950).
static bool NextNews(UplayEvent* event) {
    bool any = false;
    g_lock.Take();
    for (unsigned int i = 0; i < g_count && !any; ++i) {
        Friend& f = g_friends[i];
        if (f.told == Friend::Added && f.shown == f.known)
            continue;
        any = true;
        if (f.told == Friend::New) {
            f.told = Friend::Listed;
            *event = {kFriendListUpdated, nullptr};
            continue;
        }
        bool added = f.told == Friend::Added;
        Fill(f, f.before, added ? f.shown : f.known, added);
        Fill(f, f.now, f.known);
        f.told = Friend::Added;
        f.shown = f.known;
        g_updated = {&f.before.entry, &f.now.entry};
        *event = {kFriendUpdated, &g_updated};
    }
    g_lock.Leave();
    return any;
}

template <class T> static T Uplay(const char* name) {
    static void* loader = GetModuleHandleW(L"uplay_r1_loader64.dll");
    return loader && !EnhancedPatchOn(L"P0005") ? (T)GetProcAddress(loader, name) : nullptr;
}

// --- P0156: the two import thunks. Without a server of our own they lead to Uplay as before, or with P0005 to nobody.
extern "C" int UPLAY_FRIENDS_GetFriendList(unsigned long most, UplayList* list) {
    if (!Online()) {
        static auto original = Uplay<int (*)(unsigned long, UplayList*)>("UPLAY_FRIENDS_GetFriendList");
        if (original)
            return original(most, list);
    }
    if (list) {  // the game reads it whatever this returns
        unsigned int count = Online() ? g_count : 0;
        *list = {count < most ? count : (unsigned int)most, g_entries};
    }
    return 1;
}

extern "C" bool UPLAY_GetNextEvent(UplayEvent* event) {
    static auto original = Uplay<bool (*)(UplayEvent*)>("UPLAY_GetNextEvent");
    if (!Online())
        return original && original(event);
    while (original && original(event))
        if (event->type < kFriendListUpdated || event->type > kFriendGameInviteAccepted)  // Uplay's friends aren't here
            return true;
    TakeInvitation();
    CSessionManager* sessions = CSessionManager::Current();
    return sessions && IsReadyForFriendUpdates(sessions) && NextNews(event);  // before that the game passes over them
}

// --- P0157: what the server says of its own accord.
FC4_ORIGINAL(void, OriginalProcessNotification,
             "?ProcessNotificationEvent_V1@GlobalNotificationEventManager@rdv@@UEAAXIIAEBVNotificationEvent@2@@Z", void* self,
             unsigned int source, unsigned int destination, const NotificationEvent* event);
void ProcessNotification(void* self, unsigned int source, unsigned int destination, const NotificationEvent* event)
    __asm__("?ProcessNotificationEvent_V1@GlobalNotificationEventManager@rdv@@UEAAXIIAEBVNotificationEvent@2@@Z");
void ProcessNotification(void* self, unsigned int source, unsigned int destination, const NotificationEvent* event) {
    if (Online() && event->text.text) {
        RdvString id;
        UuidText(event->player, &id);
        bool ours = FromServer(id.text, event->text.text);
        if (IsInvitation(event->text.text)) {
            g_lock.Take();
            Copy(g_inviter, id.text);
            g_lock.Leave();
        }
        FreeString(&id);
        if (ours)
            return;
    }
    OriginalProcessNotification(self, source, destination, event);
}

// The PC's own way to invite opens Uplay's overlay; the class it is made from has the server do it.
ORIGINAL(int, SendInviteByServer,
         "?SendInvite@CGameInviteProvider_RdV@@EEAA?AW4SessionResult@@PEAVCSendInviteParam@@AEAVCServiceCallContext@@@Z",
         void* self, void* param, void* context);
FC4_ORIGINAL(int, OriginalSendInvite,
             "?SendInvite@CGameInviteProvider_UPlayPC@@UEAA?AW4SessionResult@@PEAVCSendInviteParam@@AEAVCServiceCallContext@@@Z",
             void* self, void* param, void* context);
int SendInvite(void* self, void* param, void* context) __asm__(
    "?SendInvite@CGameInviteProvider_UPlayPC@@UEAA?AW4SessionResult@@PEAVCSendInviteParam@@AEAVCServiceCallContext@@@Z");
int SendInvite(void* self, void* param, void* context) {
    return Online() ? SendInviteByServer(self, param, context) : OriginalSendInvite(self, param, context);
}
