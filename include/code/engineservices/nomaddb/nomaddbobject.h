// CNomadDbObject: an object of the database: a nomad object with a type, a name and a key. Its reference count and three
// flags share 32 bits.
#pragma once
#include "code/core/containers/string.h"
#include "code/engineservices/nomadobject/nomadobject.h"

class __declspec(novtable) CNomadDbObject : public CNomadObject {
    DECLARE_NOMAD_OBJECT(CNomadDbObject, CNomadObject)  // line 16

    __forceinline CNomadDbObject() : m_refCount(0), m_singleObject(0), m_sharedObject(0), m_canBeShared(1) {
        ms_kCountBlue++;
    }
    __forceinline ~CNomadDbObject() { ms_kCountBlue--; }

    virtual ndStringBase<char> GetName() const = 0;
    virtual void SetName(const char* name) = 0;
    virtual uint64 GetKey() const = 0;
    virtual void SetKey(uint64 key) = 0;
    FC4_EMIT virtual void OnChange() {}
    FC4_EMIT virtual CStringID GetTypeId() const { return CStringID(); }  // line 28

    bool GetSingleObject() const { return m_singleObject; }                         // line 30
    void SetSingleObject(bool singleObject) { m_singleObject = singleObject; }      // line 31
    __forceinline bool IsSharedObject() const { return m_sharedObject; }
    bool GetCanBeShared() const { return m_canBeShared; }                           // line 36
    void SetCanBeShared(bool canBeShared) { m_canBeShared = canBeShared; }          // line 37
    __forceinline uint32 AddRef() const { return ++m_refCount; }
    __forceinline uint32 GetRefCount() const { return m_refCount; }

    FC4_EXTERN_MEMBER int ms_kCountBlue;  // how many objects there are

private:
    mutable uint32 m_refCount : 29;  // not atomic
    uint32 m_singleObject : 1;
    uint32 m_sharedObject : 1;
    uint32 m_canBeShared : 1;
};
FC4_SIZE(CNomadDbObject, 0x10);

// One whose key is a CRC-32.
class __declspec(novtable) CNomadDbObject32 : public CNomadDbObject {
    DECLARE_DYNAMIC_TYPE(CNomadDbObject32, CNomadDbObject)  // line 66
    static void RegisterProperties();
    static __forceinline uint32 GetKey32FromKey(uint64 key) { return (uint32)key; }
    __forceinline uint32 GetKey32() const { return GetKey32FromKey(GetKey()); }

protected:
    static CNomadObjectDescriptorBSS ms_descriptor;
};
