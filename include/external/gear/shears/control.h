// Gear::Shears::Control (partial): owns the job system. Made in place in g_ControlObjBuffer.
#pragma once
#include "external/gear/shears/hardwareinfo.h"

namespace Gear {
namespace Shears {
class BaseShearsFunctor {
protected:
    union {
        void* m_function;
        unsigned char m_storage[0x10];
    };
    void* m_object;
};

template <class R> class ShearsFunctorR;
template <> class ShearsFunctorR<bool> : public BaseShearsFunctor {
public:
    // A member function that is called directly, by its address.
    template <class T, class Member> __forceinline ShearsFunctorR(const T* object, Member function) {
        static_assert(sizeof(function) == 8, "a plain member function");
        *reinterpret_cast<Member*>(m_storage) = function;
        m_object = const_cast<T*>(object);
        m_thunk = &thunkMember<Member, T>;
    }

private:
    // 1802FE470  shears_functor.h:398
    template <class Member, class T> static bool thunkMember(const BaseShearsFunctor& functor, void* object) {
        return (static_cast<T*>(object)->**reinterpret_cast<const Member*>(&functor))();
    }

    bool (*m_thunk)(const BaseShearsFunctor& functor, void* object);
};
FC4_SIZE(ShearsFunctorR<bool>, 0x20);

class Control {
public:
    static __forceinline Control& GetInstance();  // our name
    void YieldToFiber(ShearsFunctorR<bool> condition);  // runs other tasks until it is true; only on a worker
};
__forceinline Control& Control::GetInstance() { return *reinterpret_cast<Control*>(g_ControlObjBuffer); }
}  // namespace Shears
}  // namespace Gear
