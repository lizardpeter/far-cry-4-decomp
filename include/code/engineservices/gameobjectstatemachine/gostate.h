// CGOState (partial): a state of a pawn's state machine. It lasts a set time, and what it does is at shares of it.
#pragma once
#include "fc4.h"

class IGOStateContext;
struct SGOStateActivationContext;

class CGOState {
public:
    virtual void Update(IGOStateContext* context, float dtFrame);
    virtual void Activate(IGOStateContext* context, SGOStateActivationContext* activationContext);

    char unk_08[0x30];
    float m_frameTimePercentStart;  // TRange<float> m_frameTimePercent: what the last update went through, in loops
    float m_frameTimePercentEnd;
    float m_loopTimePercent;
    int m_currentLoop;
    char unk_48[0x30];
    float m_duration;  // seconds
    uint32 m_name;
    bool m_isLooping;
    bool m_isPaused;
    unsigned short m_pausedUpdates;  // the enhanced build's, as the next; the original has nothing in these 6 bytes
    float m_lostTime;
};
FC4_OFFSET(CGOState, m_frameTimePercentStart, 0x38);
FC4_OFFSET(CGOState, m_duration, 0x78);
FC4_OFFSET(CGOState, m_isPaused, 0x81);
