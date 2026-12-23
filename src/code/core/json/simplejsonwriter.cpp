#include "code/core/json/simplejsonwriter.h"

FC4_CRT char* strncpy(char* to, const char* from, uint64 n);
FC4_CRT char* _itoa(int value, char* string, int radix);
FC4_CRT int sprintf(char* buffer, const char* format, ...);
FC4_CRT int _snprintf(char* buffer, uint64 count, const char* format, ...);

// 18001BD80  code/core/json/simplejsonwriter.cpp:5
CSimpleJSONWriter::CSimpleJSONWriter(char* buf, unsigned int size) : m_buf(buf) {
    m_buf[0] = '{';
    m_curPtr = m_buf + 1;
    m_amountLeft = size - 1;
}

// 18001E050  code/core/json/simplejsonwriter.cpp:13  Nothing in the value is escaped.
void CSimpleJSONWriter::Add(const char* name, const char* value) {
    int nameLength = (int)strlen(name);
    int valueLength = (int)strlen(value);
    int needed = nameLength + valueLength + 6;
    if (needed < (int)m_amountLeft) {
        char* p = m_curPtr;
        *p++ = '"';
        strncpy(p, name, nameLength);
        p += nameLength;
        *p++ = '"';
        *p++ = ':';
        *p++ = '"';
        strncpy(p, value, valueLength);
        p += valueLength;
        *p++ = '"';
        *p++ = ',';
        AdvancePointer(needed);
    }
}

// 18001E100  code/core/json/simplejsonwriter.cpp:47
void CSimpleJSONWriter::AddJsonFormatedString(const char* name, const char* value) {
    int nameLength = (int)strlen(name);
    int valueLength = (int)strlen(value);
    int needed = nameLength + valueLength + 4;
    if (needed < (int)m_amountLeft) {
        char* p = m_curPtr;
        *p++ = '"';
        strncpy(p, name, nameLength);
        p += nameLength;
        *p++ = '"';
        *p++ = ':';
        strncpy(p, value, valueLength);
        p += valueLength;
        *p++ = ',';
        AdvancePointer(needed);
    }
}

// 18001E1B0  code/core/json/simplejsonwriter.cpp:78
void CSimpleJSONWriter::Add(const char* name, bool value) { AddJsonFormatedString(name, value ? "1" : "0"); }

// 18001E1D0  code/core/json/simplejsonwriter.cpp:84
void CSimpleJSONWriter::Add(const char* name, int value) {
    char string[32];
    _itoa(value, string, 10);
    AddJsonFormatedString(name, string);
}

// 18001E2A0  code/core/json/simplejsonwriter.cpp:92
void CSimpleJSONWriter::Add(const char* name, uint32 value) {
    char string[32];
    sprintf(string, "%u", value);
    AddJsonFormatedString(name, string);
}

// 18001E360  code/core/json/simplejsonwriter.cpp:100
void CSimpleJSONWriter::Add(const char* name, uint64 value) {
    char string[32];
    sprintf(string, "%llu", value);
    AddJsonFormatedString(name, string);
}

// 18001E420  code/core/json/simplejsonwriter.cpp:108
void CSimpleJSONWriter::Add(const char* name, float value, int precision) {
    char format[20];
    _snprintf(format, sizeof(format), "%%.%df", precision);
    char string[50];
    sprintf(string, format, value);
    AddJsonFormatedString(name, string);
}

// 1800246E0  code/core/json/simplejsonwriter.cpp:119  As {"X":x,"Y":y,"Z":z}; one digit of precision.
void CSimpleJSONWriter::Add(const char* name, const ndVec_tpl<float, 3>& value, int precision) {
    char format[] = "%.0f";
    format[2] = (char)('0' + precision);
    char string[96];
    char* p = string;
    memcpy(p, "{\"X\":", 5);
    p += 5;
    sprintf(p, format, value.x);
    p += strlen(p);
    memcpy(p, ",\"Y\":", 5);
    p += 5;
    sprintf(p, format, value.y);
    p += strlen(p);
    memcpy(p, ",\"Z\":", 5);
    p += 5;
    sprintf(p, format, value.z);
    p += strlen(p);
    p[0] = '}';
    p[1] = 0;
    AddJsonFormatedString(name, string);
}

// 18001BDA0  code/core/json/simplejsonwriter.cpp:147  Over the last comma, or the brace of an empty object.
void CSimpleJSONWriter::Finish() { m_curPtr[-1] = '}'; }
