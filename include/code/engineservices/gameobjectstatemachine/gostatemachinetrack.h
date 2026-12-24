// CGOStateMachineTrack (partial): one of the state machines that run side by side in a pawn.
#pragma once
#include "code/core/strings/stringid.h"
#include "code/engineservices/gameobjectstatemachine/gostate.h"

struct SGOStateActivationContext;

class CGOStateMachineTrack {
public:
    void Signal(const CStringID& signal);  // kept only if the current state has a use for it
    void Update(IGOStateContext* context, SGOStateActivationContext* activationContext, float dtFrame);

    char unk_00[0x28];
    CGOState* m_currentState;  // a RefCountedPtr
    char unk_30[8];
    CStringID* m_requestedSignals;  // a vector
    uint32 m_requestedSignalCount;
};
FC4_OFFSET(CGOStateMachineTrack, m_requestedSignalCount, 0x40);
