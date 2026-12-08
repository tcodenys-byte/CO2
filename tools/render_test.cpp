// CO2 — by byte
// Engine smoke test: loads Carbon8 .syx patches (or the init patch) and renders a phrase to WAV.
//   render_test out_dir [patch.syx ...]
#include "engine/Engine.h"
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

using namespace co2;

static void writeWav (const std::string& path, const std::vector<float>& l, const std::vector<float>& r, int sr)
{
    std::ofstream f (path, std::ios::binary);
    const int n = (int) l.size();
    const int dataBytes = n * 4;
    auto u32 = [&] (uint32_t v) { f.write ((const char*) &v, 4); };
    auto u16 = [&] (uint16_t v) { f.write ((const char*) &v, 2); };
    f.write ("RIFF", 4); u32 (36 + (uint32_t) dataBytes); f.write ("WAVE", 4);
    f.write ("fmt ", 4); u32 (16); u16 (1); u16 (2); u32 ((uint32_t) sr); u32 ((uint32_t) sr * 4); u16 (4); u16 (16);
    f.write ("data", 4); u32 ((uint32_t) dataBytes);
    for (int i = 0; i < n; ++i)
    {
        const int16_t a = (int16_t) std::lround (std::clamp (l[(size_t) i], -1.0f, 1.0f) * 32767.0f);
        const int16_t b = (int16_t) std::lround (std::clamp (r[(size_t) i], -1.0f, 1.0f) * 32767.0f);
        f.write ((const char*) &a, 2); f.write ((const char*) &b, 2);
    }
}

static bool loadSyx (const std::string& path, int* values)
{
    std::ifstream f (path, std::ios::binary);
    std::vector<uint8_t> d ((std::istreambuf_iterator<char> (f)), {});
    if (d.size() < 137 || d[0] != 0xF0 || d[1] != 0x00 || d[2] != 0x21 || d[3] != 0x07 || d[5] != 0x02) return false;
    paramsFromPatch (d.data() + 8, values, d[4]);
    return true;
}

int main (int argc, char** argv)
{
    const std::string out = argc > 1 ? argv[1] : ".";
    const int sr = 48000, block = 256;
    std::vector<std::string> patches;
    for (int i = 2; i < argc; ++i) patches.push_back (argv[i]);
    if (patches.empty()) patches.push_back ("");

    for (const auto& path : patches)
    {
        Engine e;
        e.prepare (sr, block);
        if (! path.empty())
        {
            int v[NumParams];
            for (int p = 0; p < NumParams; ++p) v[p] = kParams[p].def;
            if (! loadSyx (path, v)) { std::printf ("bad syx %s\n", path.c_str()); continue; }
            for (int p = 0; p < NumParams; ++p) e.setParam (p, v[p]);
            char buf[64];
            for (int p : { P_CORE1, P_CORE2, P_XCORE, P_FILTER_TYPE, P_VOICE_MODE, P_FX1_TYPE, P_FX2_TYPE, P_FX3_TYPE, P_ARP_ON })
            {
                formatParam (p, v[p], buf, 64);
                std::printf ("  %-14s %s\n", kParams[p].name, buf);
            }
        }
        const int seconds = 8;
        std::vector<float> L ((size_t) sr * seconds), R ((size_t) sr * seconds);
        // phrase: chord, then a melody
        struct Ev { double t; int note; bool on; };
        std::vector<Ev> evs = { { 0.0, 48, true }, { 0.0, 55, true }, { 0.0, 60, true }, { 0.0, 64, true },
                                { 2.5, 48, false }, { 2.5, 55, false }, { 2.5, 60, false }, { 2.5, 64, false },
                                { 3.0, 60, true }, { 3.5, 60, false }, { 3.5, 67, true }, { 4.0, 67, false },
                                { 4.0, 72, true }, { 5.0, 72, false }, { 5.0, 36, true }, { 6.5, 36, false } };
        size_t ei = 0;
        float peak = 0.0f; double rms = 0.0;
        for (int pos = 0; pos < sr * seconds; pos += block)
        {
            while (ei < evs.size() && evs[ei].t * sr <= pos)
            {
                if (evs[ei].on) e.keyOn (evs[ei].note, 0.8f); else e.keyOff (evs[ei].note);
                ++ei;
            }
            e.process (L.data() + pos, R.data() + pos, block);
        }
        for (size_t i = 0; i < L.size(); ++i) { peak = std::max (peak, std::abs (L[i])); rms += L[i] * L[i]; }
        std::string name = path.empty() ? "init" : path.substr (path.find_last_of ('/') + 1);
        name = name.substr (0, name.find_last_of ('.'));
        writeWav (out + "/" + name + ".wav", L, R, sr);
        std::printf ("%s: peak %.3f rms %.4f\n", name.c_str(), peak, std::sqrt (rms / L.size()));
    }
    return 0;
}
