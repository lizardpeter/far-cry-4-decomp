#include "latch/late_latch.h"
#include "code/graphicsrenderer/renderer/framerenderer/rendercontext.h"
#include "latch/latch_input.h"
#include "runtime/settings.h"
#include "tick/blend.h"
#include "tick/tick.h"

FC4_CRT float sqrtf(float x);

using Vec3 = ndVec_tpl<float, 3>;

struct LateLatchFrame {
    const CSceneCamera* camera;  // null: no turning in this frame
    Vec3 pitchAxis;
    double takenX, takenY;  // counts
    LatchTurn turn;
    bool isDecided;
    float yaw, pitch;  // radians, once decided
};
static struct {
    LateLatchFrame note;
    unsigned int camera;  // its index; the original can have another address in each frame
} s_ticks[2];                     // the engine thread's: of the last two ticks, the older first
static LateLatchFrame s_noted;    // the engine thread's
static LateLatchFrame s_current;  // the render thread's, but for the hand-over

void LateLatchNote(const CSceneCamera& camera, const Vec3& pitchAxis, CPawn& pawn) {
    if (!g_settings.late_latch || !LatchTurnPerCount(pawn, s_noted.turn))
        return;
    s_noted.camera = &camera;
    s_noted.pitchAxis = pitchAxis;
    const LatchCounts taken = LatchCountsTaken();
    s_noted.takenX = (double)taken.x;
    s_noted.takenY = (double)taken.y;
}

void LateLatchEndTick() {
    s_ticks[0] = s_ticks[1];
    s_ticks[1].note = s_noted;
    s_ticks[1].camera = s_noted.camera ? Blend::GetCameraIndex(s_noted.camera) : ~0u;
    s_noted.camera = nullptr;
}

void LateLatchForget() {
    s_ticks[0].note.camera = s_ticks[1].note.camera = nullptr;
}

// What a tick would have noted if it had ended where the frame looks
static LateLatchFrame BetweenTicks() {
    const LateLatchFrame &older = s_ticks[0].note, &newer = s_ticks[1].note;
    LateLatchFrame frame = newer;
    float share = 1.0f;
    if (newer.camera)
        frame.camera = Blend::GetCamera(s_ticks[1].camera, share);
    if (!frame.camera || share >= 1.0f)
        return frame;
    if (!older.camera || s_ticks[0].camera != s_ticks[1].camera) {
        frame.camera = nullptr;  // what the older place knew of the mouse isn't known
        return frame;
    }
    const auto mix = [share](auto a, auto b) { return a + (b - a) * share; };
    frame.takenX = mix(older.takenX, newer.takenX);
    frame.takenY = mix(older.takenY, newer.takenY);
    // to the same limits, from another place; the turn for a count is the newest
    frame.turn.up = mix(older.turn.up, newer.turn.up);
    frame.turn.down = mix(older.turn.down, newer.turn.down);
    Vec3 axis = older.pitchAxis * (1.0f - share) + newer.pitchAxis * share;
    const float length = sqrtf(axis.x * axis.x + axis.y * axis.y + axis.z * axis.z);
    frame.pitchAxis = length > 0.5f ? axis * (1.0f / length) : newer.pitchAxis;
    return frame;
}

// The scene cameras are kept twice: what the engine thread wrote to becomes the renderer's copy at the hand-over, and it
// writes to the other one next. So the address noted is the one that the renderer reads the camera from.
void LateLatchHandOver() {
    if (Ticks::AreOn()) {
        s_current = BetweenTicks();
        return;
    }
    s_current = s_noted;
    s_noted.camera = nullptr;  // a frame without a new note, as in a paused game, isn't turned
}

static float Clamp(float value, float lowest, float highest) {
    return value < lowest ? lowest : value > highest ? highest : value;
}

bool LateLatchIsPlayers(const CSceneCamera& camera) { return s_current.camera == &camera; }

bool LateLatchTurn(const CSceneCamera& camera, Vec3& front, Vec3& up) {
    if (!LateLatchIsPlayers(camera))
        return false;
    LateLatchFrame& frame = s_current;
    if (!frame.isDecided) {
        const LatchCounts now = LatchCountsSoFar();
        const float x = static_cast<float>(now.x - frame.takenX), y = static_cast<float>(now.y - frame.takenY);
        frame.yaw = Clamp(x * frame.turn.yawPerCount, -frame.turn.right, frame.turn.left);
        frame.pitch = Clamp(y * frame.turn.pitchPerCount, -frame.turn.down, frame.turn.up);
        frame.isDecided = true;
    }
    if (frame.yaw == 0.0f && frame.pitch == 0.0f)
        return false;
    // As the simulation would: the pitch is in the pawn's animation, the yaw turns all of the pawn about the world's z.
    const Vec3 worldUp(0, 0, 1);
    front = LateLatchRotate(LateLatchRotate(camera.m_frontVector, frame.pitchAxis, frame.pitch), worldUp, frame.yaw);
    up = LateLatchRotate(LateLatchRotate(camera.m_upVector, frame.pitchAxis, frame.pitch), worldUp, frame.yaw);
    return true;
}

Vec3 LateLatchRotate(const Vec3& v, const Vec3& axis, float angle) {
    const float half = sinf(angle * 0.5f);
    const float versine = 2.0f * half * half;  // 1 - cos, exact for small angles too
    const Vec3 side = Cross(axis, v);
    return v + side * sinf(angle) + Cross(axis, side) * versine;
}

// What was drawn last, newest first. CControlCamera has a constructor, so there is only room for them here.
struct LateLatchDrawnCamera {
    bool isValid;
    bool isTurned;
    Vec3 position, front, up;  // as drawn
    alignas(16) char simulated[sizeof(CControlCamera)];

    __forceinline const CControlCamera& Simulated() const { return *reinterpret_cast<const CControlCamera*>(simulated); }
    __forceinline bool Is(const CControlCamera& camera) const {
        return isValid && !(position != camera.GetPosition()) && !(front != camera.GetFrontVector()) &&
               !(up != camera.GetUpVector());
    }
};
static LateLatchDrawnCamera s_drawn[2];

void LateLatchDrawn(const CControlCamera& drawn, const CControlCamera& simulated) {
    s_drawn[1] = s_drawn[0];
    LateLatchDrawnCamera& now = s_drawn[0];
    now.isValid = true;
    now.position = drawn.GetPosition();
    now.front = drawn.GetFrontVector();
    now.up = drawn.GetUpVector();
    now.isTurned = now.front != simulated.GetFrontVector() || now.up != simulated.GetUpVector();
    memcpy(now.simulated, &simulated, sizeof(CControlCamera));
}

bool LateLatchSimulatedView(const CRenderView3dContext& view, LateLatchView& simulated) {
    if (!s_drawn[0].Is(view.m_renderCamera))
        return false;
    const bool hasPrevious = s_drawn[1].Is(view.m_renderCameraPrevious);
    if (!s_drawn[0].isTurned && !(hasPrevious && s_drawn[1].isTurned))
        return false;
    simulated.camera = &s_drawn[0].Simulated();
    simulated.previous = hasPrevious ? &s_drawn[1].Simulated() : &view.m_renderCameraPrevious;
    return true;
}
