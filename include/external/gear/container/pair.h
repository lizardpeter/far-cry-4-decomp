#pragma once
namespace Gear {
template <class A, class B> class SacPair {
public:
    __forceinline SacPair() : first(), second() {}
    __forceinline SacPair(const A& a, const B& b) : first(a), second(b) {}
    __forceinline SacPair(const SacPair& other) : first(other.first), second(other.second) {}
    A first;
    B second;
};
}  // namespace Gear
