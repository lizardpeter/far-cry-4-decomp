#include "runtime/enhanced.h"

struct CEntityProxy {
    void* unknown;
    int references;
    void* entity;
};
class CPostFxManager;
class CNoCaseStringID;
extern "C" __declspec(dllimport) void DeleteProxy(CEntityProxy* self) __asm__("?Delete@CEntityProxy@@AEAAXXZ");

FC4_ORIGINAL(void, OriginalStopFX, "?StopFX@CPostFxManager@@QEAAXV?$TEntityHandle@VCEntity@@@@AEBVCNoCaseStringID@@K@Z", CPostFxManager* self,
             CEntityProxy** entity, const CNoCaseStringID* effect, unsigned long track);

// P0175 (B0262). 180C4BFF0
// Pawns, weapons and gadgets stop their effects when they go, and the crash shows that some do so without a manager. The effects are the
// manager's, so there is nothing left to stop. The handle is the callee's to release.
void StopFX(CPostFxManager* self, CEntityProxy** entity, const CNoCaseStringID* effect, unsigned long track)
    __asm__("?StopFX@CPostFxManager@@QEAAXV?$TEntityHandle@VCEntity@@@@AEBVCNoCaseStringID@@K@Z");
void StopFX(CPostFxManager* self, CEntityProxy** entity, const CNoCaseStringID* effect, unsigned long track) {
    if (self)
        return OriginalStopFX(self, entity, effect, track);
    if (--(*entity)->references == 0)
        DeleteProxy(*entity);
}
