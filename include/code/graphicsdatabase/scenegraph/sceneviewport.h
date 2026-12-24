// code/graphicsdatabase/scenegraph/sceneviewport.h (partial) and what the renderer keeps for each viewport
#pragma once
#include "code/graphicsdatabase/scenegraph/scenecamera.h"
#include "code/graphicstoolbox/controlcamera.h"

class ISceneObjectPrivateData {
public:
    virtual ~ISceneObjectPrivateData();
};

// The renderer's side of a scene object: one slot for each kind of private data.
class CSceneObjectPrivateDataHolder {
public:
    template <typename T>
    __forceinline T* Get() const { return static_cast<T*>(m_data[T::ms_privateDataHandle]); }  // our name

private:
    uint64 unk_0;
    ISceneObjectPrivateData* m_data[1];
};

class CSceneViewportPrivateData : public ISceneObjectPrivateData {
public:
    FC4_EXTERN_MEMBER uint32 ms_privateDataHandle;

    ndVec_tpl<int, 2> m_viewportPosition;
    ndVec_tpl<int, 2> m_viewportSize;
    CControlCamera m_cullingCamera;
    CControlCamera m_renderCamera;  // inverted depth
    CControlCamera m_renderPreviousCamera;
    float m_gameDeltaTime;

    static __forceinline void CheckLayout() {
        FC4_OFFSET(CSceneViewportPrivateData, m_viewportPosition, 8);
        FC4_OFFSET(CSceneViewportPrivateData, m_cullingCamera, 0x20);
        FC4_OFFSET(CSceneViewportPrivateData, m_gameDeltaTime, 0xC80);
    }
};

class CSceneViewport {
public:
    __forceinline const CSceneObjectHandle<CSceneCamera>& GetCameraHandle() const { return m_cameraHandle; }

    void* m_vtable;  // our name
    CSceneObjectPrivateDataHolder* m_privateDataHolder;
    CSceneObjectHandle<CSceneCamera> m_cameraHandle;
    char unk_14[0x38 - 0x14];
    bool m_updateCullingCamera;
    bool m_updateRenderingCamera;
};
FC4_OFFSET(CSceneViewport, m_cameraHandle, 0x10);
FC4_OFFSET(CSceneViewport, m_updateCullingCamera, 0x38);
