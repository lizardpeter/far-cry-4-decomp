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

// The same, by its function type and with any number of arguments (partial).
template <class F> class CSimpleCallback;
template <class R, class... Args> class CSimpleCallback<R(Args...)> {
public:
    __forceinline bool IsValid() const { return m_function != nullptr; }
    __forceinline R operator()(Args... args) const { return m_function(reinterpret_cast<void*>(m_object), args...); }

private:
    uint64 m_object;
    R (*m_function)(void* object, Args... args);
};

// The same with two arguments. Two callbacks are equal when they bind the same function to the same object.
template <class R, class Arg1, class Arg2> class CSimpleCallback2 {
public:
    CSimpleCallback2(const CSimpleCallback2& other);
    __forceinline R operator()(Arg1 arg1, Arg2 arg2) const {
        return m_function(reinterpret_cast<void*>(m_object), arg1, arg2);
    }
    __forceinline bool operator==(const CSimpleCallback2& other) const {
        return m_object == other.m_object && m_function == other.m_function;
    }

private:
    uint64 m_object;
    R (*m_function)(void* object, Arg1 arg1, Arg2 arg2);
};

// Callbacks with 3 and 6 arguments, for plain functions only (partial).
class CSimpleCallbackBase {
protected:
    class Target {};   // our name: any class, for a member function to call
    Target* m_target;  // the function itself, or the functor with the top bit set
    void (Target::*m_call)();
};

template <class R, class A1, class A2, class A3> class CSimpleCallback3 : public CSimpleCallbackBase {
public:
    typedef R (*Function)(A1, A2, A3);
    __forceinline CSimpleCallback3(Function function) {
        m_target = (Target*)function;
        m_call = reinterpret_cast<void (Target::*)()>(&ThisCallToCDecl::Call);
    }
    __forceinline R operator()(A1 a1, A2 a2, A3 a3) const {
        return (m_target->*reinterpret_cast<R (Target::*)(A1, A2, A3)>(m_call))(a1, a2, a3);
    }

private:
    class ThisCallToCDecl {  // `this` is the function
    public:
        R Call(A1 a1, A2 a2, A3 a3) { return ((Function)this)(a1, a2, a3); }
    };
};

template <class R, class A1, class A2, class A3, class A4, class A5, class A6>
class CSimpleCallback6 : public CSimpleCallbackBase {
public:
    typedef R (*Function)(A1, A2, A3, A4, A5, A6);
    __forceinline CSimpleCallback6(Function function) {
        m_target = (Target*)function;
        m_call = reinterpret_cast<void (Target::*)()>(&ThisCallToCDecl::Call);
    }
    __forceinline R operator()(A1 a1, A2 a2, A3 a3, A4 a4, A5 a5, A6 a6) const {
        return (m_target->*reinterpret_cast<R (Target::*)(A1, A2, A3, A4, A5, A6)>(m_call))(a1, a2, a3, a4, a5, a6);
    }

private:
    class ThisCallToCDecl {  // `this` is the function
    public:
        R Call(A1 a1, A2 a2, A3 a3, A4 a4, A5 a5, A6 a6) { return ((Function)this)(a1, a2, a3, a4, a5, a6); }
    };
};
