#include "code/crygame/gamemodes/services/login/fcxloginservice.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalReturnToStartScreen, "?ReturnToStartScreen@CFCXLoginService@@QEAAXXZ", CFCXLoginService* self);

// P0176 (B0264). 18106BCD0
// When the connection to the server is lost, the player is logged out and logged in again offline, and then sent to the title screen. The
// offline login stayed. The title screen starts a login only for a player who has none, and does nothing at all otherwise, so it said
// "Setting up profile" for good. Now the login ends with the return to the title screen, whether it is done or still under way.
void ReturnToStartScreen(CFCXLoginService* self) __asm__("?ReturnToStartScreen@CFCXLoginService@@QEAAXXZ");
void ReturnToStartScreen(CFCXLoginService* self) {
    OriginalReturnToStartScreen(self);
    LoginStateMachine* login = GetCredentials(self, self->primary);
    if (!login || login->status < LOGGING_IN_READY || login->status > LOGGING_OUT)
        return;
    login->after_logout = 0;  // no login again, neither offline nor online
    if (login->status < LOG_OUT)
        SetLoginStatus(self, self->primary, LOG_OUT);
}
