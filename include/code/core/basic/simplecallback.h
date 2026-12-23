// CSimpleCallback1: a function with a bound first argument. The top bit of the bound pointer marks an invoker object that
// the callback owns; m_function is then InvokerCall::Call.
#pragma once
#include "fc4.h"

template <class R, class Arg1> class CSimpleCallback1 {
public:
    class Invoker {  // our name; InvokerWithData derives from it
    public:
        virtual ~Invoker();
        virtual R Invoke(Arg1 arg);
        virtual Invoker* Duplicate();
    };

    __forceinline CSimpleCallback1() : m_object(0), m_function(nullptr) {}
    __forceinline CSimpleCallback1(const CSimpleCallback1& other) : m_object(other.m_object), m_function(other.m_function) {
        if (other.OwnsInvoker())
            m_object = reinterpret_cast<uint64>(other.GetInvoker()->Duplicate()) | ms_ownsInvoker;
    }
    __forceinline CSimpleCallback1& operator=(const CSimpleCallback1& other) {
        CSimpleCallback1 copy(other);
        uint64 object = m_object;
        m_object = copy.m_object;
        m_function = copy.m_function;
        copy.m_object = object;
        return *this;
    }
    __forceinline ~CSimpleCallback1() {
        if (OwnsInvoker())
            delete GetInvoker();
    }

    __forceinline bool IsValid() const { return m_function != nullptr; }
    __forceinline R operator()(Arg1 arg) const { return m_function(reinterpret_cast<void*>(m_object), arg); }

private:
    static const uint64 ms_ownsInvoker = 1ull << 63;
    __forceinline bool OwnsInvoker() const { return (m_object & ms_ownsInvoker) != 0; }
    __forceinline Invoker* GetInvoker() const { return reinterpret_cast<Invoker*>(m_object & ~ms_ownsInvoker); }

    uint64 m_object;
    R (*m_function)(void* object, Arg1 arg);
};
