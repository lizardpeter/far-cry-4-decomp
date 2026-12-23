#pragma once
#include "code/graphicstoolbox/shaderframework/renderjob.h"

namespace RenderListSort {
enum ESortMethod {
    ESortMethod_Shader,
    ESortMethod_Layer_Shader,
    ESortMethod_FrontToBack_Shader,
    ESortMethod_FrontToBack,
    ESortMethod_BackToFront,
    ESortMethod_BackToFront_Shader,
    ESortMethod_FrontToBack_OcclusionTest,
    ESortMethod_PixelCounter,
    ESortMethod_BackToFrontStable,
    ESortMethod_Unsorted,
};

void Sort(ESortMethod sortMethod, CRenderJob** begin, CRenderJob** end);
}  // namespace RenderListSort
