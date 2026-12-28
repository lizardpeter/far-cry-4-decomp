// The little of the game that enhanced/external/cJSON and enhanced/code/graphicstoolbox/png.cpp need, for a native build with sanitizers.
#pragma once
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>
typedef unsigned long long uint64;
#define FC4_EXTERN extern
#define FC4_SIZE(cls, size)
template <class T> struct ndStringBase : std::string {
    ndStringBase(const char* s) : std::string(s ? s : "") {}
};
template <class T> struct ndVector : std::vector<T> {
    void InlinePushBack(const T& v) { this->push_back(v); }
};
namespace Gear {
template <class A, class B> using SacPair = std::pair<A, B>;
}
struct CMemMng {
    static void* NMalloc(unsigned size, unsigned) { return malloc(size); }
    static void NFree(void* p) { free(p); }
};
struct CDataBlob {
    void* m_data;
    unsigned m_size;
};
