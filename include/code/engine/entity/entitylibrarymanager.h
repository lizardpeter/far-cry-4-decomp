// CEntityLibraryManager: archetypes by ID, path and resource (partial).
#pragma once
#include "code/core/basic/singleton.h"
#include "code/engine/resources/entityarchetyperesource.h"

class CEntityLibraryManager {
    FC4_SINGLETON(CEntityLibraryManager)
    virtual void OnPatchesLoaded();

protected:
    virtual ~CEntityLibraryManager();

public:
    virtual void unk_10();  // three of GetArchetypeDescription
    virtual void unk_18();
    virtual void unk_20();
    virtual void unk_28();  // GetArchetypeFullPathFromId
    virtual void unk_30();  // two of GetArchetypeIdFromFullPath
    virtual void unk_38();
    // From the library, for a resource that isn't loaded. (Overloads are laid out in reverse.)
    virtual CEntityArchetypeId GetArchetypeIdFromArchetypeRes(CPathID id) const;
    virtual CEntityArchetypeId GetArchetypeIdFromArchetypeRes(const CSmartResourcePtr<CEntityArchetypeRes>& resource) const;
};
