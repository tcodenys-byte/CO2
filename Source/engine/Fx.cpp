// CO2 — by byte
#include "Fx.h"

namespace co2
{
// ---------------------------------------------------------------- biquads (RBJ)
static void rbj (Biquad& q, float b0, float b1, float b2, float a0, float a1, float a2)
{
    q.b0 = b0 / a0; q.b1 = b1 / a0; q.b2 = b2 / a0; q.a1 = a1 / a0; q.a2 = a2 / a0;
}
void Biquad::setLowShelf (float fs, float f, float dB)
{
    const float A = std::pow (10.0f, dB / 40.0f), w = kTwoPi * f / fs, c = std::cos (w), s = std::sin (w);
    const float al = s / 2.0f * std::sqrt (2.0f), sa = 2.0f * std::sqrt (A) * al;
    rbj (*this, A * ((A + 1) - (A - 1) * c + sa), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sa),
         (A + 1) + (A - 1) * c + sa, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sa);
}
void Biquad::setHighShelf (float fs, float f, float dB)
{
    const float A = std::pow (10.0f, dB / 40.0f), w = kTwoPi * f / fs, c = std::cos (w), s = std::sin (w);
    const float al = s / 2.0f * std::sqrt (2.0f), sa = 2.0f * std::sqrt (A) * al;
    rbj (*this, A * ((A + 1) + (A - 1) * c + sa), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sa),
         (A + 1) - (A - 1) * c + sa, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sa);
}
void Biquad::setPeak (float fs, float f, float q, float dB)
{
    const float A = std::pow (10.0f, dB / 40.0f), w = kTwoPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
    rbj (*this, 1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
}
void Biquad::setHP (float fs, float f, float q)
{
    const float w = kTwoPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
    rbj (*this, (1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
}
void Biquad::setLP (float fs, float f, float q)
{
    const float w = kTwoPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
    rbj (*this, (1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
}

// ---------------------------------------------------------------- slot
void FxSlot::prepare (float sampleRate)
{
    fs = sampleRate;
    const int big = (int) (fs * 4.2f);   // long delay mode reaches 4 s
    dl[0].init (big);
    dl[1].init (big);
    for (int i = 2; i < 8; ++i) dl[i].init ((int) (fs * 0.35f));
    pre[0].init ((int) (fs * 0.3f));
    pre[1].init ((int) (fs * 0.3f));
    for (auto& a : ap) a.init ((int) (fs * 0.03f));
    reset();
}

void FxSlot::reset()
{
    for (auto& d : dl) d.clear();
    for (auto& d : pre) d.clear();
    for (auto& d : ap) d.clear();
    for (auto& v : fb) v = 0;
    for (auto& r : phz) for (auto& v : r) v = 0;
    for (auto& v : apState) v = 0;
    for (auto& v : lp) v.y = 0;
    for (auto& v : hp) v.y = 0;
    env = 0;
    for (auto& r : eq) for (auto& b : r) b.reset();
}

static float delaySeconds (float p, bool sync, float bpm, int mode)
{
    if (sync)
    {
        static const float beats[16] = { 1.0f / 16, 1.0f / 12, 1.0f / 8, 1.0f / 6, 3.0f / 16, 1.0f / 4, 1.0f / 3, 3.0f / 8,
                                         1.0f / 2, 2.0f / 3, 3.0f / 4, 1.0f, 4.0f / 3, 1.5f, 2.0f, 3.0f };
        float b = beats[std::min (15, (int) (p * 15.999f))];
        if (mode == 2) b *= 2.0f;
        return std::min (4.0f, b * 60.0f / std::max (20.0f, bpm));
    }
    const float maxS = mode == 2 ? 4.0f : 2.0f;
    return 0.001f + maxS * p * p;
}

void FxSlot::process (int type, const float p[6], float amount, int delayMode, bool sync, float bpm,
                      float* L, float* R, int n)
{
    if (type != lastType) { reset(); lastType = type; }
    if (type <= 0) return;
    const float wetMul = clampf (amount, 0.0f, 2.0f);
    const float inv = 1.0f / fs;

    switch (type)
    {
        case 1: case 2: case 5: case 6: case 7:   // chorus / chorus V2 / flangers / unisoniser
        {
            const bool flange = type == 5 || type == 6;
            const bool v2 = type == 2;
            const bool uni = type == 7;
            const float wet = clamp01 (p[0] * wetMul);
            const float depth = p[1];
            const float rate = 0.03f + 6.0f * p[2] * p[2];
            float base, modAmt, feed, phaseOff;
            if (uni)
            {
                base = 0.012f; modAmt = 0.0005f + depth * 0.006f; feed = 0.0f; phaseOff = 0.25f + p[3] * 0.25f;
            }
            else if (flange)
            {
                base = 0.0002f + p[3] * 0.006f; modAmt = depth * 0.004f;
                feed = (p[4] * 0.95f) * (type == 6 ? -1.0f : 1.0f); phaseOff = p[5] * 0.5f;
            }
            else if (v2)
            {
                base = 0.010f; modAmt = depth * 0.008f; feed = p[3] * 0.85f; phaseOff = 1.0f / 3.0f;
            }
            else
            {
                base = 0.004f + p[3] * 0.030f; modAmt = depth * 0.008f; feed = (p[4] * 2.0f - 1.0f) * 0.85f; phaseOff = p[5] * 0.5f;
            }
            const int voices = uni ? 2 + (int) (p[2] * 4.0f) : (v2 ? 3 : 1);
            const float uniRate = uni ? 0.0f : rate;
            for (int i = 0; i < n; ++i)
            {
                lfoPhase += (uni ? 0.13f : uniRate) * inv;
                lfoPhase -= std::floor (lfoPhase);
                float wl = 0, wr = 0;
                for (int v = 0; v < voices; ++v)
                {
                    float ph = lfoPhase + (float) v / (float) voices;
                    float ml, mr;
                    if (uni)
                    {
                        // detuned copies: saw-swept delays give a steady pitch offset
                        const float det = (v + 1) * (0.5f + depth * 20.0f) * 0.0006f;
                        const float s = frac (lfoPhase * (1.0f + v * 0.37f) * 40.0f * (0.2f + det * 50.0f));
                        ml = base + modAmt * s;
                        mr = base + modAmt * frac (s + phaseOff);
                    }
                    else
                    {
                        ml = base + modAmt * (0.5f + 0.5f * sineFast (ph));
                        mr = base + modAmt * (0.5f + 0.5f * sineFast (ph + phaseOff));
                    }
                    wl += dl[0].read (ml * fs);
                    wr += dl[1].read (mr * fs);
                }
                wl /= (float) voices;
                wr /= (float) voices;
                if (uni && p[4] > 0.0f) { wl = lp[0].lp (wl, 1.0f - p[4] * 0.9f); wr = lp[1].lp (wr, 1.0f - p[4] * 0.9f); }
                dl[0].push (L[i] + feed * wl);
                dl[1].push (R[i] + feed * wr);
                if (uni && p[3] > 0.0f) { const float m = 0.5f * (wl + wr); wl = lerp (m, wl, p[3]); wr = lerp (m, wr, p[3]); }
                L[i] = lerp (L[i], wl, wet);
                R[i] = lerp (R[i], wr, wet);
            }
            break;
        }
        case 3: case 4:   // phaser / phaser V2
        {
            const bool v2 = type == 4;
            const float wet = clamp01 (p[0] * wetMul);
            const float depth = p[1];
            const float rate = 0.02f + 5.0f * p[2] * p[2];
            const float centre = 200.0f * std::exp2 (p[3] * 5.0f);
            const float feed = v2 ? p[4] * 0.9f : (p[4] * 2.0f - 1.0f) * 0.9f;
            const int stages = v2 ? 2 + 2 * (int) (p[5] * 5.0f) : 6;
            const float stOff = v2 ? 0.25f : p[5] * 0.5f;
            for (int i = 0; i < n; ++i)
            {
                lfoPhase += rate * inv;
                lfoPhase -= std::floor (lfoPhase);
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float lfo = sineFast (lfoPhase + (ch ? stOff : 0.0f));
                    const float f = clampf (centre * std::exp2 (lfo * depth * 2.5f), 30.0f, fs * 0.45f);
                    const float t = std::tan (kPi * f / fs);
                    const float a = (t - 1.0f) / (t + 1.0f);
                    float x = (ch ? R[i] : L[i]) + fb[ch] * feed;
                    for (int s = 0; s < stages; ++s)
                    {
                        const float y = a * x + phz[ch][s];
                        phz[ch][s] = x - a * y;
                        x = y;
                    }
                    fb[ch] = x;
                    float& o = ch ? R[i] : L[i];
                    o = lerp (o, 0.5f * (o + x) * 1.4f, wet);
                }
            }
            break;
        }
        case 8:   // tremolo
        {
            const float depth = clamp01 (p[0] * wetMul);
            const float rate = 0.1f + 15.0f * p[2] * p[2];
            const float stereo = p[1] * 0.5f;
            const float shape = p[3];
            for (int i = 0; i < n; ++i)
            {
                lfoPhase += rate * inv;
                lfoPhase -= std::floor (lfoPhase);
                auto g = [&] (float ph)
                {
                    const float s = sineFast (ph);
                    const float sq = clampf (s * (1.0f + shape * 20.0f), -1.0f, 1.0f);
                    return 1.0f - depth * (0.5f + 0.5f * sq);
                };
                L[i] *= g (lfoPhase);
                R[i] *= g (lfoPhase + stereo);
            }
            break;
        }
        case 9:   // lofi redux
        {
            const float amt = clamp01 (p[0] * wetMul);
            const float hold = 1.0f + p[1] * p[1] * 60.0f;
            const float bits = 16.0f - p[2] * 14.0f;
            const float steps = std::exp2 (bits);
            const float bcAmt = p[3];
            const float noise = p[4] * 0.05f;
            for (int i = 0; i < n; ++i)
            {
                if ((holdCount += 1.0f) >= hold) { holdCount -= hold; holdL = L[i]; holdR = R[i]; }
                float l = holdL, r = holdR;
                const float ql = std::round (l * steps) / steps, qr = std::round (r * steps) / steps;
                l = lerp (l, ql, bcAmt); r = lerp (r, qr, bcAmt);
                env += 0.001f * (std::max (std::abs (L[i]), std::abs (R[i])) - env);   // noise follows the signal
                l += noise * env * 8.0f * rng.bip(); r += noise * env * 8.0f * rng.bip();
                L[i] = lerp (L[i], l, amt);
                R[i] = lerp (R[i], r, amt);
            }
            break;
        }
        case 10:  // rotary speaker
        {
            const float wet = clamp01 (p[0] * wetMul);
            const float target = 0.8f + p[1] * 6.0f;
            const float vib = p[2];
            const float bal = p[3];
            const float width = p[4];
            for (int i = 0; i < n; ++i)
            {
                rotSpeed += (target - rotSpeed) * 0.00005f;
                rotHorn += rotSpeed * inv; rotHorn -= std::floor (rotHorn);
                rotDrum += rotSpeed * 0.85f * inv; rotDrum -= std::floor (rotDrum);
                const float m = 0.5f * (L[i] + R[i]);
                const float lo = lp[0].lp (m, 1.0f - std::exp (-kTwoPi * 800.0f / fs));
                const float hi = m - lo;
                dl[0].push (hi);
                const float sh = sineFast (rotHorn);
                const float hl = dl[0].read ((0.002f + vib * 0.0012f * (1.0f + sh)) * fs) * (1.0f + 0.5f * sh);
                const float hr = dl[0].read ((0.002f + vib * 0.0012f * (1.0f - sh)) * fs) * (1.0f - 0.5f * sh);
                const float sd = sineFast (rotDrum);
                const float dlv = lo * (1.0f + 0.3f * sd), drv = lo * (1.0f - 0.3f * sd);
                const float hornG = bal * 2.0f, drumG = (1.0f - bal) * 2.0f;
                float ol = hl * hornG + dlv * drumG, orr = hr * hornG + drv * drumG;
                const float mid = 0.5f * (ol + orr);
                ol = lerp (mid, ol, width); orr = lerp (mid, orr, width);
                L[i] = lerp (L[i], ol * 0.7f, wet);
                R[i] = lerp (R[i], orr * 0.7f, wet);
            }
            break;
        }
        case 11: case 12: case 13:   // stereo / ping-pong / x-over delays
        {
            const float wet = clamp01 (p[0] * wetMul);
            const float t = delaySeconds (p[1], sync, bpm, delayMode) * fs;
            const float feed = std::min (p[2] * 1.05f, 1.02f);
            const float hpA = 1.0f - std::exp (-kTwoPi * (20.0f * std::exp2 (p[3] * 8.0f)) / fs);
            const float lpA = 1.0f - std::exp (-kTwoPi * std::min (fs * 0.45f, 20000.0f * std::exp2 (-p[4] * 6.5f)) / fs);
            const float width = type == 12 ? p[5] : 1.0f;
            const bool colour = delayMode == 0;
            for (int i = 0; i < n; ++i)
            {
                float dlL = dl[0].read (t), dlR = dl[1].read (type == 13 ? t * 1.5f : t);
                float fL = dlL - hp[0].lp (dlL, hpA), fR = dlR - hp[1].lp (dlR, hpA);
                fL = lp[0].lp (fL, lpA); fR = lp[1].lp (fR, lpA);
                if (colour) { fL = softclip (fL * 1.2f) * 0.85f; fR = softclip (fR * 1.2f) * 0.85f; }
                if (type == 11)
                {
                    dl[0].push (L[i] + feed * fL);
                    dl[1].push (R[i] + feed * fR);
                }
                else if (type == 12)
                {
                    dl[0].push (0.5f * (L[i] + R[i]) + feed * fR);
                    dl[1].push (feed * fL);
                }
                else
                {
                    dl[0].push (L[i] + feed * fR);
                    dl[1].push (R[i] + feed * fL);
                }
                const float mid = 0.5f * (dlL + dlR);
                const float ol = lerp (mid, dlL, width), orr = lerp (mid, dlR, width);
                L[i] = L[i] * (1.0f - wet * 0.5f) + ol * wet;
                R[i] = R[i] * (1.0f - wet * 0.5f) + orr * wet;
            }
            break;
        }
        case 14: reverb (p, false, L, R, n, wetMul); break;
        case 15: reverb (p, true, L, R, n, wetMul); break;
        case 16:  // EQ
        {
            const float key[5] = { p[0], p[1], p[2], p[3], p[4] };
            bool changed = false;
            for (int k = 0; k < 5; ++k) if (key[k] != eqKey[k]) { eqKey[k] = key[k]; changed = true; }
            if (changed)
                for (int ch = 0; ch < 2; ++ch)
                {
                    eq[ch][0].setLowShelf (fs, 40.0f * std::exp2 (p[1] * 4.0f), (p[0] * 2.0f - 1.0f) * 15.0f);
                    eq[ch][1].setPeak (fs, 1000.0f, 0.8f, (p[2] * 2.0f - 1.0f) * 15.0f);
                    eq[ch][2].setHighShelf (fs, 1500.0f * std::exp2 (p[4] * 3.5f), (p[3] * 2.0f - 1.0f) * 15.0f);
                }
            for (int i = 0; i < n; ++i)
            {
                float l = L[i], r = R[i];
                for (int b = 0; b < 3; ++b) { l = eq[0][b].process (l); r = eq[1][b].process (r); }
                L[i] = l; R[i] = r;
            }
            break;
        }
        case 17:  // compressor
        {
            const float wet = clamp01 (p[0] * wetMul);
            const float thr = std::pow (10.0f, (-p[1] * 48.0f) / 20.0f);
            const float ratio = 1.0f + p[2] * 19.0f;
            const float att = 1.0f - std::exp (-1.0f / ((0.0002f + p[3] * 0.1f) * fs));
            const float rel = 1.0f - std::exp (-1.0f / ((0.01f + p[4] * 1.0f) * fs));
            const float makeup = std::pow (10.0f, (p[5] * 24.0f) / 20.0f);
            for (int i = 0; i < n; ++i)
            {
                const float x = std::max (std::abs (L[i]), std::abs (R[i]));
                env += (x > env ? att : rel) * (x - env);
                float g = 1.0f;
                if (env > thr) g = std::pow (env / thr, 1.0f / ratio - 1.0f);
                L[i] = lerp (L[i], L[i] * g * makeup, wet);
                R[i] = lerp (R[i], R[i] * g * makeup, wet);
            }
            break;
        }
        case 18:  // utility
        {
            const float gain = std::pow (10.0f, ((p[0] * 2.0f - 1.0f) * 18.0f) / 20.0f);
            const float pan = p[1] * 2.0f - 1.0f;
            const float width = p[2] * 2.0f;
            const float monoF = 20.0f + p[3] * 480.0f;
            const float cutF = 10.0f + p[4] * p[4] * 990.0f;
            if (monoF != utilKey[0] || cutF != utilKey[1])
            {
                utilKey[0] = monoF; utilKey[1] = cutF;
                for (int ch = 0; ch < 2; ++ch) { monoLp[ch].setLP (fs, monoF); utilHp[ch].setHP (fs, cutF); }
            }
            const float gl = gain * std::min (1.0f, 1.0f - pan), gr = gain * std::min (1.0f, 1.0f + pan);
            for (int i = 0; i < n; ++i)
            {
                float l = utilHp[0].process (L[i]), r = utilHp[1].process (R[i]);
                if (p[3] > 0.0f)
                {
                    const float ll = monoLp[0].process (l), lr = monoLp[1].process (r);
                    const float m = 0.5f * (ll + lr);
                    l = l - ll + m; r = r - lr + m;
                }
                const float mid = 0.5f * (l + r), side = 0.5f * (l - r) * width;
                L[i] = (mid + side) * gl;
                R[i] = (mid - side) * gr;
            }
            break;
        }
        default:  // drives 19..26
        {
            if (type < 19 || type > 26) break;
            const int mode = (type - 19) & 3;
            const bool mono = type <= 22;
            const float wet = clamp01 (p[0] * wetMul);
            const float drive = 1.0f + p[1] * p[1] * 40.0f;
            const float makeup = std::pow (10.0f, ((p[2] * 2.0f - 1.0f) * 18.0f) / 20.0f);
            auto shape = [mode] (float x)
            {
                switch (mode)
                {
                    case 0: return clampf (x, -1.0f, 1.0f);
                    case 1: return softclip (x);
                    case 2: return softclip (std::abs (x) * 2.0f - 0.5f);
                    default: { const float t = frac ((x + 1.0f) * 0.25f); return 4.0f * std::abs (t - 0.5f) - 1.0f; }
                }
            };
            for (int i = 0; i < n; ++i)
            {
                float l = L[i], r = R[i];
                if (mono) { const float m = 0.5f * (l + r); l = r = m; }
                const float comp = 1.0f / std::sqrt (drive);
                float ol = shape (l * drive) * makeup * std::max (comp, 0.35f);
                float orr = shape (r * drive) * makeup * std::max (comp, 0.35f);
                L[i] = lerp (L[i], ol, wet);
                R[i] = lerp (R[i], orr, wet);
            }
            break;
        }
    }
}

// 8-line feedback delay network with input diffusion
void FxSlot::reverb (const float p[6], bool v2, float* L, float* R, int n, float amount)
{
    const float wet = clamp01 (p[0] * amount);
    const float decay = 0.2f + p[1] * p[1] * 14.0f;  // seconds RT60
    const float size = v2 ? 0.85f : 0.3f + 0.7f * p[2];
    const float damp = v2 ? 1.0f - p[2] : p[3];
    const float preS = (v2 ? p[5] : p[4]) * 0.25f;
    const float modAmt = (v2 ? p[4] : p[5]) * 12.0f;
    const float hpF = v2 ? 20.0f + p[3] * 600.0f : 20.0f;
    static const float lens[8] = { 0.0297f, 0.0371f, 0.0411f, 0.0437f, 0.0533f, 0.0617f, 0.0683f, 0.0751f };
    static const float apl[4] = { 0.0047f, 0.0036f, 0.0127f, 0.0093f };
    float g[8], d[8];
    for (int k = 0; k < 8; ++k)
    {
        d[k] = lens[k] * size * fs;
        g[k] = std::pow (10.0f, -3.0f * (lens[k] * size) / decay);
    }
    const float dampA = 1.0f - 0.85f * damp;
    const float hpA = 1.0f - std::exp (-kTwoPi * hpF / fs);
    for (int i = 0; i < n; ++i)
    {
        lfoPhase += 0.7f / fs; lfoPhase -= std::floor (lfoPhase);
        pre[0].push (L[i]); pre[1].push (R[i]);
        float il = preS > 0.0f ? pre[0].read (std::max (1.0f, preS * fs)) : L[i];
        float ir = preS > 0.0f ? pre[1].read (std::max (1.0f, preS * fs)) : R[i];
        float x = 0.5f * (il + ir);
        // diffusion
        for (int a = 0; a < 4; ++a)
        {
            const float dd = apl[a] * fs;
            const float z = ap[a].read (dd);
            const float y = -0.6f * x + z;
            ap[a].push (x + 0.6f * y);
            x = y;
        }
        float o[8];
        for (int k = 0; k < 8; ++k)
        {
            const float m = (k == 1 || k == 6) ? modAmt * sineFast (lfoPhase + k * 0.13f) : 0.0f;
            o[k] = dl[k].read (d[k] + m);
        }
        // Householder mix
        float s = 0.0f;
        for (int k = 0; k < 8; ++k) s += o[k];
        s *= 0.25f;
        for (int k = 0; k < 8; ++k)
        {
            float v = (o[k] - s) * g[k];
            v = lp[k].lp (v, dampA);
            dl[k].push (v + x * (k < 4 ? 0.5f : -0.5f));
        }
        float wl = (o[0] + o[2] + o[4] + o[6]) * 0.35f;
        float wr = (o[1] + o[3] + o[5] + o[7]) * 0.35f;
        if (v2) { wl -= hp[0].lp (wl, hpA); wr -= hp[1].lp (wr, hpA); }
        L[i] = L[i] * (1.0f - wet * 0.6f) + wl * wet;
        R[i] = R[i] * (1.0f - wet * 0.6f) + wr * wet;
    }
}
} // namespace co2
