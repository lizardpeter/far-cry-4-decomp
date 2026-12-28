#include "code/crygame/gamemodes/services/login/fcxloginservice.h"
#include "runtime/enhanced.h"

class CTitleScreenInputListener;
class CActionValue;
struct SContext;
extern "C" __declspec(dllimport) CFCXLoginService* loginService __asm__("?ms_currentGameModeInstance@CFCXLoginService@@0PEAV1@EA");
extern "C" __declspec(dllimport) char* gameModeManager __asm__("?ms_instance@IGameModeManager@@1PEAV1@EA");

FC4_ORIGINAL(void, OriginalExecute, "?Execute@CTitleScreenInputListener@@UEAAXAEBVCActionValue@@AEAUSContext@ITerminalInputListener@@@Z",
             CTitleScreenInputListener* self, const CActionValue* action, SContext* context);

// P0176 (B0264). 180F3C030
// The title screen takes one press and then stops listening. While a player is being logged out that press would come to nothing, so it
// isn't taken yet: "press start" stays, and the next press counts.
void Execute(CTitleScreenInputListener* self, const CActionValue* action, SContext* context)
    __asm__("?Execute@CTitleScreenInputListener@@UEAAXAEBVCActionValue@@AEAUSContext@ITerminalInputListener@@@Z");
void Execute(CTitleScreenInputListener* self, const CActionValue* action, SContext* context) {
    // the services are there while a game mode is: the manager's flag at +B0
    if (gameModeManager && gameModeManager[0xB0] && loginService) {
        const LoginStateMachine* login = GetCredentials(loginService, loginService->primary);
        if (login && (login->status == LOG_OUT || login->status == LOGGING_OUT))
            return;
    }
    OriginalExecute(self, action, context);
}
