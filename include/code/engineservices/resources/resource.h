// CResource: something loaded from files on demand, counted twice: the object by its references, its data by the locks on
// it. CSmartResourcePtr holds a reference and, if asked to, a lock.
#pragma once
#include "code/core/basic/dynamictype.h"
#include "code/core/strings/pathid.h"
#include "code/engineservices/engineservices.h"
#include "external/gear/container/rbtree.h"

class CResource;
class CResourceContainer;
class ISerializableNode;
class XmlConstNodeRef;
class XmlNodeRef;

class CBaseResource : public CDynamicType {
public:
    __forceinline CBaseResource() : m_resRefCount(0) {}
    virtual void LockResourceData();
    virtual void UnlockResourceData();

    __forceinline void IncRef() {
        CEngineServices::GetInstance()->CheckEngineThread();
        ++m_resRefCount;
    }
    __forceinline void DecRef() {
        if (CEngineServices::GetInstance())
            CEngineServices::GetInstance()->CheckEngineThread();
        if (--m_resRefCount == 0)
            delete this;
    }

protected:
    int m_resRefCount;
};
FC4_SIZE(CBaseResource, 0x10);

class CResource : public CBaseResource {
public:
    static const SHierarchyInfo* GetClassHierarchyInfo();
    const SHierarchyInfo* GetHierarchyInfo() const override;
    void LockResourceData() override;
    void UnlockResourceData() override;
    virtual int GetExportLevel() const;
    virtual bool IsLoadFail(bool checkChildren) const;
    virtual bool IsLoaded() const;
    virtual void LoadFromXML(const XmlConstNodeRef& xmlNode);
    virtual void SaveToNode(ISerializableNode* node, int level) const;
    virtual void GetXML(const XmlNodeRef& xmlNode, int level) const;
    virtual void NotifyLoaded(CResource* child);
    virtual void NotifyUnloaded(CResource* child);
    virtual bool IsRawDataInThisResource() const = 0;
    virtual void Reload();
    virtual void LockResourceDataLowPriority();
    virtual void LockResourceDataHighPriority();
    virtual void LockResourceDataHires();
    virtual void UnlockResourceDataHires();
    virtual void GetResources(ndSet<CResource*>& resources);
    virtual void AttemptCachedLoad();
    virtual void GetMissingRessourceErrorString(ndStringBase<char>& error);
    virtual CResource* GetChild(const CPathID& id) const;
    virtual bool CanBeRelaxed() const;
    virtual float GetLoadedRatio() const;

    __forceinline const CPathID& GetID() const { return m_resID; }
    __forceinline int GetLockDataCount() const { return m_dataRefCount; }

protected:
    CResource();
    ~CResource() override;
    virtual void SetLoaded(bool loaded);

public:
    virtual bool ClientProcessRawData(void* data, int size) = 0;
    virtual void ClientFreeData() = 0;

protected:
    CPathID m_resID;
    uint64 m_parents;  // one, or a tagged pointer to a set of them
    int m_size;
    short m_dataRefCount;
    short m_dataRefCountHires;
    short m_nbChildLoaded;
    unsigned char m_internBool;  // flags

    static __forceinline void CheckLayout() {
        FC4_OFFSET(CResource, m_resID, 0x10);
        FC4_OFFSET(CResource, m_dataRefCount, 0x24);
    }
};
FC4_SIZE(CResource, 0x30);

template <class T> class CSmartResourcePtr {
public:
    __forceinline CSmartResourcePtr() : m_ptr(nullptr), m_locked(false) {}
    __forceinline CSmartResourcePtr(T* resource) : m_ptr(resource), m_locked(false) { Increment(); }
    __forceinline CSmartResourcePtr(const CSmartResourcePtr& other) : m_ptr(other.m_ptr), m_locked(false) { Increment(); }
    template <class U> __forceinline explicit CSmartResourcePtr(const CSmartResourcePtr<U>& other)
        : m_ptr(static_cast<T*>(other.GetPtr())), m_locked(false) {
        Increment();
    }
    __forceinline ~CSmartResourcePtr() { Decrement(m_ptr, m_locked); }

    __forceinline T* GetPtr() const { return m_ptr; }
    __forceinline bool IsValid() const { return m_ptr != nullptr; }
    __forceinline bool IsDataLocked() const { return m_locked; }
    __forceinline T* operator->() const { return m_ptr; }

private:
    __forceinline void Increment() {
        if (m_ptr)
            m_ptr->IncRef();
    }
    static __forceinline void Decrement(T* resource, bool locked) {
        if (resource) {
            if (locked)
                resource->UnlockResourceData();
            resource->DecRef();
        }
    }

    T* m_ptr;
    bool m_locked;
};
FC4_SIZE(CSmartResourcePtr<CResource>, 0x10);
