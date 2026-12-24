// IEntitySystemSink: hears of every entity's life. What a sink doesn't override isn't called at all.
#pragma once
#include "code/engineservices/entity/entityproxy.h"

class CEntity;

struct IEntitySystemSink {
    enum SinkFlag {  // 1 << the function's place; our names
        eSink_Spawn = 1,
        eSink_ChangeId = 2,
        eSink_Remove = 4,
        eSink_Initialize = 8,
        eSink_Finalize = 0x10,
        eSink_Ready = 0x20,
        eSink_Unload = 0x40,
    };

    SinkFlag ComputeFlag();  // which functions its vtable has replaced

    virtual ~IEntitySystemSink();
    virtual void OnSpawn(const TEntityHandle<CEntity>& entity);
    virtual void OnChangeId(EntityId oldId, EntityId newId);
    virtual void OnRemove(const TEntityHandle<CBaseEntity>& entity);
    virtual void OnInitialize(const TEntityHandle<CEntity>& entity);
    virtual void OnFinalize(const TEntityHandle<CEntity>& entity);
    virtual void OnReady(const TEntityHandle<CEntity>& entity);
    virtual void OnUnload(const TEntityHandle<CEntity>& entity);
    virtual int GetPriority() const;  // lower ones are called first
};
