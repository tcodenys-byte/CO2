// CO2 — by byte
// LFOs (15 shapes with Transform) and 4-stage envelopes (8 types).
#pragma once
#include "Dsp.h"

namespace co2
{
// LFO rate (free running): Carbon8 law 0.0001 + 18 (Rate/127)^3 Hz
inline float lfoHz (float rate01) { const float r = clamp01 (rate01); return 0.0001f + 18.0f * r * r * r; }
// synced rate: 20 divisions over the Rate range, 4 bars at 0 ... 1/64 from 114 (as the Carbon8 panel names them)
inline float lfoSyncBeats (float rate01)
{
    static const float b[20] = { 16, 8, 4, 3, 2, 4.0f / 3.0f, 1.5f, 1, 2.0f / 3.0f, 0.75f, 0.5f, 1.0f / 3.0f,
                                 0.375f, 0.25f, 1.0f / 6.0f, 0.1875f, 0.125f, 1.0f / 12.0f, 0.09375f, 0.0625f };
    return b[std::min (19, (int) (clamp01 (rate01) * 127.0f + 0.5f) / 6)];
}

struct Lfo
{
    float phase = 0.0f;
    float out = 0.0f;
    float randPrev = 0.0f, randNext = 0.0f, slew = 0.0f;
    bool done = false;
    Rng rng { 0x1234567u };

    void retrigger() { phase = 0.0f; done = false; randPrev = randNext; randNext = rng.bip(); }

    // advance by cycles and compute; shape 0..14, t (transform) -1..1, mode 0 retrig, 1 free, 2 single
    float tick (float cycles, float shapeF, float t, int mode)
    {
        if (! done)
        {
            phase += cycles;
            if (phase >= 1.0f)
            {
                if (mode == 2) { phase = 0.9999f; done = true; }
                else
                {
                    phase -= std::floor (phase);
                    randPrev = randNext;
                    randNext = rng.bip();
                }
            }
        }
        const int shape = std::clamp ((int) (shapeF + 0.5f), 0, 14);
        // LFOs modulate one way (0 .. depth): the sine / triangle shapes start a cycle at their bottom
        const float ph = shape <= 4 ? frac (phase + 0.75f) : phase;
        out = eval (shape, ph, clampf (t, -1.0f, 1.0f), cycles);
        return out;
    }

    float eval (int shape, float p, float t, float cycles)
    {
        const float at = std::abs (t);
        auto tri = [] (float q) { q = frac (q); return q < 0.5f ? 4.0f * q - 1.0f : 3.0f - 4.0f * q; };
        switch (shape)
        {
            case 0: { const float s = sineFast (p); const float saw = t >= 0 ? 2.0f * p - 1.0f : 1.0f - 2.0f * p; return lerp (s, saw, at); }
            case 1:
            {
                const float pw = 0.5f + 0.45f * t;
                const float q = p < pw ? 0.5f * p / pw : 0.5f + 0.5f * (p - pw) / (1.0f - pw);
                return sineFast (q);
            }
            case 2:
            {
                const float sym = 0.5f + 0.49f * t;
                return p < sym ? -1.0f + 2.0f * p / sym : 1.0f - 2.0f * (p - sym) / (1.0f - sym);
            }
            case 3: return tri (p * (1.0f + 3.0f * at) + 0.25f);
            case 4: return clampf (tri (p + 0.25f) * (1.0f + 4.0f * at), -1.0f, 1.0f);
            case 5: return p < 0.5f + 0.45f * t ? 1.0f : -1.0f;
            case 6:
            {
                const float k = 4.0f + (1.0f - (t + 1.0f) * 0.5f) * 60.0f;
                return p < 0.5f ? 1.0f - 2.0f * std::exp (-k * p) : -1.0f + 2.0f * std::exp (-k * (p - 0.5f));
            }
            case 7: case 10:
            {
                const float y = 2.0f * std::pow (p, std::exp2 (t * 2.0f)) - 1.0f;
                return shape == 10 ? y : -y;   // Ramp< rises, Ramp> falls
            }
            case 8: case 11:
            {
                const float m = 0.5f + 0.4f * t;
                const float y = p < m ? -1.0f + p / m : (p - m) / (1.0f - m);
                return shape == 11 ? y : -y;
            }
            case 9: case 12:
            {
                const float y = clampf ((2.0f * p - 1.0f) * (1.0f + 3.0f * at), -1.0f, 1.0f);
                return shape == 12 ? y : -y;
            }
            case 13:
            {
                const float f = 0.02f + 0.98f * (t + 1.0f) * 0.5f;
                return p < f ? lerp (randPrev, randNext, p / f) : randNext;
            }
            case 14:
            default:
            {
                const float rate = 0.0005f + std::pow (1.0f - (t + 1.0f) * 0.5f, 3.0f) * 0.5f;
                const float coef = 1.0f - std::exp (-std::max (cycles, 1e-6f) / rate);
                slew += (randNext - slew) * coef;
                return slew;
            }
        }
    }
};

// ---------------------------------------------------------------- envelopes
// Stage time: 12 s x (v/127)^3.5, fitted to two hardware recordings (Attack 70 = ~1.5 s on Despair Strings,
// Decay 36 = ~0.13 s on Squarized Arp); Long types double it.
inline float egSeconds (float v01, bool longType)
{
    const float v = clamp01 (v01);
    return (0.0006f + 12.0f * v * v * v * std::sqrt (v)) * (longType ? 2.0f : 1.0f);
}

struct Env
{
    enum Stage { Idle, Attack, Decay, Sustain, Release };
    Stage stage = Idle;
    float level = 0.0f, start = 0.0f, x = 0.0f;

    void gate (bool on, bool legato = false)
    {
        if (on)
        {
            if (legato && stage != Idle && stage != Release) return;
            stage = Attack; start = level; x = 0.0f;
        }
        else if (stage != Idle)
        {
            stage = Release; start = level; x = 0.0f;
        }
    }
    void kill() { stage = Idle; level = 0.0f; }
    bool active() const { return stage != Idle; }

    static float curve (int type, float u, bool rising)
    {
        switch (type & 3)
        {
            case 0: return rising ? (1.0f - std::exp (-2.5f * u)) / (1.0f - std::exp (-2.5f))
                                  : (1.0f - std::exp (-5.0f * u)) / (1.0f - std::exp (-5.0f));
            case 1: return rising ? (1.0f - std::exp (-5.0f * u)) / (1.0f - std::exp (-5.0f))
                                  : (1.0f - std::exp (-9.0f * u)) / (1.0f - std::exp (-9.0f));
            case 2: return u * u * (3.0f - 2.0f * u);
            default: return u;
        }
    }

    // a/d/r 0..1 (times), s 0..1 level; dt in seconds; drSpeed speeds up decay and release
    float process (int type, float a, float d, float s, float r, float dt, float drSpeed = 1.0f)
    {
        const bool lng = type >= 4;
        switch (stage)
        {
            case Idle: level = 0.0f; break;
            case Attack:
                x += dt / egSeconds (a, lng);
                if (x >= 1.0f) { level = 1.0f; stage = Decay; start = 1.0f; x = 0.0f; }
                else level = start + (1.0f - start) * curve (type, x, true);
                break;
            case Decay:
                x += dt * drSpeed / egSeconds (d, lng);
                if (x >= 1.0f) { level = s; stage = Sustain; }
                else level = start + (s - start) * curve (type, x, false);
                break;
            case Sustain: level += (s - level) * 0.01f; break;
            case Release:
            {
                const float rs = std::min (egSeconds (r, lng), lng ? 20.0f : 10.0f);
                x += dt * drSpeed / rs;
                if (x >= 1.0f) { level = 0.0f; stage = Idle; }
                else level = start * (1.0f - curve (type, x, false));
                break;
            }
        }
        return level;
    }
};
} // namespace co2
