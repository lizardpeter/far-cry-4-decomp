// code/graphicsdatabase/scenegraph/scenecamera.h (partial), and what it needs of code/graphicsdatabase/base
#pragma once
#include "code/graphicstoolbox/camera/simplecamera.h"

class CSceneObjectPrivateDataHolder;
class CSceneCamera;

// Scene objects are kept twice: the game changes the originals while the renderer reads last frame's copies.
template <typename T>
class CSceneObjectHandle {
public:
    uint32 m_unionHandle;  // index: 24 bits, generation: 8

    __forceinline uint32 GetIndex() const { return m_unionHandle & 0xFFFFFF; }
    __forceinline T& ModifyOriginal() const { return T::ms_typeInfo.m_objectList.ModifyOriginal(*this, true); }
    __forceinline const T& ReadOriginal() const { return T::ms_typeInfo.m_objectList.ReadOriginal(*this); }
    __forceinline const T& ReadCopy() const { return T::ms_typeInfo.m_objectList.ReadCopy(*this); }
    __forceinline bool IsCopyValid() const { return T::ms_typeInfo.m_objectList.IsCopyValid(*this); }  // our name
};

template <typename T>
class CSceneObjectContainer {
public:
    // The first change in a frame gives the original memory of its own (copied from the last frame's if doCopy).
    T& ModifyOriginal(const CSceneObjectHandle<T>& handle, bool doCopy);
    __forceinline const T& ReadOriginal(const CSceneObjectHandle<T>& handle) const {
        return *m_originals->m_nodes[handle.GetIndex()];
    }
    __forceinline const T& ReadCopy(const CSceneObjectHandle<T>& handle) const {
        return *m_copies->m_nodes[handle.GetIndex()];
    }
    __forceinline bool IsCopyValid(const CSceneObjectHandle<T>& handle) const {
        return handle.GetIndex() != 0xFFFFFF && handle.GetIndex() < m_copies->m_size && m_copies->m_nodes[handle.GetIndex()];
    }

private:
    struct CSceneObjectContainerContext {
        T** m_nodes;
        uint32 m_size;
    };
    char unk_00[0x10];
    CSceneObjectContainerContext* m_originals;
    CSceneObjectContainerContext* m_copies;
};

template <typename T>
class CSceneObjectTypeInfo {
public:
    char unk_00[0x30];
    CSceneObjectContainer<T> m_objectList;
};

class CSceneObject {
public:
    CSceneObjectPrivateDataHolder* m_privateDataHolder;
};

class CSceneCamera : public CSceneObject, public CSimpleCamera {
public:
    FC4_EXTERN_MEMBER CSceneObjectTypeInfo<CSceneCamera> ms_typeInfo;

    CSceneCamera& operator=(const CSceneCamera& camera);

    float m_waterLevelAdjustment;
    float m_underWaterLevel;
    bool m_isUnderWater;
    bool m_isFullyUnderWater;
    float m_underwaterBlend;
    bool m_ignoreUnderWater;
};
FC4_OFFSET(CSceneCamera, m_waterLevelAdjustment, 0x9C);
FC4_SIZE(CSceneCamera, 0xB0);
