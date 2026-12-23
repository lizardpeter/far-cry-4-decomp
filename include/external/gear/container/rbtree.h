// Gear's red-black tree and map (partial). What the original has out of line is only declared.
#pragma once
#include "fc4.h"
#include "code/core/mem/memmng.h"

template <class T> class ndStringBase;

namespace Gear {
template <int N> class TagMarker;
template <class T> struct IsLessThanFunctor;
template <class T> struct Select1st;

template <class A, class B> class SacPair {
public:
    __forceinline SacPair(const A& a, const B& b) : first(a), second(b) {}
    A first;
    B second;
};

class SacRBTreeBase {
public:
    struct TreeNodeBase {
        TreeNodeBase* m_left;
        TreeNodeBase* m_right;
        TreeNodeBase* m_parent;
        int m_color;

        TreeNodeBase();
    };

    SacRBTreeBase();

protected:
    void Init();

    TreeNodeBase m_tree;  // the end node: leftmost, rightmost, root
    unsigned int m_count;
};
FC4_SIZE(SacRBTreeBase, 0x28);

template <class Value, class Key, class Container, class Tag, class Less, class KeyOfValue>
class SacRBTree : public SacRBTreeBase {
public:
    struct Node : TreeNodeBase {  // our name
        Value m_value;
    };
    class Iterator {
    public:
        Iterator() {}
        TreeNodeBase* m_node;
    };

    __forceinline SacRBTree() { Init(); }
    __forceinline ~SacRBTree() { Clear(); }

    __forceinline void Clear() {
        InternalClear(m_tree.m_parent);
        Init();
    }
    __forceinline Node* LowerBound(const Key& key) {
        TreeNodeBase* found = &m_tree;
        for (TreeNodeBase* node = m_tree.m_parent; node;) {
            if (static_cast<Node*>(node)->m_value.first < key) {
                node = node->m_right;
            } else {
                found = node;
                node = node->m_left;
            }
        }
        return static_cast<Node*>(found);
    }

protected:
    SacPair<Iterator, bool> InsertUnique(const Value& value);
    void InternalClear(TreeNodeBase* node);
};

template <class Key, class T, class Container, class Tag, class Less>
class SacMap : public SacRBTree<SacPair<const Key, T>, Key, Container, Tag, Less, Select1st<SacPair<const Key, T>>> {
public:
    __forceinline ~SacMap() { this->Clear(); }

    __forceinline T* Find(const Key& key) {  // our shape: the original returns an iterator
        auto* node = this->LowerBound(key);
        return node == &this->m_tree || key < node->m_value.first ? nullptr : &node->m_value.second;
    }
    __forceinline T& operator[](const Key& key) {
        if (T* found = Find(key))
            return *found;
        typedef typename SacMap::Node Node;
        return static_cast<Node*>(this->InsertUnique(SacPair<const Key, T>(key, T())).first.m_node)->m_value.second;
    }

private:
    Less m_less;
};
template <class T> struct IsLessThanFunctor {};
}  // namespace Gear

class ndMapContainerInterface;

template <class Key, class T, class Less = Gear::IsLessThanFunctor<Key>>
using ndMap = Gear::SacMap<Key, T, ndMapContainerInterface, Gear::TagMarker<0>, Less>;  // a class in the original
