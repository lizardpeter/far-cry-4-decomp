#pragma once
#include "code/core/containers/fixedstring.h"
#include "code/engineservices/nomaddb/nomaddbobject.h"

// An object whose key comes from its name.
class CNomadDbObjectNamed : public CNomadDbObject32 {
    DECLARE_NOMAD_OBJECT(CNomadDbObjectNamed, CNomadDbObject32)  // line 10

    __forceinline CNomadDbObjectNamed(CStringID type) : m_type(type) {}

    FC4_EMIT ndStringBase<char> GetName() const override { return ndStringBase<char>(m_name.LogStr().c_str()); }  // line 19
    void SetName(const char* name) override;
    FC4_EMIT uint64 GetKey() const override { return GenerateKeyFromName(m_name); }  // line 21
    void SetKey(uint64 key) override;
    FC4_EMIT CStringID GetTypeId() const override { return m_type; }  // line 24
    __forceinline CStringID GetNameId() const { return m_name; }
    __forceinline const char* GetConstName() const { return m_nameStr.c_str(); }

protected:
    virtual uint64 GenerateKeyFromName(CStringID name) const;

private:
    void PostLoad_LegacyDataConversion();

    CStringID m_type;
    ndStringBase<char> m_nameStr;
    CStringID m_name;
};
FC4_SIZE(CNomadDbObjectNamed, 0x28);
