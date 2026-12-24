// code/graphicsdatabase/base/sceneobjectmanager.h (partial): all kinds of scene objects
#pragma once
#include "code/core/basic/singleton.h"
#include "code/core/containers/vector.h"

class ISceneObjectTypeInfo {  // our name
public:
    virtual ~ISceneObjectTypeInfo();
    virtual void unk_08();
    virtual void unk_10();
    virtual void unk_18();
    virtual void unk_20();
    virtual void unk_28();
    virtual void unk_30();
    virtual void unk_38();
    virtual void unk_40();
    virtual void Synchronize();  // what the game changed becomes the renderer's copies
};

class CSceneObjectManager {
    FC4_SINGLETON(CSceneObjectManager)
    // On the engine's thread, while the render thread waits for its next frame.
    void Synchronize();

private:
    uint64 unk_00;
    ndVector<ISceneObjectTypeInfo*> m_typeInfos;  // our name
    char unk_18[0x48 - 0x18];
    uint32 m_bufferIndex;  // our name: 0 and 1 in turn

    static __forceinline void CheckLayout() {
        FC4_OFFSET(CSceneObjectManager, m_typeInfos, 8);
        FC4_OFFSET(CSceneObjectManager, m_bufferIndex, 0x48);
    }
};
