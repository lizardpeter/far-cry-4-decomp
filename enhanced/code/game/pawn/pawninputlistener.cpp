#include "code/game/pawn/pawninputlistener.h"
#include "code/engine/input/actionvalue.h"
#include "code/engineservices/timer/timer.h"
#include "code/game/weapons/mountedweapon.h"
#include "input/jump_time.h"
#include "input/moments.h"
#include "input/raw_input.h"
#include "input/sensitivity.h"
#include "input/shot_view.h"
#include "latch/latch_input.h"
#include "runtime/enhanced.h"

extern "C" __declspec(dllimport) int GetSystemMetrics(int index);

FC4_ORIGINAL(void, OriginalProcessLook,
             "?ProcessLook@CPawnInputListener@@AEAAXAEBVCInputAxisValue@@AEAUSContext@ITerminalInputListener@@@Z",
             CPawnInputListener* self, const CInputAxisValue& axisValue, void* context);
FC4_ORIGINAL(void, OriginalUpdateLook, "?UpdateLook@CPawnInputListener@@AEAAXM@Z", CPawnInputListener* self, float deltaTime);
FC4_ORIGINAL(void, OriginalUpdateCameraOffset, "?UpdateCameraOffset@CPawnInputListener@@AEAAXM@Z", CPawnInputListener* self,
             float deltaTime);
FC4_ORIGINAL(void, OriginalUpdateSpeed, "?UpdateSpeed@CPawnInputListener@@AEAAXM@Z", CPawnInputListener* self, float deltaTime);
FC4_ORIGINAL(void, OriginalProcessJump, "?ProcessJump@CPawnInputListener@@AEAAXXZ", CPawnInputListener* self);
FC4_ORIGINAL(void, OriginalResetInputs, "?ResetInputs@CPawnInputListener@@AEAAXXZ", CPawnInputListener* self);

// What the mouse has moved and no frame has turned the view by yet, and what rounding the angles left over.
static struct {
    CPawnInputListener* listener;
    double yaw, pitch;          // degrees, right and up
    double yawRest, pitchRest;  // radians, less than a float's last digit
    unsigned int turnedFrame;   // the timer's frame in which the mouse last had the view, moved or not
    bool helper;                // an aiming helper made the last value: it isn't the mouse's movement

    void Forget() { yaw = pitch = 0.0; }
} g_mouse;

// What this frame's look turned the pawn's view by, for the shots of this frame (GetShotTurn).
static struct {
    CPawnInputListener* listener;
    unsigned int frame;
    float yaw, pitch;    // radians, left and up
    float startPitch;
    bool isMouse;
    double degrees;      // the rest for a mouse: a count's
    double x, y;         // counts, right and up
    double deflection;   // recoil that a turn down takes back first
} g_look;

// The newest press of the trigger.
static struct {
    unsigned int frame;
    bool isKnown;    // where the mouse was
    long long x, y;  // counts
} g_press;

static bool HasFreeLook(const CPawnInputListener& listener) {
    return !listener.m_lookLocked &&
           (!listener.m_lookPOVEnabled || (listener.m_lookPOV.x == 0.0f && listener.m_lookPOV.y == 0.0f));
}

bool MouseTurnsView(CPawnInputListener& listener, MouseSides& sides) {
    const CTimer* timer = CTimer::GetInstance();
    sides = {!listener.m_blockLookLeft, !listener.m_blockLookRight, !listener.m_blockLookUpDown};
    return g_mouse.listener == &listener && g_mouse.turnedFrame == timer->GetFrameCounter() && !g_mouse.helper &&
           HasFreeLook(listener) && !timer->IsGamePaused() && !timer->IsGamePausedByCheat() &&
           !CMountedWeapon::GetCurrentMountedWeapon(listener.m_pawn);
}

// P0010 (B0025, B0026). 180C3A230
// Counts become degrees here, by the settings alone: no weapon, stance, sprint, cover or menu multiplier. The original
// still does all its work, because animation, sway and sprinting read what it leaves. A count is kept until a frame turns the view by it,
// and only while the game is paused, or the view isn't the pawn's to turn, is it thrown away.
void CPawnInputListener::ProcessLook(const CInputAxisValue& axisValue, SContext& context) {
    if (g_mouse.listener != this) {
        g_mouse = {};
        g_mouse.listener = this;
    }
    bool turns = axisValue.m_usedAxis >= 2 && HasFreeLook(*this);
    OriginalProcessLook(this, axisValue, &context);
    g_mouse.helper = m_pawn->GetSkills().m_zoomFOV.m_aimHelperActivated;
    const CTimer* timer = CTimer::GetInstance();
    if (!m_LookIsMouseInput || g_mouse.helper || !turns || timer->IsGamePaused() || timer->IsGamePausedByCheat() ||
        CMountedWeapon::GetCurrentMountedWeapon(m_pawn))
        return g_mouse.Forget();

    double x = GetMouseCounts(axisValue.GetRawAxisValue(0));
    double y = GetMouseCounts(axisValue.GetRawAxisValue(1));
    if (m_gamerProfileConfig && m_gamerProfileConfig->m_mouseInvertY)
        y = -y;
    if (m_blockLookUpDown)
        y = 0.0;
    if ((m_blockLookLeft && x < 0.0) || (m_blockLookRight && x > 0.0))
        x = 0.0;
    double degrees = GetMouseDegreesPerCount(GetAimDownSightsShare(m_pawn));
    g_mouse.yaw += x * degrees;
    g_mouse.pitch += y * degrees;
}

constexpr double PI = 3.1415926535897932;

// Writes an angle and keeps what a float has no room for, to go with the next turn.
static void Set(ndAngle<float>& angle, double& rest, double value) {
    angle.m_value = (float)value;
    rest = value - (double)angle.m_value;
}

// Recoil is taken back before the view goes down.
static double TakeBackRecoil(double pitch, double& deflection) {
    if (pitch >= 0.0 || __builtin_fabs(deflection) <= 1e-06)
        return pitch;
    double left = deflection + pitch;
    deflection = left > 0.0 ? left : 0.0;
    return left < 0.0 ? left : 0.0;
}

// The view goes from the effective angles, those of the skeleton and of the last picture, to the desired ones.
static void NoteLook(CPawnInputListener& listener) {
    const ndAngle3<float>& from = listener.m_pawn->GetEffectiveData().m_lookAngles;
    const ndAngle3<float>& to = listener.m_pawn->GetDesiredData().m_lookAngles;
    double yaw = (double)to[2].m_value - from[2].m_value;
    yaw = yaw > PI ? yaw - 2.0 * PI : yaw < -PI ? yaw + 2.0 * PI : yaw;
    g_look.listener = &listener;
    g_look.frame = CTimer::GetInstance()->GetFrameCounter();
    g_look.yaw = (float)yaw;
    g_look.startPitch = from[0].m_value;
    g_look.pitch = to[0].m_value - from[0].m_value;
}

// P0010. 180C53690
// The view turns by exactly what the mouse moved: once, whatever the frame time and slow motion are, and without
// following an enemy that the stick's aiming help was following. Recoil is still taken back before the view goes down.
void CPawnInputListener::UpdateLook(float deltaTime) {
    if (!m_LookIsMouseInput || g_mouse.listener != this || g_mouse.helper) {
        // A stick (B0028): the original averages its value with the last frame's while the stick moves outwards, that is
        // if the value is the larger one. So it is told that the last one was larger.
        m_LastUpDown = m_LastLeftRight = 1e18f;
        // B0179: a locked look, or no action at all, leaves the values of an earlier frame.
        if (!m_lookInputReceived)
            m_lookUpDown = m_lookLeftRight = 0.0f;
        OriginalUpdateLook(this, deltaTime);
        g_look.isMouse = false;
        return NoteLook(*this);
    }

    // The original does the rest: it starts from the angles the pawn came to, and turns by nothing.
    float upDown = m_lookUpDown, leftRight = m_lookLeftRight;
    m_lookUpDown = m_lookLeftRight = 0.0f;
    m_followEnemy = false;
    OriginalUpdateLook(this, deltaTime);
    m_lookUpDown = upDown;
    m_lookLeftRight = leftRight;

    double yaw = -g_mouse.yaw * RADIANS_PER_DEGREE, pitch = g_mouse.pitch * RADIANS_PER_DEGREE;
    g_look.isMouse = true;
    g_look.degrees = GetMouseDegreesPerCount(GetAimDownSightsShare(m_pawn));
    g_look.x = g_mouse.yaw / g_look.degrees;
    g_look.y = g_mouse.pitch / g_look.degrees;
    g_look.deflection = 0.0;
    g_mouse.Forget();
    const CPawnSkills& skills = m_pawn->GetSkills();
    if (skills.m_inventoryWheelOpen || skills.m_craftingWheelOpen || skills.m_coopComWheelOpen)
        return NoteLook(*this);
    g_mouse.turnedFrame = CTimer::GetInstance()->GetFrameCounter();
    if (CWeapon* weapon = m_pawn->GetInventoryView()->GetEquippedWeapon()) {
        ndAngle<float>& deflection = weapon->GetRecoil().m_desired.m_deflection;
        double left = g_look.deflection = deflection.m_value;
        pitch = TakeBackRecoil(pitch, left);
        deflection.m_value = (float)left;
    }
    CPawnDataContainer& desired = m_pawn->GetDesiredData();
    ndAngle3<float>& look = desired.m_lookAngles;
    yaw += (double)look[2].m_value + g_mouse.yawRest;
    while (yaw > PI)
        yaw -= 2.0 * PI;
    while (yaw <= -PI)
        yaw += 2.0 * PI;
    pitch += (double)look[0].m_value + g_mouse.pitchRest;
    pitch = pitch > PI ? PI : pitch < -PI ? -PI : pitch;  // not round to the other side: its limit comes later
    Set(look[2], g_mouse.yawRest, yaw);
    Set(look[0], g_mouse.pitchRest, pitch);
    desired.m_aimAngles = desired.m_lookAngles;
    NoteLook(*this);
}

// P0102. In the frame of the trigger's press, before the look is processed or after.
static unsigned int s_trigger = 0;  // the key or button that shoots, once a press has shown it
void NoteTriggerPress() {
    unsigned int primary = GetSystemMetrics(23 /* SM_SWAPBUTTON */) ? RawInput::BUTTON_RIGHT : RawInput::BUTTON_LEFT;
    unsigned int wanted = s_trigger ? s_trigger : primary;
    RawInput::Event event, press = {};
    unsigned int presses = 0;
    for (long long i = RawInput::GetFirstEventOfFrame(); RawInput::GetSeenEvent(i, event); ++i) {
        if (!event.isDown || (presses && event.code == press.code))
            continue;
        ++presses;
        if (presses == 1 || event.code == wanted)
            press = event;
    }
    if (presses == 1)
        s_trigger = press.code;
    g_press = {CTimer::GetInstance()->GetFrameCounter(), presses != 0, press.x, press.y};
}

// P0160
bool GetTriggerShare(bool isDown, float& share) {
    constexpr unsigned int SHOOTING_TRIGGER = 0xA56E9BB9;  // the signal
    if (GetSignalShare(SHOOTING_TRIGGER, isDown ? SIGNAL_DOWN : SIGNAL_UP, share))
        return true;
    RawInput::Event event;
    bool isKnown = false;
    for (long long i = RawInput::GetFirstEventOfFrame(); RawInput::GetSeenEvent(i, event); ++i) {
        if (event.code != s_trigger || event.isDown != isDown || !s_trigger)
            continue;
        share = GetShareOfFrame(event.time);
        isKnown = true;
    }
    return isKnown;
}

// P0102
bool GetShotTurn(CPawn& pawn, ShotTurn& turn) {
    const CPawnInputListener& listener = pawn.GetInputListener();
    unsigned int frame = CTimer::GetInstance()->GetFrameCounter();
    if (g_look.listener != &listener || g_look.frame != frame || CMountedWeapon::GetCurrentMountedWeapon(&pawn))
        return false;
    double yaw = g_look.yaw, pitch = g_look.pitch;
    if (g_look.isMouse && g_press.frame == frame && g_press.isKnown) {
        const RawInput::Motion taken = RawInput::GetGameMotion().taken;
        double x = g_look.x - (double)(taken.x - g_press.x);  // what had moved by the time of the press
        double down = (double)(taken.y - g_press.y);
        const CProfileSpecificGameConfig* config = listener.m_gamerProfileConfig;
        double y = listener.m_blockLookUpDown ? 0.0 : config && config->m_mouseInvertY ? g_look.y - down : g_look.y + down;
        if ((listener.m_blockLookLeft && x < 0.0) || (listener.m_blockLookRight && x > 0.0))
            x = 0.0;
        double radians = g_look.degrees * RADIANS_PER_DEGREE, all = g_look.deflection, then = all;
        yaw -= (x - g_look.x) * radians;
        pitch += TakeBackRecoil(y * radians, then) - TakeBackRecoil(g_look.y * radians, all);
    }
    float end = (float)(g_look.startPitch + pitch);
    if (!LimitLookPitch(pawn, end))
        return false;
    turn = {(float)yaw, end - g_look.startPitch};
    return true;
}

// P0116 (B0181). 180C39DB0
// While a script lets the player look around without turning the pawn. The original turns by the value times 180 degrees and
// the frame time, so it is given the value that makes that what the mouse moved. UpdateLook, which comes next, takes the
// same movement.
void CPawnInputListener::UpdateCameraOffset(float deltaTime) {
    if (!m_LookIsMouseInput || g_mouse.listener != this || g_mouse.helper)
        return OriginalUpdateCameraOffset(this, deltaTime);
    float upDown = m_lookUpDown, leftRight = m_lookLeftRight;
    m_lookUpDown = (float)(g_mouse.pitch / 180.0 / (double)deltaTime);
    m_lookLeftRight = (float)(g_mouse.yaw / 180.0 / (double)deltaTime);
    OriginalUpdateCameraOffset(this, deltaTime);
    m_lookUpDown = upDown;
    m_lookLeftRight = leftRight;
}

// P0010. 180C3A630
void CPawnInputListener::ResetInputs() {
    OriginalResetInputs(this);
    g_mouse.Forget();
}

// The speed that the player wants. The game has the frame's mean, the next frame starts from what it came to at the end.
static struct {
    CPawnInputListener* listener;
    ndVec_tpl<float, 3> mean, end;
    bool sprintToggled, sprintHeld, isSprinting;  // at the end of the last frame
} g_speed;
constexpr unsigned int SPRINT = 0xEF8055B7, SPRINT_HELD = 0x72158628, SPRINT_ENDS = 0x705E01C7;  // signals
constexpr unsigned int JUMP = 0xA7B30616;

static bool IsSprinting(CPawn* pawn) { return pawn->GetSkills().m_internBool[1] & CPawnSkills::INTERN_SPRINTING; }

static bool IsNear(float a, float b) { return __builtin_fabsf(a - b) < 1e-3f; }  // a stick, worked out twice

static bool IsSame(const ndVec_tpl<float, 3>& a, const ndVec_tpl<float, 3>& b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

// P0158 (B0256). 180C3E5D0
// The original takes the keys that are down at the frame's end for all of it, and the speed that it has come to by the end
// too. So a tap moves the player further the longer the frames are, as does every start, and every stop less far. Here the
// frame is gone through in pieces, each with the keys of its own time and at most 1 ms long while the speed changes, and the pawn moves by the
// mean speed, which takes it where it would be at any frame rate.
void CPawnInputListener::UpdateSpeed(float deltaTime) {
    constexpr float LONGEST_PIECE = 1.0f / 1000.0f, SLIVER = 5e-5f;
    ndVec_tpl<float, 3>& speed = m_pawn->GetDesiredData().m_worldSpeed;
    if (g_speed.listener == this && IsSame(speed, g_speed.mean))
        speed = g_speed.end;  // nobody else has set it since
    const float upDown = m_moveUpDown, leftRight = m_moveLeftRight;
    // Only if what the controller sent is what the pawn is to do: scripts and menus can take it away.
    const bool hasMoments = g_moveInput.count && g_moveInput.frame == CTimer::GetInstance()->GetFrameCounter() &&
                            IsNear(g_moveInput.sent[0], upDown) && IsNear(g_moveInput.sent[1], leftRight);
    const unsigned int count = hasMoments ? g_moveInput.count : 1;
    double x = 0.0, y = 0.0, z = 0.0;  // metres
    bool isMoving = false;
    float sprinted = 0.0f;  // seconds, the last piece
    bool startedSprint = false;

    // P0162. A sprint that a key started or ended in this frame: until then it is as it was.
    const bool isLast = g_speed.listener == this, isSprinting = IsSprinting(m_pawn);
    const bool sprintToggled = m_sprintToggled, sprintHeld = m_sprintHeld;
    float changeShare = 0.0f;
    const bool isStart = isLast && ((sprintToggled && !g_speed.sprintToggled) || (sprintHeld && !g_speed.sprintHeld)) &&
                         (GetSignalShare(SPRINT_HELD, SIGNAL_SENT, changeShare) || GetSignalShare(SPRINT, SIGNAL_SENT, changeShare));
    const bool isEnd = isLast && g_speed.isSprinting && !isSprinting && !isStart &&
                       GetSignalShare(SPRINT_ENDS, SIGNAL_SENT, changeShare);
    float toChange = isStart || isEnd ? changeShare * deltaTime : 0.0f;  // seconds
    if (isStart) {
        m_sprintToggled = g_speed.sprintToggled;
        m_sprintHeld = g_speed.sprintHeld;
    }
    for (unsigned int i = 0; i < count; ++i) {
        float start = 0.0f, end = 1.0f;
        if (hasMoments) {
            start = g_moveInput.moments[i].share;
            end = i + 1 < count ? g_moveInput.moments[i + 1].share : 1.0f;
            if (end <= start && deltaTime > 0.0f)
                continue;
            m_moveUpDown = g_moveInput.moments[i].axis[0];
            m_moveLeftRight = g_moveInput.moments[i].axis[1];
        }
        bool isStarted = false;
        float left = (end - start) * deltaTime;
        const float longest = left / (float)((int)(left / LONGEST_PIECE) + 1) + 1e-7f;
        do {
            const ndVec_tpl<float, 3> before = speed;
            float piece = left < longest ? left : longest;
            if (toChange > 0.0f && toChange < piece)
                piece = toChange;
            toChange -= piece;
            if (isEnd && toChange >= 0.0f && piece > 0.0f) {  // still at the sprint's speed
                x += (double)speed.x * piece;
                y += (double)speed.y * piece;
                z += (double)speed.z * piece;
                left -= piece;
                continue;
            }
            if (isStart && toChange < 0.0f) {
                m_sprintToggled = sprintToggled;
                m_sprintHeld = sprintHeld;
            }
            // From rest the original speeds up as fast as it slows down, for one update.
            if ((before.x == 0.0f || before.y == 0.0f) && !isStarted && piece > SLIVER)
                toChange += piece - SLIVER, piece = SLIVER;
            isStarted = true;
            // The caller counts how long a sprint has lasted, once a frame, and the original ends one that is faster than a
            // walk and has lasted no time. One that began in this frame has lasted for the pieces since.
            if (IsSprinting(m_pawn) && (startedSprint || m_sprintTime == 0.0f)) {
                m_sprintTime += sprinted;
                startedSprint = true;
            }
            OriginalUpdateSpeed(this, piece);
            sprinted = piece;
            if (IsSame(before, speed) && left > piece && !(toChange >= 0.0f && isStart)) {  // so it stays; the timers still have to go on
                OriginalUpdateSpeed(this, left - piece);
                piece = left;
            }
            // Between two speeds it changes evenly, but a sprint has its speed at once.
            const bool isAtOnce = IsSprinting(m_pawn);
            const ndVec_tpl<float, 3>& from = isAtOnce ? speed : before;
            x += 0.5 * ((double)from.x + speed.x) * piece;
            y += 0.5 * ((double)from.y + speed.y) * piece;
            z += 0.5 * ((double)from.z + speed.z) * piece;
            isMoving |= m_movementInputReceived;
            left -= piece;
        } while (left > 0.0f);
    }
    m_moveUpDown = upDown;
    m_moveLeftRight = leftRight;
    if (isStart) {
        m_sprintToggled |= sprintToggled && toChange >= 0.0f;
        m_sprintHeld |= sprintHeld && toChange >= 0.0f;
    }
    g_speed.sprintToggled = m_sprintToggled;
    g_speed.sprintHeld = m_sprintHeld;
    g_speed.isSprinting = IsSprinting(m_pawn);
    g_speed.listener = this;
    g_speed.end = speed;
    if (deltaTime > 0.0f && !IsSame(speed, {(float)(x / deltaTime), (float)(y / deltaTime), (float)(z / deltaTime)})) {
        speed.x = (float)(x / deltaTime);
        speed.y = (float)(y / deltaTime);
        speed.z = (float)(z / deltaTime);
        m_movementInputReceived = isMoving;
    }
    g_speed.mean = speed;
}

// P0162. 180C3A980  A jump begins when the key goes down, not with the frame: see enhanced/input/jump_time.h.
void CPawnInputListener::ProcessJump() {
    const auto isJumping = [this] { return (m_pawn->GetSkills().m_internBool[0] & CPawnSkills::INTERN_JUMPS) != 0; };
    const bool wasJumping = isJumping();
    OriginalProcessJump(this);
    float share;
    if (!wasJumping && isJumping() && GetSignalShare(JUMP, SIGNAL_SENT, share)) {
        const CTimer* timer = CTimer::GetInstance();
        g_jumpTime = {m_pawn, timer->GetFrameCounter(), share * timer->GetFrameGameTime()};
    }
}
