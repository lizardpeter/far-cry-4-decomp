// code/core/strings/stringid.h (partial): a name by its CRC-32.
#pragma once
#include "fc4.h"

class CStringID {
public:
    uint32 m_value;  // all ones for none
};
class CNoCaseStringID {
public:
    uint32 m_value;
};
