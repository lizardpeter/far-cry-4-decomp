#include "video/bink_file.h"

bool BinkFile::ReadHead(const unsigned char* head) {
    version = Word(head);
    size = 8ull + Word(head + 4);
    frames = Word(head + 8);
    largest = Word(head + 12);
    m_indexed = Word(head + 16);
    width = Word(head + 20);
    height = Word(head + 24);
    rateTop = Word(head + 28);
    rateBottom = Word(head + 32);
    flags = Word(head + 36);
    tracks = Word(head + 40);
    const unsigned int kind = version & 0xFFFFFF;
    return (kind == (kBink1 & 0xFFFFFF) || kind == ('K' | 'B' << 8 | '2' << 16)) && frames && frames <= m_indexed && m_indexed <= 1000000
           && largest <= size && width && height && width < 32768 && height < 32768 && rateTop && rateBottom && tracks <= kMostTracks
           && kHead + TableSize() <= size;
}

bool BinkFile::ReadTable(const unsigned char* table) {
    for (unsigned int i = 0; i < tracks; ++i) {
        unsigned int kind = Word(table + (tracks + i) * 4);
        track[i].rate = kind & 0xFFFF;
        track[i].flags = kind >> 16;
        track[i].id = Word(table + (2 * tracks + i) * 4);
    }
    m_index = table + tracks * 12;
    for (unsigned int i = 0; i < frames; ++i)
        if (FrameStart(i) < kHead + TableSize() || FrameStart(i + 1) < FrameStart(i) || FrameStart(i + 1) > size || FrameSize(i) > largest)
            return false;
    return true;
}

bool BinkFile::Split(const unsigned char* packet, unsigned int left, const unsigned char* (&sound)[kMostTracks],
                     unsigned int (&soundSize)[kMostTracks], const unsigned char*& picture, unsigned int& pictureSize) const {
    for (unsigned int i = 0; i < tracks; ++i) {
        if (left < 4 || Word(packet) > left - 4)
            return false;
        soundSize[i] = Word(packet);
        sound[i] = packet + 4;
        packet += 4 + soundSize[i];
        left -= 4 + soundSize[i];
    }
    picture = packet;
    pictureSize = left;
    return true;
}
