// Whether somebody speaks, so that a room's noise isn't sent. No Windows here (tests/audio).
#pragma once

class VoiceGate {
public:
    /// One frame of 960 samples of full scale 1.
    bool Speaks(const float* samples);
    void Reset() { *this = VoiceGate(); }

private:
    float m_floor = 0;       // dB: the quietest of late, the room without the voice
    float m_low = 0;         // the part below 100 Hz, which is left out: hum and knocks on the desk
    int m_after = 0;         // frames that still count as speech, so that quiet ends of words aren't cut
    bool m_known = false;
};
