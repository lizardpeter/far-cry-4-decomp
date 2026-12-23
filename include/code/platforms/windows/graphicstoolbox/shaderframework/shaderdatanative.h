// What is kept of a compiled shader: the D3D11 object and which parameters go to which registers (partial).
#pragma once
#include "code/graphicstoolbox/shadercache/shadercache.h"

#define FC4_SHADER_DATA(Class, Size)                          \
    class Class : public CShaderCache::CCacheableData {      \
    public:                                                   \
        Class();                                              \
        virtual ~Class();                                     \
        void Initialize(const uint32* code, unsigned int size); \
                                                              \
    private:                                                  \
        unsigned char unk_10[Size - 0x10];                    \
    };                                                        \
    FC4_SIZE(Class, Size)

FC4_SHADER_DATA(CVertexShaderData, 0x130);
FC4_SHADER_DATA(CPixelShaderData, 0x108);
FC4_SHADER_DATA(CComputeShaderData, 0x108);
FC4_SHADER_DATA(CGeometryShaderData, 0x108);
FC4_SHADER_DATA(CHullShaderData, 0x108);
FC4_SHADER_DATA(CDomainShaderData, 0x108);
#undef FC4_SHADER_DATA
