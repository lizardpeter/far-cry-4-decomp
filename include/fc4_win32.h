// The Win32 functions used by src/, with plain types so that no Windows header is needed. Not part of the original source.
#pragma once
#include "fc4.h"

#define FC4_WINAPI extern "C" __declspec(dllimport)

constexpr uint32 kInfinite = 0xFFFFFFFF;     // INFINITE
constexpr uint32 kWaitTimeout = 0x102;       // WAIT_TIMEOUT
constexpr uint32 kMemCommit = 0x1000;        // MEM_COMMIT
constexpr uint32 kMemReserve = 0x2000;       // MEM_RESERVE
constexpr uint32 kMemDecommit = 0x4000;      // MEM_DECOMMIT
constexpr uint32 kPageReadWrite = 4;         // PAGE_READWRITE
constexpr uint32 kCreateSuspended = 4;       // CREATE_SUSPENDED

FC4_WINAPI void InitializeCriticalSection(void* section);
FC4_WINAPI int InitializeCriticalSectionAndSpinCount(void* section, uint32 spinCount);
FC4_WINAPI void DeleteCriticalSection(void* section);
FC4_WINAPI void EnterCriticalSection(void* section);
FC4_WINAPI void LeaveCriticalSection(void* section);
FC4_WINAPI int TryEnterCriticalSection(void* section);
FC4_WINAPI void* CreateEventA(void* attributes, int manualReset, int initialState, const char* name);
FC4_WINAPI int SetEvent(void* event);
FC4_WINAPI int ResetEvent(void* event);
FC4_WINAPI void* CreateSemaphoreA(void* attributes, long initialCount, long maximumCount, const char* name);
FC4_WINAPI int ReleaseSemaphore(void* semaphore, long count, long* previous);
FC4_WINAPI uint32 WaitForSingleObject(void* handle, uint32 milliseconds);
FC4_WINAPI uint32 WaitForMultipleObjects(uint32 count, void* const* handles, int waitAll, uint32 milliseconds);
FC4_WINAPI int CloseHandle(void* handle);
FC4_WINAPI uint32 GetCurrentThreadId();
FC4_WINAPI int SwitchToThread();
FC4_WINAPI void* GetCurrentProcess();
FC4_WINAPI int GetProcessAffinityMask(void* process, uint64* processMask, uint64* systemMask);
FC4_WINAPI uint64 SetThreadAffinityMask(void* thread, uint64 mask);
FC4_WINAPI int SetThreadPriority(void* thread, int priority);
FC4_WINAPI int SetThreadPriorityBoost(void* thread, int disableBoost);
FC4_WINAPI uint32 SuspendThread(void* thread);
FC4_WINAPI uint32 ResumeThread(void* thread);
FC4_WINAPI uint32 GetVersion();
FC4_WINAPI void RaiseException(uint32 code, uint32 flags, uint32 argumentCount, const uint64* arguments);
FC4_WINAPI void* VirtualAlloc(void* address, uint64 size, uint32 type, uint32 protect);
FC4_WINAPI int VirtualFree(void* address, uint64 size, uint32 type);

extern "C" long _InterlockedExchange(long volatile*, long);
extern "C" long _InterlockedExchangeAdd(long volatile*, long);
extern "C" long _InterlockedIncrement(long volatile*);
extern "C" long _InterlockedDecrement(long volatile*);
extern "C" long _InterlockedCompareExchange(long volatile*, long exchange, long comparand);
extern "C" void* _InterlockedExchangePointer(void* volatile*, void*);
#pragma intrinsic(_InterlockedExchange, _InterlockedExchangeAdd, _InterlockedIncrement, _InterlockedDecrement)
#pragma intrinsic(_InterlockedCompareExchange, _InterlockedExchangePointer)
