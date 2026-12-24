// Curves by archetype id (partial; each class has its own file in the original).
#pragma once
#include "fc4.h"

class CEntityArchetypeId {
public:
    __forceinline CEntityArchetypeId() : m_id(0) {}
    __forceinline CEntityArchetypeId(const CEntityArchetypeId& id) : m_id(id.m_id) {}

    uint64 m_id;
};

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
