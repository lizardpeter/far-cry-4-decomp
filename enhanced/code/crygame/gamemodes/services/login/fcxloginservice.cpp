#include "code/crygame/gamemodes/services/login/fcxloginservice.h"
#include "runtime/enhanced.h"

class CFCXFrontEndUiEngine;  // NS_FrontEndUi
extern "C" __declspec(dllimport) CFCXFrontEndUiEngine* g_frontEndUi __asm__("?ms_instance@CFCXFrontEndUiEngine@NS_FrontEndUi@@1PEAV12@EA");
extern "C" __declspec(dllimport) void PurgeAll(CFCXFrontEndUiEngine* self, int priority, bool isSkipped)
    __asm__("?PurgeAll@CFCXFrontEndUiEngine@NS_FrontEndUi@@AEAAXW4EUiPriority@2@_N@Z");

FC4_ORIGINAL(void, OriginalReturnToStartScreen, "?ReturnToStartScreen@CFCXLoginService@@QEAAXXZ", CFCXLoginService* self);

// P0176 (B0264). 18106BCD0
// When the connection to the server is lost, the player is logged out and logged in again offline, and then sent to the title screen. The
// offline login stayed. The title screen starts a login only for a player who has none, and does nothing at all otherwise, so it said
// "Setting up profile" for good. Now the login ends with the return to the title screen, whether it is done or still under way.
// In a match there may be a second message in the queue, that the host is gone. It is about what the player has left, and to close it opens
// the main menu; so the queue is emptied, too.
void ReturnToStartScreen(CFCXLoginService* self) __asm__("?ReturnToStartScreen@CFCXLoginService@@QEAAXXZ");
void ReturnToStartScreen(CFCXLoginService* self) {
    OriginalReturnToStartScreen(self);
    if (g_frontEndUi)
        PurgeAll(g_frontEndUi, 0x7FFFFFFF, true);  // all below this priority; the one that led here is over anyway
    LoginStateMachine* login = GetCredentials(self, self->primary);
    if (!login || login->status < LOGGING_IN_READY || login->status > LOGGING_OUT)
        return;
    login->after_logout = 0;  // no login again, neither offline nor online
    if (login->status < LOG_OUT)
        SetLoginStatus(self, self->primary, LOG_OUT);
}

FC4_ORIGINAL(void, OriginalReturnToMainMenuRoot, "?ReturnToMainMenuRoot@CFCXLoginService@@QEAAXXZ", CFCXLoginService* self);

// P0176 (B0264). 181056F90
// The same message can also come after the return to the title screen. Its main menu then lay over the title screen, without a login, and
// without a way to one.
void ReturnToMainMenuRoot(CFCXLoginService* self) __asm__("?ReturnToMainMenuRoot@CFCXLoginService@@QEAAXXZ");
void ReturnToMainMenuRoot(CFCXLoginService* self) {
    if (self->front_end != TITLE_SCREEN)
        OriginalReturnToMainMenuRoot(self);
}
