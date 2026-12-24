// CResourceContainer: a resource made of others. Locking it locks them all.
#pragma once
#include "code/core/containers/vector.h"
#include "code/engineservices/resources/resource.h"

class CResourceContainer : public CResource {
public:
    CResourceContainer();
    ~CResourceContainer() override;

    static const SHierarchyInfo* GetClassHierarchyInfo();
    const SHierarchyInfo* GetHierarchyInfo() const override;
    void LockResourceData() override;
    void UnlockResourceData() override;
    int GetExportLevel() const override;
    bool IsLoadFail(bool checkChildren) const override;
    bool IsLoaded() const override;
    void LoadFromXML(const XmlConstNodeRef& xmlNode) override;
    void SaveToNode(ISerializableNode* node, int level) const override;
    void GetXML(const XmlNodeRef& xmlNode, int level) const override;
    void NotifyLoaded(CResource* child) override;
    void NotifyUnloaded(CResource* child) override;
    void LockResourceDataLowPriority() override;
    void LockResourceDataHighPriority() override;
    void LockResourceDataHires() override;
    void UnlockResourceDataHires() override;
    void GetResources(ndSet<CResource*>& resources) override;
    CResource* GetChild(const CPathID& id) const override;
    float GetLoadedRatio() const override;
    bool IsRawDataInThisResource() const override;
    bool ClientProcessRawData(void* data, int size) override;
    void ClientFreeData() override;

    virtual void Clear();
    virtual void AddResource(CResource* resource);
    virtual void RemoveResource(CResource* resource);
    virtual void CopyChildren(const CResourceContainer* other);
    virtual void OnIsUnloaded();
    virtual void OnIsLoaded();
    virtual int GetWholeDataSize_SLOW();

    void Reserve(uint32 count);
    __forceinline int NbChildren() const { return (int)m_childList.Size(); }

protected:
    ndVector<CResource*> m_childList;

    static __forceinline void CheckLayout() { FC4_OFFSET(CResourceContainer, m_childList, 0x30); }
};
FC4_SIZE(CResourceContainer, 0x40);
