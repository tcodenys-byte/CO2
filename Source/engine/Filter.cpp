// CO2 — by byte
// Filters, modelled on the published analysis of the Carbon8 engines:
//  * SVF LP/BP/HP and LP/Notch/HP: trapezoidal 2-pole, Warp crossfades the outputs.
//  * Dual: two parallel 2-pole SVFs, Warp spreads their cutoffs up to +/-2 octaves,
//    input gain 0.6 clipped at +/-4, output 1.2 x a per-type mix of the two filters.
//  * L modes: 4-pole zero-delay-feedback ladder, feedback k(0.75 - y4^2/16) saturating,
//    output = pole mix (u, y1..y4) per type; Warp drives the input (1 + 5.65w)(clip(x) + 0.1),
//    compensated by 1/(1 + 1.4125w).
//  * Adj Phaser: the ladder with a pole mix computed from Warp.
#include "Filter.h"

namespace co2
{
namespace
{
// (u, y1, y2, y3, y4) per L mode (types 8..32)
// Rows follow from products of the one-pole stages G: LP_n = G^n, HP_n = (1 - G)^n, notch N = 1 - 2G + 2G^2
// (zero at the cutoff), so "BP a/b" = HP_a x LP_b and "X+Notch" = X x N, all at unity gain.
const float kLMix[25][5] = {
    { 0, 0, 0, 0, 1 },        // 24 LP
    { 0, 0, 0, 1, 0 },        // 18 LP
    { 0, 0, 1, 0, 0 },        // 12 LP
    { 0, 1, 0, 0, 0 },        // 6 LP
    { 1, -4, 6, -4, 1 },      // 24 HP
    { 1, -3, 3, -1, 0 },      // 18 HP
    { 1, -2, 1, 0, 0 },       // 12 HP
    { 1, -1, 0, 0, 0 },       // 6 HP
    { 0, 0, 1, -2, 1 },       // BP 12/12  = HP2 LP2
    { 0, 1, -1, 0, 0 },       // BP 6/6    = HP1 LP1
    { 0, 0, 1, -1, 0 },       // BP 6/12   = HP1 LP2
    { 0, 1, -2, 1, 0 },       // BP 12/6   = HP2 LP1
    { 0, 0, 0, 1, -1 },       // BP 6/18   = HP1 LP3
    { 0, 1, -3, 3, -1 },      // BP 18/6   = HP3 LP1
    { 1, -2, 2, 0, 0 },       // Notch     = N
    { 1, -4, 8, -8, 4 },      // Notch Alt = N^2 (deeper, wider)
    { 0, 1, -2, 2, 0 },       // LP+Notch  = LP1 N
    { 0, 0, 1, -2, 2 },       // LP+Notch Alt = LP2 N
    { 0, 1, -2, 2, 0 },       // LP+Notch+Res = LP1 N
    { 0, 1, -3, 4, -2 },      // BP+Notch  = HP1 LP1 N
    { 0, 1, -3, 4, -2 },      // BP+Notch+Res
    { 1, -4, 8, -8, 4 },      // Phaser Ladder (the Adj Phaser row at Warp 0)
    { 1, -3, 4, -2, 0 },      // HP+Notch  = HP1 N
    { 1, -3, 4, -2, 0 },      // HP+Notch+Res
    { 1, 0, 1, -2, 1 },       // Peaking   = input + BP 12/12
};

// (LP_A, BP_A, HP_A, LP_B, BP_B, HP_B) per Dual type
const float kDualMix[6][6] = {
    { 1, 0, 0, 1, 0, 0 },
    { 0, 1, 0, 0, 1, 0 },
    { 0, 0, 1, 0, 0, 1 },
    { -0.9f, 0, 0, 1.2f, 0, 0 },
    { 1, 0, 0, -1, 0, 0.1f },
    { 1, 0, 0, 0, 1.2f, 1 },
};
} // namespace

float Filter::process (float x, float hz, float r, float w)
{
    hz = clampf (hz, 8.0f, std::min (20000.0f, fs * 0.45f));
    const float g = std::tan (kPi * hz / fs);

    if (type <= 1)
    {
        const float k = 2.0f - 1.96f * r;
        float lp, bp, hp;
        a.process (x, g, k, lp, bp, hp);
        const float mid = type == 0 ? bp : (lp + hp);
        return w < 0.5f ? lerp (lp, mid, w * 2.0f) : lerp (mid, hp, w * 2.0f - 2.0f + 1.0f);
    }
    if (type <= 7)
    {
        const float spread = w * 2.0f;  // octaves
        const float ga = std::tan (kPi * clampf (hz * std::exp2 (-spread), 8.0f, fs * 0.45f) / fs);
        const float gb = std::tan (kPi * clampf (hz * std::exp2 (spread), 8.0f, fs * 0.45f) / fs);
        const float k = 2.0f - 1.9f * r;
        const float in = clampf (x * 0.6f, -4.0f, 4.0f);
        float la, ba, ha, lb, bb, hb;
        a.process (in, ga, k, la, ba, ha);
        b.process (in, gb, k, lb, bb, hb);
        const float* m = kDualMix[type - 2];
        return 1.2f * (m[0] * la + m[1] * ba + m[2] * ha + m[3] * lb + m[4] * bb + m[5] * hb);
    }

    // ---- ladder (L modes, Adj Phaser, Cobalt Reso LP / Balanced LP / HP / Phase)
    const bool phaser = type == 33 || type == 37;
    const bool cobaltMorph = type >= 34;
    const float drive = phaser || cobaltMorph ? 0.0f : w;
    const float in = (clampf (x, -4.0f, 4.0f) + 0.1f) * (1.0f + 5.65f * drive);
    const float G = g / (1.0f + g);
    const float kBase = r * 4.3f * 1.38f;
    const float y4p = lastY4;
    const float k = std::abs (y4p) < 2.0f ? kBase * (0.75f - y4p * y4p * (1.0f / 16.0f)) : kBase / std::abs (y4p);
    // zero-delay feedback solve (linear stages)
    const float s0 = z[0], s1 = z[1], s2 = z[2], s3 = z[3];
    const float b1 = (1.0f - G);
    // each stage: y = G*v + (1-G)*s  where s is the integrator state scaled
    const float Sig = G * G * G * b1 * s0 + G * G * b1 * s1 + G * b1 * s2 + b1 * s3;
    const float G4 = G * G * G * G;
    const float u = (in - k * Sig) / (1.0f + k * G4);
    float v = u, y[4];
    float* st = z;
    for (int i = 0; i < 4; ++i)
    {
        // stages saturate (soft, about +-2): this is where Warp's drive turns into harmonics
        const float sv = i == 0 ? 2.0f * softclip (v * 0.5f) : v;
        const float vv = (sv - st[i]) * G;
        y[i] = vv + st[i];
        st[i] = y[i] + vv;
        v = y[i];
    }
    lastY4 = y[3];
    float out;
    if (phaser)
    {
        const float w2 = w * w;
        out = u - 4.0f * y[0] + 4.0f * (w2 + 2.0f) * y[1] - 8.0f * (w2 + 1.0f) * y[2] + 4.0f * (w2 + 1.0f) * y[3];
        out *= 0.5f;
    }
    else if (type == 34)
    {
        // Reso LP: Morph fades 12 dB -> 24 dB
        out = lerp (y[1], y[3], w);
    }
    else if (type == 35 || type == 36)
    {
        // Balanced LP / HP: Morph goes 4-pole -> bandpass -> 1-pole (Cobalt8 manual); the passband is held up
        // as the resonance rises (the "balanced" types lose less low end at high resonance)
        const float comp = 1.0f + k * (type == 35 ? 0.45f : 0.25f);
        const float bp = 4.0f * (y[1] - 2.0f * y[2] + y[3]);
        const float p4 = type == 35 ? y[3] : u - 4.0f * y[0] + 6.0f * y[1] - 4.0f * y[2] + y[3];
        const float p1 = type == 35 ? y[0] : u - y[0];
        out = (w < 0.5f ? lerp (p4, bp, w * 2.0f) : lerp (bp, p1, w * 2.0f - 1.0f)) * comp;
    }
    else
    {
        const float* m = kLMix[std::min (type, 32) - 8];
        out = m[0] * u + m[1] * y[0] + m[2] * y[1] + m[3] * y[2] + m[4] * y[3];
    }
    return out / (1.0f + 1.4125f * drive);
}
} // namespace co2
