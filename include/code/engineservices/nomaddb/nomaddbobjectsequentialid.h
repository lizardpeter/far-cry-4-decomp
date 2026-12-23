#pragma once
#include "code/core/containers/fixedstring.h"
#include "code/engineservices/nomaddb/nomaddb.h"
#include "code/engineservices/nomaddb/nomaddbobject.h"
#include "code/engineservices/nomadobject/typehandler.h"

// An object with a small key: the first number above every other object's in the library, given with its first name.
template <class Id> class CNomadDbObjectSeqId : public CNomadDbObject {
    DECLARE_DYNAMIC_TEMPLATE_TYPE(CNomadDbObjectSeqId, CNomadDbObject, TypeDescription<Id>::GetName())  // line 12
    DECLARE_NOMAD_PROPERTIES(CNomadDbObjectSeqId, CNomadDbObject)

    __forceinline CNomadDbObjectSeqId(CStringID type) : m_type(type), m_id(InvalidId) {}

    ndStringBase<char> GetName() const override { return ndStringBase<char>(m_name.LogStr().c_str()); }  // line 19
    void SetName(const char* name) override {                                                             // line 23
        if (m_id == InvalidId) {
            const auto& library = CNomadDb::GetInstance()->GetLibMap(m_type);
            uint64 id = library.Size();
            for (auto i = library.Begin(); i; ++i) {
                const CNomadDbObjectSeqId* object = static_cast<const CNomadDbObjectSeqId*>(i->second);
                if (object->m_id >= id)
                    id = object->m_id + 1;
            }
            // A full library leaves the object without a key.
            if (id < InvalidId)
                m_id = (Id)id;
        }
        m_name.SetContent(name);
    }
    uint64 GetKey() const override { return m_id; }           // line 52
    void SetKey(uint64 key) override { m_id = (Id)key; }      // line 60
    virtual bool IsValid() const { return m_id != InvalidId; }  // line 65

private:
    static const Id InvalidId = (Id)~0;  // our name

    CStringID m_type;
    CStringID m_name;
    Id m_id;
};
FC4_SIZE(CNomadDbObjectSeqId<unsigned char>, 0x20);
