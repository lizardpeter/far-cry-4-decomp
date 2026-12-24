#include "latch/latch_input.h"
#include "code/game/pawn/beautifiers/pawnbeautifierfirst.h"
#include "code/game/pawn/pawnbeautifiercomponent.h"
#include "code/game/pawn/pawninputlistener.h"
#include "input/raw_input.h"
#include "input/sensitivity.h"

LatchCounts LatchCountsSoFar() {
    const RawInput::Motion motion = RawInput::GetMotion();
    return {motion.x, motion.y};
}

LatchCounts LatchCountsTaken() {
    const RawInput::Motion taken = RawInput::GetGameMotion().taken;
    return {taken.x, taken.y};
}

extern template CPawnBeautifierFirst* CPawnBeautifierComponent::GetContextBeautifier<CPawnBeautifierFirst>();  // the game's

struct LatchAccess {
    // How far CPawnBeautifierFirst::ComputeLookAngles lets the pitch go on. False if it limits the yaw as well (seats,
    // ladders, scripts): near such a limit the simulation can jump to its other end, so nothing is guessed.
    static bool GetRoom(const CPawnBeautifierFirst& beautifier, float pitch, LatchTurn& turn) {
        const float up = beautifier.m_maxLookAngle[0].m_value - pitch, down = pitch - beautifier.m_minLookAngle[0].m_value;
        turn.up = up > 0.0f ? up : 0.0f;
        turn.down = down > 0.0f ? down : 0.0f;
        return !beautifier.m_enableYawLimits;
    }
    static bool Limit(const CPawnBeautifierFirst& beautifier, float& pitch) {
        const float highest = beautifier.m_maxLookAngle[0].m_value, lowest = beautifier.m_minLookAngle[0].m_value;
        pitch = pitch > highest ? highest : pitch < lowest ? lowest : pitch;
        return !beautifier.m_enableYawLimits;
    }
};

static CPawnBeautifierFirst* GetBeautifier(CPawn& pawn) {
    CPawnBeautifierComponent* component = pawn.GetEntity().GetPtr()->GetComponent<CPawnBeautifierComponent, 2>();
    return component ? component->GetContextBeautifier<CPawnBeautifierFirst>() : nullptr;
}

bool LimitLookPitch(CPawn& pawn, float& pitch) {
    CPawnBeautifierFirst* beautifier = GetBeautifier(pawn);
    return beautifier && LatchAccess::Limit(*beautifier, pitch);
}

bool LatchTurnPerCount(CPawn& pawn, LatchTurn& turn) {
    CPawnInputListener& listener = pawn.GetInputListener();
    MouseSides sides;
    if (!RawInput::GetGameMotion().isTaking || !MouseTurnsView(listener, sides))
        return false;
    CPawnBeautifierFirst* beautifier = GetBeautifier(pawn);
    if (!beautifier || !LatchAccess::GetRoom(*beautifier, pawn.GetDesiredData().m_lookAngles[0].m_value, turn))
        return false;

    const float radians = (float)(GetMouseDegreesPerCount(GetAimDownSightsShare(&pawn)) * RADIANS_PER_DEGREE);
    const CProfileSpecificGameConfig* config = listener.m_gamerProfileConfig;
    turn.yawPerCount = -radians;
    turn.pitchPerCount = config && config->m_mouseInvertY ? radians : -radians;
    turn.left = sides.left ? ndAngle<float>::PI : 0.0f;
    turn.right = sides.right ? ndAngle<float>::PI : 0.0f;
    // While recoil is left, a turn down takes that back first (UpdateLook) and doesn't show at once.
    CWeapon* weapon = pawn.GetInventoryView()->GetEquippedWeapon();
    if (weapon && __builtin_fabsf(weapon->GetRecoil().m_desired.m_deflection.m_value) > 1e-06f)
        turn.down = 0.0f;
    if (!sides.upDown)
        turn.up = turn.down = 0.0f;
    return true;
}
