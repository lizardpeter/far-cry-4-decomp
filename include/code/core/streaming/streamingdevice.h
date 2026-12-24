// StreamingDevice: the thread that reads resources from the archives, in order of priority. The rest of the engine asks
// through StreamingManager.
#pragma once
#include "code/core/file/archive.h"
#include "code/core/thread/critsection.h"
#include "code/core/thread/event.h"
#include "code/core/thread/thread.h"
#include "fc4_ptrvector.h"

class AsynchStream;

class StreamingRequest {
public:
    __forceinline unsigned char GetPriority() const { return m_priority; }

private:
    friend struct StreamingRequestOffsets;
    StreamingRequest* m_next;
    const CNomadArchive* m_archive;
    CNomadArchive::CFatItemSizeAndSeek m_fatItemSizeAndSeek;
    unsigned char unk_1C[0x1C];
    void* m_memory;
    uint32 m_memorySize;
    unsigned char m_priority;  // the queue it goes in: 0 first
    bool m_cancelled;
    bool m_ownsMemory;
    bool m_includeInBudget;
};
struct StreamingRequestOffsets {
    FC4_OFFSET(StreamingRequest, m_memory, 0x38);
    FC4_OFFSET(StreamingRequest, m_priority, 0x44);
};

class StreamingDevice : public Nomad::CThread {
public:
    void QueueRequest(StreamingRequest* request);
    void Run() override;

private:
    void UpdateStreamingThread();
    void UpdateAudioStreams();
    __forceinline bool ShouldQuit() { return m_quitEvent.TryWait(); }

    friend struct StreamingDeviceOffsets;
    FC4PtrVector<AsynchStream> m_streams;
    FC4PtrVector<AsynchStream> m_localTempStreams;
    Nomad::CEvent m_quitEvent;
    CCritSection m_streamLock;
    CCritSection m_StreamingRequestsMutex;
    FC4PtrVector<StreamingRequest> m_StreamingRequests[3];
    FC4PtrVector<StreamingRequest> m_activeStreamingRequests;  // taken from the first two queues, sorted
    long long m_audioQoSTimer;
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
struct StreamingDeviceOffsets {
    FC4_OFFSET(StreamingDevice, m_quitEvent, 0x138);
    FC4_OFFSET(StreamingDevice, m_StreamingRequestsMutex, 0x170);
    FC4_OFFSET(StreamingDevice, m_audioQoSTimer, 0x1E0);
};
#pragma clang diagnostic pop
