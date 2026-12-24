// code/game/camera/cameragamecomponent.h (partial)
#pragma once
#include "code/core/containers/vector.h"
#include "code/core/mem/memmng.h"
#include "code/engine/entity/component/cameracomponent.h"

// code/game/network/cameranetworkcomponent.h
class CCameraNetworkComponent : public CCameraComponent {
public:
    char m_netSimulationCameraHandler[0x30];
};
FC4_SIZE(CCameraNetworkComponent, 0xE0);

// A camera that can be made to look at something for a while.
class CCameraGameComponent : public CCameraNetworkComponent {
public:
    virtual void SetFocus(TEntityHandle<CEntity> entity);

    // Back to the camera's own rotation, over a second.
    void StopLookAt();
    void UpdateLookAt(float deltaTime);
    // Turns quat towards what is looked at, as seen from vOrigin.
    void BlendLookAnglesWithLookAt(const ndVec_tpl<float, 3>& vOrigin, Gear::Quaternion4<float>& quat);
    __forceinline bool IsLookingAt() const { return m_lookAtInfo.Size() != 0; }  // our name; true while it blends back too

private:
    // One of the rotations that are blended by weight.
    struct SLookAt {
        EntityId m_entity;
        ndVec_tpl<float, 3> m_pos;  // where the entity was last, or what to look at without one
        bool m_lookat;              // false: stands for the camera's own rotation
        float m_weight;
        float m_targetWeight;
        float m_blendTimeRemaining;  // of a second
        float m_startWeightBlend;

        __forceinline SLookAt() : m_pos(0, 0, 0), m_lookat(false), m_blendTimeRemaining(1.0f) {}
        static __forceinline void* operator new(size_t size) { return CMemMng::NMalloc((uint32)size, 0); }
        static __forceinline void operator delete(void* p) { CMemMng::NFree(p); }
    };
    struct LookAtVector : ndVector<SLookAt*> {  // our name: gives access to the vector's own functions
        using ndVector<SLookAt*>::MoreItems;
        void EraseAt(uint32 i);
    };

    SLookAt* AddNoLookAt();
    void StartBlendAllToZero();
    void DeleteAllLookAts();  // our name

    ndVector<SLookAt*> m_lookAtInfo;
};
FC4_SIZE(CCameraGameComponent, 0xF0);
