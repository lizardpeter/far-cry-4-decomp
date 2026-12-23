// ndHashMap: chained buckets (partial). Find and iteration are inlined everywhere in the original; what it has out of
// line for each map is only declared.
#pragma once
#include "external/gear/container/pair.h"
#include "fc4.h"

class CStringID;
class ndHashMapContainerInterface;

// The bucket of a key: one step of the minimal standard generator, x * 16807 mod (2^31 - 1), over the key's low half.
// A negative result stays negative and is then taken as unsigned.
__forceinline int ndHash(int key) {  // our name
    key ^= 0xdeadbeef;
    int high = key / 127773;
    return 16807 * (key - high * 127773) - 2836 * high;
}
template <class Key> class NomadDefaultHashFunctor {
public:
    __forceinline int operator()(const Key& key) const { return ndHash((int)key); }
};
template <> class NomadDefaultHashFunctor<CStringID> {
public:
    template <class T> __forceinline int operator()(const T& key) const { return ndHash((int)key.GetUniqueID()); }
};

namespace Gear {
template <int N> class TagMarker;
void* HashBaseHelper_Begin(void** buckets, int bucketCount);
void HashBaseHelper_IteratorForward(void** node, int bucket, void** buckets, int bucketCount);

template <class Pair, class Interface> class HashBaseContainerInterface;
template <class K, class T, class Interface, class HashFunctor, class Tag, class HashFunctor2, class Container>
class HashMapTrait {
public:
    using Key = K;
    using Value = T;
    using Hash = HashFunctor;
};

template <class Trait> class SacHash_Base {
public:
    using Key = typename Trait::Key;
    using Value = typename Trait::Value;
    struct Node {  // our name
        Node* m_next;
        SacPair<const Key, Value> m_value;
    };

    class Iterator {
    public:
        __forceinline Iterator(const SacHash_Base* map, Node* node) : m_pMap(map), m_iterator(node) {}
        __forceinline explicit operator bool() const { return m_iterator != nullptr; }  // our name: != End()
        __forceinline SacPair<const Key, Value>* operator->() const { return &m_iterator->m_value; }
        __forceinline Iterator& operator++() {
            HashBaseHelper_IteratorForward((void**)&m_iterator, m_pMap->Bucket(m_iterator->m_value.first),
                                           (void**)m_pMap->m_buckets, m_pMap->m_bucketCount);
            return *this;
        }

    private:
        const SacHash_Base* m_pMap;
        Node* m_iterator;
    };

    __forceinline SacHash_Base() : m_count(0), m_bucketCount(8), m_buckets(nullptr) {}
    __forceinline ~SacHash_Base() { Clear(); }

    __forceinline uint32 Size() const { return m_count; }
    __forceinline Iterator Find(const Key& key) const {
        Node* node = nullptr;
        if (m_buckets) {
            for (node = m_buckets[Bucket(key)]; node; node = node->m_next) {
                if (node->m_value.first == key)
                    break;
            }
        }
        return Iterator(this, node);
    }
    __forceinline Iterator Begin() const {
        return Iterator(this, (Node*)HashBaseHelper_Begin((void**)m_buckets, m_bucketCount));
    }
    bool Erase(const Key& key);
    void Clear();

protected:
    __forceinline int Bucket(const Key& key) const { return (unsigned int)typename Trait::Hash()(key) % m_bucketCount; }

    unsigned int m_interface;  // our name: the allocator's place, never set
    unsigned int m_count;
    unsigned int m_bucketCount;  // 8 until something is inserted
    Node** m_buckets;
    uint64 m_tag;
};
}  // namespace Gear

template <class Key, class T, class HashFunctor = NomadDefaultHashFunctor<Key>,
          class Interface = ndHashMapContainerInterface, int Growth = 4, class Tag = Gear::TagMarker<0>>
class ndHashMap
    : public Gear::SacHash_Base<Gear::HashMapTrait<Key, T, Interface, HashFunctor, Tag, HashFunctor,
                                                   Gear::HashBaseContainerInterface<Gear::SacPair<Key, T>, Interface>>> {
public:
    T& operator[](const Key& key);  // adds a default value when there is none
};
