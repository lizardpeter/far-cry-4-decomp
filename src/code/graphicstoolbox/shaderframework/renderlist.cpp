#include "code/graphicstoolbox/shaderframework/renderlist.h"
#include "code/platforms/windows/graphicstoolbox/shaderframework/shaderhandlermanagernative.h"

class CRenderListJobManager {
public:
    void ReleaseRenderListJob(CRenderListJob* job);
    __forceinline static CRenderListJobManager* GetInstance() { return ms_instance; }

protected:
    FC4_EXTERN_MEMBER CRenderListJobManager* ms_instance;
};

// 180151500  code/graphicstoolbox/shaderframework/renderlist.cpp:105
CRenderList::CRenderList(bool, RenderListSort::ESortMethod, const char*)
    : m_renderJobs(), m_renderListJob(nullptr), m_shaderHandlers(), m_abortedRenderJobs(0), m_hasBeenScheduled(false),
      m_waitForPreviousDraw(false), m_drawStarted(false) {}

// 180156E60  code/graphicstoolbox/shaderframework/renderlist.cpp:122
CRenderList::~CRenderList() {
    if (m_renderListJob)
        CRenderListJobManager::GetInstance()->ReleaseRenderListJob(m_renderListJob);
    m_shaderHandlers.ClearAndFree();
    m_renderJobs.ClearAndFree();
}

// 18015A6B0  code/graphicstoolbox/shaderframework/renderlist.cpp:133
void CRenderList::Clear() {
    m_hasBeenScheduled = false;
    m_shaderHandlers.Resize(0);
    m_renderJobs.Resize(0);
}

// 180156EA0  code/graphicstoolbox/shaderframework/renderlist.cpp:177
void CRenderList::AddRenderJob(CRenderJob& renderJob, int layerId, float sortingZ, const IShaderParameterProvider** const,
                               unsigned int) {
    if (renderJob.m_shaderID) {
        renderJob.m_layerId = layerId;
        renderJob.m_sortingZ = sortingZ;
        m_renderJobs.Add(&renderJob);
    }
}

// 18015A6E0  code/graphicstoolbox/shaderframework/renderlist.cpp:276
void CRenderList::RetrieveShaderHandlers(uint64 commonOptions) {
    m_shaderHandlers.Resize((m_renderJobs.Size() + 15) & ~15u);
    CShaderHandler** shaderHandler = m_shaderHandlers.Begin();
    for (CRenderJob **i = m_renderJobs.Begin(), **end = m_renderJobs.End(); i != end; ++i) {
        (*i)->m_shaderID |= commonOptions;
        *shaderHandler++ = CShaderHandlerManager::GetInstance()->GetShaderHandler((*i)->m_shaderID, true, false, false, false);
    }
}

// 18015FA40  code/graphicstoolbox/shaderframework/renderlist.cpp:361
void CRenderList::SortAndRetrieve(RenderListSort::ESortMethod sortMethod, uint64 commonOptions) {
    RenderListSort::Sort(sortMethod, m_renderJobs.Begin(), m_renderJobs.End());
    RetrieveShaderHandlers(commonOptions);
}

// 180158C90  code/graphicstoolbox/shaderframework/renderlist.cpp:849
void CRenderList::AsyncDraw() { m_drawStarted = false; }
