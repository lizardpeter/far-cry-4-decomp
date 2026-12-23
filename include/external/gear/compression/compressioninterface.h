// Gear's compression classes (partial): LZO.
#pragma once
#include "fc4.h"

namespace Gear {
class CompressionInterface {
public:
    __forceinline CompressionInterface() {}
    virtual ~CompressionInterface() {}
    virtual void FeedInputBuffer(const void* buffer, uint32 size) = 0;
    virtual void FeedOutputBuffer(void* buffer, uint32 size) = 0;
    virtual uint32 GetAvailableInputSize() const = 0;
    virtual uint32 GetAvailableOutputSize() const = 0;
    virtual uint32 GetOutputDataSize() const = 0;
    virtual int Process() = 0;  // 0 when it succeeds
    virtual int Flush();
    virtual int Reset();
    virtual int CallProcess() = 0;
};

class Lzo : public CompressionInterface {
public:
    Lzo();
    ~Lzo();
    void FeedInputBuffer(const void* buffer, uint32 size) override;
    void FeedOutputBuffer(void* buffer, uint32 size) override;
    uint32 GetAvailableInputSize() const override;
    uint32 GetAvailableOutputSize() const override;
    uint32 GetOutputDataSize() const override;
    int Process() override;

private:
    struct LzoObj {
        uint32 OutputSize;
        uint32 InputBufferSize;
        uint32 OutputBufferSize;
        const unsigned char* pInputBuffer;
        unsigned char* pOutputBuffer;
    };
    LzoObj m_LzoObj;
};
FC4_SIZE(Lzo, 0x28);

class LzoInflate : public Lzo {
public:
    __forceinline LzoInflate(bool safeMode) : m_SafeMode(safeMode) {}
    __forceinline ~LzoInflate() {}
    int Flush() override;

private:
    int CallProcess() override;

    bool m_SafeMode;
};
FC4_SIZE(LzoInflate, 0x30);
}  // namespace Gear
