// P0133: the language the player picks is kept in fc4_enhanced.ini, not in the registry.
//
// The original writes it to the installer's key, and so only if there is one. That key is still read, as the first choice of
// an installed game; what the player picked comes before it.
#include "code/core/languages.h"
#include "files/widepath.h"
#include "runtime/enhanced.h"

namespace ERegion {
enum Enum { None = 0xFFFF };
}
FC4_WINAPI int WritePrivateProfileStringW(const unsigned short* section, const unsigned short* key,
                                          const unsigned short* value, const unsigned short* file);
bool checkProductIdInRegistry(unsigned long product, ELanguages::Enum* language);

static const wchar_t* const kTags[ELanguages::Count] = {
    L"en-US", L"zh-Hant", L"zh-Hans", L"cs-CZ", L"da-DK", L"nl-NL", L"fi-FI", L"fr-FR", L"de-DE", L"hu-HU", L"it-IT",
    L"ja-JP", L"ko-KR", L"nb-NO", L"pl-PL", L"pt-PT", L"pt-BR", L"ru-RU", L"es-ES", L"es-MX", L"sv-SE", L"tr-TR",
};

static const unsigned short* U(const wchar_t* text) { return (const unsigned short*)text; }

struct IniPath {
    wchar_t text[1100];
    IniPath() {
        wchar_t* end = text;
        for (const wchar_t* from = EnhancedFolder(); *from;)
            *end++ = *from++;
        for (const wchar_t* from = L"fc4_enhanced.ini"; (*end++ = *from++);) {
        }
    }
};

// 180075A50
bool NomadSaveUILaguage(unsigned long, ELanguages::Enum language) {
    return (unsigned int)language < ELanguages::Count
           && WritePrivateProfileStringW(U(L"game"), U(L"language"), U(kTags[language]), U(IniPath().text));
}

// 180075DB0
ERegion::Enum NomadDetectRegion(ELanguages::Enum* language) {
    struct Product {
        unsigned int id, region;
    };
    static const Product kProducts[] = {{0x1A4, 10}, {0x358, 10}, {0x3CA, 9}, {0x3CC, 9}, {0x3C9, 8}, {0x3CB, 8}};
    unsigned int region = ERegion::None;
    for (const Product& product : kProducts)
        if (checkProductIdInRegistry(product.id, language)) {
            region = product.region;
            break;
        }
    if (!language)
        return (ERegion::Enum)region;
    if (region == ERegion::None)
        *language = ELanguages::Unknown;
    unsigned short picked[16];
    GetPrivateProfileStringW(U(L"game"), U(L"language"), U(L""), picked, 16, U(IniPath().text));
    for (int i = 0; i < ELanguages::Count; ++i) {
        const wchar_t* tag = kTags[i];
        int n = 0;
        while (tag[n] && tag[n] == picked[n])
            ++n;
        if (!tag[n] && !picked[n])
            *language = (ELanguages::Enum)i;
    }
    return (ERegion::Enum)region;
}
