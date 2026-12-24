// Expat 1.x, changed by the game's authors to take an allocator and to be C++ (partial: what the engine's parser uses).
#pragma once
#include "fc4.h"

typedef char XML_Char;
class IXML_Allocator;

void* XML_ParserCreate_MM(const XML_Char* encodingName, const XML_Char* nameSep, IXML_Allocator* allocator);
int XML_Parse(void* parser, const char* s, int len, int isFinal);  // 0: an error
void XML_ParserFree(void* parser);

struct ENCODING {
    void* unk_00[12];
    void (*updatePosition)(const ENCODING*, const char* ptr, const char* end, struct POSITION*);
};
struct POSITION {
    unsigned long lineNumber;
    unsigned long columnNumber;
};

// The original has these in place, or as macros over the parser's first fields.
struct XML_ParserStruct {
    void* m_userData;
    void* m_handlerArg;
    char unk_10[0x40];
    void (*m_startElementHandler)(void* userData, const XML_Char* name, const XML_Char** atts);
    void (*m_endElementHandler)(void* userData, const XML_Char* name);
    void (*m_characterDataHandler)(void* userData, const XML_Char* s, int len);
    char unk_68[0x98];
    const ENCODING* m_encoding;
    char unk_108[0xE0];
    int m_errorCode;
    const char* m_eventPtr;
    const char* m_eventEndPtr;
    const char* m_positionPtr;
    char unk_208[0x188];
    POSITION m_position;
};
FC4_OFFSET(XML_ParserStruct, m_startElementHandler, 0x50);
FC4_OFFSET(XML_ParserStruct, m_encoding, 0x100);
FC4_OFFSET(XML_ParserStruct, m_errorCode, 0x1E8);
FC4_OFFSET(XML_ParserStruct, m_positionPtr, 0x200);
FC4_OFFSET(XML_ParserStruct, m_position, 0x390);

__forceinline void XML_SetUserData(void* parser, void* userData) {
    XML_ParserStruct* p = (XML_ParserStruct*)parser;
    if (p->m_handlerArg == p->m_userData)
        p->m_handlerArg = userData;
    p->m_userData = userData;
}
__forceinline void XML_SetElementHandler(void* parser, void (*start)(void*, const XML_Char*, const XML_Char**),
                                         void (*end)(void*, const XML_Char*)) {
    ((XML_ParserStruct*)parser)->m_startElementHandler = start;
    ((XML_ParserStruct*)parser)->m_endElementHandler = end;
}
__forceinline void XML_SetCharacterDataHandler(void* parser, void (*handler)(void*, const XML_Char*, int)) {
    ((XML_ParserStruct*)parser)->m_characterDataHandler = handler;
}
__forceinline int XML_GetCurrentLineNumber(void* parser) {
    XML_ParserStruct* p = (XML_ParserStruct*)parser;
    if (p->m_eventPtr) {
        p->m_encoding->updatePosition(p->m_encoding, p->m_positionPtr, p->m_eventPtr, &p->m_position);
        p->m_positionPtr = p->m_eventPtr;
    }
    return p->m_position.lineNumber + 1;
}
__forceinline int XML_GetErrorCode(void* parser) { return ((XML_ParserStruct*)parser)->m_errorCode; }
extern __declspec(dllimport) const char* xmlErrorMessages[] __asm__("?message@?1??XML_ErrorString@@YAPEBDH@Z@4PAPEBDA");
__forceinline const char* XML_ErrorString(int code) {
    return code > 0 && code <= 23 ? xmlErrorMessages[code] : nullptr;
}
