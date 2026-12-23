#pragma once
#include "code/engineservices/nomaddb/nomaddbobject.h"

// An object whose 64-bit key was generated when it was made, so that it can be renamed.
class CNomadDbObjectGenId : public CNomadDbObject {
    DECLARE_NOMAD_OBJECT(CNomadDbObjectGenId, CNomadDbObject)  // line 15

    static const uint64 ms_invalidKey = ~0ull;

    __forceinline CNomadDbObjectGenId(CStringID type) : m_nomadDbObjType(type), m_id(ms_invalidKey) {}

    FC4_EMIT uint64 GetKey() const override { return m_id; }
    FC4_EMIT ndStringBase<char> GetName() const override { return m_name; }  // line 21
    FC4_EMIT void SetKey(uint64 key) override { m_id = key; }                // line 23
    FC4_EMIT void SetName(const char* name) override { m_name = name; }      // line 24

private:
    CStringID m_nomadDbObjType;
    uint64 m_id;
    ndStringBase<char> m_name;
};
FC4_SIZE(CNomadDbObjectGenId, 0x28);
