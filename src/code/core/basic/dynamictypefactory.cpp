#include "code/core/basic/dynamictypefactory.h"
#include "external/gear/container/pair.h"

// 18000D920  code/core/basic/dynamictypefactory.cpp:7
CDynamicTypeFactory::CDynamicTypeFactory() {}

// code/core/basic/dynamictypefactory.cpp:12, inlined in the PC build
CDynamicTypeFactory::~CDynamicTypeFactory() {}

// 18078B210  code/core/basic/dynamictypefactory.cpp:17
bool CDynamicTypeFactory::Register(const CStringID& typeID, CDynamicType* (*instantiate)(const CStringID& typeID)) {
    return m_factory.Register(typeID, instantiate, false, Gear::SacPair<unsigned int, unsigned int>());
}

// 180789570  code/core/basic/dynamictypefactory.cpp:22
bool CDynamicTypeFactory::UnRegister(const CStringID& typeID) { return m_factory.UnRegister(typeID); }

// 18000D960  code/core/basic/dynamictypefactory.cpp:27
bool CDynamicTypeFactory::IsRegistered(const CStringID& typeID) { return m_factory.IsRegistered(typeID); }

// 180BCE1D0  code/core/basic/dynamictypefactory.cpp:32
CDynamicType* CDynamicTypeFactory::Create(const CStringID& typeID) { return m_factory.CreateObject(typeID); }
