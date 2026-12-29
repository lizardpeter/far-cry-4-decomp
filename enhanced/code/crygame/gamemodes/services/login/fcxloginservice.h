// What the enhanced build needs to know of CFCXLoginService.
#pragma once

// NS_LoginService::ELoginStatus, as far as it is used here
enum LoginStatus { LOGGING_IN_READY = 3, LOGGED_IN = 11, LOG_OUT = 12, LOGGING_OUT = 13 };

struct LoginStateMachine {  // NS_LoginService::SLoginStateMachine
    char credentials[0x2C];
    int status;
    char unknown[0x38];
    int after_logout;  // 1: log in offline, 2: log in online
};

struct CFCXLoginService {
    char unknown[0x1B0];
    unsigned char primary;  // the player's controller, 255 without a login
    char unknown2[0x33];
    int front_end;  // EFrontEnd: which menu is up
};
const int TITLE_SCREEN = -1;

#define LOGIN_SERVICE(ret, name, decorated, ...) \
    extern "C" __declspec(dllimport) ret name(__VA_ARGS__) __asm__(decorated)
LOGIN_SERVICE(LoginStateMachine*, GetCredentials,
              "?GetCredentials@CFCXLoginService@@QEBAPEBUSLoginStateMachine@NS_LoginService@@E@Z", const CFCXLoginService* self,
              unsigned char player);
LOGIN_SERVICE(void, SetLoginStatus, "?SetLoginStatusInternal@CFCXLoginService@@QEAAXEW4ELoginStatus@NS_LoginService@@@Z",
              CFCXLoginService* self, unsigned char player, int status);
#undef LOGIN_SERVICE

static_assert(__builtin_offsetof(LoginStateMachine, status) == 0x2C && __builtin_offsetof(LoginStateMachine, after_logout) == 0x68 &&
              __builtin_offsetof(CFCXLoginService, primary) == 0x1B0 && __builtin_offsetof(CFCXLoginService, front_end) == 0x1E4);
