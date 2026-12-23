// CSimpleJSONWriter: one flat JSON object into a caller's buffer. A member that doesn't fit is left out.
#pragma once
#include "code/core/math/vector.h"
#include "fc4.h"

class CSimpleJSONWriter {
public:
    CSimpleJSONWriter(char* buf, unsigned int size);
    void Add(const char* name, const char* value);
    void AddJsonFormatedString(const char* name, const char* value);
    void Add(const char* name, bool value);
    void Add(const char* name, int value);
    void Add(const char* name, uint32 value);
    void Add(const char* name, uint64 value);
    void Add(const char* name, float value, int precision);
    void Add(const char* name, const ndVec_tpl<float, 3>& value, int precision);
    void Finish();

private:
    __forceinline void AdvancePointer(int amount) {
        m_amountLeft -= amount;
        m_curPtr += amount;
    }

    char* m_buf;
    char* m_curPtr;
    unsigned int m_amountLeft;
};
FC4_SIZE(CSimpleJSONWriter, 0x18);
