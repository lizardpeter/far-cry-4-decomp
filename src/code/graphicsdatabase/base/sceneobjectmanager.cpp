// code/graphicsdatabase/base/sceneobjectmanager.cpp (partial)
#include "code/graphicsdatabase/base/sceneobjectmanager.h"

// 1801C2B00  sceneobjectmanager.cpp:81
void CSceneObjectManager::Synchronize() {
    ISceneObjectTypeInfo** end = m_typeInfos.End();
    for (ISceneObjectTypeInfo** type = m_typeInfos.Begin(); type != end; ++type)
        (*type)->Synchronize();
    m_bufferIndex = (m_bufferIndex - 1) & 1;
}
