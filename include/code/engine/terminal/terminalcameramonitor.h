// CTerminalCameraMonitor: which camera a terminal looks through, and those it looked through before (partial).
#pragma once
#include "code/core/strings/pathid.h"
#include "code/engine/entity/entity.h"
#include "code/engine/entity/entityarchetypeid.h"

class CCameraComponent;

class CTerminalCameraMonitor {
public:
    void Reset();
    void SetFocus(EntityId entity);  // what the camera follows
    void SetCamera(TEntityHandle<CEntity> camera, bool unk, bool unk2);
    void SetCamera(CEntityArchetypeId archetype, bool unk, bool unk2, float unk3);
    void SetCamera(CPathID archetype, bool unk, bool unk2, float unk3);
    void SetPreviousCamera();
    bool OnCameraUnloaded(CCameraComponent* camera);
    void LockCamera();
    void UnlockCamera();
    CCameraComponent* GetCamera();  // null without one that is loaded
    EntityId GetCameraId() const;
    __forceinline EntityId InlineGetCameraId() const {  // our name: for CTerminal, where it is inlined
        EntityId id;
        if (const SCameraInstance* instance = GetInstance())
            id = instance->m_camera.GetId();
        return id;
    }
    CPathID GetCameraArchetypeResId() const;
    void UpdateSoundCallbackValues();

private:
    struct SCameraInstance {
        TEntityHandle<CEntity> m_camera;  // our names
        CPathID m_archetypeResId;
        bool m_isOurs;  // made by the monitor, which then removes it, too
    };

    bool CreateCameraInstance(CPathID archetype);
    __forceinline const SCameraInstance* GetInstance() const {  // our name
        return m_current >= 0 && (uint32)m_current < m_cameras.Size() ? &m_cameras[m_current] : nullptr;
    }

    char unk_000[0xA8];
    int m_current;  // our names; -1 for none
    bool m_isLocked;
    ndVector<SCameraInstance> m_cameras;

    static __forceinline void CheckLayout() {
        FC4_SIZE(SCameraInstance, 0x18);
        FC4_OFFSET(CTerminalCameraMonitor, m_current, 0xA8);
        FC4_OFFSET(CTerminalCameraMonitor, m_isLocked, 0xAC);
        FC4_OFFSET(CTerminalCameraMonitor, m_cameras, 0xB0);
    }
};
