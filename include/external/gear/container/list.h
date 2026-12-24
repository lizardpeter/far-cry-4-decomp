// Gear::SacList: a circular doubly linked list whose head is its end (partial: what the original has inlined).
#pragma once
#include "code/core/mem/memmng.h"
#include "code/core/mem/dunianew.h"

class ndListContainerInterface;

namespace Gear {
template <int N> class TagMarker;

class SacListBase {
protected:
    struct ListNodeBase {
        ListNodeBase* m_prev;
        ListNodeBase* m_next;
    };
};

template <class T, class Interface, class Tag> class SacList : protected SacListBase {
    struct ListNode : ListNodeBase {
        T m_value;
    };

public:
    class Iterator {
    public:
        __forceinline T& operator*() const { return static_cast<ListNode*>(m_node)->m_value; }
        __forceinline Iterator& operator++() {
            m_node = m_node->m_next;
            return *this;
        }
        __forceinline bool operator==(const Iterator& i) const { return m_node == i.m_node; }
        __forceinline bool operator!=(const Iterator& i) const { return m_node != i.m_node; }

        ListNodeBase* m_node;
    };

    __forceinline SacList() { Reset(); }
    __forceinline ~SacList() { Clear(); }

    __forceinline uint64 Size() const { return m_size; }
    __forceinline Iterator Begin() const { return Iterator{m_head.m_next}; }
    __forceinline Iterator End() const { return Iterator{const_cast<ListNodeBase*>(&m_head)}; }
    __forceinline void Erase(Iterator i) {
        ListNodeBase *previous = i.m_node->m_prev, *next = i.m_node->m_next;
        previous->m_next = next;
        next->m_prev = previous;
        CMemMng::NFree(i.m_node);
        --m_size;
    }
    __forceinline void Clear() {
        for (ListNodeBase* node = m_head.m_next; node != &m_head;) {
            ListNodeBase* next = node->m_next;
            CMemMng::NFree(node);
            node = next;
        }
        Reset();
    }

private:
    __forceinline void Reset() {
        m_size = 0;
        m_head.m_next = &m_head;
        m_head.m_prev = &m_head;
    }

    ListNodeBase m_head;
    uint64 m_size;
    uint64 m_interface;  // our name: never set
};
}  // namespace Gear

template <class T, class Interface = ndListContainerInterface, class Tag = Gear::TagMarker<0>>
class ndList : public Gear::SacList<T, Interface, Tag> {};
