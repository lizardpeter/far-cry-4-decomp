// ndVector: data pointer, then size and capacity. Functions the original has out of line for an instantiation are only
// declared; one it hasn't doesn't link, and its body has to be written where it was inlined.
#pragma once
#include "code/core/mem/dunianew.h"

class NoLock {};
namespace Meta {
template <int N> struct ID {};
}

// Capacity is mantissa << exponent; the low bit marks storage the vector doesn't own.
template <int SizeBits, int ExponentBits, int MantissaBits> struct ndVectorTracker {
    unsigned int m_size;
    unsigned int m_external : 1;
    unsigned int m_exponent : ExponentBits;
    unsigned int m_mantissa : MantissaBits;

    __forceinline uint32 GetCapacity() const { return m_mantissa << m_exponent; }
    uint32 SetCapacity(uint32 capacity);
};

template <class T, class Lock, class Tracker> class ndVectorBase : public Lock {
public:
    T* m_data;
    Tracker m_properties;
};

// How ResizeInternal takes the value of the new elements: numbers by value (our name).
template <class T> struct ndVectorFill { typedef const T& Type; };
template <> struct ndVectorFill<float> { typedef float Type; };
template <> struct ndVectorFill<unsigned long> { typedef unsigned long Type; };

template <class T, class Lock = NoLock, class Tracker = ndVectorTracker<32, 5, 26>, int Tag = 0>
class ndVector : public ndVectorBase<T, Lock, Tracker> {
public:
    using value_type = T;
    class CodeNative;  // the growth code's view of the vector: elements that are plain bytes, or objects
    class CodeObject;

    __forceinline ndVector() {
        this->m_data = nullptr;
        this->m_properties = Tracker();
    }
    __forceinline ndVector(const ndVector& v) : ndVector() {
        T* i = MoreItems(Begin(), v.Size());
        for (const T* from = v.Begin(); from != v.End(); ++from, ++i)
            new (i) T(*from);
    }
    __forceinline ~ndVector() { ClearAndFree(); }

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
    T* Erase(uint64 i);
    __forceinline T& PushBackEmpty();
    __forceinline T* LessItemsCopy(T* i, uint64 n);
    __forceinline T* LessItemsNative(T* i, uint64 n) {  // for elements that are plain bytes (our name)
        CodeNative code(*this);
        return (T*)code.LessItemsCopy((unsigned char*)i, n);
    }
    __forceinline T* Insert(T* i, const T& value) { return new (MoreItems(i, 1)) T(value); }
    template <class Iterator> T* InsertRangeHelper(T* i, Iterator first, Iterator last, Meta::ID<1>);
    template <class Iterator> __forceinline T* Insert(T* i, Iterator first, Iterator last) {
        return InsertRangeHelper(i, first, last, Meta::ID<1>());
    }
    __forceinline T* Append(uint64 n) { return MoreItems(End(), n); }  // our name: PushBack and PushBackItems, inlined

    // For callers into which the original inlined PushBack or Erase (our names).
    __forceinline T* InlineMoreItems(T* i, uint64 n) { return MoreItemsInline<CodeObject>(i, n); }
    __forceinline T& Add(const T& value) { return *MoreItems(End(), 1) = value; }
    __forceinline T& InlinePushBack(const T& value) { return *new (MoreItems(End(), 1)) T(value); }
    __forceinline void PopBack() {
        End()[-1].~T();
        this->m_properties.m_size--;
    }
    __forceinline T* AddUninitialized() { return MoreItems(End(), 1); }

protected:
    T* MoreItems(T* i, uint64 n);
    void ResizeInternal(uint64 n, typename ndVectorFill<T>::Type value);

    // MoreItems where the original has it inline, for the headers that specialize it. Code: CodeNative or CodeObject.
    template <class Code> __forceinline T* MoreItemsInline(T* i, uint64 n) {
        uint64 total = Size() + n;
        if (i == End() && total <= this->m_properties.GetCapacity()) {
            this->m_properties.m_size = (unsigned int)total;
            return i;
        }
        Code code(*this);
        return (T*)code.MoreItems((unsigned char*)i, n, __alignof(T));
    }
};
FC4_SIZE(ndVector<int>, 0x10);

// The original has this one inline, around ResizeInternal.
template <> __forceinline void ndVector<float>::Resize(uint64 n) {
    if (n != Size())
        ResizeInternal(n, 0);
}

// A vector that starts in a buffer of its own, for N elements.
template <class T, int N, class Lock = NoLock, int Tag = 0> class ndVectorOnStack : public ndVector<T, Lock> {
public:
    __forceinline ndVectorOnStack() {
        const uint64 align = __alignof(T);
        this->m_data = (T*)(((uint64)m_buffer + align - 1) & ~(align - 1));
        this->m_properties.m_external = 1;
        this->m_properties.m_mantissa = N;
    }

private:
    char m_buffer[N * sizeof(T) + __alignof(T) - 1];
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

template <class T, class Lock, class Tracker, int Tag>
class ndVector<T, Lock, Tracker, Tag>::CodeNative : public ndVectorHelper {
public:
    __forceinline CodeNative(ndVector& v) {
        m_data = (unsigned char**)&v.m_data;
        m_container = &v;
        m_smallVectorProperties = nullptr;
        m_bigVectorProperties = &v.m_properties;
        m_size = sizeof(T);
    }
};

template <class T, class Lock, class Tracker, int Tag>
class ndVector<T, Lock, Tracker, Tag>::CodeObject : public ndVectorHelper {
public:
    __forceinline CodeObject(ndVector& v) {
        m_data = (unsigned char**)&v.m_data;
        m_container = &v;
        m_smallVectorProperties = nullptr;
        m_bigVectorProperties = &v.m_properties;
        m_size = sizeof(T);
    }
    virtual void CallDestructRange(void* begin, void* end);
    virtual void* CallMoveToNewRange(void* begin, void* end, void* to);
    virtual void* CallMoveToNewRangeBackward(void* begin, void* end, void* to);
    virtual void* CallMoveToRange(void* begin, void* end, void* to);
};

class Memory {
public:
    static void* Copy(const void* first, const void* last, void* i);
    static void* Copy(const void* first, uint64 n, void* i);
    static void* Move(const void* first, const void* last, void* i);
    static void* Move(const void* first, uint64 n, void* i);
};

// Plain elements are zeroed in place; objects are copied from a default one.
template <class T, class Lock, class Tracker, int Tag>
__forceinline T& ndVector<T, Lock, Tracker, Tag>::PushBackEmpty() {
    if constexpr (__is_trivially_constructible(T))
        *MoreItems(End(), 1) = T();
    else
        ResizeInternal(Size() + 1, T());
    return End()[-1];
}
template <class T, class Lock, class Tracker, int Tag>
__forceinline T* ndVector<T, Lock, Tracker, Tag>::LessItemsCopy(T* i, uint64 n) {
    CodeObject code(*this);
    return (T*)code.LessItemsCopy((unsigned char*)i, n);
}
