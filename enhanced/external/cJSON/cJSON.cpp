// P0172: the game's JSON parser (src/external/cJSON), for texts from the network. The original's rules for what is a text
// and what it means are kept, its odd ones too; what is new is where it stops.
#include "runtime/enhanced.h"

struct cJSON {
    cJSON *next, *prev, *child;
    int type;
    char* valuestring;
    int valueint;
    double valuedouble;
    char* string;
};
enum { cJSON_False, cJSON_True, cJSON_NULL, cJSON_Number, cJSON_String, cJSON_Array, cJSON_Object };

FC4_EXTERN void* (*g_malloc)(uint64) __asm__("cJSON_malloc");
FC4_EXTERN const char* g_error __asm__("ep");
const char* parse_number(cJSON* item, const char* text);

// B0223: how deep arrays and objects may be in each other. Later versions of the library have the same limit.
static const int kDeepest = 1000;

static const char* Fail(const char* at) {
    g_error = at;
    return nullptr;
}

static const char* Skip(const char* p) {
    while (*p && (unsigned char)*p <= 32)
        ++p;
    return p;
}

static bool Starts(const char* p, const char* word) {
    while (*word)
        if (*p++ != *word++)
            return false;
    return true;
}

static cJSON* NewItem() {
    cJSON* item = (cJSON*)g_malloc(sizeof(cJSON));
    if (item)
        *item = {};
    return item;
}

// Four hexadecimal digits before `end`, or 0.
static unsigned Hex4(const char* p, const char* end) {
    if (end - p < 4)
        return 0;
    unsigned value = 0;
    for (int i = 0; i < 4; ++i) {
        unsigned char c = p[i], lower = c | 0x20;
        if (c >= '0' && c <= '9')
            value = value * 16 + c - '0';
        else if (lower >= 'a' && lower <= 'f')
            value = value * 16 + lower - 'a' + 10;
        else
            return 0;
    }
    return value;
}

static const char* Step(const char* p, int n, const char* end) {
    return end - p < n ? end : p + n;
}

// After "\u", for one character or a surrogate pair.
static const char* Unicode(const char* p, const char* end, char*& out) {
    unsigned code = Hex4(p, end);
    p = Step(p, 4, end);
    if (!code || (code >= 0xDC00 && code <= 0xDFFF))
        return p;
    if (code >= 0xD800 && code <= 0xDBFF) {
        if (end - p < 2 || p[0] != '\\' || p[1] != 'u')
            return p;
        unsigned low = Hex4(p + 2, end);
        p = Step(p, 6, end);
        if (low < 0xDC00 || low > 0xDFFF)
            return p;
        code = 0x10000 + ((code & 0x3FF) << 10 | (low & 0x3FF));
    }
    if (code < 0x80) {
        *out++ = (char)code;
        return p;
    }
    int more = code < 0x800 ? 1 : code < 0x10000 ? 2 : 3;
    *out++ = (char)(0xFF00 >> (more + 1) | code >> 6 * more);
    while (more--)
        *out++ = (char)(0x80 | (code >> 6 * more & 0x3F));
    return p;
}

// 1822518E0. The original finds the string's end twice, once to count and once to copy, and a \u that is cut short makes the second
// time miss it (B0221). Here the copy goes to the end that was counted, and every step of it writes at most as much as it reads.
const char* parse_string(cJSON* item, const char* text) {
    if (*text != '"')
        return Fail(text);
    const char* end = text + 1;
    while (*end && *end != '"') {
        if (*end == '\\' && end[1])  // B0222: a backslash can be the text's last character
            ++end;
        ++end;
    }
    char* out = (char*)g_malloc((uint64)(end - text));
    if (!out)
        return nullptr;
    char* to = out;
    for (const char* p = text + 1; p < end;) {
        char c = *p++;
        if (c != '\\') {
            *to++ = c;
            continue;
        }
        if (p == end)
            break;
        switch (c = *p++) {
        case 'b': *to++ = '\b'; break;
        case 'f': *to++ = '\f'; break;
        case 'n': *to++ = '\n'; break;
        case 'r': *to++ = '\r'; break;
        case 't': *to++ = '\t'; break;
        case 'u': p = Unicode(p, end, to); break;
        default: *to++ = c; break;
        }
    }
    *to = 0;
    item->valuestring = out;
    item->type = cJSON_String;
    return *end ? end + 1 : end;
}

static const char* ParseValue(cJSON* item, const char* text, int depth);

// An array or, with names, an object.
static const char* ParseItems(cJSON* item, const char* text, int depth, bool named) {
    if (depth >= kDeepest)
        return Fail(text);
    item->type = named ? cJSON_Object : cJSON_Array;
    const char close = named ? '}' : ']';
    const char* p = Skip(text + 1);
    if (*p == close)
        return p + 1;
    cJSON* last = nullptr;
    for (;;) {
        cJSON* child = NewItem();
        if (!child)
            return nullptr;
        if (last) {
            last->next = child;
            child->prev = last;
        } else {
            item->child = child;
        }
        last = child;
        if (named) {
            p = parse_string(child, p);
            if (!p)
                return nullptr;
            child->string = child->valuestring;
            child->valuestring = nullptr;
            p = Skip(p);
            if (*p != ':')
                return Fail(p);
            p = Skip(p + 1);
        }
        p = ParseValue(child, p, depth + 1);
        if (!p)
            return nullptr;
        p = Skip(p);
        if (*p == close)
            return p + 1;
        if (*p != ',')
            return Fail(p);
        p = Skip(p + 1);
    }
}

static const char* ParseValue(cJSON* item, const char* text, int depth) {
    if (Starts(text, "null")) {
        item->type = cJSON_NULL;
        return text + 4;
    }
    if (Starts(text, "false")) {
        item->type = cJSON_False;
        return text + 5;
    }
    if (Starts(text, "true")) {
        item->type = cJSON_True;
        item->valueint = 1;
        return text + 4;
    }
    if (*text == '"')
        return parse_string(item, text);
    if (*text == '-' || (*text >= '0' && *text <= '9'))
        return parse_number(item, text);
    if (*text == '[' || *text == '{')
        return ParseItems(item, text, depth, *text == '{');
    return Fail(text);
}

// 1822529B0. The only caller outside is cJSON_ParseWithOpts; parse_array and parse_object of the original are not called any more.
const char* parse_value(cJSON* item, const char* text) {
    return text ? ParseValue(item, text, 0) : nullptr;
}
