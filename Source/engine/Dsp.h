// CO2 — by byte
// Small DSP helpers shared by the engine. Plain C++17, no JUCE.
#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <vector>

namespace co2
{
constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float clamp01 (float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
inline float clampf (float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float frac (float x) { return x - std::floor (x); }
inline float lerp (float a, float b, float t) { return a + (b - a) * t; }
inline float semis (float s) { return std::exp2 (s * (1.0f / 12.0f)); }
inline float bi (int v) { return (float) (v - 63) / 63.0f; }      // 0..127, 63 = 0 -> -1..+1
inline float uni (int v) { return (float) v / 127.0f; }

// fast tanh-ish soft clip
inline float softclip (float x)
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// xorshift noise, -1..1
struct Rng
{
    uint32_t s = 0x9E3779B9u;
    explicit Rng (uint32_t seed = 0x9E3779B9u) : s (seed ? seed : 1u) {}
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float bip() { return (float) (int32_t) next() * (1.0f / 2147483648.0f); }
    float unit() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }
};

// one-pole smoother
struct Smooth
{
    float y = 0.0f, a = 0.01f;
    void setTime (float seconds, float fs) { a = 1.0f - std::exp (-1.0f / std::max (1.0f, seconds * fs)); }
    float process (float x) { y += a * (x - y); return y; }
    void reset (float v) { y = v; }
};

// DC blocker
struct DcBlock
{
    float x1 = 0, y1 = 0, r = 0.9995f;
    float process (float x) { const float y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
    void reset() { x1 = y1 = 0; }
};

// 2x decimator: windowed-sinc half-band FIR (63 taps, Blackman-Harris)
struct Halfband
{
    static constexpr int T = 63;
    float h[T];
    float buf[T * 2] {};
    int pos = 0;
    Halfband();
    // feed two oversampled samples (older first), get one output sample
    float process (float s0, float s1)
    {
        push (s0);
        push (s1);
        float acc = 0.0f;
        const float* x = buf + pos;   // last T samples, oldest first
        for (int i = 0; i < T; ++i) acc += h[i] * x[i];
        return acc;
    }
    void push (float s)
    {
        buf[pos] = s;
        buf[pos + T] = s;
        pos = (pos + 1) % T;
    }
    void reset() { std::fill (buf, buf + T * 2, 0.0f); pos = 0; }
};

// ---------------------------------------------------------------- band-limited single-cycle tables
// 0 sine, 1 triangle, 2 saw, 3 square, 4..7 WT1..WT4, 8 random (a fixed random cycle, as Carbon's wave 4)
enum Wave { W_SINE, W_TRI, W_SAW, W_SQR, W_WT1, W_WT2, W_WT3, W_WT4, W_RAND, NumWaves };

struct WaveTables
{
    static constexpr int N = 2048, Levels = 11;
    // table[wave][level][N+1]
    std::vector<float> data;
    WaveTables();
    const float* table (int w, int level) const { return data.data() + ((size_t) w * Levels + (size_t) level) * (N + 1); }
    // level from the phase increment (cycles per sample at the oversampled rate)
    static int levelFor (float dt)
    {
        // level 0 holds up to 512 harmonics; each level halves
        const float h = 0.45f / std::max (1e-7f, dt);
        int l = 0;
        float lim = 512.0f;
        while (l < Levels - 1 && h < lim) { lim *= 0.5f; ++l; }
        return l;
    }
    float read (int w, int level, float phase) const
    {
        const float* t = table (w, level);
        const float x = frac (phase) * (float) N;
        const int i = (int) x;
        const float f = x - (float) i;
        return t[i] + (t[i + 1] - t[i]) * f;
    }
    static const WaveTables& get();
};

float sineFast (float phase); // phase in cycles
} // namespace co2
