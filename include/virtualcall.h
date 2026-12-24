// Build-environment helper, not part of the original source: calls a virtual function of a class whose vtable isn't
// declared yet, by its offset in the vtable. For use inside the member that names it.
#pragma once

template <typename R, typename... A>
__forceinline R CallVirtual(const void* object, int offset, A... args) {
    using Function = R(const void*, A...);
    return (*reinterpret_cast<Function* const*>(*reinterpret_cast<const char* const*>(object) + offset))(object, args...);
}
