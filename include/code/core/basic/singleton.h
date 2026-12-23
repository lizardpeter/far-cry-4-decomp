// What the original's singleton macros leave visible: a protected ms_instance and its accessor. Our macro.
#pragma once
#include "fc4.h"

#define FC4_SINGLETON(cls)                                            \
public:                                                               \
    static __forceinline cls* GetInstance() { return ms_instance; } \
                                                                      \
protected:                                                            \
    FC4_EXTERN_MEMBER cls* ms_instance;                               \
                                                                      \
public:

// Ten virtual functions of a class that aren't used here
#define FC4_TEN_VIRTUALS(name) \
    virtual void name##0(); virtual void name##1(); virtual void name##2(); virtual void name##3(); \
    virtual void name##4(); virtual void name##5(); virtual void name##6(); virtual void name##7(); \
    virtual void name##8(); virtual void name##9();
