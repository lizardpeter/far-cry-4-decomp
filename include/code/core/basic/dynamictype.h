// CDynamicType (partial)
#pragma once
#include "fc4.h"

class CDynamicType {
public:
    struct SHierarchyInfo;
    virtual ~CDynamicType();
    virtual const SHierarchyInfo* GetHierarchyInfo() const;
};
