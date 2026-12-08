// CO2 — by byte
// Three serial FX slots, 26 effect types (+ Off), as on the Carbon8.
#pragma once
#include "Dsp.h"
#include <vector>

namespace co2
{
struct DelayLine
{
    std::vector<float> buf;
    int w = 0;
    void init (int n) { buf.assign ((size_t) std::max (4, n), 0.0f); w = 0; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
    void push (float x) { buf[(size_t) w] = x; if (++w >= (int) buf.size()) w = 0; }
    // fractional read, d samples behind the most recent write (d >= 1)
    float read (float d) const
    {
        const int n = (int) buf.size();
        d = clampf (d, 1.0f, (float) (n - 2));
        float r = (float) w - d;
        while (r < 0) r += (float) n;
        const int i = (int) r;
        const float f = r - (float) i;
        const float a = buf[(size_t) i], b = buf[(size_t) ((i + 1) % n)];
        return a + (b - a) * f;
    }
};

struct OnePole
{
    float y = 0;
    float lp (float x, float a) { y += a * (x - y); return y; }
};

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    float process (float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void setLowShelf (float fs, float f, float dB);
    void setHighShelf (float fs, float f, float dB);
    void setPeak (float fs, float f, float q, float dB);
    void setHP (float fs, float f, float q = 0.707f);
    void setLP (float fs, float f, float q = 0.707f);
    void reset() { z1 = z2 = 0; }
};

class FxSlot
{
public:
    void prepare (float sampleRate);
    void reset();
    // p: the slot's six parameters 0..1, amount: global FX amount multiplier (0..2)
    void process (int type, const float p[6], float amount, int delayMode, bool sync, float bpm,
                  float* L, float* R, int n);

private:
    float fs = 48000.0f;
    int lastType = -1;
    DelayLine dl[8];          // generic delay lines (L/R + reverb taps)
    DelayLine pre[2];
    DelayLine ap[8];          // allpass diffusers
    float apState[16] {};
    float lfoPhase = 0.0f, lfoPhase2 = 0.0f, rotHorn = 0.0f, rotDrum = 0.0f, rotSpeed = 0.0f;
    float fb[8] {};
    float phz[2][12] {};      // phaser allpass states
    float env = 0.0f;         // compressor envelope
    float holdL = 0, holdR = 0, holdCount = 0;
    OnePole lp[8], hp[8];
    Biquad eq[2][3];
    Biquad utilHp[2], monoLp[2];
    float eqKey[5] { -1, -1, -1, -1, -1 };
    float utilKey[2] { -1, -1 };
    Rng rng;

    void reverb (const float p[6], bool v2, float* L, float* R, int n, float amount);
};
} // namespace co2
