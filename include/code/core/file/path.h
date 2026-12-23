// CNomadPath: the engine's directories.
#pragma once
#include "code/core/containers/string.h"

class CNomadPath {
public:
    __forceinline const char* GetDataPath() const { return m_dataPath.m_container.CStr(); }
    const char* GetGenericDataPath() const;  // null on PC

    static __forceinline CNomadPath* GetInstance() { return ms_instance; }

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
    virtual ~CNomadPath();
    FC4_EXTERN_MEMBER CNomadPath* ms_instance;
};
FC4_SIZE(CNomadPath, 0x78);
