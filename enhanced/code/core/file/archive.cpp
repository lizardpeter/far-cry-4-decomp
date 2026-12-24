// P0066. Reads from an archive don't wait for each other (B0066).
//
// The original holds the archive's lock for the whole disk read, because all share one file position. Windows does the same
// for a handle opened for synchronous use, even with an offset given. So each archive that is only read gets a second
// handle, for overlapped reads: these carry their own offset, and neither use nor change the position that the original's
// handle and CPhysicalFile remember. Whatever can't be done that way (an archive being written, in memory or part of
// another file, or an error) takes the original's way, which also reports errors.
#include "runtime/enhanced.h"
#include "code/core/file/archive.h"
#include "threads/exchangepool.h"

struct Overlapped {  // OVERLAPPED
    uint64 internal[2];
    uint32 offset, offsetHigh;
    void* event;
};
FC4_WINAPI int ReadFile(void* file, void* buffer, uint32 size, uint32* read, Overlapped* overlapped);
FC4_WINAPI int GetOverlappedResult(void* file, Overlapped* overlapped, uint32* read, int wait);
FC4_WINAPI void* ReOpenFile(void* file, uint32 access, uint32 share, uint32 flags);
FC4_WINAPI uint32 GetLastError();

FC4_ORIGINAL(uint32, OriginalRead, "?Read@CNomadArchive@@QEAAKPEAX_KK@Z", CNomadArchive* self, void* buffer, uint64 offset,
             uint32 size);
FC4_ORIGINAL(void, OriginalDestructor, "??1CNomadArchive@@QEAA@XZ", CNomadArchive* self);
extern "C" __declspec(dllimport) void* const PhysicalFileTable[] __asm__("??_7CPhysicalFile@@6B@");
extern "C" __declspec(dllimport) void* const NativeFileSystemTable[] __asm__("??_7CNativeFileSystem@@6B@");

namespace {
struct PhysicalFile {  // CPhysicalFile's layout. Its header would bring its functions along, which would replace the game's
    void* const* table;
    int handle;
    uint64 currentPos, size;
    void* const** fileSystem;
};
FC4_OFFSET(PhysicalFile, fileSystem, 0x20);

void* GetHandle(IFile* file) {
    PhysicalFile* physical = (PhysicalFile*)file;
    if (physical->table != PhysicalFileTable || *physical->fileSystem != NativeFileSystemTable)
        return nullptr;
    return (void*)(long long)physical->handle;
}

// Which handle belongs to which archive. An entry is written under the archive's own lock, handle first; it is read
// without one by threads that use the archive, and removed by the archive's destructor, when none may use it any more.
// So a reader that finds its archive finds that archive's handle. Other entries may change meanwhile; it only compares them.
struct Entry {
    void* volatile archive;
    void* volatile handle;
};
Entry s_entries[64];
void* const kNone = (void*)-1;  // INVALID_HANDLE_VALUE: this archive has to be read the original's way

Entry* Find(const void* archive) {
    for (Entry& entry : s_entries)
        if (entry.archive == archive)
            return &entry;
    return nullptr;
}

void Add(const void* archive, void* handle) {
    // Other archives may be adding theirs: a slot is claimed by a value that no reader looks for.
    for (Entry& entry : s_entries) {
        if (!entry.archive && !_InterlockedCompareExchangePointer(&entry.archive, kNone, nullptr)) {
            entry.handle = handle;
            _InterlockedExchangePointer(&entry.archive, (void*)archive);
            return;
        }
    }
    if (handle != kNone)
        CloseHandle(handle);  // full: read the original's way
}

ExchangePool<void, 16> s_events;  // for the reads in flight, one each

// False if it has to be done the original's way.
bool ReadAt(void* file, void* buffer, uint64 offset, uint32 size, uint32& read) {
    void* event = s_events.Take();
    if (!event && !(event = CreateEventA(nullptr, 1, 0, nullptr)))
        return false;
    Overlapped overlapped = {{0, 0}, (uint32)offset, (uint32)(offset >> 32), event};
    read = 0;
    // The event is in the structure, so another read's end isn't taken for this one's.
    bool done = ReadFile(file, buffer, size, nullptr, &overlapped) || GetLastError() == 997;  // ERROR_IO_PENDING
    done = done && GetOverlappedResult(file, &overlapped, &read, 1);
    if (!done && GetLastError() == 38) {  // ERROR_HANDLE_EOF, which the original's kind of read reports as 0 bytes
        read = 0;
        done = true;
    }
    if (!s_events.Give(event))
        CloseHandle(event);
    return done;
}
}  // namespace

uint32 CNomadArchive::Read(void* pBuffer, uint64 offset, uint32 numberOfBytesToRead) {
    if (!m_readOnly || offset == ~0ull)
        return OriginalRead(this, pBuffer, offset, numberOfBytesToRead);
    Entry* entry = Find(this);
    if (!entry) {
        m_criticalSection.Lock();
        if (!Find(this)) {
            void* file = m_datFile ? GetHandle(m_datFile) : nullptr;
            // GENERIC_READ; shared for reading and writing, as the original opens it; FILE_FLAG_OVERLAPPED
            Add(this, file ? ReOpenFile(file, 0x80000000, 3, 0x40000000) : kNone);
        }
        m_criticalSection.Unlock();
        entry = Find(this);
    }
    uint32 read;
    if (!entry || entry->handle == kNone || !ReadAt(entry->handle, pBuffer, offset, numberOfBytesToRead, read))
        return OriginalRead(this, pBuffer, offset, numberOfBytesToRead);
    return read;
}

// The archive's memory may be another's next, so its entry goes with it. Under the destructor's name, but a function: as a
// destructor it would destroy the members a second time.
extern "C" void DestroyArchive(CNomadArchive* self) __asm__("??1CNomadArchive@@QEAA@XZ");
void DestroyArchive(CNomadArchive* self) {
    if (Entry* entry = Find(self)) {
        void* handle = entry->handle;
        _InterlockedExchangePointer(&entry->archive, nullptr);
        if (handle != kNone)
            CloseHandle(handle);
    }
    OriginalDestructor(self);
}

FC4_ORIGINAL(void, OriginalRemoveSubFat, "?RemoveSubFat@CNomadArchive@@QEAAXAEBVCPathID@@@Z", CNomadArchive* self,
             const CPathID& subFatId);

// P0119 (B0064). 180007F60
// The original doesn't look whether there is such a part: then it removes what lies behind the last one.
void CNomadArchive::RemoveSubFat(const CPathID& subFatId) {
    m_subFatSection.Lock();
    bool found = false;
    for (const SSubFat* it = m_subFats.Begin(); it != m_subFats.End() && !found; ++it)
        found = it->m_id.m_value == subFatId.m_value;
    if (found)
        OriginalRemoveSubFat(this, subFatId);  // the lock can be taken again by its owner
    m_subFatSection.Unlock();
}
