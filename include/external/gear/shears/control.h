// Gear::Shears::Control: owns the job system. Made in place in g_ControlObjBuffer.
#pragma once
#include "external/gear/shears/task.h"

namespace Gear {
namespace Shears {
// A member function without arguments, bound to an object.
template <class R> class ShearsFunctorR {
public:
    template <class T> __forceinline ShearsFunctorR(T* object, R (T::*function)()) : m_object(object) {
        *(R(T::**)())m_function = function;
        m_thunk = thunkMember<R (T::*)(), T>;
    }

private:
    template <class F, class T> static R thunkMember(const void* functor, void* object) {
        return (((T*)object)->**(F*)functor)();
    }

    void* m_function[2];
    void* m_object;
    R (*m_thunk)(const void* functor, void* object);
};

class Control {
public:
    __forceinline static Control& Get() { return *(Control*)g_ControlObjBuffer; }
    // Lets the thread run other tasks until the condition holds. Only on a worker.
    void YieldToFiber(ShearsFunctorR<bool> condition);
};
}  // namespace Shears
}  // namespace Gear
