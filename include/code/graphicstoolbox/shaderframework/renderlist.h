// CRenderList: the draws of one pass, sorted, with their shaders.
#pragma once
#include "code/core/containers/vector.h"
#include "code/graphicstoolbox/shaderframework/renderlistsort.h"

class CRenderListJob;
class CShaderHandler;

class CRenderList {
public:
    CRenderList(bool asynchronous, RenderListSort::ESortMethod sortMethod, const char* name);
    ~CRenderList();

    void Clear();
    void AddRenderJob(CRenderJob& renderJob, int layerId, float sortingZ, const IShaderParameterProvider** const providers,
                      unsigned int providerCount);
    void SortAndRetrieve(RenderListSort::ESortMethod sortMethod, uint64 commonOptions);
    void AsyncDraw();

private:
    void RetrieveShaderHandlers(uint64 commonOptions);

protected:
    ndVector<CRenderJob*> m_renderJobs;
    CRenderListJob* m_renderListJob;
    ndVector<CShaderHandler*> m_shaderHandlers;  // of the job at the same place; null while the shader isn't loaded
    unsigned int m_abortedRenderJobs;
    bool m_hasBeenScheduled;
    bool m_waitForPreviousDraw;
    bool m_drawStarted;

    friend struct RenderListLayout;
};
struct RenderListLayout {  // ours
    FC4_OFFSET(CRenderList, m_shaderHandlers, 0x18);
    FC4_OFFSET(CRenderList, m_hasBeenScheduled, 0x2c);
};
