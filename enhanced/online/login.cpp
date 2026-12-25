// The login, when fc4_online.ini names a server. The game's own order is: log in to Ubisoft's web services with a Uplay
// ticket, then to RendezVous at the address and with the ticket those services gave. Here the first step is left out,
// and RendezVous is logged in to with a name and password of our server, by the library's own older call for that
// (Login instead of LoginWithToken). No ticket is asked for, used or sent.
#include "online/online.h"
#include "runtime/enhanced.h"

#define ORIGINAL(ret, alias, decorated, ...) \
    extern "C" __declspec(dllimport) ret alias(__VA_ARGS__) __asm__(decorated)

struct RdvString {  // rdv::String
    char* text;
};
struct Client;                  // CClient
struct LoginOperationParam;     // CLoginOperationParam
template <class T> struct Counted {  // CSmartPtr<T> passed by value: the callee releases it
    T* object;
};

ORIGINAL(RdvString*, MakeString, "??0String@rdv@@QEAA@PEBD@Z", RdvString* self, const char* text);
ORIGINAL(void, FreeString, "??1String@rdv@@QEAA@XZ", RdvString* self);
ORIGINAL(void, SetSandboxAccessKey, "?SetSandboxAccessKey@BackEndServices@rdv@@SAXAEBVString@2@@Z", const RdvString* key);
ORIGINAL(bool, FacadeDoLogin, "?DoLogin@Facade@rdv@@AEAA_NPEAVCallContext@2@AEBVString@2@11GV42@@Z", void* self,
         void* context, const RdvString* password, const RdvString* sandbox, const RdvString* address,
         unsigned short port, RdvString* name /* freed by the callee */);
ORIGINAL(void*, GetSimpleAuthenticationClient,
         "?GetSimpleAuthenticationClient@BackEndServices@rdv@@QEBAPEAVSimpleAuthenticationClient@2@XZ", const void* self);
ORIGINAL(bool, LoginRDV,
         "?LoginRDV@SimpleAuthenticationClient@rdv@@UEAA_NPEAVProtocolCallContext@2@PEAVqResult@2@AEBVString@2@2"
         "PEAVRVConnectionData@2@PEAV52@@Z",
         void* self, void* context, void* result, const RdvString* name, const RdvString* password, void* connection,
         RdvString* message);

template <class T> static T& At(void* object, uint64 offset) {
    return *(T*)((char*)object + offset);
}

// --- P0090: COnlineServicesLoginOperationProvider_Online::DoLogin starts with Ubisoft's web services (+38); start with
// RendezVous (+40) instead. Its OnOperationDone needs no change: it asks both whose operation has ended.
FC4_ORIGINAL(bool, OriginalOnlineDoLogin,
             "?DoLogin@COnlineServicesLoginOperationProvider_Online@@UEAA_NV?$CSmartPtr@VCClient@@@@KE@Z", void* self,
             Counted<Client>* client, unsigned long flags, unsigned char localIndex);
bool OnlineDoLogin(void* self, Counted<Client>* client, unsigned long flags, unsigned char localIndex)
    __asm__("?DoLogin@COnlineServicesLoginOperationProvider_Online@@UEAA_NV?$CSmartPtr@VCClient@@@@KE@Z");
bool OnlineDoLogin(void* self, Counted<Client>* client, unsigned long flags, unsigned char localIndex) {
    if (!Online())
        return OriginalOnlineDoLogin(self, client, flags, localIndex);
    void* web = At<void*>(self, 0x38);
    At<void*>(self, 0x38) = At<void*>(self, 0x40);
    bool finished = OriginalOnlineDoLogin(self, client, flags, localIndex);
    At<void*>(self, 0x38) = web;
    if (finished)  // the caller reads the result here, after the original took it from +38
        At<int>(self, 0x18) = At<int>(At<void*>(self, 0x40), 0x18);
    return finished;
}

// After the login the original has the web services' provider (+38) finish, and RendezVous' (+40) only if that one did.
// The first has no client, because it never logged in, and says so with an error. The second gives the player the id and
// name of the account; without it every player has the id 0 to the others.
FC4_ORIGINAL(int, OriginalOnlinePostLogin,
             "?PostLoginInitializeOnlineSystems@COnlineServicesLoginOperationProvider_Online@@UEBA?AW4SessionResult@@XZ",
             const void* self);
int OnlinePostLogin(const void* self)
    __asm__("?PostLoginInitializeOnlineSystems@COnlineServicesLoginOperationProvider_Online@@UEBA?AW4SessionResult@@XZ");
int OnlinePostLogin(const void* self) {
    if (!Online())
        return OriginalOnlinePostLogin(self);
    void* rendezVous = At<void*>((void*)self, 0x40);
    return (*(int (***)(void*))rendezVous)[6](rendezVous);
}

// --- P0091: the library's facade is made without Ubisoft's web services, which it otherwise asks for the server's
// address and a ticket.
FC4_ORIGINAL(void, OriginalPrepareData,
             "?PrepareData@CRendezVousClientImpl@@MEAAXV?$CSmartPtr@VCLoginOperationParam@@@@PEAVFacade@ubiservices@@@Z",
             void* self, Counted<LoginOperationParam>* param, void* webServices);
void PrepareData(void* self, Counted<LoginOperationParam>* param, void* webServices)
    __asm__("?PrepareData@CRendezVousClientImpl@@MEAAXV?$CSmartPtr@VCLoginOperationParam@@@@PEAVFacade@ubiservices@@@Z");
void PrepareData(void* self, Counted<LoginOperationParam>* param, void* webServices) {
    OriginalPrepareData(self, param, Online() ? nullptr : webServices);
}

FC4_ORIGINAL(bool, OriginalLogin,
             "?Login@CRendezVousClientImpl@@UEAA_NV?$CSmartPtr@VCLoginOperationParam@@@@AEAVCServiceCallContext_RdV@@@Z",
             void* self, Counted<LoginOperationParam>* param, void* context);
bool Login(void* self, Counted<LoginOperationParam>* param, void* context)
    __asm__("?Login@CRendezVousClientImpl@@UEAA_NV?$CSmartPtr@VCLoginOperationParam@@@@AEAVCServiceCallContext_RdV@@@Z");
bool Login(void* self, Counted<LoginOperationParam>* param, void* context) {
    const OnlineSettings* online = Online();
    if (!online)
        return OriginalLogin(self, param, context);
    if (!param->object)
        return false;
    RdvString key, name, password, address, sandbox;
    MakeString(&key, online->access_key);
    SetSandboxAccessKey(&key);
    FreeString(&key);
    MakeString(&name, online->name);
    MakeString(&password, online->password);
    MakeString(&address, online->address);
    MakeString(&sandbox, "");
    bool started = FacadeDoLogin(At<void*>(self, 0x28), At<void*>(context, 0x18), &password, &sandbox, &address,
                                 online->port, &name);
    FreeString(&sandbox);
    FreeString(&address);
    FreeString(&password);
    // the smart pointer: its count is at +10, and its object with the deleting destructor at +8
    if (--At<int>(param->object, 0x10) == 0)
        (*(void (***)(void*))((char*)param->object + 8))[1]((char*)param->object + 8);
    return started;
}

// The one managed client that needs those web services from the start: it would send Ubisoft's friends list to the server.
FC4_ORIGINAL(void, OriginalPrepareServiceClients, "?PrepareServiceClients@CRendezVousClientImpl@@UEAAXK@Z", void* self,
             unsigned long systems);
void PrepareServiceClients(void* self, unsigned long systems)
    __asm__("?PrepareServiceClients@CRendezVousClientImpl@@UEAAXK@Z");
void PrepareServiceClients(void* self, unsigned long systems) {
    const unsigned long friendSync = 2;
    OriginalPrepareServiceClients(self, Online() ? systems & ~friendSync : systems);
}

// --- P0092: name and password instead of a ticket.
FC4_ORIGINAL(bool, OriginalJobDoLogin, "?DoLogin@JobBackEndServicesLogin@rdv@@MEAA_NXZ", void* self);
bool JobDoLogin(void* self) __asm__("?DoLogin@JobBackEndServicesLogin@rdv@@MEAA_NXZ");
bool JobDoLogin(void* self) {
    if (!Online())
        return OriginalJobDoLogin(self);
    return LoginRDV(GetSimpleAuthenticationClient(At<void*>(self, 0x88)), (char*)self + 0x90, At<void*>(self, 0x430),
                    &At<RdvString>(self, 0x2D8), &At<RdvString>(self, 0x2E8), (char*)self + 0x170,
                    At<RdvString*>(self, 0x2D0));
}
