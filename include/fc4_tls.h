// Thread-local variables of the original, reached as its own code does it. Not part of the original source.
#pragma once
#include "fc4.h"

extern "C" __declspec(dllimport) uint32 _tls_index;

__forceinline char* fc4TlsBlock() {
    char** blocks = *(char** __attribute__((address_space(256)))*)0x58;  // gs:[0x58], the TEB's TLS array
    return blocks[_tls_index];
}

// The thread-local whose MAP address is `offset` past the start of the .tls section (18348F000 in the PC prototype).
#define FC4_THREAD(type, offset) (*(type*)(fc4TlsBlock() + (offset)))
