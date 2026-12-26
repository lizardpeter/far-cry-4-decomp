// CDynamicTypeFactory: every CDynamicType class that can be created by name.
#pragma once
#include "code/core/basic/dynamictype.h"
#include "code/core/basic/factory.h"

class CDynamicTypeFactory {
public:
    DUNIA_NEW

    static __forceinline CDynamicTypeFactory* GetInstance() { return ms_instance; }

    bool Register(const CStringID& typeID, CDynamicType* (*instantiate)(const CStringID& typeID));
    bool UnRegister(const CStringID& typeID);
    bool IsRegistered(const CStringID& typeID);
    CDynamicType* Create(const CStringID& typeID);

protected:
    CDynamicTypeFactory();
    virtual ~CDynamicTypeFactory();

    FC4_EXTERN_MEMBER CDynamicTypeFactory* ms_instance;

private:
    CFactory<CDynamicType, CCritSection> m_factory;
};
FC4_SIZE(CDynamicTypeFactory, 0x50);
