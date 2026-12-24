// Curves by archetype id (partial; each class has its own file in the original).
#pragma once
#include "code/engine/entity/entityarchetypeid.h"

// code/engineservices/curveobj.h (partial)
class CCurveObj {
public:
    float GetValue(float x) const;
};

// code/engine/curvemgr.h (partial)
class TCurveHandle {
public:
    TCurveHandle(CEntityArchetypeId id);
    __forceinline TCurveHandle(const TCurveHandle& h) : m_curveId(h.m_curveId), m_curvePtr(h.m_curvePtr) {}
    __forceinline const CCurveObj* GetPtr() const { return m_curveId.m_id && m_curvePtr ? *m_curvePtr : nullptr; }

    CEntityArchetypeId m_curveId;
    CCurveObj** m_curvePtr;
};
FC4_SIZE(TCurveHandle, 0x10);
