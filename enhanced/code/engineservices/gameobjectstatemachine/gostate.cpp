#include "code/engineservices/gameobjectstatemachine/gostate.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalActivate, "?Activate@CGOState@@UEAAXPEAVIGOStateContext@@PEAUSGOStateActivationContext@@@Z", CGOState* self,
             IGOStateContext* context, SGOStateActivationContext* activationContext);
FC4_ORIGINAL(void, OriginalUpdate, "?Update@CGOState@@UEAAXPEAVIGOStateContext@@M@Z", CGOState* self, IGOStateContext* context,
             float dtFrame);

// m_pausedUpdates counts from here. Anything else in it: the state wasn't activated, and nobody has set the two members.
constexpr unsigned short NONE = 0xA5C0, ONE = NONE + 1, MORE = NONE + 2;

// P0163 (B0260). 1800B0770
void CGOState::Activate(IGOStateContext* context, SGOStateActivationContext* activationContext) {
    m_pausedUpdates = NONE;
    m_lostTime = 0.0f;
    OriginalActivate(this, context, activationContext);
}

// P0163 (B0260). 18009AB60
// A state with an animation waits for it to start, usually until the end of the frame that it began in. That time was lost, half
// a frame for each state on average, so that a reload of several states took longer at a low frame rate. It is made up for when
// the state goes on. A wait of more than one update was for something, such as another animation to end, and stays one.
void CGOState::Update(IGOStateContext* context, float dtFrame) {
    if (m_isPaused) {
        if (m_pausedUpdates == NONE) {
            m_pausedUpdates = ONE;
            m_lostTime = dtFrame;
        } else if (m_pausedUpdates == ONE) {
            m_pausedUpdates = MORE;
        }
    } else if (m_pausedUpdates == ONE) {
        m_pausedUpdates = MORE;
        dtFrame += m_lostTime;
    }
    OriginalUpdate(this, context, dtFrame);
}
