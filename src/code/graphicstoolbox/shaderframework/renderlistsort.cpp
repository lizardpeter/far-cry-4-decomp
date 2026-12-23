#include "code/graphicstoolbox/shaderframework/renderlistsort.h"

// MSVC 2010's sorts. The linker folded those over any pointer into one, whose name this is.
namespace std {
template <class Arg1, class Arg2, class Result, class Function = Result(__cdecl*)(Arg1, Arg2)>
class pointer_to_binary_function {
public:
    __forceinline explicit pointer_to_binary_function(Function function) : m_function(function) {}

protected:
    Function m_function;
};
template <class RanIt, class Diff, class Pr> void _Sort(RanIt first, RanIt last, Diff ideal, Pr pred);
template <class BidIt, class Pr> void stable_sort(BidIt first, BidIt last, Pr pred);
}  // namespace std

namespace RenderListSort {
static const int layerSortedByDepth = -777;  // our name

static __forceinline float Abs(float x) { return __builtin_fabsf(x); }
static __forceinline float Floor(float x) {  // floorf, as the original's compiler expands it
    int i = static_cast<int>(x);
    if (i == static_cast<int>(0x80000000) || static_cast<float>(i) == x)
        return x;
    return static_cast<float>(i - (x < 0));
}

// 18014DD50  code/graphicstoolbox/shaderframework/renderlistsort.cpp:15
template <class Job> bool PredRenderJobSortShader(const Job* a, const Job* b) {
    if (a->m_shaderID != b->m_shaderID)
        return a->m_shaderID < b->m_shaderID;
    if (a->m_parameterProviders[0] != b->m_parameterProviders[0])
        return a->m_parameterProviders[0] < b->m_parameterProviders[0];
    return a->m_geometryProvider < b->m_geometryProvider;
}

// 18014DD80  code/graphicstoolbox/shaderframework/renderlistsort.cpp:35
template <class Job> bool PredRenderJobSortLayerShader(const Job* a, const Job* b) {
    if (a->m_layerId != b->m_layerId)
        return a->m_layerId < b->m_layerId;
    if (a->m_layerId == layerSortedByDepth && Abs(a->m_sortingZ - b->m_sortingZ) >= 0.5f)
        return a->m_sortingZ < b->m_sortingZ;
    return PredRenderJobSortShader(a, b);
}

// 18014DE00  code/graphicstoolbox/shaderframework/renderlistsort.cpp:69
template <class Job> bool PredRenderJobSortFrontToBackShader(const Job* a, const Job* b) {
    if (a->m_layerId != b->m_layerId)
        return a->m_layerId < b->m_layerId;
    if (Abs(a->m_sortingZ - b->m_sortingZ) < 0.5f)
        return a->m_shaderID < b->m_shaderID;
    return a->m_sortingZ < b->m_sortingZ;
}

// 18014DE60  code/graphicstoolbox/shaderframework/renderlistsort.cpp:89
template <class Job> bool PredRenderJobSortFrontToBack(const Job* a, const Job* b) {
    if (a->m_layerId != b->m_layerId)
        return a->m_layerId < b->m_layerId;
    return a->m_sortingZ < b->m_sortingZ;
}

// 18014DEC0  code/graphicstoolbox/shaderframework/renderlistsort.cpp:102
template <class Job> bool PredRenderJobSortBackToFrontShader(const Job* a, const Job* b) {
    if (a->m_layerId != b->m_layerId)
        return a->m_layerId < b->m_layerId;
    if (Floor(a->m_sortingZ) == Floor(b->m_sortingZ))
        return a->m_shaderID < b->m_shaderID;
    return a->m_sortingZ > b->m_sortingZ;
}

// 18014DE90  code/graphicstoolbox/shaderframework/renderlistsort.cpp:122
template <class Job> bool PredRenderJobSortBackToFront(const Job* a, const Job* b) {
    if (a->m_layerId != b->m_layerId)
        return a->m_layerId < b->m_layerId;
    return a->m_sortingZ > b->m_sortingZ;
}

typedef std::pointer_to_binary_function<const unsigned long*, const unsigned long*, bool> TPred;

static __forceinline void SortBy(bool (*pred)(const CRenderJob*, const CRenderJob*), CRenderJob** begin, CRenderJob** end) {
    unsigned long** first = reinterpret_cast<unsigned long**>(begin);
    unsigned long** last = reinterpret_cast<unsigned long**>(end);
    std::_Sort(first, last, static_cast<long long>(last - first),
               TPred(reinterpret_cast<bool (*)(const unsigned long*, const unsigned long*)>(pred)));
}

// 18015E270  code/graphicstoolbox/shaderframework/renderlistsort.cpp:195
void Sort(ESortMethod sortMethod, CRenderJob** begin, CRenderJob** end) {
    switch (sortMethod) {
    case ESortMethod_Shader:
        SortBy(PredRenderJobSortShader<CRenderJob>, begin, end);
        break;
    case ESortMethod_Layer_Shader:
        SortBy(PredRenderJobSortLayerShader<CRenderJob>, begin, end);
        break;
    case ESortMethod_FrontToBack_Shader:
        SortBy(PredRenderJobSortFrontToBackShader<CRenderJob>, begin, end);
        break;
    case ESortMethod_FrontToBack:
        SortBy(PredRenderJobSortFrontToBack<CRenderJob>, begin, end);
        break;
    case ESortMethod_BackToFront:
        SortBy(PredRenderJobSortBackToFront<CRenderJob>, begin, end);
        break;
    case ESortMethod_BackToFront_Shader:
        SortBy(PredRenderJobSortBackToFrontShader<CRenderJob>, begin, end);
        break;
    case ESortMethod_BackToFrontStable:
        std::stable_sort(reinterpret_cast<unsigned long**>(begin), reinterpret_cast<unsigned long**>(end),
                         TPred(reinterpret_cast<bool (*)(const unsigned long*, const unsigned long*)>(
                             PredRenderJobSortBackToFront<CRenderJob>)));
        break;
    default:
        break;
    }
}
}  // namespace RenderListSort
