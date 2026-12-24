// CEntitySystemUpdater: the objects of one class that are updated in one step at one level of the hierarchy, and the
// passes that go over them. See docs/entities.md.
#pragma once
#include "code/core/basic/dynamictype.h"
#include "code/core/containers/vectormap.h"
#include "code/core/mem/dunianew.h"
#include "code/engine/entity/entityupdatemanager.h"

namespace Gear {
template <class T> class LockFreeNodeDispenser;
template <class T, class Dispenser> class LockFreeQueue {  // partial
public:
    void Add(T const& value);

private:
    alignas(16) void* m_words[6];
};
}  // namespace Gear

class CEntitySystemUpdater;
class CStepEntityUpdater;

enum MTMode {  // the batches, and the objects of a batch: one after the other or at once
    Batch_ST_Inst_ST = 1,
    Batch_MT_Inst_ST = 2,
    Batch_ST_Inst_MT = 4,
    Batch_MT_Inst_MT = 8,
};

class CEntityUpdaterPassBase : public CDynamicType {
public:
    static const SHierarchyInfo* GetClassHierarchyInfo();
    const SHierarchyInfo* GetHierarchyInfo() const override;
    virtual void Update() = 0;

    MTMode m_mode;  // our names
    uint32 m_priority;  // passes of a lower one are done before those of a higher one start
    CEntitySystemUpdater* m_updater;
};

class CEntityUpdaterPass : public CEntityUpdaterPassBase {
public:
    static const SHierarchyInfo* GetClassHierarchyInfo();
    const SHierarchyInfo* GetHierarchyInfo() const override;
    void Update() override;

    UpdateMethod m_method;  // our name
};
FC4_SIZE(CEntityUpdaterPass, 0x20);

// Runs all passes of a step at a level. The game's is CLonerTaskEntityUpdateTraverseAll.
class CEntityUpdateTraverseAll {
public:
    virtual ~CEntityUpdateTraverseAll();
    virtual void Schedule() = 0;
    virtual bool IsUpdating() const = 0;  // our name: passes can't be added now
    virtual void OnObjectRegistered(CEntitySystemUpdater* updater);  // our names
    virtual void OnObjectUnregistered(CEntitySystemUpdater* updater);
    virtual void OnCompletion();  // the next level, or the end of the step

    __forceinline void RegisterUpdatePass(CEntityUpdaterPassBase* pass) {
        if (IsUpdating())
            PostponeRegister(pass);
        else
            RegisterUpdatePassPrivate(pass);
    }

private:
    virtual void RegisterUpdatePassPrivate(CEntityUpdaterPassBase* pass) = 0;
    virtual void UnregisterUpdatePassPrivate(CEntityUpdaterPassBase* pass) = 0;
    void PostponeRegister(CEntityUpdaterPassBase* pass);
};

class CEntitySystemUpdater {
public:
    CEntitySystemUpdater(EEntityUpdateStep step, unsigned long level, CStringID type, CEntityUpdateTraverseAll* traverseAll);
    ~CEntitySystemUpdater();

    // While an update runs it is put off until the step is done, unless `now` is set. False if nothing changed.
    bool RegisterObject(void* object, bool now);
    bool UnregisterObject(void* object, bool now);
    void OnCompletion();  // does what was put off

    void Update(UpdateMethod method);  // for all objects
    void AddUpdatePass(CEntityUpdaterPassBase* pass);
    void AddUpdatePass(UpdateMethod method, MTMode mode, unsigned long priority);

    static __forceinline void SetDeltaTime(float deltaTime) { ms_deltaTime = deltaTime; }
    __forceinline CEntityUpdaterPassBase* GetFirstPass() const { return m_passes[0]; }

private:
    FC4_EXTERN_MEMBER float ms_deltaTime;

    __forceinline int FindIndex(void* object) const;  // ~ its place when it isn't there (our name)
    __forceinline void RegisterForCompletion();       // our name

    CEntityUpdateTraverseAll* m_traverseAll;  // our names
    ndVector<void*> m_objects;                // sorted by address: this is the order they are updated in
    CStringID m_type;
    volatile long m_isWaitingForCompletion;
    EEntityUpdateStep m_step;
    uint32 m_level;
    Gear::LockFreeQueue<void*, Gear::LockFreeNodeDispenser<void*>> m_postponed;  // bit 0 set: to register
    ndVector<CEntityUpdaterPassBase*> m_passes;

    static __forceinline void CheckLayout() {
        FC4_OFFSET(CEntitySystemUpdater, m_isWaitingForCompletion, 0x1C);
        FC4_OFFSET(CEntitySystemUpdater, m_postponed, 0x30);
        FC4_OFFSET(CEntitySystemUpdater, m_passes, 0x60);
    }
};
FC4_SIZE(CEntitySystemUpdater, 0x70);
