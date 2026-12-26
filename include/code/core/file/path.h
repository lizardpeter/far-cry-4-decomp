// CNomadPath: the engine's directories.
#pragma once
#include "code/core/containers/string.h"
#include "code/core/mem/dunianew.h"

class CNomadPath {
public:
    DUNIA_NEW

    __forceinline const char* GetDataPath() const { return m_dataPath.m_container.CStr(); }
    const char* GetGenericDataPath() const;  // null on PC

    __forceinline const char* GetMainPath() const { return m_mainPath.m_container.CStr(); }
    __forceinline const char* GetOutputPath() const { return m_outputPath.m_container.CStr(); }
    __forceinline const char* GetPersonalPath() const { return m_personalPath.m_container.CStr(); }
    __forceinline const char* GetPersonalApplicationDataPath() const {
        return m_personalApplicationDataPath.m_container.CStr();
    }
    void SetGenericDataPath(const char* path);
    void SetPersonalPathGameSuffix(const char* suffix);  // the folder below the user's own
    void ResetWithPath(const char* mainPath);

    static __forceinline CNomadPath* GetInstance() { return ms_instance; }
    static void DetermineExePath(char* path);
    static bool RemoveFileSpec(char* path);  // leaves the last slash; false when there is none
    static void ExtractUserPaths(ndString& path);  // %APPDATA% or %MYDOCS%, the first one only
    static void ComputeMainPathFromExePath(const ndString& exe, ndString& main);

    ndString m_exePath;
    ndString m_mainPath;
    ndString m_dataPath;  // data_win32
    ndString m_genericDataPath;
    ndString m_outputPath;
    ndString m_levelPath;
    ndString m_personalPath;
    ndString m_personalPathRoot;
    ndString m_personalApplicationDataPath;
    ndString m_personalApplicationDataPathRoot;
    ndString m_generatedDataDirPath;
    ndString m_generatedDataSubDir;
    ndString m_genericGeneratedDataDirPath;
    ndString m_gameDataCachePath;

protected:
    CNomadPath();
    virtual ~CNomadPath();
    FC4_EXTERN_MEMBER CNomadPath* ms_instance;

private:
    void ResetWithPath_Native(const char* mainPath);

    FC4_EXTERN_MEMBER ndWString ms_alternateModulePath;
    FC4_EXTERN_MEMBER ndString ms_localDir;
};
FC4_SIZE(CNomadPath, 0x78);
