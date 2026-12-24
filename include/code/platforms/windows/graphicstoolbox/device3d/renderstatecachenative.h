// CRenderStateCacheNative: the Direct3D state objects of every set of render states used so far, by the states' hash.
#pragma once
#include "code/core/containers/vectormap.h"
#include "code/graphicstoolbox/device3d/com_ptr.h"
#include "code/graphicstoolbox/renderstates.h"
#include "external/d3d11/d3d11.h"

struct CRenderStatesNativeObjects {
    __forceinline CRenderStatesNativeObjects() {}
    __forceinline CRenderStatesNativeObjects(const CRenderStatesNativeObjects& other)
        : m_blendState(other.m_blendState),
          m_depthStencilState(other.m_depthStencilState),
          m_rasterizerState(other.m_rasterizerState) {}
    ~CRenderStatesNativeObjects();
    CRenderStatesNativeObjects& operator=(const CRenderStatesNativeObjects& other);

    // Null for states that don't set any of an object's: what is bound then stays.
    com_ptr<ID3D11BlendState> m_blendState;
    com_ptr<ID3D11DepthStencilState> m_depthStencilState;
    com_ptr<ID3D11RasterizerState> m_rasterizerState;
};

class CRenderStateCacheNative {
public:
    const CRenderStatesNativeObjects& GetRenderStatesNative(uint64 id, const CRenderStates& states);

private:
    ID3D11BlendState* BuildBlendStateObject(const CRenderStates& states);
    ID3D11DepthStencilState* BuildDepthStencilStateObject(const CRenderStates& states);
    ID3D11RasterizerState* BuildRasterizerStateObject(const CRenderStates& states);

public:
    ndVectorMap<uint64, CRenderStatesNativeObjects> m_nativeObjects;  // our name; never emptied
};
