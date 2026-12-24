// Gear::SacRBTree, SacMap and the engine's ndMap over them (partial). Members the original has out of line are only
// declared; inlined ones are forced inline.
#pragma once
#include "code/core/mem/memmng.h"
#include "external/gear/string/gearbasicstring.h"

class ndMapContainerInterface {
public:
    __forceinline static void Deallocate(void* p) { CMemMng::NFree(p); }  // our name
};
class ndSetContainerInterface : public ndMapContainerInterface {};

namespace Gear {
template <class T> struct IsLessThanFunctor {
    __forceinline bool operator()(const T& a, const T& b) const { return a < b; }
};
template <class Pair> struct Select1st {
    __forceinline const auto& operator()(const Pair& p) const { return p.first; }
};
template <class T> struct IdentityFunctor {
    __forceinline const T& operator()(const T& t) const { return t; }
};
template <class First, class Second> class SacPair {
public:
    __forceinline SacPair() {}
    __forceinline SacPair(const First& a, const Second& b) : first(a), second(b) {}
    First first;
    Second second;
};

class SacRBTreeBase {
public:
    struct TreeNodeBase {
        TreeNodeBase* m_left;
        TreeNodeBase* m_right;
        TreeNodeBase* m_parent;
        int m_color;

        static TreeNodeBase* Successor(TreeNodeBase* node);
    };

    SacRBTreeBase();

protected:
    void Init();
    void FixupDelete(TreeNodeBase* node, TreeNodeBase*& root, TreeNodeBase*& leftmost, TreeNodeBase*& rightmost);

    // The header node: leftmost, rightmost, root. It is also the end.
    TreeNodeBase m_header;
    unsigned int m_count;
};
FC4_SIZE(SacRBTreeBase, 0x28);

template <class Value, class Key, class Interface, class Tag, class Compare, class KeyOfValue>
class SacRBTree : public SacRBTreeBase {
public:
    struct TreeNode : TreeNodeBase {
        Value m_value;
    };
    class Iterator {  // partial
    public:
        TreeNodeBase* m_node;
        __forceinline Value& operator*() const { return static_cast<TreeNode*>(m_node)->m_value; }
        __forceinline Value* operator->() const { return &static_cast<TreeNode*>(m_node)->m_value; }
        __forceinline Iterator& operator++() { m_node = TreeNodeBase::Successor(m_node); return *this; }
        __forceinline bool operator==(const Iterator& i) const { return m_node == i.m_node; }
        __forceinline bool operator!=(const Iterator& i) const { return m_node != i.m_node; }
    };

    __forceinline SacRBTree() { Init(); }
    __forceinline ~SacRBTree() { Clear(); }
    __forceinline Iterator Begin() { return Iterator{m_header.m_left}; }
    __forceinline Iterator End() { return Iterator{&m_header}; }
    __forceinline void Clear() {
        InternalClear(m_header.m_parent);
        Init();
    }
    __forceinline Iterator Find(const Key& key) {
        TreeNodeBase* found = nullptr;
        for (TreeNodeBase* node = m_header.m_parent; node;) {
            if (Compare()(KeyOfValue()(static_cast<TreeNode*>(node)->m_value), key)) {
                node = node->m_right;
            } else {
                found = node;
                node = node->m_left;
            }
        }
        if (!found || Compare()(key, KeyOfValue()(static_cast<TreeNode*>(found)->m_value)))
            return End();
        return Iterator{found};
    }
    __forceinline void Erase(Iterator i) {
        if (i == End())
            return;
        TreeNodeBase::Successor(i.m_node);  // the original returns the next element
        FixupDelete(i.m_node, m_header.m_parent, m_header.m_left, m_header.m_right);
        Interface::Deallocate(i.m_node);
        --m_count;
    }

protected:
    SacPair<Iterator, bool> InsertUnique(const Value& value);
    void InternalClear(TreeNodeBase* node);

    Compare m_compare;
};

template <class Key, class Value, class Interface, class Tag, class Compare>
class SacMap : public SacRBTree<SacPair<const Key, Value>, Key, Interface, Tag, Compare, Select1st<SacPair<const Key, Value>>> {
public:
    __forceinline ~SacMap() { this->Clear(); }
    __forceinline Value& operator[](const Key& key) { return Reference(key).second; }
    // For callers into which the original inlined operator[] down to InsertUnique (our name).
    __forceinline Value& InlineReference(const Key& key) {
        auto i = this->Find(key);
        if (i != this->End())
            return i->second;
        return this->InsertUnique(SacPair<const Key, Value>(key, Value())).first->second;
    }

protected:
    SacPair<const Key, Value>& Reference(const Key& key);
};
}  // namespace Gear

template <class Key, class Value, class Compare = Gear::IsLessThanFunctor<Key>, class Interface = ndMapContainerInterface,
          class Tag = Gear::TagMarker<0>>
class ndMap : public Gear::SacMap<Key, Value, Interface, Tag, Compare> {};

template <class T>
class ndSet : public Gear::SacRBTree<T, T, ndSetContainerInterface, Gear::TagMarker<0>, Gear::IsLessThanFunctor<T>,
                                     Gear::IdentityFunctor<T>> {
public:
    __forceinline void Insert(const T& value) { this->InsertUnique(value); }
};
