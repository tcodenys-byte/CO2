// CO2 — by byte
// Oscillator Cores. Each Core is a waveform family with one Contour control, as on the
// Carbon8. Everything runs at the engine's 2x rate and reads band-limited tables chosen
// by the (effective) frequency, so aliasing stays low on the plain and lightly-shaped waves.
#include "Osc.h"

namespace co2
{
namespace
{
enum Family { F_HSYNC, F_FOLD, F_PWM, F_WINSYNC, F_PINCH, F_SQUASH, F_SCRUNCH, F_ALTSYNC, F_DEREZ,
              F_PM, F_REV, F_SHAPER, F_LOFIFOLD, F_CLKNOISE, F_RESNOISE, F_RESO, F_DUALINV };

struct CoreDef { uint8_t family, wave, variant; };

const CoreDef kCores[56] = {
    { F_HSYNC, W_SAW, 0 }, { F_HSYNC, W_SQR, 0 }, { F_HSYNC, W_TRI, 0 }, { F_HSYNC, W_SINE, 1 },
    { F_FOLD, W_TRI, 0 }, { F_FOLD, W_TRI, 1 }, { F_FOLD, W_SAW, 1 }, { F_FOLD, W_TRI, 2 },
    { F_PWM, W_SAW, 0 },
    { F_WINSYNC, W_SINE, 0 }, { F_WINSYNC, W_WT1, 0 }, { F_WINSYNC, W_WT2, 0 }, { F_WINSYNC, W_WT3, 0 },
    { F_PINCH, W_WT1, 0 }, { F_PINCH, W_WT2, 0 }, { F_PINCH, W_WT3, 0 }, { F_PINCH, W_WT4, 0 },
    { F_SQUASH, W_SINE, 0 }, { F_SQUASH, W_WT1, 0 }, { F_SQUASH, W_WT2, 0 }, { F_SQUASH, W_WT3, 0 },
    { F_SCRUNCH, W_WT1, 0 }, { F_SCRUNCH, W_WT2, 0 }, { F_SCRUNCH, W_WT3, 0 }, { F_SCRUNCH, W_WT4, 0 },
    { F_ALTSYNC, W_WT1, 0 }, { F_ALTSYNC, W_WT2, 0 }, { F_ALTSYNC, W_WT3, 0 }, { F_ALTSYNC, W_WT4, 0 },
    { F_DEREZ, W_TRI, 0 }, { F_DEREZ, W_WT1, 0 }, { F_DEREZ, W_WT2, 0 }, { F_DEREZ, W_WT3, 0 },
    { F_PM, W_WT1, 0 }, { F_PM, W_WT2, 0 }, { F_PM, W_TRI, 0 }, { F_PM, W_WT3, 0 },
    { F_REV, W_WT1, 0 }, { F_REV, W_WT2, 0 }, { F_REV, W_WT3, 0 }, { F_REV, W_WT4, 0 },
    { F_SHAPER, W_WT1, 0 }, { F_SHAPER, W_WT2, 0 }, { F_SHAPER, W_WT3, 0 }, { F_SHAPER, W_WT4, 0 },
    { F_LOFIFOLD, W_WT1, 0 }, { F_LOFIFOLD, W_WT2, 0 },
    { F_CLKNOISE, W_SINE, 0 }, { F_RESNOISE, W_SINE, 0 },
    { F_RESO, W_SINE, 0 }, { F_RESO, W_SAW, 1 }, { F_RESO, W_SQR, 2 },
    { F_DUALINV, W_SAW, 0 }, { F_DUALINV, W_TRI, 0 }, { F_DUALINV, W_WT1, 0 }, { F_DUALINV, W_WT2, 0 },
};

inline float triFold (float x)
{
    // triangle wavefolder: maps any x back into -1..1
    const float t = frac ((x + 1.0f) * 0.25f);
    return 4.0f * std::abs (t - 0.5f) - 1.0f;
}

inline float quant (float x, float steps) { return std::round (x * steps) / steps; }
} // namespace

void Osc::reset (bool resetPhase, float startPhase)
{
    if (resetPhase)
    {
        phase = startPhase;
        slave = 0.0f;
        sign = 1.0f;
        heldPhase = 1.0f;
    }
}

float Osc::process (float dt, float c)
{
    const auto& T = WaveTables::get();
    const auto& d = kCores[core < 0 ? 0 : (core > 55 ? 55 : core)];
    dt = std::min (dt, 0.45f);

    phase += dt;
    bool wrapped = false;
    if (phase >= 1.0) { phase -= std::floor (phase); wrapped = true; }
    const float p = (float) phase;
    const int lvl = WaveTables::levelFor (dt);
    const int w = d.wave;
    float y = 0.0f;

    switch (d.family)
    {
        case F_HSYNC:
        {
            const float ratio = std::exp2 (c * 4.0f);           // 1..16
            slave += dt * ratio;
            if (wrapped) { slave = p * ratio; if (d.variant == 1) { randA = randB; randB = rng.bip(); } }
            if (d.variant == 1)
            {
                // random slave: new random target every slave cycle, cosine-smoothed
                if (slave >= 1.0f) { slave -= std::floor (slave); randA = randB; randB = rng.bip(); }
                const float t = 0.5f - 0.5f * std::cos (kPi * slave);
                y = lerp (randA, randB, t);
            }
            else
                y = T.read (w, WaveTables::levelFor (dt * ratio), slave);
            break;
        }
        case F_FOLD:
        {
            float x = d.variant == 2 ? 0.5f * (T.read (W_TRI, lvl, p) + T.read (W_SAW, lvl, p)) : T.read (w, lvl, p);
            if (d.variant >= 1) x = quant (x, 24.0f);
            y = triFold (x * (1.0f + c * 7.0f));
            if (d.variant >= 1) y = quant (y, 16.0f);
            break;
        }
        case F_PWM:
        {
            const float width = 0.5f - c * 0.47f;
            // band-limited pulse = difference of two saws (DC is removed after the filter)
            y = (T.read (W_SAW, lvl, p) - T.read (W_SAW, lvl, p + width)) * 0.9f;
            break;
        }
        case F_WINSYNC:
        {
            const float ratio = 1.0f + c * 15.0f;
            slave += dt * ratio;
            if (wrapped) slave = p * ratio;
            const float win = 0.5f - 0.5f * T.read (W_SINE, 0, p + 0.25f);   // hann over the master cycle
            y = T.read (w, WaveTables::levelFor (dt * ratio), slave) * win * 1.3f;
            break;
        }
        case F_PINCH:
        {
            const float k = 1.0f + c * 12.0f;
            const float q = p < 0.5f ? 0.5f * std::pow (2.0f * p, k) : 1.0f - 0.5f * std::pow (2.0f * (1.0f - p), k);
            y = T.read (w, std::max (0, lvl - (int) (c * 3.0f)), q);
            break;
        }
        case F_SQUASH:
        {
            const float q = std::pow (p, 1.0f + c * 7.0f);
            y = T.read (w, std::max (0, lvl - (int) (c * 3.0f)), q);
            break;
        }
        case F_SCRUNCH:
        {
            const float k = 1.0f + c * 7.0f;
            const float q = p * k;
            y = q < 1.0f ? T.read (w, WaveTables::levelFor (dt * k), q) : 0.0f;
            break;
        }
        case F_ALTSYNC:
        {
            const float ratio = 1.0f + c * 7.0f;
            slave += dt * ratio;
            if (wrapped) { slave = p * ratio; sign = -sign; }
            y = sign * T.read (w, WaveTables::levelFor (dt * ratio), slave);
            break;
        }
        case F_DEREZ:
        {
            const float inv = 1.0f - c;
            const float steps = 2.0f + inv * inv * inv * 2045.0f;
            const float q = std::floor (p * steps) / steps;
            y = T.read (w, lvl, q);
            break;
        }
        case F_PM:
        {
            const float m = T.read (W_SINE, 0, p * 2.0f);
            y = T.read (w, std::max (0, lvl - (int) (c * 3.0f)), p + c * 0.45f * m);
            break;
        }
        case F_REV:
        {
            const float ratio = 1.0f + c * 7.0f;
            slave += dt * ratio;
            if (wrapped) slave = p * ratio;
            y = T.read (w, WaveTables::levelFor (dt * ratio), 1.0f - frac (slave));
            break;
        }
        case F_SHAPER:
        {
            const float x = T.read (w, lvl, p);
            const float k = 1.0f + c * 6.0f;
            y = T.read (W_SINE, 0, x * k * 0.25f);
            break;
        }
        case F_LOFIFOLD:
        {
            const float x = quant (T.read (w, lvl, p), 32.0f);
            y = quant (triFold (x * (1.0f + c * 6.0f)), 12.0f);
            break;
        }
        case F_CLKNOISE:
        {
            // LFSR clocked at a multiple of the pitch; Contour shortens the register (more tonal)
            const float k = 1.0f + (1.0f - c) * 31.0f;
            heldPhase += dt * k;
            if (heldPhase >= 1.0f)
            {
                heldPhase -= std::floor (heldPhase);
                const int bits = c > 0.66f ? 7 : (c > 0.33f ? 11 : 15);
                const uint32_t mask = (1u << bits) - 1u;
                const uint32_t b = ((lfsr >> 0) ^ (lfsr >> 1)) & 1u;
                lfsr = ((lfsr >> 1) | (b << (bits - 1))) & mask;
                if (lfsr == 0) lfsr = 1;
                held = (lfsr & 1u) ? 0.8f : -0.8f;
            }
            y = held;
            break;
        }
        case F_RESNOISE:
        {
            // white noise through a resonant state-variable filter at the note's pitch
            const float g = std::tan (kPi * std::min (dt, 0.24f));
            const float k = 0.06f;
            const float n = rng.bip();
            const float hp = (n - (k + g) * svfBand - svfLow) / (1.0f + g * (g + k));
            const float bp = g * hp + svfBand;
            const float lp = g * bp + svfLow;
            svfBand = g * hp + bp;
            svfLow = g * bp + lp;
            const float m = c * 2.0f;
            y = m < 1.0f ? lerp (lp, bp * 0.6f, m) : lerp (bp * 0.6f, hp, m - 1.0f);
            y = softclip (y * 0.5f);
            break;
        }
        case F_RESO:
        {
            // resonant phase-distortion: a sine at a higher ratio, restarted each cycle under a window
            const float ratio = 1.0f + c * 15.0f;
            slave += dt * ratio;
            if (wrapped) slave = p * ratio;
            const float s = T.read (W_SINE, WaveTables::levelFor (dt * ratio), slave);
            float win;
            if (d.variant == 0)      win = 0.5f - 0.5f * T.read (W_SINE, 0, p + 0.25f);
            else if (d.variant == 1) win = 1.0f - p;
            else                     win = p < 0.5f ? 1.0f : std::max (0.0f, 1.0f - (p - 0.5f) * 8.0f);
            y = (s * 0.5f + 0.5f) * win * 2.0f - 1.0f;
            break;
        }
        case F_DUALINV:
        {
            y = T.read (w, lvl, p);
            const float hw = c * 0.25f;
            if (std::abs (p - 0.25f) < hw || std::abs (p - 0.75f) < hw) y = -y;
            break;
        }
        default: break;
    }
    return y;
}

// ---------------------------------------------------------------- XCore
float XCore::combine (int mode, float o1, float o2, float x, float g1, float g2, float subDt)
{
    float f = o2;
    switch (mode)
    {
        case 0: f = o2 + x * (o1 * o2 - o2); break;                                          // RM
        case 1: { const float t = 1.0f - x; f = std::min (o2, o1 + 2.0f * t * t); break; }   // Min Mod
        case 2:
        {
            // osc1 sweeps a one-pole lowpass on osc2
            const float u = clamp01 ((o1 + 1.0f) * 0.5f) * x;
            const float coef = 1.0f - std::exp (-kTwoPi * (0.003f + 0.45f * u * u));
            lp += coef * (o2 - lp);
            f = x <= 0.0001f ? o2 : lp;
            break;
        }
        case 3: { const float u = clamp01 ((o1 + 1.0f) * 0.5f); f = o2 + u * x * (o2 * o2 - o2); break; } // Shaper
        case 4:
        {
            sub += subDt * 0.5f;
            sub -= std::floor (sub);
            const float s = sineFast (sub);
            f = o2 + x * (s * o2 - o2);
            break;
        }
        default: break;   // 5: Single Contour is applied before osc2 renders; plain sum here
    }
    return o1 * g1 + f * g2;
}

float levelGain (float l)
{
    // Carbon8 level curve (gain x 10000 per Level value)
    static const short G[128] = {
        0, 0, 8, 9, 10, 12, 13, 15, 17, 19, 21, 23, 26, 29, 32, 35, 39, 43, 47, 52, 57, 63, 69, 76, 83, 91,
        99, 108, 117, 128, 139, 150, 163, 176, 191, 206, 222, 239, 257, 277, 297, 319, 342, 366, 391, 418,
        447, 476, 508, 540, 575, 611, 649, 688, 729, 773, 818, 864, 913, 964, 1017, 1072, 1129, 1188, 1250,
        1314, 1380, 1448, 1518, 1591, 1667, 1744, 1824, 1907, 1992, 2079, 2170, 2262, 2357, 2455, 2555,
        2658, 2763, 2871, 2981, 3095, 3210, 3328, 3449, 3572, 3698, 3827, 3957, 4091, 4227, 4365, 4506,
        4649, 4795, 4942, 5093, 5245, 5400, 5557, 5717, 5878, 6042, 6208, 6376, 6546, 6718, 6891, 7067,
        7245, 7424, 7605, 7788, 7973, 8159, 8347, 8536, 8727, 8919, 9113, 9308, 9504, 9702, 9901,
    };
    const float x = clamp01 (l) * 127.0f;
    const int i = std::min (126, (int) x);
    return (G[i] + (G[i + 1] - G[i]) * (x - (float) i)) * 0.0001f;
}
} // namespace co2
