// CO2 — by byte
// The 56 oscillator Cores and the XCore combine stage.
#pragma once
#include "Dsp.h"

namespace co2
{
struct Osc
{
    int core = 0;
    double phase = 0.0;     // master phase (cycles)
    float slave = 0.0f;     // slave / window phase
    float sign = 1.0f;      // alternating sync polarity
    float held = 0.0f;      // derez / clocked value
    float heldPhase = 0.0f;
    float randA = 0.0f, randB = 0.0f;
    uint32_t lfsr = 0x7FFF;
    float svfLow = 0, svfBand = 0;
    Rng rng;
    // Cobalt algorithm state
    double ph2 = 0.0, ph3 = 0.0;
    int cycle = 0;
    float nlp = 0.0f, chaosR = 1.0f;
    float invFs = 1.0f / 96000.0f;   // engine rate (set by the engine)

    void reset (bool resetPhase, float startPhase = 0.0f);
    // dt = cycles per sample, c = contour (Cobalt: Param A) 0..1, b = Cobalt Param B 0..1
    float process (float dt, float c, float b = 0.0f);
private:
    float cobalt (int alg, float p, bool wrapped, float dt, float a, float b);
};

// o1/o2 = oscillator outputs, x = XMod 0..1, g1/g2 = level gains
struct XCore
{
    float lp = 0.0f;
    float sub = 0.0f;  // phase of the hidden sine
    float combine (int mode, float o1, float o2, float x, float g1, float g2, float subDt);
};

float levelGain (float level01);   // Carbon8 level curve
} // namespace co2
