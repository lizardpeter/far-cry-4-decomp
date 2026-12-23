// The original's thread-local variables. Not part of the original source, which says __declspec(thread).
#pragma once
#include "fc4.h"

FC4_EXTERN_STATIC(uint32, _tls_index);  // the module's slot in the thread's table of TLS blocks

#define FC4_GS(type, offset) (*(type __attribute__((address_space(256)))*)offset)  // of the thread block

// `static __declspec(thread) type name;` as an accessor `type& name()`: a reconstructed file can't add to the original's
// TLS block, so the variable is found by its place in it, the MAP's address less the start of .tls (18348F000).
#define FC4_THREAD(type, name, offset) \
    static __forceinline type& name() { return *(type*)(FC4_GS(char**, 0x58)[_tls_index] + offset); }
