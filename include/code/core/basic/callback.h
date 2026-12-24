// CSimpleCallback: an object and the function called with it. The path is ours: the original's header isn't known.
#pragma once
#include "fc4.h"

// With its top bit set, m_object is an invoker the callback owns: a polymorphic functor cloned on copy.
struct CSimpleCallbackInvoker {  // our name
    virtual ~CSimpleCallbackInvoker();
    virtual void unk_08();
    virtual CSimpleCallbackInvoker* Clone() const;
};

template <class R> class CSimpleCallback0;
template <> class CSimpleCallback0<void> {
public:
    __forceinline CSimpleCallback0() : m_object(0), m_function(nullptr) {}
    template <class T> __forceinline CSimpleCallback0(T* object, void (T::*function)()) {
        static_assert(sizeof(function) == 8, "a plain member function");
        union {
            void (T::*member)();
            void (*code)(uint64);
        } convert;
        convert.member = function;
        m_object = reinterpret_cast<uint64>(object);
        m_function = convert.code;
    }
    __forceinline CSimpleCallback0(const CSimpleCallback0& other) : m_object(other.m_object), m_function(other.m_function) {
        if (IsInvoker())
            m_object = reinterpret_cast<uint64>(Invoker()->Clone()) | kOwned;
    }
    __forceinline CSimpleCallback0& operator=(const CSimpleCallback0& other) {
        CSimpleCallback0 copy(other);
        uint64 object = m_object;
        m_object = copy.m_object;
        m_function = copy.m_function;
        copy.m_object = object;  // destroyed with the copy
        return *this;
    }
    __forceinline ~CSimpleCallback0() {
        if (IsInvoker())
            delete Invoker();
    }
    CSimpleCallback0& operator=(const CSimpleCallback0& other);
    __forceinline bool IsInvoker() const { return (m_object & kOwned) != 0; }
    __forceinline void Call() const { m_function(m_object); }

private:
    static const uint64 kOwned = 0x8000000000000000ull;
    __forceinline CSimpleCallbackInvoker* Invoker() const {
        return reinterpret_cast<CSimpleCallbackInvoker*>(m_object & ~kOwned);
    }

    uint64 m_object;
    void (*m_function)(uint64);
};

template <class F> class CSimpleCallback;
template <> class CSimpleCallback<void()> : public CSimpleCallback0<void> {
public:
    using CSimpleCallback0<void>::CSimpleCallback0;
};
