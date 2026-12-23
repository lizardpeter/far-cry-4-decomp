// com_ptr: a reference to an object counted by its own AddRef and Release.
#pragma once

template <class T> class com_ptr {
public:
    __forceinline com_ptr() : p(nullptr) {}
    __forceinline com_ptr(const com_ptr& other) : p(other.p) {
        if (p)
            p->AddRef();
    }
    __forceinline ~com_ptr() { Release(); }
    __forceinline com_ptr& operator=(const com_ptr& other) { return *this = other.p; }
    __forceinline com_ptr& operator=(T* object) {
        if (p != object) {
            if (object)
                object->AddRef();
            if (p)
                p->Release();
            p = object;
        }
        return *this;
    }
    __forceinline void Release() {
        if (p) {
            p->Release();
            p = nullptr;
        }
    }
    __forceinline T** GetForInit() {  // our name: drops the reference it holds
        Release();
        return &p;
    }
    __forceinline T* operator->() const { return p; }
    __forceinline operator T*() const { return p; }

private:
    T* p;
};
