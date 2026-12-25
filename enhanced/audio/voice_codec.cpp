#include "audio/voice_codec.h"
#include "external/opus/include/opus.h"

static void Copy(unsigned char* to, const unsigned char* from, int n) {
    for (int i = 0; i < n; ++i)
        to[i] = from[i];
}

bool VoiceEncoder::Start() {
    if (m_opus)
        return true;
    int error = 0;
    // At this rate the mode for music is far closer to the voice than the one made for speech, and 4 ms faster.
    m_opus = opus_encoder_create(kVoiceRate, 1, OPUS_APPLICATION_RESTRICTED_LOWDELAY, &error);
    if (!m_opus)
        return false;
    opus_encoder_ctl(m_opus, OPUS_SET_BITRATE(kVoiceBits));
    opus_encoder_ctl(m_opus, OPUS_SET_VBR(0));  // every frame is exactly 160 bytes
    opus_encoder_ctl(m_opus, OPUS_SET_COMPLEXITY(10));
    m_have = 0;
    return true;
}

void VoiceEncoder::Stop() {
    if (m_opus)
        opus_encoder_destroy(m_opus);
    m_opus = nullptr;
}

void VoiceEncoder::Add(const short* samples, int count) {
    for (int i = 0; m_opus && i < count; ++i) {
        m_samples[m_have++] = samples[i];
        if (m_have < kVoiceFrame)
            continue;
        m_have = 0;
        // Full: the oldest frame that isn't on its way yet makes room. The pieces that go out stay in step.
        if (m_made - m_sent == kQueue) {
            unsigned int oldest = m_sent + (m_piece ? 1 : 0);
            for (unsigned int f = oldest; f + 1 != m_made; ++f)
                Copy(m_frames[f % kQueue], m_frames[(f + 1) % kQueue], kFrameBytes);
            --m_made;
        }
        unsigned char* frame = m_frames[m_made % kQueue];
        if (opus_encode(m_opus, m_samples, kVoiceFrame, frame, kFrameBytes) == kFrameBytes)
            ++m_made;
    }
}

bool VoiceEncoder::Take(unsigned char* piece) {
    if (m_made == m_sent)
        return false;
    Copy(piece, m_frames[m_sent % kQueue] + m_piece * kPieceBytes, kPieceBytes);
    if (++m_piece == kPieces) {
        m_piece = 0;
        ++m_sent;
    }
    return true;
}

bool VoiceDecoder::Start() {
    if (m_opus)
        return true;
    int error = 0;
    m_opus = opus_decoder_create(kVoiceRate, 1, &error);
    m_any = m_speaking = false;
    m_tooOld = m_missing = m_waited = m_looked = m_calm = 0;
    m_wait = kLeastWait;
    m_ended = kResumed;
    m_least = kSlots;
    for (Slot& s : m_slots)
        s.parts = 0;
    return m_opus != nullptr;
}

void VoiceDecoder::Stop() {
    if (m_opus)
        opus_decoder_destroy(m_opus);
    m_opus = nullptr;
}

void VoiceDecoder::Add(unsigned char number, const unsigned char* piece) {
    unsigned char index = (unsigned char)(number - 1);
    int part = index % kPieces, short_ = index / kPieces;  // the frame's number modulo 32
    if (!m_any) {
        m_any = true;
        m_newest = 32 + short_;
        m_played = m_newest - 1;
    }
    int ahead = (short_ - (int)(m_newest % 32)) & 31;  // the nearest frame with that number, before or after the newest
    unsigned int frame = m_newest + (ahead < 16 ? ahead : ahead - 32);
    if ((int)(frame - m_played) <= 0) {
        ++late;
        // Many in a row aren't late: so much was lost in between that the numbers went round.
        if (++m_tooOld > 2 * kPieces) {
            m_any = m_speaking = false;
            m_tooOld = 0;
        }
        return;
    }
    m_tooOld = 0;
    if ((int)(frame - m_newest) > 0)
        m_newest = frame;
    Slot& s = m_slots[frame % kSlots];
    if (s.frame != frame || !s.parts) {
        s.frame = frame;
        s.parts = 0;
    }
    s.parts |= 1u << part;
    Copy(s.bytes + part * kPieceBytes, piece, kPieceBytes);
}

int VoiceDecoder::Decode(short* samples) {
    if (!m_opus || !m_any)
        return 0;
    if (!m_speaking) {
        if (m_ended < kResumed)
            ++m_ended;
        unsigned int first = m_played + 1;
        while ((int)(m_newest - first) >= 0 && !Whole(first))
            ++first;
        if ((int)(m_newest - first) < 0) {
            m_waited = 0;
            return 0;
        }
        if (!m_waited && m_ended < kResumed && m_wait < kMostWait)
            ++m_wait;  // it only ran dry
        if (m_waited++ < m_wait)
            return 0;
        m_waited = m_missing = m_looked = 0;
        m_least = kSlots;
        m_speaking = true;
        m_played = first - 1;
    }
    unsigned int next = m_played + 1;
    int waiting = (int)(m_newest - m_played);
    // Always more than was needed for a while (the sender's clock is faster, or the network has calmed down), or far too
    // much: one frame is left out.
    m_least = waiting < m_least ? waiting : m_least;
    bool look = ++m_looked >= kLook;
    if (((look && m_least > 1 + m_wait) || waiting > kSlots - 6) && Whole(next)) {
        if (opus_decode(m_opus, m_slots[next % kSlots].bytes, kFrameBytes, samples, kVoiceFrame, 0) < 0)
            return 0;
        m_played = next++;
    }
    if (look) {
        m_looked = 0;
        m_least = kSlots;
        if (++m_calm >= 5 && m_wait > kLeastWait) {  // 10 s of speech
            m_calm = 0;
            --m_wait;
        }
    }
    if (Whole(next)) {
        m_missing = 0;
        m_played = next;
        ++decoded;
        int n = opus_decode(m_opus, m_slots[next % kSlots].bytes, kFrameBytes, samples, kVoiceFrame, 0);
        return n > 0 ? n : 0;
    }
    bool more = false;  // a later one is here: this one is lost
    for (unsigned int f = next + 1; (int)(m_newest - f) >= 0; ++f)
        more |= Whole(f);
    if (more)
        m_played = next;
    else if (++m_missing > kConceal) {
        m_speaking = false;
        m_ended = m_calm = 0;
        return 0;
    }
    ++concealed;
    int n = opus_decode(m_opus, nullptr, 0, samples, kVoiceFrame, 0);  // goes on as it was, more and more quietly
    return n > 0 ? n : 0;
}
