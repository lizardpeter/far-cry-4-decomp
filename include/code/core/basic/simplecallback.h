// CSimpleCallbackN: a call through a plain function or an owned functor (partial: functions, 3 and 6 arguments).
#pragma once
#include "fc4.h"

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
