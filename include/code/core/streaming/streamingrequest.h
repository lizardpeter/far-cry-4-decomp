// StreamingRequest and StreamingManager (partial): a file read in the background.
#pragma once
#include "code/core/strings/pathid.h"
#include "code/core/strings/stringid.h"

class StreamingRequest {
public:
    StreamingRequest(CPathID key, void (*callback)(const StreamingRequest&), CStringID typeID, void* memory,
                     uint64 memorySize);

    __forceinline void SetUserData(void* userData) { m_userData = userData; }
    __forceinline void* GetUserData() const { return m_userData; }
    __forceinline void* GetMemory() const { return m_memory; }
    __forceinline uint32 GetMemorySize() const { return m_memorySize; }
    __forceinline void SetPriority(unsigned char priority) { m_priority = priority; }
    __forceinline void DoNotFreeMemory() const { m_ownsMemory = false; }

private:
    StreamingRequest* m_next;
    const class CNomadArchive* m_archive;
    unsigned int m_fatItemSizeAndSeek[3];
    CStringID m_typeID;
    CPathID m_key;
    void (*m_callback)(const StreamingRequest&);
    void* m_userData;
    void* m_memory;
    unsigned int m_memorySize;
    unsigned char m_priority;
    bool m_cancelled;
    mutable bool m_ownsMemory;
    bool m_includeInBudget;

    friend struct StreamingRequestLayout;
};
struct StreamingRequestLayout {  // ours
    FC4_OFFSET(StreamingRequest, m_typeID, 0x1c);
    FC4_OFFSET(StreamingRequest, m_userData, 0x30);
    FC4_OFFSET(StreamingRequest, m_ownsMemory, 0x46);
};
FC4_SIZE(StreamingRequest, 0x48);

class StreamingManager {
public:
    __forceinline static StreamingManager& Instance() { return *m_pInstance; }
    const StreamingRequest* RequestStreaming(const StreamingRequest& request);

private:
    FC4_EXTERN_MEMBER StreamingManager* m_pInstance;
};
