#include "code/core/basic/callback.h"
#include "code/core/mem/dunianew.h"
#include "code/core/thread/thread.h"
#include "external/gear/shears/task.h"
#include "external/gear/system/system.h"

// A bounded lock-free queue whose slots carry the ticket they wait for. The rest of it is in the original.
namespace Gear {
template <class T, int Bits, long long InvalidTicket> class LockFreeFixedSizeQueue {
public:
    __forceinline LockFreeFixedSizeQueue() : m_read(0), m_write(0) {
        for (Value& value : m_buffer) {
            value.m_ticket = InvalidTicket;
            value.m_value = nullptr;
        }
    }
    bool PushBack(T value);  // false when it is full
    bool PopFront(T& value);

private:
    struct alignas(16) Value {
        long long m_ticket;
        T m_value;
    };
    uint32 m_read;
    uint32 m_write;
    Value m_buffer[1 << Bits];
};
}  // namespace Gear

using namespace Gear::Shears;

class NomadLonerTask : public LonerTask {
public:
    static NomadLonerTask* New(CSimpleCallback<void()> callback, Nomad::TaskType type);
    void SetAutoDelete();  // goes back to the spare ones when it is done

protected:
    void DeleteCB(LonerTask* task);
};

namespace Private {
struct NomadPrivateLonerTask : NomadLonerTask {
    DUNIA_NEW

    NomadPrivateLonerTask(CSimpleCallback<void()> callback, Nomad::TaskType type);
    void Setup(CSimpleCallback<void()> callback, Nomad::TaskType type);
    void DoExecute();

    CSimpleCallback<void()> m_callback;
};
FC4_SIZE(NomadPrivateLonerTask, 0x50);
struct NomadPrivateBatchLonerTask;

template <class T> using Spares = Gear::LockFreeFixedSizeQueue<T*, 8, 0xFFFFFFFF>;
FC4_EXTERN Spares<NomadPrivateLonerTask>* g_PrivateLonerDispenser;
FC4_EXTERN Spares<NomadPrivateBatchLonerTask>* g_PrivateBatchLonerDispenser;
}  // namespace Private

// The original's NomadBaseTaskProvider holds one of these for each task type.
class NomadWorkload : public BaseTask {
    void* unk_20[3];  // which function of the task it calls
};
FC4_SIZE(NomadWorkload, 0x38);

namespace Private {
struct NomadBaseTaskProvider {
    virtual ~NomadBaseTaskProvider();
    __forceinline static BaseTask* Get(Nomad::TaskType type) { return &ms_instance->m_workloads[type]; }  // our name

    NomadWorkload m_workloads[Nomad::TaskType_Count];

protected:
    FC4_EXTERN_MEMBER NomadBaseTaskProvider* ms_instance;
};
FC4_SIZE(NomadBaseTaskProvider, 0x200);

// 180065EE0  code/core/thread/shearsexec.cpp:71
NomadPrivateLonerTask::NomadPrivateLonerTask(CSimpleCallback<void()> callback, Nomad::TaskType type) : m_callback(callback) {
    m_data = this;
    m_baseTask = NomadBaseTaskProvider::Get(type);
}

// 180065F70  code/core/thread/shearsexec.cpp:90
void NomadPrivateLonerTask::Setup(CSimpleCallback<void()> callback, Nomad::TaskType type) {
    m_callback = callback;
    m_baseTask = NomadBaseTaskProvider::Get(type);
}

// 180062830  code/core/thread/shearsexec.cpp:108
void NomadPrivateLonerTask::DoExecute() { m_callback.Call(); }
}  // namespace Private

// 1800661F0  code/core/thread/shearsexec.cpp:219
__declspec(noinline) NomadLonerTask* NomadLonerTask::New(CSimpleCallback<void()> callback, Nomad::TaskType type) {
    Private::NomadPrivateLonerTask* task;
    if (Private::g_PrivateLonerDispenser->PopFront(task))
        task->Setup(callback, type);
    else
        task = new (CMemMng::NMalloc(sizeof(Private::NomadPrivateLonerTask), 0)) Private::NomadPrivateLonerTask(callback, type);
    return task;
}

// 180065E00  code/core/thread/shearsexec.h:86
void NomadLonerTask::DeleteCB(LonerTask* /*task*/) {
    bool kept = m_data == this ? Private::g_PrivateLonerDispenser->PushBack((Private::NomadPrivateLonerTask*)this)
                               : Private::g_PrivateBatchLonerDispenser->PushBack((Private::NomadPrivateBatchLonerTask*)this);
    if (!kept)
        delete this;
}

// 18004C5E0  code/core/thread/shearsexec.cpp:305
__declspec(noinline) void ShearsSafeSchedule(LTSync& sync, LonerTask* task) {
    while (sync.GetRemainingTaskCount() >= 0x7FFF)  // the most a group counts
        Gear::System::YieldCPU();
    sync.Schedule(task);
}

// 1803CA1B0  code/core/thread/shearsexec.h:113
void ShearsExec(LTSync& sync, CSimpleCallback<void()> callback, Nomad::TaskType type) {
    NomadLonerTask* task = NomadLonerTask::New(callback, type);
    task->SetAutoDelete();
    ShearsSafeSchedule(sync, task);
}
