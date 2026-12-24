// The Win32 file functions used by src/, declared as fc4_win32.h does. Not part of the original source.
#pragma once
#include "fc4_win32.h"

struct FILETIME {
    uint32 dwLowDateTime;
    uint32 dwHighDateTime;
};
struct SYSTEMTIME {
    unsigned short wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds;
};
struct WIN32_FILE_ATTRIBUTE_DATA {
    uint32 dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    uint32 nFileSizeHigh;
    uint32 nFileSizeLow;
};
struct BY_HANDLE_FILE_INFORMATION {
    uint32 dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    uint32 dwVolumeSerialNumber;
    uint32 nFileSizeHigh;
    uint32 nFileSizeLow;
    uint32 nNumberOfLinks;
    uint32 nFileIndexHigh;
    uint32 nFileIndexLow;
};
struct WIN32_FIND_DATAW {
    uint32 dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    uint32 nFileSizeHigh;
    uint32 nFileSizeLow;
    uint32 dwReserved0;
    uint32 dwReserved1;
    unsigned short cFileName[260];
    unsigned short cAlternateFileName[14];
};
FC4_OFFSET(WIN32_FIND_DATAW, cFileName, 0x2C);

constexpr long long kInvalidHandle = -1;             // INVALID_HANDLE_VALUE
constexpr uint32 kInvalidFileAttributes = 0xFFFFFFFF;  // INVALID_FILE_ATTRIBUTES
constexpr uint32 kFileReadData = 0x1;                // FILE_READ_DATA and the other access rights
constexpr uint32 kFileWriteData = 0x2;
constexpr uint32 kFileAppendData = 0x4;
constexpr uint32 kFileReadAttributes = 0x80;
constexpr uint32 kFileWriteAttributes = 0x100;
constexpr uint32 kGenericRead = 0x80000000;
constexpr uint32 kFileShareRead = 1, kFileShareWrite = 2;
constexpr uint32 kCreateAlways = 2, kOpenExisting = 3, kOpenAlways = 4;
constexpr uint32 kFileAttributeReadOnly = 0x1;
constexpr uint32 kFileAttributeDirectory = 0x10;
constexpr uint32 kFileAttributeNormal = 0x80;
constexpr uint32 kFileFlagSequentialScan = 0x08000000;
constexpr uint32 kFileFlagNoBuffering = 0x20000000;
constexpr uint32 kErrorAlreadyExists = 0xB7;
constexpr uint32 kFormatMessageIgnoreInserts = 0x200, kFormatMessageFromSystem = 0x1000;
constexpr int kCsidlPersonal = 5, kCsidlLocalAppData = 0x1C;

FC4_WINAPI uint32 GetLastError();
FC4_WINAPI void SetLastError(uint32 error);
FC4_WINAPI uint32 FormatMessageA(uint32 flags, const void* source, uint32 message, uint32 language, char* buffer,
                                 uint32 size, char** arguments);
FC4_WINAPI void* CreateFileA(const char* name, uint32 access, uint32 share, void* security, uint32 creation,
                             uint32 flags, void* templateFile);
FC4_WINAPI int ReadFile(void* file, void* buffer, uint32 size, uint32* read, void* overlapped);
FC4_WINAPI int WriteFile(void* file, const void* buffer, uint32 size, uint32* written, void* overlapped);
FC4_WINAPI int SetFilePointerEx(void* file, long long distance, long long* position, uint32 method);
FC4_WINAPI int SetEndOfFile(void* file);
FC4_WINAPI int FlushFileBuffers(void* file);
FC4_WINAPI int GetFileSizeEx(void* file, long long* size);
FC4_WINAPI int GetFileTime(void* file, FILETIME* creation, FILETIME* access, FILETIME* write);
FC4_WINAPI int SetFileTime(void* file, const FILETIME* creation, const FILETIME* access, const FILETIME* write);
FC4_WINAPI int GetFileInformationByHandle(void* file, BY_HANDLE_FILE_INFORMATION* info);
FC4_WINAPI int GetFileAttributesExA(const char* name, int level, WIN32_FILE_ATTRIBUTE_DATA* info);
FC4_WINAPI uint32 GetFileAttributesA(const char* name);
FC4_WINAPI int SetFileAttributesA(const char* name, uint32 attributes);
FC4_WINAPI int FileTimeToLocalFileTime(const FILETIME* time, FILETIME* local);
FC4_WINAPI int FileTimeToSystemTime(const FILETIME* time, SYSTEMTIME* system);
FC4_WINAPI int CopyFileA(const char* from, const char* to, int failIfExists);
FC4_WINAPI int MoveFileA(const char* from, const char* to);
FC4_WINAPI int DeleteFileA(const char* name);
FC4_WINAPI int DeleteFileW(const unsigned short* name);
FC4_WINAPI int CreateDirectoryA(const char* name, void* security);
FC4_WINAPI int RemoveDirectoryW(const unsigned short* name);
FC4_WINAPI void* FindFirstFileW(const unsigned short* pattern, WIN32_FIND_DATAW* data);
FC4_WINAPI int FindNextFileW(void* find, WIN32_FIND_DATAW* data);
FC4_WINAPI int FindClose(void* find);
FC4_WINAPI void* GetModuleHandleW(const unsigned short* name);
FC4_WINAPI uint32 GetModuleFileNameW(void* module, unsigned short* name, uint32 size);
FC4_WINAPI uint32 GetPrivateProfileStringA(const char* section, const char* key, const char* defaultValue, char* out,
                                           uint32 size, const char* file);
FC4_WINAPI int PathCanonicalizeW(unsigned short* out, const unsigned short* path);
FC4_WINAPI long SHGetFolderPathW(void* window, int folder, void* token, uint32 flags, unsigned short* path);
