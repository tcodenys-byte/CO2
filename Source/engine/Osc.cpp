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
    { F_HSYNC, W_SAW, 0 }, { F_HSYNC, W_SQR, 0 }, { F_HSYNC, W_TRI, 0 }, { F_HSYNC, W_RAND, 0 },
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
    // Carbon8's folder: |x - 3 - 4 floor((x - 1) / 4)| - 1
    return std::abs (x - 3.0f - 4.0f * std::floor ((x - 1.0f) * 0.25f)) - 1.0f;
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

float Osc::process (float dt, float c, float b)
{
    const auto& T = WaveTables::get();
    dt = std::min (dt, 0.45f);

    phase += dt;
    bool wrapped = false;
    if (phase >= 1.0) { phase -= std::floor (phase); wrapped = true; ++cycle; }
    const float p = (float) phase;
    if (core >= 56) return cobalt (std::min (core - 56, 39), p, wrapped, dt, c, b);
    const auto& d = kCores[core < 0 ? 0 : (core > 55 ? 55 : core)];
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
            y = triFold (x * (1.0f + c * 10.0f));   // Contour 19 = gain 2.5, as on the hardware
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
            // the cycle is squeezed towards its centre, up to 4x: the table's spectrum moves up like a formant
            const float k = 1.0f + c * 3.0f;
            const float q = clamp01 (0.5f + (p - 0.5f) * k);
            y = T.read (w, std::max (0, lvl - (int) (c * 2.0f)), q);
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
            // sample-and-hold noise, a new value every 150 * Contour^3 + 1 samples (not pitched)
            heldPhase += 1.0f;
            if (heldPhase >= 150.0f * c * c * c + 1.0f) { heldPhase = 0.0f; held = rng.bip(); }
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

// ---------------------------------------------------------------- Cobalt8 algorithms
// Param A / Param B as named on the Cobalt8. Shapes follow the manual's descriptions.
float Osc::cobalt (int alg, float p, bool wrapped, float dt, float a, float b)
{
    const auto& T = WaveTables::get();
    const int lvl = WaveTables::levelFor (dt);
    static const int basic[3] = { W_SAW, W_SQR, W_TRI };
    auto rd = [&] (int w, float ph, float pdt) { return T.read (w, WaveTables::levelFor (pdt), ph); };
    auto advance = [&] (double& ph, float inc) { ph += inc; ph -= std::floor (ph); return (float) ph; };
    // Spread (Param B on several algorithms): 0 in tune, up to 63 detune, 64..127 musical intervals
    auto spreadRatio = [] (float bb)
    {
        if (bb < 0.5f) { const float x = bb * 2.0f; return std::exp2 (x * x * 0.6f / 12.0f); }
        static const float iv[8] = { 1.0f / 2.0f, 2.0f, 3.0f / 2.0f, 4.0f / 3.0f, 5.0f / 4.0f, 6.0f / 5.0f, 3.0f, 4.0f };
        return iv[std::min (7, (int) ((bb - 0.5f) * 16.0f))];
    };
    float y = 0.0f;
    switch (alg)
    {
        case 0:   // VA Sweep: sine -> tri -> saw -> square, B spread
        case 1:   // VA Crushed: sine -> tri -> saw, B bit crush
        {
            const int n = alg == 0 ? 3 : 2;
            const float x = a * (float) n;
            const int i = std::min (n - 1, (int) x);
            static const int seq[4] = { W_SINE, W_TRI, W_SAW, W_SQR };
            auto shape = [&] (float ph, float pdt) { return lerp (rd (seq[i], ph, pdt), rd (seq[i + 1], ph, pdt), x - (float) i); };
            y = shape (p, dt);
            if (alg == 0 && b > 0.0f)
            {
                const float r = spreadRatio (b);
                y = 0.6f * (y + shape (advance (ph2, dt * r), dt * r));
            }
            else if (alg == 1 && b > 0.0f)
            {
                const float steps = std::exp2 (8.0f - 6.5f * b);
                y = std::round (y * steps) / steps;
            }
            break;
        }
        case 2: case 3: case 4:   // Spread Saw / Sqr / Tri: A weight of the detuned pair, B spread
        {
            const int w = basic[alg - 2];
            const float r = spreadRatio (b);
            const float d1 = rd (w, advance (ph2, dt * r), dt * r);
            const float d2 = rd (w, advance (ph3, dt / r), dt / r);
            y = lerp (rd (w, p, dt), 0.5f * (d1 + d2), a) * (1.0f + 0.3f * a);
            break;
        }
        case 5: case 6:   // PWM / PWM Dual (width alternates every other cycle), B spread
        {
            float width = 0.5f - a * 0.47f;
            if (alg == 6 && (cycle & 1)) width = 1.0f - width;
            y = (T.read (W_SAW, lvl, p) - T.read (W_SAW, lvl, p + width)) * 0.9f;
            if (b > 0.0f)
            {
                const float r = spreadRatio (b);
                const float q = advance (ph2, dt * r);
                const int l2 = WaveTables::levelFor (dt * r);
                y = 0.6f * (y + (T.read (W_SAW, l2, q) - T.read (W_SAW, l2, q + width)) * 0.9f);
            }
            break;
        }
        case 7:   // PWM Tri Sqr: A triangle width, B asymmetry towards a square
        {
            const float sym = 0.5f + (a - 0.5f) * 0.96f;
            const float tri = p < sym ? -1.0f + 2.0f * p / sym : 1.0f - 2.0f * (p - sym) / (1.0f - sym);
            y = lerp (tri, clampf (tri * 4.0f, -1.0f, 1.0f), b);
            break;
        }
        case 8:   // PWM Saw Erase: A saw / pulse ratio, B pulse width
        {
            const float width = 0.5f - b * 0.47f;
            const float pulse = (T.read (W_SAW, lvl, p) - T.read (W_SAW, lvl, p + width)) * 0.9f;
            y = lerp (T.read (W_SAW, lvl, p), p < width ? T.read (W_SAW, lvl, p) : pulse * 0.5f, a);
            break;
        }
        case 9:   // PWM Tri Pinch: A width, B asymmetry
        {
            const float width = 0.5f - a * 0.45f;
            const float q = p < width ? 0.5f * p / width : 0.5f + 0.5f * (p - width) / (1.0f - width);
            const float k = 1.0f + b * 6.0f;
            const float pinch = q < 0.5f ? 0.5f * std::pow (2.0f * q, k) : 1.0f - 0.5f * std::pow (2.0f * (1.0f - q), k);
            y = T.read (W_TRI, lvl, pinch);
            break;
        }
        case 10: case 11: case 12:   // Hard Sync: A sync ratio, B sub-oscillator (square, -1 octave)
        {
            const int w = basic[alg - 10];
            const float ratio = std::exp2 (a * 4.0f);
            slave += dt * ratio;
            if (wrapped) slave = p * ratio;
            const float sub = (cycle & 1) ? -1.0f : 1.0f;
            y = lerp (T.read (w, WaveTables::levelFor (dt * ratio), slave), sub * 0.8f, b * 0.5f);
            break;
        }
        case 13: case 14: case 15:   // Fractal: A sync ratio, B asymmetry
        {
            const int w = basic[alg - 13];
            const float ratio = 1.0f + a * 7.0f;
            const float q = frac (p * ratio + b * 0.5f * p);
            y = 0.55f * (T.read (w, lvl, p) + T.read (w, WaveTables::levelFor (dt * ratio), q) * (1.0f - p * b));
            break;
        }
        case 16: case 17: case 18:   // Reverse: A playback rate, B switch point
        {
            const int w = basic[alg - 16];
            const float ratio = 1.0f + a * 3.0f;
            const float sw = 0.1f + b * 0.8f;
            const float q = p < sw ? frac (p * ratio) : frac ((1.0f - (p - sw) / (1.0f - sw) * (1.0f - sw)) * ratio);
            y = T.read (w, WaveTables::levelFor (dt * ratio), q);
            break;
        }
        case 19:  // Window Amp Sync: A sync ratio, B window shape (hann -> trapezoid)
        {
            const float ratio = 1.0f + a * 15.0f;
            slave += dt * ratio;
            if (wrapped) slave = p * ratio;
            const float hann = 0.5f - 0.5f * T.read (W_SINE, 0, p + 0.25f);
            const float trap = clampf ((0.5f - std::abs (p - 0.5f)) * 8.0f, 0.0f, 1.0f);
            y = T.read (W_SINE, WaveTables::levelFor (dt * ratio), slave) * lerp (hann, trap, b) * 1.3f;
            break;
        }
        case 20: case 21: case 22:   // Metal: A sync rate, B carrier / modulated balance
        {
            const int w = basic[alg - 20];
            const float ratio = 1.0f + a * 7.0f;
            const float m = T.read (W_SQR, WaveTables::levelFor (dt * ratio * 1.414f), p * ratio * 1.414f);
            const float base = T.read (w, lvl, p);
            y = lerp (base * m, base, b);
            break;
        }
        case 23: case 24: case 25: case 26: case 27: case 28:   // Ring mod: A coarse ratio (16 steps), B fine
        {
            static const int car[6] = { W_SAW, W_SQR, W_TRI, W_TRI, W_SAW, W_SAW };
            static const int mod[6] = { W_SAW, W_SQR, W_TRI, W_SQR, W_SQR, W_TRI };
            // 16 ratios 0.125 ... 4 (A >> 3), quarter steps so that A = 64 / 96 land on 2x / 3x (harmonic)
            static const float ratios[17] = { 0.125f, 0.25f, 0.5f, 0.75f, 1.0f, 1.25f, 1.5f, 1.75f, 2.0f,
                                              2.25f, 2.5f, 2.75f, 3.0f, 3.25f, 3.5f, 4.0f, 4.0f };
            const int k = std::min (15, (int) (a * 127.0f + 0.5f) >> 3);
            const float r = lerp (ratios[k], ratios[k + 1], b);
            const float q = advance (ph2, dt * r);
            y = T.read (car[alg - 23], lvl, p) * T.read (mod[alg - 23], WaveTables::levelFor (dt * r), q) * 1.2f;
            break;
        }
        case 29: case 30: case 31:   // FM by a square: A depth, B modulator frequency
        {
            static const int car[3] = { W_SAW, W_SQR, W_TRI };
            const float r = 0.5f + b * 7.5f;
            const float m = T.read (W_SQR, WaveTables::levelFor (dt * r), advance (ph2, dt * r));
            y = T.read (car[alg - 29], std::min (WaveTables::Levels - 1, lvl + (int) (a * 3.0f)), p + a * a * 0.6f * m);
            break;
        }
        case 32: case 33: case 34:   // Noise AM: A depth, B noise filter cutoff
        {
            static const int car[3] = { W_SAW, W_SQR, W_TRI };
            const float coef = 0.002f + b * b * 0.9f;
            nlp += coef * (rng.bip() - nlp);
            const float n = clampf (nlp * (2.0f + (1.0f - b) * 6.0f), -1.0f, 1.0f);
            y = T.read (car[alg - 32], lvl, p) * (1.0f - a + a * n);
            break;
        }
        case 35: case 36: case 37:   // Chaos: A unquantised ring-mod ratio, B randomisation per cycle
        {
            const int w = basic[alg - 35];
            if (wrapped) chaosR = 1.0f + rng.bip() * b * 0.5f;
            const float r = (1.0f + a * 7.0f) * chaosR;
            y = T.read (w, lvl, p) * T.read (w, WaveTables::levelFor (dt * r), advance (ph2, dt * r));
            break;
        }
        case 38:  // Fold Tri: A fold, B DC offset
            y = triFold (T.read (W_TRI, lvl, p) * (1.0f + a * 10.0f) + (b - 0.5f) * 2.0f);
            break;
        default:  // 39 Filt Noise: A cutoff, B morph LP -> BP -> HP
        {
            const float fc = 30.0f * std::exp2 (a * 9.5f);
            const float g = std::tan (kPi * std::min (0.24f, fc * invFs));
            const float k = 0.5f;
            const float n = rng.bip();
            const float hp = (n - (k + g) * svfBand - svfLow) / (1.0f + g * (g + k));
            const float bp = g * hp + svfBand, lp = g * bp + svfLow;
            svfBand = g * hp + bp; svfLow = g * bp + lp;
            const float m = b * 2.0f;
            y = (m < 1.0f ? lerp (lp, bp, m) : lerp (bp, hp, m - 1.0f)) * 0.8f;
            break;
        }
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
