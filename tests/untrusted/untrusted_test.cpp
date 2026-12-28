// Broken texts and pictures, for the sanitizers to watch. The seeds are given as files; what is right for good input is compared with the original in
// tests/enhanced/test_untrusted.py.
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <random>

#include "external/cJSON/cJSON.cpp"
#include "code/graphicstoolbox/png.cpp"

extern "C" unsigned long crc32(unsigned long, const unsigned char*, unsigned);

void* (*g_malloc)(uint64);
const char* g_error;
static int g_refuse;  // allocations until one fails

static void* Allocate(uint64 size) { return g_refuse && !--g_refuse ? nullptr : malloc(size); }

const char* parse_number(cJSON* item, const char* p) {  // not ours: only where it ends matters
    ++p;
    while (*p && strchr("0123456789+-.eE", *p))
        ++p;
    item->type = cJSON_Number;
    return p;
}

static void Free(cJSON* item) {
    while (item) {
        cJSON* next = item->next;
        Free(item->child);
        free(item->valuestring);
        free(item->string);
        free(item);
        item = next;
    }
}

static bool Json(const std::string& text) {
    // a block of just the size, so that a byte too far is seen
    char* exact = (char*)malloc(text.size() + 1);
    memcpy(exact, text.c_str(), text.size() + 1);
    cJSON* root = (cJSON*)calloc(1, sizeof(cJSON));
    const char* end = parse_value(root, exact);
    assert(!end || (end > exact && end <= exact + strlen(exact)));
    Free(root);
    free(exact);
    return end;
}

static bool Picture(const std::string& file, bool rgb = false) {
    void* exact = malloc(file.size() + !file.size());
    memcpy(exact, file.data(), file.size());
    CDataBlob blob = {exact, (unsigned)file.size()};
    SImageInfo image = {};
    bool good = LoadPngFromFileInMemory(image, blob, rgb, true);
    if (good) {
        unsigned sum = 0;
        for (uint64 i = 0; i < (uint64)image.m_width * image.m_height * image.m_numChannels; ++i)
            sum += image.m_imageData[i];
        volatile unsigned seen = sum;
        (void)seen;
        free(image.m_imageData);
    } else {
        assert(!image.m_imageData);
    }
    free(exact);
    return good;
}

int main(int count, char** names) {
    g_malloc = Allocate;
    std::mt19937 random(7);
    auto below = [&](size_t n) { return n ? random() % n : 0; };

    // --- texts
    const char* const wrong[] = {"\"\\u1\"", "\"\\u12\\\\\"", "\"\\uabc\\\\\"after\"", "\"\\", "\"abc\\", "\"\\ud83d\\u\"", "\"\\ud83d\\", "\"\\u", "[\"\\u\"", "{\"\\u1\":\"\\"};
    for (const char* text : wrong)
        for (const char* tail : {"", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\""})
            Json(std::string(text) + tail);
    assert(Json(std::string(999, '[') + "[]" + std::string(999, ']')) && !Json(std::string(1000, '[') + "[]" + std::string(1000, ']')));
    assert(!Json(std::string(5000000, '[')));
    std::string objects;
    for (int i = 0; i < 1000000; ++i)
        objects += "{\"a\":";
    assert(!Json(objects));
    const std::string pieces[] = {"\"", "\\", "\\u", "\\\"", "\\\\", "d83d", "dE00", "00e9", "0000", "1", "[", "]", "{", "}", ",", ":", "\"a\":", "null", "true", " ", "x", "\xC3\xA9", "\\n"};
    for (int i = 0; i < 400000; ++i) {
        std::string text = below(3) ? "\"" : "";
        for (size_t n = below(14); n--;)
            text += pieces[below(std::size(pieces))];
        g_refuse = below(4) ? 0 : 1 + below(5);
        Json(text);
    }
    g_refuse = 0;

    // --- pictures
    int read = 0, tried = 0;
    for (int i = 1; i < count; ++i) {
        std::ifstream in(names[i], std::ios::binary);
        const std::string file((std::istreambuf_iterator<char>(in)), {});
        for (size_t n = 0; n < file.size(); ++n)
            Picture(file.substr(0, n));
        for (int round = 0; round < 6000; ++round, ++tried) {
            std::string bad = file;
            for (size_t n = 1 + below(4); n--;) {
                size_t at = below(bad.size());
                switch (below(4)) {
                case 0: bad[at] = (char)random(); break;
                case 1: bad[at] ^= 1 << below(8); break;
                case 2: bad.erase(at, below(12)); break;
                default: bad.insert(at, bad.substr(below(bad.size()), below(40)));
                }
            }
            // with right sums again, or most would only show that sums are looked at
            for (size_t at = 8; at + 12 <= bad.size();) {
                size_t size = (unsigned char)bad[at] << 24 | (unsigned char)bad[at + 1] << 16 | (unsigned char)bad[at + 2] << 8 | (unsigned char)bad[at + 3];
                if (size > bad.size() - at - 12)
                    break;
                unsigned sum = (unsigned)crc32(0, (const unsigned char*)bad.data() + at + 4, (unsigned)size + 4);
                for (int k = 0; k < 4; ++k)
                    bad[at + 8 + size + k] = (char)(sum >> (24 - 8 * k));
                at += size + 12;
            }
            read += Picture(bad, round & 1);
        }
    }
    printf("texts and pictures: %d of %d broken pictures were readable, and nothing went out of bounds\n", read, tried);
    assert(count > 1 && read > tried / 100 && read < tried);
}
