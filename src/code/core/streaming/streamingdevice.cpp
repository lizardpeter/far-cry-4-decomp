#include "code/core/streaming/streamingdevice.h"
#include "external/gear/system/system.h"

// 1800790D0  code/core/streaming/streamingdevice.cpp:104
void StreamingDevice::Run() {
    do {
        if (IsQuitRequested())
            Gear::System::Sleep(0x7FFFFFFF);
        UpdateStreamingThread();
        UpdateAudioStreams();
    } while (!ShouldQuit());
}

// 18006A4F0  code/core/streaming/streamingdevice.cpp:230
void StreamingDevice::QueueRequest(StreamingRequest* request) {
    unsigned char priority = request->GetPriority();
    m_StreamingRequestsMutex.Lock();
    m_StreamingRequests[priority].Append(request);
    m_StreamingRequestsMutex.Unlock();
}
