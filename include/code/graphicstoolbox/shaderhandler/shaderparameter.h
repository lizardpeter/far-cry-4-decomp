// code/graphicstoolbox/shaderhandler (partial): the values a shader reads from a constant buffer, and the object that
// owns them. Setting a value only marks the owner; the next draw that uses the owner copies them all to the GPU
// (UpdateConstantBuffer).
#pragma once
#include "code/core/math/matrix.h"

namespace Device3D {
class IDeviceObject;
}
class CConstantBuffer;
class CTexture;

class IShaderParameterProvider {
protected:
    void UpdateConstantBuffer(Device3D::IDeviceObject& device) const;

    uint32 m_descriptorIndex;  // our names from here on
    uint32 unk_4;
    mutable bool m_isPersistent;
    mutable bool m_isDirty;
    mutable CConstantBuffer* m_constantBuffer;
    char unk_18[8];

    static __forceinline void CheckLayout() {
        FC4_OFFSET(IShaderParameterProvider, m_isPersistent, 8);
        FC4_OFFSET(IShaderParameterProvider, m_constantBuffer, 0x10);
    }
};
FC4_SIZE(IShaderParameterProvider, 0x20);

class CShaderParameterBase {  // our name
public:
    __forceinline void SetDirty() { reinterpret_cast<bool*>(this)[m_dirtyOffset] = true; }

private:
    uint64 unk_0;
    short m_dirtyOffset;  // from here to the owner's flag
};

template <typename T>
class alignas(16) CShaderParameter : public CShaderParameterBase {
public:
    // Writing one element marks the owner too.
    __forceinline float& operator()(uint32 i) {
        SetDirty();
        return reinterpret_cast<float*>(&m_value)[i];
    }
    __forceinline CShaderParameter& operator=(const T& value) {
        SetDirty();
        m_value = value;
        return *this;
    }

    alignas(16) T m_value;
};

// Shaders read matrices by columns.
template <>
class alignas(16) CShaderParameter<Matrix44_tpl<float>> : public CShaderParameterBase {
public:
    __forceinline float operator()(uint32 row, uint32 column) {
        SetDirty();  // the original has no reading form in use
        return m_value.m[column][row];
    }
    __forceinline CShaderParameter& operator=(const Matrix44_tpl<float>& value) {
        SetDirty();
        for (int i = 0; i < 4; ++i)
            m_value.m[i] = Gear::Vector4<float>(value.m[0][i], value.m[1][i], value.m[2][i], value.m[3][i]);
        return *this;
    }

    Matrix44_tpl<float> m_value;
};
FC4_SIZE(CShaderParameter<Matrix44_tpl<float>>, 0x50);
