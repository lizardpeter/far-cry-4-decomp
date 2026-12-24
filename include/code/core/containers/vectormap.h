// ndVectorMap: a map as a vector of pairs sorted by key (partial). Find is out of line in the original; what else is
// needed is only declared.
#pragma once
#include "code/core/containers/vector.h"

template <class A, class B> struct Pair {
    A first;
    B second;
};
template <class T> struct LessThan;

// How a key is passed: numbers by value (our name).
template <class T> struct ndMapKey {
    using Type = const T&;
};
template <> struct ndMapKey<uint64> {
    using Type = uint64;
};

template <class T, class Less, class Lock, class Container> class ndVectorSet {
public:
    Container data;
};

template <class Key, class Value, class Less = LessThan<Key>, class Lock = NoLock,
          class Container = ndVector<Pair<Key, Value>>>
class ndVectorMap {
public:
    using value_type = Pair<Key, Value>;
    struct PairComparer;

    __forceinline ndVectorMap() {}
    __forceinline value_type* End() { return data.data.End(); }
    __forceinline const value_type* End() const { return data.data.End(); }
    value_type* Find(typename ndMapKey<Key>::Type key);  // End() when there is none
    Value& operator[](typename ndMapKey<Key>::Type key);
    __forceinline const value_type* Find(const Key& key) const {
        const value_type* begin = data.data.Begin();
        int count = (int)data.data.Size();
        int low = 0;
        for (int high = count; low < high;) {
            int middle = (low + high) / 2;
            if (begin[middle].first < key)
                low = middle + 1;
            else
                high = middle;
        }
        return low < count && begin[low].first == key ? begin + low : begin + count;
    }

    ndVectorSet<value_type, PairComparer, Lock, Container> data;
};
