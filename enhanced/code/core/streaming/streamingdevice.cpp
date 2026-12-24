// P0068. A request wakes the streaming thread, which looked for one only every 2 to 15 ms (B0094).
#include "runtime/enhanced.h"
#include "code/core/streaming/streamingdevice.h"
#include "external/gear/system/system.h"
#include "fc4_win32.h"

FC4_ORIGINAL(void, OriginalQueueRequest, "?QueueRequest@StreamingDevice@@QEAAXPEAVStreamingRequest@@@Z", StreamingDevice* self,
             StreamingRequest* request);

extern "C" __declspec(dllimport) volatile bool QuitRequested __asm__("?m_quitRequest@CThread@Nomad@@0_NC");
static void* volatile s_requested;  // an event that resets itself. The game has one StreamingDevice

// Set after the request is in its queue, so the thread that wakes finds it. A request made before Run has made the event
// isn't lost either: both sides go through the queues' lock after their write (the request, the event) and before their
// read (the event, the queues), so at least one of them sees the other's.
void StreamingDevice::QueueRequest(StreamingRequest* request) {
    OriginalQueueRequest(this, request);
    if (void* event = s_requested)
        SetEvent(event);
}

// As the original, but with nothing queued it waits here, not in UpdateStreamingThread's Sleep(2). Sound streams have no
// signal: they are still looked at every 2 ms.
void StreamingDevice::Run() {
    void* event = CreateEventA(nullptr, 0, 0, nullptr);
    s_requested = event;
    do {
        if (QuitRequested)
            Gear::System::Sleep(0x7FFFFFFF);
        m_StreamingRequestsMutex.Lock();
        bool idle = !m_StreamingRequests[0].Size() && !m_StreamingRequests[1].Size() && !m_StreamingRequests[2].Size() &&
                    !m_activeStreamingRequests.Size();
        m_StreamingRequestsMutex.Unlock();
        if (!idle)
            UpdateStreamingThread();
        else if (event)
            WaitForSingleObject(event, 2);
        else
            Gear::System::Sleep(2);
        UpdateAudioStreams();
    } while (!ShouldQuit());
    s_requested = nullptr;  // the handle stays open: a request being queued now may still set it
}
