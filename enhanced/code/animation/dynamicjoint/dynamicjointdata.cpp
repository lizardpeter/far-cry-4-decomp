#include "framepacing/framerate.h"
#include "runtime/enhanced.h"

FC4_CRT float powf(float x, float y);
class CVector3 {
public:
    float x, y, z, w;
};
class CRigidTransform {
public:
    float m_rotation[4], m_position[4];
};
class CDynamicJoint {  // partial; our names
public:
    char unk_00[0x18];
    float m_inertia, m_damping;
};

class CDynamicJointData {  // partial; our names
    void UpdatePointMass(float deltaTime, const CRigidTransform& transform, const CDynamicJoint& joint, const CVector3& a,
                         const CVector3& b, const CVector3& c);

    float m_velocity[4];      // of the part it hangs from
    float m_lastPosition[4];
    float m_speed[4], m_direction[4];
    float m_acceleration[4];  // smoothed
};

FC4_ORIGINAL(void, OriginalUpdatePointMass,
             "?UpdatePointMass@CDynamicJointData@@AEAAXMAEBVCRigidTransform@@AEBVCDynamicJoint@@AEBVCVector3@@22@Z",
             CDynamicJointData* self, float deltaTime, const CRigidTransform& transform, const CDynamicJoint& joint, const CVector3& a,
             const CVector3& b, const CVector3& c);

// P0165 (B0165). 1804ED060
// Straps and tails follow the acceleration of what they hang from: 0.9 of the last frame's and 0.1 of the new one. The original
// is told such a last one that its result is that of a share for the frame's length.
void CDynamicJointData::UpdatePointMass(float deltaTime, const CRigidTransform& transform, const CDynamicJoint& joint,
                                        const CVector3& a, const CVector3& b, const CVector3& c) {
    if (deltaTime > 0.0f) {
        float moved[3];
        bool isFar = false;
        for (int i = 0; i < 3; ++i) {
            moved[i] = transform.m_position[i] - m_lastPosition[i];
            isFar |= __builtin_fabsf(moved[i]) > 100.0f;  // it was put there
        }
        const float share = ShareForFrame(0.1, deltaTime);
        const float scale = -powf(joint.m_damping, deltaTime) * joint.m_inertia / deltaTime;
        for (int i = 0; i < 3; ++i) {
            const float now = scale * ((isFar ? 0.0f : moved[i] / deltaTime) - m_velocity[i]);
            m_acceleration[i] = ((1.0f - share) * m_acceleration[i] + (share - 0.1f) * now) / 0.9f;
        }
    }
    OriginalUpdatePointMass(this, deltaTime, transform, joint, a, b, c);
}
