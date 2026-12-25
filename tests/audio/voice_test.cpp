// enhanced/audio/voice_codec.cpp on a network that loses, delays and mixes up pieces. Built and run by run.py.
#include "audio/voice_codec.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

static int g_failed;
static void Check(bool ok, const char* name, const char* detail) {
    printf("%s  %s: %s\n", ok ? "ok  " : "FAIL", name, detail);
    g_failed += !ok;
}

// Something like a voice: a pitch that moves, with overtones up to 12 kHz, which 8 kHz sampling couldn't have carried.
static short Voice(int i) {
    double t = i / 48000.0, phase = 2 * M_PI * (140 * t + 12 * sin(2 * M_PI * 1.3 * t) / (2 * M_PI * 1.3)), v = 0;
    for (int h = 1; h < 80; ++h)
        v += sin(h * phase) / h;
    return (short)(5000 * v * (0.6 + 0.4 * sin(2 * M_PI * 3 * t)));
}

struct Net {
    int loss = 0;          // percent of the 20 ms messages
    int jitter = 0;        // ticks of 20 ms, at random up to this
    int limit = 10;        // pieces in a message
    int ticks = 500;
    int speak = 1 << 30, silent = 0;  // ticks of speech and of silence in turns
    int lump = 1;          // the network sends only every so many ticks, up to `jitter` later
    int extra = 0;         // one more frame of samples every so many ticks: the sender's clock is faster
};
struct Result {
    int heard, frames, spoken;
    unsigned concealed, late, settled;  // `settled`: concealed in the second half
    double noise;  // dB below the voice, at the best alignment
    int delay;     // samples
};

static Result Run(const Net& net, unsigned seed) {
    srand(seed);
    VoiceEncoder e;
    VoiceDecoder d;
    e.Start();
    d.Start();
    struct Piece {
        int due;
        unsigned char number, bytes[kPieceBytes];
    };
    std::vector<Piece> wire;
    std::vector<short> in, out;
    unsigned char number = 0;
    Result r = {};
    int at = 0, lumpDue = -1, lumpLate = 0;
    unsigned settled = 0;
    for (int t = 0; t < net.ticks; ++t) {
        bool speaking = t % (net.speak + net.silent) < net.speak;
        for (int k = 0; k < 1 + (net.extra && t % net.extra == 0); ++k) {
            short s[kVoiceFrame];
            for (short& v : s)
                v = Voice(at++);
            in.insert(in.end(), s, s + kVoiceFrame);
            if (speaking) {
                e.Add(s, 500);  // the microphone doesn't come in frames
                e.Add(s + 500, kVoiceFrame - 500);
                ++r.spoken;
            }
        }
        bool lost = rand() % 100 < net.loss;
        int due = (t + net.lump - 1) / net.lump * net.lump;
        if (net.lump == 1)
            due += net.jitter ? rand() % (net.jitter + 1) : 0;
        else if (due != lumpDue)  // one delay for all that goes together
            lumpDue = due, lumpLate = net.jitter ? rand() % (net.jitter + 1) : 0;
        if (net.lump > 1)
            due += lumpLate;
        Piece p;
        for (int i = 0; i < net.limit && e.Take(p.bytes); ++i) {
            p.number = ++number;
            p.due = due;
            if (!lost)
                wire.push_back(p);
        }
        for (size_t i = 0; i < wire.size();)
            if (wire[i].due <= t) {
                d.Add(wire[i].number, wire[i].bytes);
                wire.erase(wire.begin() + i);
            } else
                ++i;
        short s[kVoiceFrame] = {};
        int n = d.Decode(s);
        r.heard += n > 0;
        if (t == net.ticks / 2)
            settled = d.concealed;
        ++r.frames;
        out.insert(out.end(), s, s + kVoiceFrame);
    }
    r.concealed = d.concealed;
    r.settled = d.concealed - settled;
    r.late = d.late;
    r.noise = -1e9;
    const int from = 48000, length = 48000;
    for (int delay = 0; delay < 9600; ++delay) {
        double signal = 0, error = 0;
        for (int i = from; i < from + length; i += 7) {
            double a = in[i - delay], b = out[i];
            signal += a * a;
            error += (a - b) * (a - b);
        }
        double db = 10 * log10(signal / (error + 1));
        if (db > r.noise)
            r.noise = db, r.delay = delay;
    }
    e.Stop();
    d.Stop();
    return r;
}

int main() {
    char s[200];
    auto text = [&](const Result& r) {
        snprintf(s, sizeof s, "heard %d of %d frames, %u concealed (%u in the second half), %u late, voice %.1f dB over the error, %.1f ms late", r.heard, r.frames,
                 r.concealed, r.settled, r.late, r.noise, r.delay / 48.0);
        return s;
    };
    Net net;
    Result r = Run(net, 1);
    Check(r.noise > 18 && r.heard >= r.frames - 3 && !r.concealed && r.delay < 48 * 30, "a good network", text(r));
    net.loss = 5;
    r = Run(net, 2);
    Check(r.heard >= r.frames - 4 && r.concealed > 10 && r.concealed < 50, "5% lost", text(r));
    net.loss = 0;
    net.jitter = 3;
    r = Run(net, 3);
    Check(r.heard >= r.frames * 9 / 10 && r.late < 80, "up to 60 ms of jitter, out of order", text(r));
    net.lump = 4;
    net.jitter = 2;
    net.ticks = 2000;
    r = Run(net, 7);
    Check(r.settled < 10 && r.delay < 48 * 240, "13 packets a second, up to 40 ms late", text(r));
    net.lump = 1;
    net.jitter = 0;
    net.ticks = 500;
    net.speak = 30, net.silent = 20;
    r = Run(net, 4);
    // five concealed frames let each voice fade out
    Check(r.heard >= r.spoken - 2 && r.heard <= r.spoken + 5 * 10 + 5, "speech with pauses", text(r));
    net.speak = 1 << 29, net.silent = 0;
    net.extra = 25;
    net.ticks = 3000;
    r = Run(net, 5);
    Check(r.heard >= r.frames - 3 && r.concealed == 0, "a sender 4% too fast", text(r));

    // a gap of any length, also one after which the numbers have gone round
    int silentRuns = 0;
    for (int gap = 1; gap < 200; gap += 3) {
        VoiceEncoder e;
        VoiceDecoder d;
        e.Start(), d.Start();
        unsigned char number = 0, piece[kPieceBytes];
        int heard = 0;
        for (int t = 0; t < gap + 60; ++t) {
            short v[kVoiceFrame];
            for (int i = 0; i < kVoiceFrame; ++i)
                v[i] = Voice(t * kVoiceFrame + i);
            e.Add(v, kVoiceFrame);
            while (e.Take(piece)) {
                ++number;
                if (t < 10 || t >= 10 + gap)
                    d.Add(number, piece);
            }
            heard += d.Decode(v) > 0 && t >= 10 + gap;
        }
        silentRuns += heard < 40;
        e.Stop(), d.Stop();
    }
    snprintf(s, sizeof s, "%d of 67 stay silent", silentRuns);
    Check(silentRuns == 0, "after gaps of 20 ms to 4 s", s);

    // whatever comes in
    VoiceDecoder d;
    d.Start();
    srand(6);
    for (int i = 0; i < 200000; ++i) {
        unsigned char piece[kPieceBytes];
        for (unsigned char& b : piece)
            b = (unsigned char)rand();
        d.Add((unsigned char)(rand() % 3 ? i : rand()), piece);
        short v[kVoiceFrame];
        if (i % 8 == 0)
            d.Decode(v);
    }
    d.Stop();
    Check(true, "nonsense", "200000 pieces");

    // nobody takes the pieces for a while: what is sent afterwards is whole frames in step
    VoiceEncoder e;
    e.Start(), d.Start();
    unsigned char number = 0, piece[kPieceBytes];
    int heard = 0;
    for (int t = 0; t < 100; ++t) {
        short v[kVoiceFrame];
        for (int i = 0; i < kVoiceFrame; ++i)
            v[i] = Voice(t * kVoiceFrame + i);
        e.Add(v, kVoiceFrame);
        for (int i = 0; i < 10 && (t < 20 || t >= 50) && !(t == 19 && i == 3) && e.Take(piece); ++i)
            d.Add(++number, piece);
        heard += d.Decode(v) > 0 && t >= 50;
    }
    snprintf(s, sizeof s, "%d of 50 frames heard afterwards", heard);
    Check(heard >= 45, "a stopped sender", s);
    e.Stop(), d.Stop();
    printf("%d failure(s)\n", g_failed);
    return g_failed;
}
