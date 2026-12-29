#include "online/online.h"
#include "runtime/enhanced.h"

class CAccountHandler;
struct NetGameControllerManager {  // CNetGameControllerManager
    char unknown[0x60];
    bool isOffline;  // the game mode was loaded without a connection to the server
};
extern "C" __declspec(dllimport) NetGameControllerManager* netGame __asm__("?ms_instance@CNetGameControllerManager@@1PEAV1@EA");

FC4_ORIGINAL(void, OriginalHandlePressStartInternal, "?HandlePressStartInternal@CAccountHandler@@AEAAXEE@Z", CAccountHandler* self,
             unsigned char, unsigned char player);

// P0177 (B0265). 180DAC1E0
// Asks for an offline login if the game mode, here the menu, was loaded without a connection. After the connection was lost in a match that is
// always so. The press on the title screen then led to a menu without anything online, although the server was there again. With a
// server in fc4_online.ini it always asks for the server first, as after the start of the game.
void HandlePressStartInternal(CAccountHandler* self, unsigned char unused, unsigned char player)
    __asm__("?HandlePressStartInternal@CAccountHandler@@AEAAXEE@Z");
void HandlePressStartInternal(CAccountHandler* self, unsigned char unused, unsigned char player) {
    if (!Online() || !netGame)
        return OriginalHandlePressStartInternal(self, unused, player);
    const bool wasOffline = netGame->isOffline;
    netGame->isOffline = false;
    OriginalHandlePressStartInternal(self, unused, player);
    netGame->isOffline = wasOffline;
}
