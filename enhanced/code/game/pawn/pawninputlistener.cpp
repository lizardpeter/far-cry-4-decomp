#include "runtime/enhanced.h"

class CPawnInputListener {
private:
    void UpdateLook(float deltaTime);

    char unk_0[0xAC];
    float m_LastUpDown;
    float m_LastLeftRight;

    static __forceinline void CheckLayout() { FC4_OFFSET(CPawnInputListener, m_LastUpDown, 0xAC); }
};

FC4_ORIGINAL(void, OriginalUpdateLook, "?UpdateLook@CPawnInputListener@@AEAAXM@Z", CPawnInputListener* self, float deltaTime);

// P0035 (B0028). 180C53690
// The original averages a stick's value with the last frame's while the stick moves outwards. It does so only if the
// value is larger than the last one, so it is told that the last one was larger. The mouse was never averaged.
void CPawnInputListener::UpdateLook(float deltaTime) {
    m_LastUpDown = m_LastLeftRight = 1e18f;
    OriginalUpdateLook(this, deltaTime);
}
