// CO2 — by byte
// The 34 filter types: 2 morphing SVFs, 6 dual SVFs, 25 "L" ladder modes, Adjustable Phaser.
#pragma once
#include "Dsp.h"

namespace co2
{
struct TptSvf
{
    float s1 = 0, s2 = 0;
    // returns lp/bp/hp through refs
    inline void process (float x, float g, float k, float& lp, float& bp, float& hp)
    {
        hp = (x - (g + k) * s1 - s2) / (1.0f + g * (g + k));
        bp = g * hp + s1;
        lp = g * bp + s2;
        s1 = g * hp + bp;
        s2 = g * bp + lp;
        // gentle saturation of the resonant state
        s1 = softclip (s1 * 0.5f) * 2.0f;
    }
    void reset() { s1 = s2 = 0; }
};

struct Filter
{
    int type = 8;
    float fs = 96000.0f;
    TptSvf a, b;
    float z[4] {};     // ladder states
    float lastY4 = 0;

    void reset() { a.reset(); b.reset(); for (auto& v : z) v = 0; lastY4 = 0; }
    // hz cutoff, r = resonance 0..1, w = warp 0..1
    float process (float x, float hz, float r, float w);
};
} // namespace co2
