// CNomadDb: the game's settings and definitions, as libraries of CNomadDbObjects by type ID and key, and single objects by
// type and name.
#pragma once
#include "code/core/basic/simplecallback.h"
#include "code/core/containers/hashmap.h"
#include "code/core/containers/string.h"
#include "code/core/containers/vector.h"
#include "code/core/strings/stringid.h"

class CNomadDbObject;
class ISerializableNode;

class CNomadDb {
public:
    DUNIA_NEW

    enum eValidatorType { EValidate_Save, EValidate_Load };
    enum ELibraryOperation { eLibUpdate, eLibAdd, eLibDel, eLibRename };
    using LibraryMap = ndHashMap<uint64, CNomadDbObject*>;  // our names
    using Creator = CNomadDbObject* (*)();
    using Validator = bool (*)(const LibraryMap& library, eValidatorType type);
    using LibraryCallback = CSimpleCallback2<void, ELibraryOperation, const CNomadDbObject*>;

    static __forceinline CNomadDb* GetInstance() { return ms_instance; }

    void RegisterSingleObject(Creator creator, const char* typeName, const char* name, const char* group);
    void RegisterSingleLibrary(Creator creator, const char* typeName, const char* prefix, const char* group,
                               uint64 invalidKey, Validator validator);
    void UnregisterSingleObject(const char* typeName, const char* name);
    void UnregisterSingleLibrary(const char* typeName);

    // Finds an object's key among the temporary ones.
    bool RecoverTempLibraryObjectKey(CStringID typeId, const CNomadDbObject* object, uint64& key) const;
    const LibraryMap& GetLibMap(CStringID typeId) const;  // an empty one for an unknown type
    void MoveLibraryObject(CStringID typeId, uint64 oldKey, uint64 newKey);

    void RegisterLibraryCallback(CStringID typeId, const LibraryCallback& callback);
    void UnregisterLibraryCallback(CStringID typeId, const LibraryCallback& callback);
    void CallLibraryCallback(CStringID typeId, ELibraryOperation operation, const CNomadDbObject* object);
    void RefreshLibrary(const char* libraryName);

protected:
    CNomadDb();
    virtual ~CNomadDb();

    FC4_EXTERN_MEMBER CNomadDb* ms_instance;

private:
    enum EType { EType_SingleObject, EType_SingleLibrary, EType_MultipleLibrary };
    struct SSingleObject {
        Creator m_creator;
        CNomadDbObject* m_object;
    };
    struct SType {
        Creator m_creator;
        Validator m_validator;
        EType m_type;
        ndHashMap<CStringID, SSingleObject> m_obj;
        LibraryMap m_lib;
        LibraryMap* m_sharedLib;
        uint64 m_invalidKey;
        ndStringBase<char> m_prefix;
        ndStringBase<char> m_group;
    };

    SType* GenRegisterLibrary(EType type, Creator creator, const char* typeName, const char* prefix, const char* group,
                              uint64 invalidKey, Validator validator);
    void GenUnregisterSingleLibrary(EType type, const char* typeName);
    void LoadSingleLibrary_Internal(SType& typeObj, const char* typeName);
    CNomadDbObject* GenRecoverSingleObject(CStringID typeId, CStringID nameId) const;
    CNomadDbObject* FindLibraryObject(CStringID typeId, uint64 key) const;
    CNomadDbObject* GenRecoverLibraryObject(CStringID typeId, uint64 key) const;
    CNomadDbObject* GenRecoverTempLibraryObject(CStringID typeId, uint64 key);
    CNomadDbObject* CreateLibraryObject_Internal(SType& typeObj, CStringID typeId, uint64 key, CNomadDbObject* object);

    ndHashMap<CStringID, SType> m_map;
    // Objects asked for before their library had them, to be filled in when it does.
    ndHashMap<CStringID, LibraryMap> m_tempMap;
    ndHashMap<CStringID, ndVector<LibraryCallback>> m_libraryCallbacks;
    ndVector<CSimpleCallback1<void, const char*>> m_refreshCallbacks;
    const CStringID m_defaultId;  // "Default", the name of a type's only object
    ndVector<CStringID> m_sharedType;

    friend struct CNomadDbLayout;
};
#pragma clang diagnostic ignored "-Winvalid-offsetof"
struct CNomadDbLayout {  // ours, for the checks
    FC4_SIZE(CNomadDb::LibraryMap, 0x20);
    FC4_OFFSET(CNomadDb::SType, m_type, 0x10);
    FC4_OFFSET(CNomadDb::SType, m_lib, 0x38);
    FC4_OFFSET(CNomadDb::SType, m_invalidKey, 0x60);
    FC4_SIZE(CNomadDb::SType, 0x78);
    FC4_OFFSET(CNomadDb, m_tempMap, 0x28);
    FC4_OFFSET(CNomadDb, m_refreshCallbacks, 0x68);
    FC4_OFFSET(CNomadDb, m_defaultId, 0x78);
};
