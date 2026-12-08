// CO2 — by byte
#include "Dsp.h"

namespace co2
{
Halfband::Halfband()
{
    const int M = T - 1;
    double sum = 0.0;
    for (int i = 0; i < T; ++i)
    {
        const double n = i - M / 2.0;
        const double sinc = n == 0.0 ? 0.5 : std::sin (3.14159265358979 * 0.5 * n) / (3.14159265358979 * n);
        const double a = 2.0 * 3.14159265358979 * i / M;
        const double w = 0.35875 - 0.48829 * std::cos (a) + 0.14128 * std::cos (2 * a) - 0.01168 * std::cos (3 * a);
        h[i] = (float) (sinc * w);
        sum += h[i];
    }
    for (auto& v : h) v = (float) (v / sum);
}

namespace
{
struct Harm { float amp, phase; };

std::vector<Harm> harmonicsFor (int w)
{
    std::vector<Harm> hs (1024, { 0.0f, 0.0f });
    Rng r (1234567u);
    for (int n = 1; n < 1024; ++n)
    {
        float a = 0.0f, ph = 0.0f;
        switch (w)
        {
            case W_SINE: a = n == 1 ? 1.0f : 0.0f; break;
            case W_TRI:  if (n & 1) a = (((n - 1) / 2) & 1 ? -1.0f : 1.0f) / (float) (n * n); break;
            case W_SAW:  a = -1.0f / (float) n; break;
            case W_SQR:  if (n & 1) a = 1.0f / (float) n; break;
            case W_WT1:  a = (n & 1) ? 1.0f / (float) n : 0.45f / (float) n; break;
            case W_WT2:
            {
                const float d1 = (n - 7.0f) / 2.5f, d2 = (n - 17.0f) / 3.0f;
                a = (n == 1 ? 0.6f : 0.0f) + std::exp (-d1 * d1) * 0.5f + std::exp (-d2 * d2) * 0.25f;
                a /= std::sqrt ((float) n) * 0.5f + 0.5f;
                break;
            }
            case W_WT3:
            {
                switch (n) { case 1: a = 1.0f; break; case 2: a = 0.6f; break; case 3: a = 0.5f; break; case 4: a = 0.3f; break;
                             case 6: a = 0.25f; break; case 8: a = 0.2f; break; case 10: a = 0.1f; break; case 12: a = 0.08f; break;
                             case 16: a = 0.05f; break; default: a = 0.0f; }
                break;
            }
            case W_WT4:  a = 1.0f / std::pow ((float) n, 0.75f); ph = r.unit(); break;
            case W_RAND: a = (0.4f + 0.6f * r.unit()) / std::sqrt ((float) n); ph = r.unit(); break;
            default: break;
        }
        hs[(size_t) n] = { a, ph };
    }
    return hs;
}
} // namespace

WaveTables::WaveTables()
{
    data.assign ((size_t) NumWaves * Levels * (N + 1), 0.0f);
    std::vector<float> sinT (N);
    for (int i = 0; i < N; ++i) sinT[(size_t) i] = (float) std::sin (2.0 * 3.14159265358979 * i / N);
    for (int w = 0; w < NumWaves; ++w)
    {
        const auto hs = harmonicsFor (w);
        float scale = 1.0f;
        for (int l = 0; l < Levels; ++l)
        {
            const int maxH = std::max (1, 512 >> l);
            float* t = data.data() + ((size_t) w * Levels + (size_t) l) * (N + 1);
            for (int n = 1; n <= maxH; ++n)
            {
                const float a = hs[(size_t) n].amp;
                if (a == 0.0f) continue;
                const int off = (int) (hs[(size_t) n].phase * N);
                for (int i = 0; i < N; ++i)
                    t[i] += a * sinT[(size_t) (((long long) n * i + off) % N)];
            }
            if (l == 0)
            {
                float pk = 0.0f;
                for (int i = 0; i < N; ++i) pk = std::max (pk, std::abs (t[i]));
                scale = pk > 0.0f ? 1.0f / pk : 1.0f;
            }
            for (int i = 0; i < N; ++i) t[i] *= scale;
            t[N] = t[0];
        }
    }
}

const WaveTables& WaveTables::get()
{
    static const WaveTables t;
    return t;
}

float sineFast (float phase)
{
    return WaveTables::get().read (W_SINE, 0, phase);
}
} // namespace co2
