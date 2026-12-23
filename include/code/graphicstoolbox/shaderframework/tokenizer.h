#pragma once
#include "code/core/containers/string.h"

class CTokenizer {
public:
    void TokenizeString(const char* string, const char* separators, const char* tokens);  // the last two are our names

private:
    virtual void OnToken(const ndStringBase<char>& token) = 0;
};
