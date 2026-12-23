// P0004: Steam is never the store. The original CSteamClient::IsSteamVersion checks that distribution.steam and
// steam_api64.dll both exist, and when they do InitializeUplayAndSteam calls SteamAPI_RestartAppIfNecessary(0x48c7e),
// SteamAPI_Init() and later the Steam callbacks; any failure aborts the game before the engine starts.
// Always false: the Steam branch and every guarded CSteamClient call are skipped, so steam_api64.dll is never
// delay-loaded and distribution.steam is ignored.

class CSteamClient {
public:
    static bool IsSteamVersion();
};

// 180C4D400
bool CSteamClient::IsSteamVersion() { return false; }
