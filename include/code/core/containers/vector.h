// ndVector: data pointer, then size and capacity. Functions the original has out of line for an instantiation are only
// declared; one it hasn't doesn't link, and its body has to be written where it was inlined.
#pragma once
#include "fc4.h"

class NoLock {};

// Capacity is mantissa << exponent; the low bit marks storage the vector doesn't own.
template <int SizeBits, int ExponentBits, int MantissaBits> struct ndVectorTracker {
    unsigned int m_size;
    unsigned int m_external : 1;
    unsigned int m_exponent : ExponentBits;
    unsigned int m_mantissa : MantissaBits;

    __forceinline uint32 GetCapacity() const { return m_mantissa << m_exponent; }
    uint32 SetCapacity(uint32 capacity);
};

template <class T, class Lock, class Tracker> class ndVectorBase {
public:
    T* m_data;
    Tracker m_properties;
};

// Type-erased growth, code/core/containers/vector.cpp.
class ndVectorHelper {
public:
    virtual void CallDestructRange(void* begin, void* end);
    virtual void* CallMoveToNewRange(void* begin, void* end, void* to);
    virtual void* CallMoveToNewRangeBackward(void* begin, void* end, void* to);
    virtual void* CallMoveToRange(void* begin, void* end, void* to);

    unsigned char* MoreItems(unsigned char* i, uint64 n, uint64 align);
    unsigned char* LessItemsCopy(unsigned char* i, uint64 n);
    unsigned char* LessItemsSwap(unsigned char* i, uint64 n);
    uint64 CallExpandBy(uint64 count, uint64 n);
    void ResizeBuffer(uint64 count, uint64 total, uint64 align);
    void Free();

    __forceinline ndVectorTracker<32, 5, 26>& Properties() {  // our name
        return m_smallVectorProperties ? *m_smallVectorProperties : *m_bigVectorProperties;
    }

    unsigned char** m_data;
    void* m_container;
    ndVectorTracker<32, 5, 26>* m_smallVectorProperties;  // <18, 4, 9> on Xbox 360; the PC build has one kind
    ndVectorTracker<32, 5, 26>* m_bigVectorProperties;    // used when m_smallVectorProperties is null
    uint64 m_size;  // of one element
};
FC4_SIZE(ndVectorHelper, 0x30);

template <class T, class Lock = NoLock, class Tracker = ndVectorTracker<32, 5, 26>, int Tag = 0>
class ndVector : public ndVectorBase<T, Lock, Tracker> {
public:
    __forceinline uint32 Size() const { return this->m_properties.m_size; }
    __forceinline T* Begin() { return this->m_data; }
    __forceinline const T* Begin() const { return this->m_data; }
    __forceinline T* End() { return this->m_data + this->m_properties.m_size; }
    __forceinline const T* End() const { return this->m_data + this->m_properties.m_size; }
    __forceinline T& operator[](uint64 i) { return this->m_data[i]; }
    __forceinline const T& operator[](uint64 i) const { return this->m_data[i]; }

    T& PushBack(const T& value);
    void Resize(uint64 n);
    void Reserve(uint64 n);
    void Clear();
    void ClearAndFree();

protected:
    T* MoreItems(T* i, uint64 n);

public:
    // What ndVectorHelper needs to know of T: the original's functions.
    class CodeObject : public ndVectorHelper {
    public:
        __forceinline CodeObject(ndVector* v) {
            m_smallVectorProperties = nullptr;
            m_size = sizeof(T);
            m_data = reinterpret_cast<unsigned char**>(&v->m_data);
            m_container = v;
            m_bigVectorProperties = &v->m_properties;
        }
        virtual void CallDestructRange(void* begin, void* end);
        virtual void* CallMoveToNewRange(void* begin, void* end, void* to);
        virtual void* CallMoveToNewRangeBackward(void* begin, void* end, void* to);
        virtual void* CallMoveToRange(void* begin, void* end, void* to);
    };

    // For callers into which the original inlined PushBack or Erase (our names).
    __forceinline T* InlineMoreItems(T* i, uint64 n, uint64 align = 8) {
        if (i == End() && this->m_properties.m_size + n <= this->m_properties.GetCapacity()) {
            this->m_properties.m_size += static_cast<unsigned int>(n);
            return i;
        }
        CodeObject helper(this);
        return reinterpret_cast<T*>(helper.MoreItems(reinterpret_cast<unsigned char*>(i), n, align));
    }
    __forceinline T& Add(const T& value) { return *MoreItems(End(), 1) = value; }
    __forceinline T* AddUninitialized() { return MoreItems(End(), 1); }
    __forceinline void InlineErase(T* i, uint64 n) {
        CodeObject helper(this);
        helper.LessItemsCopy(reinterpret_cast<unsigned char*>(i), n);
    }
};
FC4_SIZE(ndVector<int>, 0x10);

class Memory {
public:
    static void* Copy(const void* first, const void* last, void* i);
    static void* Copy(const void* first, uint64 n, void* i);
    static void* Move(const void* first, const void* last, void* i);
    static void* Move(const void* first, uint64 n, void* i);
};
