// The parts of Microsoft's <algorithm> (Visual C++ 2010) the engine uses. The searches are inline in the original;
// _Sort is out of line there, one function for each type.
#pragma once
#include "fc4.h"

namespace std {
template <class T, class Value, class Less>
__forceinline T* lower_bound(T* first, T* last, const Value& value, Less less) {
    for (long long count = last - first; count > 0;) {
        long long half = count / 2;
        T* middle = first + half;
        if (less(*middle, value)) {
            first = middle + 1;
            count -= half + 1;
        } else {
            count = half;
        }
    }
    return first;
}

template <class T, class Value> __forceinline T* upper_bound(T* first, T* last, const Value& value) {
    for (long long count = last - first; count > 0;) {
        long long half = count / 2;
        T* middle = first + half;
        if (!(value < *middle)) {
            first = middle + 1;
            count -= half + 1;
        } else {
            count = half;
        }
    }
    return first;
}

template <class T, class Predicate> __forceinline T* find_if(T* first, T* last, Predicate predicate) {
    while (first != last && !predicate(*first))
        ++first;
    return first;
}

template <class Iterator, class Difference> void _Sort(Iterator first, Iterator last, Difference ideal);
template <class Iterator> __forceinline void sort(Iterator first, Iterator last) { _Sort(first, last, last - first); }
}  // namespace std
