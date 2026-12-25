// The playlists of Battles of Kyrat, when fc4_online.ini names a server. A playlist is a mode with its maps and rules; two
// players looking for a match find each other if they look for the same one. The game has none of its own: it fetched them
// as JSON from Ubisoft's web services after the login, and without any the menu says that there are none.
#include "online/online.h"
#include "runtime/enhanced.h"

#define ORIGINAL(ret, alias, decorated, ...) \
    extern "C" __declspec(dllimport) ret alias(__VA_ARGS__) __asm__(decorated)

ORIGINAL(void, MakeWebString, "??0String@ubiservices@@QEAA@PEBD@Z", void* self, const char* text);
ORIGINAL(void, FreeWebString, "??1String@ubiservices@@QEAA@XZ", void* self);
ORIGINAL(void, MakePlaylist, "??0CPlaylist@@QEAA@XZ", void* self);
ORIGINAL(void, FreePlaylist, "??1CPlaylist@@UEAA@XZ", void* self);
ORIGINAL(bool, DeserializePlaylist, "?DeserializeJsonToPlaylist@CPlaylistCloudDataSerializer@@QEAA_NAEAVCPlaylist@@@Z",
         void* serializer, void* playlist);
ORIGINAL(void, AddPlaylists, "?AddPlaylists@CPlaylistService@@AEAAXAEBVCPlaylist@@@Z", void* self, const void* playlist);
ORIGINAL(void, NotifyAllPlaylistsAdded, "?NotifyAllPlaylistsAdded@CPlaylistService@@IEAAXXZ", void* self);

// The rules are those the game gives a custom match (CPlaylistService::Link, 1809F9270), but for a shorter wait at the end.
// Two players are enough to start. The players of one server need the same list, by the id.
#define RULES                                                                                                        \
    "\"sessionType\":2,\"isArbitrated\":false,\"minPlayersInRound\":2,\"maxPlayersInRound\":10,"                         \
    "\"roundTimeInSecs\":600,\"postRoundCountdownInSecs\":30,\"matchCountdownInSecs\":10,\"launchCountdownInSecs\":5,"      \
    "\"joinInProgressAllowed\":true,"
#define MAPS                                                                                                         \
    "\"maps\":[{\"name\":\"pvp_bovinefarm\"},{\"name\":\"pvp_brickfactory_v3\"},{\"name\":\"pvp_distillery\"},"              \
    "{\"name\":\"pvp_hospital_v2\"},{\"name\":\"pvp_lumbermill_v2\"},{\"name\":\"pvp_mountainpass_v2\"},"                    \
    "{\"name\":\"pvp_mtncompound_v2\"},{\"name\":\"pvp_operationgun_v2\"},{\"name\":\"pvp_riverside\"},"                     \
    "{\"name\":\"pvp_school_v2\"}]"

static const char* const kPlaylists[] = {
    "{\"id\":1,\"name\":\"Outpost\",\"gameMode\":\"FCXManVsNature\"," RULES MAPS "}",
    "{\"id\":2,\"name\":\"Demon Mask\",\"gameMode\":\"FCXRelicHunt\"," RULES MAPS "}",
    "{\"id\":3,\"name\":\"Propaganda\",\"gameMode\":\"FCXPropaganda\"," RULES MAPS "}",
};

constexpr unsigned int kEntityText = 0x18 + 0x110;  // the web services' entity, and in it its JSON

class CFCXPlaylistService {
public:
    static CFCXPlaylistService* Current() { return ms_currentGameModeInstance; }

private:
    FC4_EXTERN_MEMBER CFCXPlaylistService* ms_currentGameModeInstance;
};

// --- P0093: each game mode, the menu being one, has a playlist service of its own. This is called when all services of a
// mode exist and it has begun: before that, the maps can't be looked up by name.
FC4_ORIGINAL(void, OriginalOnCreateGameMode, "?OnCreateGameMode@CGameModeManager@@AEAAXVCStringID@@@Z", void* self, void* mode);
void OnCreateGameMode(void* self, void* mode) __asm__("?OnCreateGameMode@CGameModeManager@@AEAAXVCStringID@@@Z");
void OnCreateGameMode(void* self, void* mode) {
    CFCXPlaylistService* service = Online() ? CFCXPlaylistService::Current() : nullptr;
    if (service) {
        unsigned int added = 0;
        for (const char* text : kPlaylists) {
            alignas(16) char serializer[0x200] = {};  // CPlaylistCloudDataSerializer, of which only the text is read
            alignas(16) char playlist[0x110];
            MakeWebString(serializer + kEntityText, text);
            MakePlaylist(playlist);
            if (DeserializePlaylist(serializer, playlist)) {
                AddPlaylists(service, playlist);
                ++added;
            }
            FreePlaylist(playlist);
            FreeWebString(serializer + kEntityText);
        }
        if (added)
            NotifyAllPlaylistsAdded(service);
        EnhancedLog("online: playlists added", added);
    }
    OriginalOnCreateGameMode(self, mode);
}
