#include "code/core/file/archivemanager.h"
#include "code/core/containers/stringutils.h"
#include "code/core/file/file.h"
#include "code/core/file/filemanager.h"
#include "code/core/file/path.h"

FC4_CRT char* strncpy(char* to, const char* from, uint64 count);

void CNomadArchiveManager::ArchiveInfo::Set(const char* fileName, int flags, int priority) {
    strncpy(m_fileName, fileName, sizeof(m_fileName) - 1);
    m_flags = (eArchiveFlags)flags;
    m_priority = priority;
    m_currentLayer = 0;
    m_shouldUseLayer = 0;
}

// 180013310  code/core/file/archivemanager.cpp:30
CNomadArchiveManager::CNomadArchiveManager() : m_reopeningForSwitch(false) {
    memset(m_archiveInfos, 0, sizeof(m_archiveInfos));
    const int plain = eAFResolve | eAFCached;  // our name
    m_archiveInfos[eArchiveTypePatch].Set("patch.dat", plain | eAFStreamed | eAFAutoload, 1);
    m_archiveInfos[eArchiveTypeLocPatch].Set("patch_%lang%.dat", plain | eAFStreamed, 1);
    m_archiveInfos[eArchiveTypeSoundLocPatch].Set("patch_sound_%lang%.dat", plain, 1);
    m_archiveInfos[eArchiveTypeCommon].Set(
        "common.dat", plain | eAFStreamed | eAFAutoload | eAFRequired | eAFPreload | eAFCloned, 5000);
    m_archiveInfos[eArchiveTypeSound].Set("sound.dat", plain | eAFAutoload | eAFRequired | eAFCloned, 5000);
    m_archiveInfos[eArchiveTypeSoundLoc].Set("sound_%lang%.dat", plain | eAFRequired | eAFCloned, 5000);
    m_archiveInfos[eArchiveTypeLevels].Set("", plain | eAFStreamed | eAFRequired, 5000);
    m_archiveInfos[eArchiveTypeLevelsLoc].Set("", plain | eAFStreamed | eAFRequired, 5000);
    m_archiveInfos[eArchiveTypeLevelsVistas].Set("", plain | eAFStreamed, 5000);
    m_archiveInfos[eArchiveTypeLevelsBackgroundVistas].Set("", plain | eAFStreamed, 5000);
    m_archiveInfos[eArchiveTypeLevelsHd].Set("", plain | eAFStreamed, 4999);
    m_archiveInfos[eArchiveTypeInGameEditor].Set("ige.dat", plain | eAFStreamed, 5000);
    m_archiveInfos[eArchiveTypeInGameEditorPatch].Set("igepatch.dat", plain | eAFStreamed, 5000);
    m_archiveInfos[eArchiveTypeInGameEditorMap].Set("", eAFResolve | eAFRequired, 5000);
    m_archiveInfos[eArchiveTypeShadersObj].Set("shadersobj.dat", plain | eAFAutoload | eAFRequired | eAFCloned, 5000);
    for (int i = eArchiveTypeDLC0; i < eArchiveTypeDLCLast; i++)
        m_archiveInfos[i].Set("", eAFNone, 5000);
    m_levelArchives.PushBack("worlds/fcc_main/fcc_main.dat");
    m_levelArchives.PushBack("worlds/fcc_main/fcc_main_%lang%.dat");
    m_levelArchives.PushBack("worlds/fcc_main/fcc_main_vistas.dat");
    m_levelArchives.PushBack("worlds/multicommon/multicommon.dat");
    m_levelArchives.PushBack("worlds/multicommon/multicommon_%lang%.dat");
    m_levelArchives.PushBack("worlds/multicommon/multicommon_vistas.dat");
}

// 18000EED0  code/core/file/archivemanager.cpp:162
CNomadArchiveManager::~CNomadArchiveManager() {
    for (int i = 0; i < eArchiveTypeLast; i++)
        ArchiveClose((eArchiveType)i);
}

// 180019A20  code/core/file/archivemanager.cpp:176
void CNomadArchiveManager::InitArchives(ELanguages::Enum language) {
    for (int i = 0; i < eArchiveTypeLast; i++) {
        eArchiveType type = (eArchiveType)i;
        if (GetInstance()->IsArchiveAutoload(type))
            ArchiveOpen(type, nullptr, language, IFileSystem::EOpenAccess_Read, IsArchiveAddedToResolveList(type),
                        m_archiveInfos[type].m_priority);
    }
}

// 1800027E0  code/core/file/archivemanager.cpp:218
bool MakeLanguageFileName(ELanguages::Enum language, char* localFilename) {
    if (language == ELanguages::Unknown)
        return false;
    char* tag = const_cast<char*>(strstr(localFilename, "%lang%"));
    if (!tag)
        return false;
    char result[260];
    uint64 length = 0;
    for (const char* p = localFilename; p != tag; p++)
        result[length++] = *p;
    const char* name = GetLanguageName(language);
    strcpy(result + length, name);
    strcpy(result + length + strlen(name), tag + 6);
    strcpy(localFilename, result);
    return true;
}

// 180014340  code/core/file/archivemanager.cpp:245
void CNomadArchiveManager::MakeClonedFileName(int layer, char* localFilename) {
    if (layer == 0)
        return;
    ndString name(localFilename);
    ndStringUtils::Replace(name, ".dat", "_2.dat");
    strcpy(localFilename, name.m_container.CStr());
}

// Below the data directory.
bool CNomadArchiveManager::FileExists(const char* fileName) const {
    char path[IFileSystem::MAX_FILE_PATH_SIZE];
    IFileSystem::GetInstance()->MakeFullPath(path, fileName, CNomadPath::GetInstance()->GetDataPath());
    IFileSystem::GetInstance()->ConvertPath(path, path);
    return IFileSystem::GetInstance()->FileExist(path);
}

// 180018340  code/core/file/archivemanager.cpp:277  Without the language's own file, English's.
CNomadArchive* CNomadArchiveManager::ArchiveOpen(eArchiveType type, const char* fileName, ELanguages::Enum language,
                                                 int openAccess, bool addToResolveList, int priority) {
    ArchiveInfo& info = m_archiveInfos[type];
    if (!fileName)
        fileName = info.m_fileName;
    char localFilename[IFileSystem::MAX_FILE_PATH_SIZE] = "";
    strcpy(localFilename, fileName);
    if (MakeLanguageFileName(language, localFilename) && !FileExists(localFilename)) {
        strcpy(localFilename, fileName);
        MakeLanguageFileName(ELanguages::Default, localFilename);
    }
    int layer = info.m_shouldUseLayer;
    if (layer > 0)
        MakeClonedFileName(layer, localFilename);
    ArchiveClose(type);
    CNomadArchive* archive = nullptr;
    if (FileExists(localFilename))
        archive = CFileManager::GetInstance()->ArchiveOpen(localFilename, openAccess, addToResolveList, info.m_archive,
                                                           priority, true);
    info.m_currentLayer = layer;
    info.m_shouldUseLayer = 0;
    if (archive)
        ArchiveAdd(type, archive);
    return archive;
}

// 18000DEA0  code/core/file/archivemanager.cpp:348
void CNomadArchiveManager::ArchiveClose(eArchiveType type) {
    if (CNomadArchive* archive = m_archiveInfos[type].m_archive) {
        m_archiveInfos[type].m_archive = nullptr;
        CFileManager::GetInstance()->ArchiveClose(archive);
    }
}

// 1800028F0  code/core/file/archivemanager.cpp:366
void CNomadArchiveManager::ArchiveAdd(eArchiveType type, CNomadArchive* archive) {
    m_archiveInfos[type].m_archive = archive;
}

// 180002900  code/core/file/archivemanager.cpp:406
CNomadArchiveManager::eArchiveType CNomadArchiveManager::GetFreeDLCSlot(bool sdatFormat) {
    int type = eArchiveTypeDLC0;
    while (type < eArchiveTypeDLCLast && m_archiveInfos[type].m_archive)
        type++;
    if (type >= eArchiveTypeDLCLast)
        return eArchiveTypeDLCLast;
    m_archiveInfos[type].m_flags = (eArchiveFlags)(eAFStreamed | eAFCached | eAFResolve);
    m_archiveInfos[type].m_priority = 3;
    if (sdatFormat) {
        m_archiveInfos[type].m_flags = (eArchiveFlags)(eAFStreamed | eAFCached | eAFResolve | eAFFormatSdat);
        m_archiveInfos[type].m_priority = 2;
    }
    return (eArchiveType)type;
}

// 180014720  code/core/file/archivemanager.cpp:433  Taken from the archive's name.
bool CNomadArchiveManager::GetCurrentLanguage(ELanguages::Enum& currentMountedLanguage) const {
    CNomadArchive* archive = GetArchive(eArchiveTypeSoundLoc);
    if (!archive)
        archive = GetArchive(eArchiveTypeSoundLocPatch);
    if (!archive)
        return false;
    ndString name(ndStringUtils::FindFileNameInPath(archive->GetArchiveName()));
    ndStringUtils::StripFileExtension(name);
    long underscore = (long)name.ReverseFind('_');
    if (underscore == -1)
        return false;
    currentMountedLanguage = FindLanguage(name.Substr(underscore + 1, ndString::npos).m_container.CStr());
    return true;
}
