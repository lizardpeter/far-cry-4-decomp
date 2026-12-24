// ELanguages: the languages of texts and speech. The path is ours.
#pragma once
#include "fc4.h"

namespace ELanguages {
enum Enum {
    English = 0,
    Chinese_Traditional,
    Chinese_Simplified,
    Czech,
    Danish,
    Dutch,
    Finnish,
    French,
    German,
    Hungarian,
    Italian,
    Japanese,
    Korean,
    Norwegian,
    Polish,
    Portuguese,
    Brazilian,
    Russian,
    Spanish,
    Mexican,
    Swedish,
    Turkish,
    Count,
    Unknown = 0xFFFF,
    Default = English,
};
}

// Their names, as in file names. Every object file has a copy.
static const char* const str[ELanguages::Count] = {
    "english", "chinese_traditional", "chinese_simplified", "czech", "danish", "dutch", "finnish", "french",
    "german", "hungarian", "italian", "japanese", "korean", "norwegian", "polish", "portuguese", "brazilian",
    "russian", "spanish", "mexican", "swedish", "turkish",
};

__forceinline const char* GetLanguageName(ELanguages::Enum language) {  // our name
    return language < ELanguages::Count ? str[language] : "invalid_language";
}
__forceinline ELanguages::Enum FindLanguage(const char* name) {  // our name
    for (int i = 0; i < ELanguages::Count; i++) {
        if (_stricmp(str[i], name) == 0)
            return (ELanguages::Enum)i;
    }
    return ELanguages::Unknown;
}
