// CNomadArchiveManager: which archives the game opens, and the one in each place.
#pragma once
#include "code/core/containers/vector.h"
#include "code/core/file/archive.h"
#include "code/core/languages.h"

class CNomadArchiveManager {
public:
    DUNIA_NEW

    enum eArchiveType {
        eArchiveTypeDevPatch,
        eArchiveTypeLocDevPatch,
        eArchiveTypeSoundLocDevPatch,
        eArchiveTypePatch,
        eArchiveTypeLocPatch,
        eArchiveTypeSoundLocPatch,
        eArchiveTypeShaders,
        eArchiveTypeCommon,
        eArchiveTypeSound,
        eArchiveTypeSoundLoc,
        eArchiveTypeLevels,
        eArchiveTypeLevelsLoc,
        eArchiveTypeLevelsVistas,
        eArchiveTypeLevelsBackgroundVistas,
        eArchiveTypeLevelsHd,
        eArchiveTypeInGameEditor,
        eArchiveTypeInGameEditorPatch,
        eArchiveTypeInGameEditorMap,
        eArchiveTypeShadersObj,
        eArchiveTypeStartup,
        eArchiveTypePs3ScriptSdat,
        eArchiveTypeMapUIResDevPatch,
        eArchiveTypeDLC0,  // and 39 more
        eArchiveTypeDLCLast = eArchiveTypeDLC0 + 40,
        eArchiveTypeLast = eArchiveTypeDLCLast,
    };
    enum eArchiveFlags {
        eAFNone = 0,
        eAFStreamed = 0x01,
        eAFAutoload = 0x02,  // opened by InitArchives
        eAFRequired = 0x04,
        eAFCached = 0x08,
        eAFPreload = 0x10,
        eAFResolve = 0x20,  // files are looked for in it
        eAFFormatSdat = 0x40,
        eAFCloned = 0x80,
    };

    CNomadArchiveManager();
    virtual ~CNomadArchiveManager();
    virtual void InitArchiveCache(ELanguages::Enum) {}
    virtual void CopyArchivesToCache() {}
    virtual void DvdLayerSwitch(int) {}
    virtual bool ShouldSwitchLayer(int) const { return false; }
    virtual bool ShouldSwitchArchive(eArchiveType, int, int*) const { return false; }
    virtual bool ShouldSwitchArchive(eArchiveType, int) const { return false; }
    virtual bool IsArchiveCloned(eArchiveType) const { return false; }
    virtual bool IsInstalledOnHardDrive() const { return true; }
    virtual bool MakeAbsolutePathFromContent(const char*, char*) const { return false; }

    static __forceinline CNomadArchiveManager* GetInstance() { return ms_instance; }

    void InitArchives(ELanguages::Enum language);
    // A null name: the archive's own.
    CNomadArchive* ArchiveOpen(eArchiveType type, const char* fileName, ELanguages::Enum language, int openAccess,
                               bool addToResolveList, int priority);
    void ArchiveClose(eArchiveType type);
    void ArchiveAdd(eArchiveType type, CNomadArchive* archive);
    eArchiveType GetFreeDLCSlot(bool sdatFormat);  // eArchiveTypeDLCLast when there is none
    bool GetCurrentLanguage(ELanguages::Enum& currentMountedLanguage) const;  // the speech's
    static void MakeClonedFileName(int layer, char* localFilename);

    __forceinline CNomadArchive* GetArchive(eArchiveType type) const { return m_archiveInfos[type].m_archive; }
    __forceinline bool IsArchiveAutoload(eArchiveType type) const {
        return (m_archiveInfos[type].m_flags & eAFAutoload) != 0;
    }
    __forceinline bool IsArchiveAddedToResolveList(eArchiveType type) const {
        return (m_archiveInfos[type].m_flags & eAFResolve) != 0;
    }

private:
    struct ArchiveInfo {
        char m_fileName[120];
        CNomadArchive* m_archive;
        eArchiveFlags m_flags;
        int m_priority;
        int m_currentLayer;
        int m_shouldUseLayer;

        __forceinline void Set(const char* fileName, int flags, int priority);
    };

    __forceinline bool FileExists(const char* fileName) const;

    ndVector<ndString> m_levelArchives;
    ArchiveInfo m_archiveInfos[eArchiveTypeLast];
    bool m_reopeningForSwitch;

public:
    FC4_EXTERN_MEMBER CNomadArchiveManager* ms_instance;
};
FC4_SIZE(CNomadArchiveManager, 0x2300);

// Replaces %lang% by the language's name. False when there is none, or no language.
bool MakeLanguageFileName(ELanguages::Enum language, char* localFilename);
