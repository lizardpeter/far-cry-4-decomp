// A lock that needs no set-up and no memory: Windows' slim reader/writer lock, taken for writing.
#pragma once
struct SRWLOCK {
    void* p;
};
extern "C" {
__declspec(dllimport) void AcquireSRWLockExclusive(SRWLOCK*);
__declspec(dllimport) void ReleaseSRWLockExclusive(SRWLOCK*);
}
class Lock {
public:
    explicit Lock(SRWLOCK& lock) : m_lock(lock) { AcquireSRWLockExclusive(&m_lock); }
    ~Lock() { ReleaseSRWLockExclusive(&m_lock); }

private:
    SRWLOCK& m_lock;
};
