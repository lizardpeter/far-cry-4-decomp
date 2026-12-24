// IShaderParameterProvider (partial): its values to the GPU. The original's file is unknown; this name is ours.
#include "code/graphicstoolbox/device3d/device3d.h"
#include "code/graphicstoolbox/shaderhandler/shaderparameter.h"

class CConstantBuffer {
public:
    void* Lock(Device3D::IDeviceObject& device);  // maps it, discarding what it held
    void Unlock(Device3D::IDeviceObject& device);

    char unk_00[0x18];
    const IShaderParameterProvider* m_provider;  // our name
};

class CConstantBufferPool {
public:
    CConstantBuffer* Alloc(uint32 size, uint32 descriptorIndex);
    CConstantBuffer* Borrow(uint32 size, uint32 descriptorIndex);
    void Return(CConstantBuffer* buffer, uint32 descriptorIndex);
};

// What each kind of provider's constant buffer holds. All member names are ours.
class CConstantBufferDefinitionRegistry {
public:
    struct SParameter {
        uint32 unk_0;
        unsigned short m_bufferOffset;
        unsigned short m_providerOffset;
        unsigned short m_sizeOffset;  // where the provider keeps this one's size, or 0xFFFF
        unsigned short m_size;
        uint32 unk_C;
    };
    struct SDefinition {
        const SParameter* m_parameters;
        uint32 m_parameterCount;
        uint32 unk_C;
        bool unk_10;
        bool m_hasFixedSizes;
        unsigned short m_size;
    };

    static __forceinline const CConstantBufferDefinitionRegistry* GetInstance() { return ms_instance; }

    char unk_0000[0x8020];
    SDefinition m_definitions[1];

protected:
    FC4_EXTERN_MEMBER CConstantBufferDefinitionRegistry* ms_instance;
};
FC4_OFFSET(CConstantBufferDefinitionRegistry::SDefinition, m_size, 0x12);

extern "C" void* _InterlockedExchangePointer(void* volatile* target, void* value);
#pragma intrinsic(_InterlockedExchangePointer)

// 18014FCA0  Every draw whose shader reads this provider comes here first if a value has changed since the last one.
void IShaderParameterProvider::UpdateConstantBuffer(Device3D::IDeviceObject& device) const {
    const CConstantBufferDefinitionRegistry::SDefinition& definition =
        CConstantBufferDefinitionRegistry::GetInstance()->m_definitions[m_descriptorIndex];
    CConstantBufferPool* pool = device.m_device->m_constantBufferPool;
    CConstantBuffer* buffer = m_isPersistent ? pool->Borrow(definition.m_size, m_descriptorIndex)
                                             : pool->Alloc(definition.m_size, m_descriptorIndex);
    buffer->m_provider = this;

    char* to = static_cast<char*>(buffer->Lock(device));
    const char* from = reinterpret_cast<const char*>(this);
    const CConstantBufferDefinitionRegistry::SParameter* parameter = definition.m_parameters;
    const CConstantBufferDefinitionRegistry::SParameter* end = parameter + definition.m_parameterCount;
    for (; parameter != end; ++parameter) {
        uint32 size = parameter->m_size;
        if (!definition.m_hasFixedSizes && parameter->m_sizeOffset != 0xFFFF)
            size = *reinterpret_cast<const unsigned short*>(from + parameter->m_sizeOffset);
        memcpy(to + parameter->m_bufferOffset, from + parameter->m_providerOffset, size);
    }
    buffer->Unlock(device);

    CConstantBuffer* old = static_cast<CConstantBuffer*>(
        _InterlockedExchangePointer(reinterpret_cast<void* volatile*>(&m_constantBuffer), buffer));
    m_isDirty = false;
    if (old && !m_isPersistent)
        device.m_device->m_constantBufferPool->Return(old, m_descriptorIndex);
}
