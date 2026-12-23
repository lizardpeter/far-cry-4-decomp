#include "code/engineservices/nomaddb/nomaddb.h"
#include "code/core/mem/dunianew.h"
#include "code/engineservices/nomaddb/nomaddbobject.h"

// The debug builds report every failed lookup here; the PC build has no messages.

// 1800DE960  code/engineservices/nomaddb/nomaddb.cpp:26
CNomadDb::CNomadDb() : m_defaultId("Default") {}

// 1800C3BE0  code/engineservices/nomaddb/nomaddb.cpp:276
CNomadDbObject* CNomadDb::GenRecoverSingleObject(CStringID typeId, CStringID nameId) const {
    const CStringID& name = nameId.IsValid() ? nameId : m_defaultId;
    if (auto type = m_map.Find(typeId)) {
        if (auto object = type->second.m_obj.Find(name))
            return object->second.m_object;
    }
    return nullptr;
}

// 1800DEA00  code/engineservices/nomaddb/nomaddb.cpp:295
void CNomadDb::RegisterSingleLibrary(Creator creator, const char* typeName, const char* prefix, const char* group,
                                     uint64 invalidKey, Validator validator) {
    if (SType* typeObj =
            GenRegisterLibrary(EType_SingleLibrary, creator, typeName, prefix, group, invalidKey, validator))
        LoadSingleLibrary_Internal(*typeObj, typeName);
}

// 1800DD430  code/engineservices/nomaddb/nomaddb.cpp:547
void CNomadDb::UnregisterSingleLibrary(const char* typeName) {
    GenUnregisterSingleLibrary(EType_SingleLibrary, typeName);
}

// 1800C3CC0  code/engineservices/nomaddb/nomaddb.cpp:593
CNomadDbObject* CNomadDb::FindLibraryObject(CStringID typeId, uint64 key) const {
    if (auto type = m_map.Find(typeId)) {
        const SType& typeObj = type->second;
        if (typeObj.m_type == EType_SingleLibrary && key != typeObj.m_invalidKey) {
            if (auto object = typeObj.m_lib.Find(key))
                return object->second;
        }
    }
    return nullptr;
}

// 1800C3DA0  code/engineservices/nomaddb/nomaddb.cpp:625
CNomadDbObject* CNomadDb::GenRecoverLibraryObject(CStringID typeId, uint64 key) const {
    return FindLibraryObject(typeId, key);
}

// 1800CE040  code/engineservices/nomaddb/nomaddb.cpp:673
CNomadDbObject* CNomadDb::CreateLibraryObject_Internal(SType& typeObj, CStringID typeId, uint64 key,
                                                       CNomadDbObject* object) {
    if (key == typeObj.m_invalidKey || typeObj.m_lib.Find(key))
        return nullptr;
    // One that was asked for early becomes the library's, so that who holds it sees it filled in.
    CNomadDbObject* created = nullptr;
    if (auto type = m_tempMap.Find(typeId)) {
        LibraryMap& temporary = type->second;
        if (auto found = temporary.Find(key)) {
            created = found->second;
            temporary.Erase(found->first);
        }
    }
    if (!created) {
        created = object ? object : typeObj.m_creator();
        created->AddRef();
    }
    typeObj.m_lib[key] = created;
    return created;
}

// 1800D31C0  code/engineservices/nomaddb/nomaddb.cpp:755
void CNomadDb::MoveLibraryObject(CStringID typeId, uint64 oldKey, uint64 newKey) {
    if (auto type = m_map.Find(typeId)) {
        LibraryMap& library = type->second.m_lib;
        if (auto found = library.Find(oldKey)) {
            CNomadDbObject* object = found->second;
            library.Erase(found->first);
            library[newKey] = object;
            ms_instance->CallLibraryCallback(typeId, eLibRename, object);
        }
    }
}

// 1800DD440  code/engineservices/nomaddb/nomaddb.cpp:782
CNomadDbObject* CNomadDb::GenRecoverTempLibraryObject(CStringID typeId, uint64 key) {
    LibraryMap& temporary = m_tempMap[typeId];
    if (auto found = temporary.Find(key))
        return found->second;
    auto type = m_map.Find(typeId);
    if (!type || type->second.m_type != EType_SingleLibrary || type->second.m_lib.Find(key))
        return nullptr;
    CNomadDbObject* object = type->second.m_creator();
    object->AddRef();
    temporary[key] = object;
    return object;
}

// 1800C3DC0  code/engineservices/nomaddb/nomaddb.cpp:827
bool CNomadDb::RecoverTempLibraryObjectKey(CStringID typeId, const CNomadDbObject* object, uint64& key) const {
    if (auto type = m_tempMap.Find(typeId)) {
        for (auto i = type->second.Begin(); i; ++i) {
            if (i->second == object) {
                key = i->first;
                return true;
            }
        }
    }
    return false;
}

// 1800CE250  code/engineservices/nomaddb/nomaddb.cpp:1017
const CNomadDb::LibraryMap& CNomadDb::GetLibMap(CStringID typeId) const {
    if (auto type = m_map.Find(typeId))
        return type->second.m_lib;
    static LibraryMap emptyMap;
    return emptyMap;
}

// 1800DD5F0  code/engineservices/nomaddb/nomaddb.cpp:1032
void CNomadDb::RegisterLibraryCallback(CStringID typeId, const LibraryCallback& callback) {
    new (m_libraryCallbacks[typeId].Append(1)) LibraryCallback(callback);
}

// 1800CE310  code/engineservices/nomaddb/nomaddb.cpp:1038
void CNomadDb::UnregisterLibraryCallback(CStringID typeId, const LibraryCallback& callback) {
    auto type = m_libraryCallbacks.Find(typeId);
    if (!type)
        return;
    ndVector<LibraryCallback>& callbacks = type->second;
    LibraryCallback* found = callbacks.Begin();
    LibraryCallback* end = callbacks.End();
    while (found != end && !(*found == callback))
        ++found;
    if (found != end)
        callbacks.LessItemsCopy(found, 1);
    if (callbacks.Size() == 0)
        m_libraryCallbacks.Erase(typeId);
}

// 1800CE430  code/engineservices/nomaddb/nomaddb.cpp:1056
void CNomadDb::CallLibraryCallback(CStringID typeId, ELibraryOperation operation, const CNomadDbObject* object) {
    auto type = m_libraryCallbacks.Find(typeId);
    if (!type)
        return;
    // From a copy, because a callback may register or unregister others.
    ndVector<LibraryCallback> callbacks;
    if (uint32 count = type->second.Size()) {
        LibraryCallback* to = callbacks.Append(count);
        for (const LibraryCallback *i = type->second.Begin(), *end = type->second.End(); i != end; ++i)
            new (to++) LibraryCallback(*i);
    }
    for (uint32 i = 0; i < callbacks.Size(); i++)
        callbacks[i](operation, object);
}

// 1800BDE90  code/engineservices/nomaddb/nomaddb.cpp:1084
void CNomadDb::RefreshLibrary(const char* libraryName) {
    for (uint32 i = 0; i < m_refreshCallbacks.Size(); i++)
        m_refreshCallbacks[i](libraryName);
}
