// CO2 — by byte
#include "Params.h"
#include <cstdio>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <vector>

namespace co2
{
const ParamInfo kParams[NumParams] = {
#define CO2_INFO(e, id, name, kind, mx, def, off, pack, sh) { id, name, kind, mx, def, off, pack, sh },
    CO2_PARAMS (CO2_INFO)
#undef CO2_INFO
};

const char* const kCoreNames[NumCores] = {
    "HSync Saw", "HSync Sqr", "HSync Tri", "HSync Rand",
    "Fold Tri", "Fold Tri Lofi", "Fold Saw Lofi", "Fold TriSaw Lofi",
    "PWM",
    "WinSync Sin", "WinSync WT1", "WinSync WT2", "WinSync WT3",
    "Pinch WT1", "Pinch WT2", "Pinch WT3", "Pinch WT4",
    "Squash Sine", "Squash WT1", "Squash WT2", "Squash WT3",
    "Scrunch WT1", "Scrunch WT2", "Scrunch WT3", "Scrunch WT4",
    "AltSync WT1", "AltSync WT2", "AltSync WT3", "AltSync WT4",
    "Derez Tri", "Derez WT1", "Derez WT2", "Derez WT3",
    "PM WT1", "PM WT2", "PM Tri", "PM WT3",
    "Rev WT1", "Rev WT2", "Rev WT3", "Rev WT4",
    "Shaper WT1", "Shaper WT2", "Shaper WT3", "Shaper WT4",
    "LofiFld WT1", "LofiFld WT2",
    "Clocked Noise", "Reso Noise",
    "Reso Sine", "Reso Saw", "Reso Sqr",
    "DualInv Saw", "DualInv Tri", "DualInv WT1", "DualInv WT2",
    // Cobalt8 algorithms
    "C VA Sweep",
    "C VA Crushed",
    "C Spread Saw",
    "C Spread Sqr",
    "C Spread Tri",
    "C PWM",
    "C PWM Dual",
    "C PWM Tri Sqr",
    "C PWM Saw Erase",
    "C PWM Tri Pinch",
    "C H-Sync Saw",
    "C H-Sync Sqr",
    "C H-Sync Tri",
    "C Fractal Saw",
    "C Fractal Sqr",
    "C Fractal Tri",
    "C Reverse Saw",
    "C Reverse Sqr",
    "C Reverse Tri",
    "C Wind Amp Sync",
    "C Metal Saw",
    "C Metal Sqr",
    "C Metal Tri",
    "C RM Saw",
    "C RM Sqr",
    "C RM Tri",
    "C RM Tri Sqr",
    "C RM Saw Sqr",
    "C RM Saw Tri",
    "C FM Saw Squ",
    "C FM Squ Squ",
    "C FM Tri Squ",
    "C Noise AM Saw",
    "C Noise AM Squ",
    "C Noise AM Tri",
    "C Chaos Saw",
    "C Chaos Sqr",
    "C Chaos Tri",
    "C Fold Tri",
    "C Filt Noise",
};

const char* const kContourNames[NumCores] = {
    "Sync", "Sync", "Sync", "Sync",
    "Fold", "Fold", "Fold", "Fold",
    "Width",
    "Sync", "Sync", "Sync", "Sync",
    "Pinch", "Pinch", "Pinch", "Pinch",
    "Squash", "Squash", "Squash", "Squash",
    "Scrunch", "Scrunch", "Scrunch", "Scrunch",
    "Sync", "Sync", "Sync", "Sync",
    "Derez", "Derez", "Derez", "Derez",
    "PM", "PM", "PM", "PM",
    "Sync", "Sync", "Sync", "Sync",
    "Shape", "Shape", "Shape", "Shape",
    "Fold", "Fold",
    "Reduce", "Morph",
    "Reso", "Reso", "Reso",
    "Invert", "Invert", "Invert", "Invert",
    "Shape",
    "Shape",
    "Weight",
    "Weight",
    "Weight",
    "Width",
    "Width",
    "Width",
    "Width",
    "Width",
    "Sync",
    "Sync",
    "Sync",
    "Sync",
    "Sync",
    "Sync",
    "Ratio",
    "Ratio",
    "Ratio",
    "Sync",
    "Sync",
    "Sync",
    "Sync",
    "RM Coarse",
    "RM Coarse",
    "RM Coarse",
    "RM Coarse",
    "RM Coarse",
    "RM Coarse",
    "FM Depth",
    "FM Depth",
    "FM Depth",
    "AM Depth",
    "AM Depth",
    "AM Depth",
    "Ratio",
    "Ratio",
    "Ratio",
    "Fold",
    "Cutoff",
};

const char* const kParamBNames[NumCores] = {
    "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "",
    "Spread",
    "Crush",
    "Spread",
    "Spread",
    "Spread",
    "Spread",
    "Spread",
    "Asym",
    "Asym",
    "Asym",
    "Sub",
    "Sub",
    "Sub",
    "Asym",
    "Asym",
    "Asym",
    "Asym",
    "Asym",
    "Asym",
    "Wind Shape",
    "Carrier",
    "Carrier",
    "Carrier",
    "RM Fine",
    "RM Fine",
    "RM Fine",
    "RM Fine",
    "RM Fine",
    "RM Fine",
    "Mod Freq",
    "Mod Freq",
    "Mod Freq",
    "Filter",
    "Filter",
    "Filter",
    "Rand",
    "Rand",
    "Rand",
    "DC Offset",
    "Morph",
};

const char* const kFilterNames[NumFilters] = {
    "SVF LP/BP/HP", "SVF LP/Ntch/HP",
    "Dual LP", "Dual BP", "Dual HP", "Dual LP Alt", "Dual HP Alt", "Dual Peaking",
    "L 24dB LP", "L 18dB LP", "L 12dB LP", "L 6dB LP",
    "L 24dB HP", "L 18dB HP", "L 12dB HP", "L 6dB HP",
    "L BP 12/12", "L BP 6/6", "L BP 6/12", "L BP 12/6", "L BP 6/18", "L BP 18/6",
    "L Notch", "L Notch Alt", "L LP+Notch", "L LP+Notch Alt", "L LP+Notch+Res",
    "L BP+Notch", "L BP+Notch+Res", "L Phaser", "L HP+Notch", "L HP+Notch+Res", "L Peaking",
    "Adj Phaser",
    "C Reso LP", "C Balanced LP", "C Balanced HP", "C Balanced Phase",
};

const char* const kXCoreNames[6] = { "RM", "Min Mod", "Mod LP", "Shaper", "Single RM", "Single Contour" };
const char* const kVoiceModeNames[7] = { "Mono", "Poly", "Unison 2", "Unison 4", "Unison 8", "Stack 2", "Stack 4" };
const char* const kLfoShapeNames[15] = {
    "Sine-Saw", "Sine PW", "Tri Vari", "Tri Low Sync", "Tri Clamp", "Sqr PWM", "Sqr Leaky",
    "Ramp> Shaped", "Ramp> Dual", "Ramp> Clamp", "Ramp< Shaped", "Ramp< Dual", "Ramp< Clamp",
    "S+H Ramped", "S+H Slewed",
};
const char* const kLfoModeNames[3] = { "Retrigger", "Free", "Single" };
const char* const kEgTypeNames[8] = { "Expo", "Snappy", "Soft", "Linear", "Expo Long", "Snappy Long", "Soft Long", "Linear Long" };
const char* const kArpDirNames[15] = {
    "Up", "Down", "Up/Down", "Down/Up", "Up/Down Inc", "Down/Up Inc", "As Played", "Random",
    "Converge", "Diverge", "Pinky Up", "Thumb Up", "Up 2", "Down 2", "Chord",
};
const char* const kArpDivNames[16] = {
    "1/4", "1/8", "1/16", "1/32", "1/64", "1/4T", "1/8T", "1/16T", "1/32T",
    "1/4.", "1/8.", "1/16.", "1/2", "1/1", "1/2T", "1/2.",
};
const char* const kFxNames[NumFx] = {
    "Off", "Chorus", "Chorus V2", "Phaser", "Phaser V2", "Flanger +", "Flanger -", "Unisoniser",
    "Tremolo", "LoFi Redux", "Rotary", "Stereo Delay", "Ping-Pong Dly", "X-Over Delay", "Reverb",
    "Reverb V2 +", "EQ", "Compressor", "Utility",
    "Drive-M Hard", "Drive-M Soft", "Drive-M Rect", "Drive-M Fold",
    "Drive-S Hard +", "Drive-S Soft +", "Drive-S Rect +", "Drive-S Fold +",
};
const char* const kFxParamNames[NumFx][6] = {
    { "-", "-", "-", "-", "-", "-" },
    { "Dry:Wet", "Mod Depth", "Mod Rate", "Time", "Feedback", "Phase" },
    { "Dry:Wet", "Mod Depth", "Mod Rate", "Feedback", "-", "-" },
    { "Dry:Wet", "Mod Depth", "Mod Rate", "Frequency", "Feedback", "Phase" },
    { "Dry:Wet", "Mod Depth", "Mod Rate", "Frequency", "Resonance", "Poles" },
    { "Dry:Wet", "Mod Depth", "Mod Rate", "Frequency", "Feedback", "Phase" },
    { "Dry:Wet", "Mod Depth", "Mod Rate", "Frequency", "Feedback", "Phase" },
    { "Dry:Wet", "Detune", "Stack", "Width", "Reduce", "-" },
    { "Dry:Wet", "Phase", "Rate", "Shape", "-", "-" },
    { "Amount", "SR Redux", "Bitcrush", "BC Amount", "Noise", "-" },
    { "Dry:Wet", "LFO Rate", "Vibrato", "Balance", "Width", "-" },
    { "Dry:Wet", "Time", "Feedback", "HPF", "LPF", "-" },
    { "Dry:Wet", "Time", "Feedback", "HPF", "LPF", "Width" },
    { "Dry:Wet", "Time", "Feedback", "HPF", "LPF", "-" },
    { "Dry:Wet", "Time", "Size", "Damping", "Pre-Delay", "Mod" },
    { "Dry:Wet", "Time", "Brightness", "HPF", "Mod", "Pre-Delay" },
    { "Low Gain", "Low Freq", "Mid Gain", "High Gain", "High Freq", "-" },
    { "Dry:Wet", "Threshold", "Ratio", "Attack", "Release", "Makeup" },
    { "Gain", "Pan", "Width", "Bass Mono", "Low Cut", "-" },
    { "Dry:Wet", "Drive", "Makeup", "-", "-", "-" },
    { "Dry:Wet", "Drive", "Makeup", "-", "-", "-" },
    { "Dry:Wet", "Drive", "Makeup", "-", "-", "-" },
    { "Dry:Wet", "Drive", "Makeup", "-", "-", "-" },
    { "Dry:Wet", "Drive", "Makeup", "-", "-", "-" },
    { "Dry:Wet", "Drive", "Makeup", "-", "-", "-" },
    { "Dry:Wet", "Drive", "Makeup", "-", "-", "-" },
    { "Dry:Wet", "Drive", "Makeup", "-", "-", "-" },
};
const char* const kSourceNames[NumSources + 1] = {
    "LFO1", "LFO2", "LFO3", "MOD-EG", "Note", "Velo", "Expr", "AftT", "X+", "X-", "Y+", "Y-", "None" };
const char* const kSourceShort[NumSources + 1] = {
    "LFO-1", "LFO-2", "LFO-3", "MEG", "Note", "Velo", "Expr", "AftT", "X+", "X-", "Y+", "Y-", "-" };
const char* const kDestNames[NumDests + 1] = {
    "Osc1 Contour", "Osc2 Contour", "Osc XMod", "Osc1 Level", "Osc2 Level", "Osc1 Pitch", "Osc2 Pitch",
    "LFO1 Rate", "LFO2 Rate", "LFO3 Rate", "LFO1 Shape", "LFO2 Shape", "LFO3 Shape",
    "LFO1 Depth", "LFO2 Depth", "LFO3 Depth", "LFO1 Transform", "LFO2 Transform", "LFO3 Transform",
    "Filter Cutoff", "Filter Reso", "Filter Warp",
    "FEG Attack", "FEG Decay", "FEG Sustain", "FEG Release", "FEG Amount",
    "AEG Attack", "AEG Decay", "AEG Sustain", "AEG Release", "AEG Amount",
    "MEG Attack", "MEG Decay", "MEG Sustain", "MEG Release", "MEG Amount",
    "Voice Glide", "Global Pitch", "FX Amount",
    "FX1 A", "FX1 B", "FX1 C", "FX1 D", "FX1 E", "FX1 F",
    "FX2 A", "FX2 B", "FX2 C", "FX2 D", "FX2 E", "FX2 F",
    "FX3 A", "FX3 B", "FX3 C", "FX3 D", "FX3 E", "FX3 F",
    "None", "Osc Mix", "-", "Osc1 Param B", "Osc2 Param B",
};
const char* const kDestShort[NumDests + 1] = {
    "Osc1 Cont", "Osc2 Cont", "XMod", "Osc1 Lvl", "Osc2 Lvl", "Osc1 Pitch", "Osc2 Pitch",
    "LFO1-Rate", "LFO2-Rate", "LFO3-Rate", "LFO1-Shape", "LFO2-Shape", "LFO3-Shape",
    "LFO1-Depth", "LFO2-Depth", "LFO3-Depth", "LFO1-Trans", "LFO2-Trans", "LFO3-Trans",
    "Cutoff", "Reso", "Warp",
    "FEG-Attack", "FEG-Decay", "FEG-Sustain", "FEG-Release", "FEG-Amount",
    "AEG-Attack", "AEG-Decay", "AEG-Sustain", "AEG-Release", "AEG-Depth",
    "MEG-Attack", "MEG-Decay", "MEG-Sustain", "MEG-Release", "MEG-Depth",
    "Glide", "Pitch", "FX Amt",
    "FX1-A", "FX1-B", "FX1-C", "FX1-D", "FX1-E", "FX1-F",
    "FX2-A", "FX2-B", "FX2-C", "FX2-D", "FX2-E", "FX2-F",
    "FX3-A", "FX3-B", "FX3-C", "FX3-D", "FX3-E", "FX3-F",
    "-", "Mix", "-", "Osc1 B", "Osc2 B",
};
const char* const kChordInvNames[6] = { "Oct 1:n", "Oct 2:n", "Even 1:n", "Odd 1:n", "Shuffle 1", "Shuffle n" };
const char* const kDelayModeNames[3] = { "Colour", "Clean", "Long" };

// Osc Tune: semitones per Tune value (as shown on the Carbon8)
const int kTuneSemis[128] = {
    -24, -24, -24, -24, -23, -23, -22, -22, -21, -21, -21, -20, -20, -20, -19, -19, -19, -18, -18, -17, -17, -17,
    -16, -16, -15, -15, -15, -14, -14, -13, -13, -12, -12, -12, -12, -11, -11, -10, -10, -9, -9, -9, -8, -8, -8, -7,
    -7, -7, -6, -6, -5, -5, -5, -4, -4, -3, -3, -3, -2, -2, -1, -1, 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 5,
    6, 6, 7, 7, 7, 8, 8, 9, 9, 9, 10, 10, 11, 11, 12, 12, 12, 12, 13, 13, 14, 14, 15, 15, 15, 16, 16, 16, 17, 17, 17,
    18, 18, 19, 19, 19, 20, 20, 21, 21, 21, 22, 22, 23, 23, 24, 24, 24, 24,
};

// ---------------------------------------------------------------- display
void formatParam (int p, int v, char* out, int n)
{
    const auto& d = kParams[p];
    auto pr = [&] (const char* s) { std::snprintf (out, (size_t) n, "%s", s); };
    switch (p)
    {
        case P_VOICE_MODE:  pr (kVoiceModeNames[std::clamp (v, 0, 6)]); return;
        case P_CORE1: case P_CORE2: pr (kCoreNames[std::clamp (v, 0, NumCores - 1)]); return;
        case P_FILTER_TYPE: pr (kFilterNames[std::clamp (v, 0, NumFilters - 1)]); return;
        case P_FEG_TYPE: case P_AEG_TYPE: case P_MEG_TYPE: pr (kEgTypeNames[std::clamp (v, 0, 7)]); return;
        case P_LFO1_SHAPE: case P_LFO2_SHAPE: case P_LFO3_SHAPE: pr (kLfoShapeNames[std::clamp (v, 0, 14)]); return;
        case P_LFO1_MODE: case P_LFO2_MODE: case P_LFO3_MODE: pr (kLfoModeNames[std::clamp (v, 0, 2)]); return;
        case P_XCORE: pr (kXCoreNames[std::clamp (v, 0, 5)]); return;
        case P_ARP_DIR: pr (kArpDirNames[std::clamp (v, 0, 14)]); return;
        case P_ARP_DIV: pr (kArpDivNames[std::clamp (v, 0, 15)]); return;
        case P_ARP_OCT: std::snprintf (out, (size_t) n, "%d Oct", v + 1); return;
        case P_FX1_TYPE: case P_FX2_TYPE: case P_FX3_TYPE: pr (kFxNames[std::clamp (v, 0, NumFx - 1)]); return;
        case P_FX_MODE: pr (kDelayModeNames[std::clamp (v, 0, 2)]); return;
        case P_MIX_MODE: pr (v ? "Mix (Cobalt)" : "Levels"); return;
        case P_CUT_SCALING: pr (v == 2 ? "Legacy" : v ? "Bipolar" : "Relative"); return;
        case P_OCTAVE: std::snprintf (out, (size_t) n, "%+d", v - 3); return;
        case P_CHORD_INV:
            if (v == 0) pr ("Off");
            else std::snprintf (out, (size_t) n, "%s %d", kChordInvNames[(v - 1) / 6], (v - 1) % 6 + 1);
            return;
        case P_BEND: std::snprintf (out, (size_t) n, "%d semi", (int) std::lround (v * 24.0 / 127.0)); return;
        case P_LINKED_SEQ: if (v >= 100) pr ("None"); else std::snprintf (out, (size_t) n, "Seq %02d", v); return;
        case P_GLIDE:
            if (v == 64) pr ("Off");
            else std::snprintf (out, (size_t) n, v > 64 ? "Auto %d" : "Legato %d", std::abs (v - 64));
            return;
        default: break;
    }
    if (p >= P_S1_SRC && p <= P_S8_DEP)
    {
        const int k = (p - P_S1_SRC) % 3;
        if (k == 0) { pr (kSourceNames[std::clamp (v, 0, NumSources)]); return; }
        if (k == 1) { pr (kDestNames[std::clamp (v, 0, NumDests - 1)]); return; }
    }
    switch (d.kind)
    {
        case K_SWITCH: pr (v ? "On" : "Off"); return;
        case K_BI:     std::snprintf (out, (size_t) n, "%+d", v - 63); return;
        case K_TUNE:   std::snprintf (out, (size_t) n, "%+d semi", kTuneSemis[std::clamp (v, 0, 127)]); return;
        case K_FINE:   std::snprintf (out, (size_t) n, "%+d ct", (int) std::lround ((v - 63) * 100.0 / 63.0)); return;
        default:       std::snprintf (out, (size_t) n, "%d", v); return;
    }
}

// ---------------------------------------------------------------- patch record
void paramsFromPatch (const uint8_t recIn[128], int* values, int model)
{
    uint8_t conv[128];
    const uint8_t* rec = recIn;
    if (model == MODEL_COBALT) { convertCobalt (recIn, conv); rec = conv; }
    values[P_MIX_MODE] = model == MODEL_COBALT ? 1 : 0;
    values[P_OSC_MIX] = model == MODEL_COBALT ? (recIn[0x08] & 0x7F) : 64;
    for (int p = 0; p < NumParams; ++p)
    {
        const auto& d = kParams[p];
        if (d.pack == PK_NOT_IN_PATCH) continue;
        const int b = rec[d.offset] & 0x7F;
        int v = b;
        switch (d.pack)
        {
            case PK_BOOL127: v = b >= 64 ? 1 : 0; break;
            case PK_BIT:     v = (b >> d.shift) & 1; break;
            case PK_2BIT:    v = (b >> d.shift) & 3; break;
            case PK_SHL4:    v = b >> 4; break;
            case PK_SCALE7:  v = std::min (6, b / 18); break;
            case PK_NONE127:
                if (d.max == 62) v = (b == 127 || ! isDest (b)) ? DST_NONE : b;      // destination
                else v = b >= d.max ? d.max : b;                                   // source
                break;
            default: break;
        }
        if (p == P_LFO1_SHAPE || p == P_LFO2_SHAPE || p == P_LFO3_SHAPE) v = std::min (14, b / 9);
        else if (p == P_FREE_RUN) v = b ? 1 : 0;
        values[p] = std::clamp (v, 0, d.max);
    }
}

void patchFromParams (const int* values, uint8_t rec[128])
{
    std::memset (rec, 0, 128);
    for (int p = 0; p < NumParams; ++p)
    {
        const auto& d = kParams[p];
        if (d.pack == PK_NOT_IN_PATCH) continue;
        const int v = std::clamp (values[p], 0, d.max);
        uint8_t& b = rec[d.offset];
        switch (d.pack)
        {
            case PK_BOOL127: b = (uint8_t) (v ? 127 : 0); break;
            case PK_BIT:     b = (uint8_t) (b | (v << d.shift)); break;
            case PK_2BIT:    b = (uint8_t) (b | (v << d.shift)); break;
            case PK_SHL4:    b = (uint8_t) (v << 4); break;
            case PK_SCALE7:  b = (uint8_t) (v * 18 + 1); break;
            case PK_NONE127:
                if (d.max == 62) b = (uint8_t) (isDest (v) ? v : 127);
                else b = (uint8_t) (v >= d.max ? 127 : v);
                break;
            default:         b = (uint8_t) v; break;
        }
        if (p == P_LFO1_SHAPE || p == P_LFO2_SHAPE || p == P_LFO3_SHAPE) b = (uint8_t) (v * 9);
    }
}

// ---------------------------------------------------------------- Cobalt8 -> CO2 layout
// Follows the published Cobalt-to-Carbon import: Alg -> Core 56 + Alg, Param B -> +0x66/+0x67, Mix -> the two
// Levels, filter types renumbered, Cutoff Scaling 0/1/2 (Legacy/Relative/Bipolar) -> 2/0/1, LFO shapes and modes
// re-encoded, mod destinations renumbered (Carbon inserts LFO1-3 Transform at 16-18).
float levelGain (float level01);   // Osc.cpp

static int levelFor (float rel)
{
    const float full = levelGain (1.0f);
    int best = 0; float err = 1e9f;
    for (int n = 0; n < 128; ++n)
    {
        const float e = std::abs (levelGain ((float) n / 127.0f) - rel * full);
        if (e < err) { err = e; best = n; }
    }
    return best;
}

void convertCobalt (const uint8_t in[128], uint8_t r[128])
{
    std::memcpy (r, in, 128);
    for (int i = 0; i < 128; ++i) r[i] &= 0x7F;
    r[0x31] = (uint8_t) (NumCarbonCores + std::min<int> (in[0x31], 39));
    r[0x32] = (uint8_t) (NumCarbonCores + std::min<int> (in[0x32], 39));
    r[0x66] = in[0x09] & 0x7F;
    r[0x67] = in[0x0A] & 0x7F;
    r[0x09] = r[0x0A] = 127;   // the crossfade (Osc Mix) does the balancing
    r[0x08] = 0;
    r[0x65] = 0;
    const int ft = in[0x33];
    r[0x33] = (uint8_t) (ft <= 3 ? 34 + ft : ft <= 5 ? ft - 4 : std::min (ft, 30) + 2);
    const int cs = in[0x63];
    r[0x63] = (uint8_t) (cs == 0 ? 2 : cs == 1 ? 0 : 1);
    r[0x64] = 63;
    // LFO shapes: 7 waveforms (18 values each) -> the Carbon shapes that render them at Transform 0
    static const int shapeMap[7] = { 0, 2, 6, 7, 10, 13, 14 };
    for (int off : { 0x1D, 0x26, 0x61 }) r[off] = (uint8_t) (shapeMap[std::min (6, in[off] / 18)] * 9);
    // LFO modes: LFO1 +0x2A, LFO2 +0x2B, LFO3 +0x28, each 0-41 Retrig, 42-83 Free, 84 Single
    auto mode = [] (int v) { return v >= 84 ? 2 : v >= 42 ? 1 : 0; };
    r[0x28] = (uint8_t) (mode (in[0x2A]) | (mode (in[0x2B]) << 2) | (mode (in[0x28]) << 4));
    r[0x2A] = r[0x2B] = 63;
    // mod matrix
    struct Slot { int s, d, dep; } slots[8];
    for (int i = 0; i < 8; ++i) slots[i] = { in[0x68 + i * 3], in[0x69 + i * 3], in[0x6A + i * 3] };
    for (auto& sl : slots)
    {
        if (sl.s == 127 || sl.d == 127) { sl.s = sl.d = 127; continue; }
        if (sl.d == 2) sl.d = D_MIX;
        else if (sl.d == 3) sl.d = D_PARAMB1;
        else if (sl.d == 4) sl.d = D_PARAMB2;
        else if (sl.d >= 16 && sl.d <= 54) sl.d += 3;
        else if (sl.d > 54) sl.d = 127;
    }
    for (int i = 0; i < 8; ++i)
    {
        r[0x68 + i * 3] = (uint8_t) slots[i].s;
        r[0x69 + i * 3] = (uint8_t) slots[i].d;
        r[0x6A + i * 3] = (uint8_t) std::clamp (slots[i].dep, 0, 127);
    }
}

bool isCobaltPatch (const int* v) { return v[P_MIX_MODE] != 0; }

void cobaltFromParams (const int* v, uint8_t r[128])
{
    patchFromParams (v, r);   // shared bytes
    auto alg = [] (int core) { return (uint8_t) (core >= NumCarbonCores ? core - NumCarbonCores : 0); };
    r[0x31] = alg (v[P_CORE1]);
    r[0x32] = alg (v[P_CORE2]);
    r[0x08] = (uint8_t) v[P_OSC_MIX];
    r[0x09] = (uint8_t) v[P_PARAMB1];
    r[0x0A] = (uint8_t) v[P_PARAMB2];
    const int ft = v[P_FILTER_TYPE];
    r[0x33] = (uint8_t) (ft >= 34 ? ft - 34 : ft <= 1 ? ft + 4 : ft >= 8 && ft <= 32 ? ft - 2 : 1);
    const int cs = v[P_CUT_SCALING];
    r[0x63] = (uint8_t) (cs == 2 ? 0 : cs == 0 ? 1 : 2);
    r[0x64] = r[0x65] = r[0x66] = r[0x67] = 0;
    // LFO shapes back to the 7 Cobalt waveforms
    auto wave = [] (int shape)
    {
        static const int back[15] = { 0, 0, 1, 1, 1, 2, 2, 3, 3, 3, 4, 4, 4, 5, 6 };
        return (uint8_t) (back[std::clamp (shape, 0, 14)] * 18);
    };
    r[0x1D] = wave (v[P_LFO1_SHAPE]); r[0x26] = wave (v[P_LFO2_SHAPE]); r[0x61] = wave (v[P_LFO3_SHAPE]);
    auto mode = [] (int m) { return (uint8_t) (m == 2 ? 84 : m == 1 ? 42 : 0); };
    r[0x2A] = mode (v[P_LFO1_MODE]); r[0x2B] = mode (v[P_LFO2_MODE]); r[0x28] = mode (v[P_LFO3_MODE]);
    for (int i = 0; i < 8; ++i)
    {
        int s = v[P_S1_SRC + i * 3], d = v[P_S1_DST + i * 3];
        int cd;
        if (s >= NumSources || ! isDest (d)) cd = -1;
        else if (d <= 1) cd = d;
        else if (d == D_MIX) cd = 2;
        else if (d == D_PARAMB1) cd = 3;
        else if (d == D_PARAMB2) cd = 4;
        else if (d >= 5 && d <= 15) cd = d;
        else if (d >= 19 && d <= 57) cd = d - 3;
        else cd = -1;   // XMod, Levels, LFO Transforms: no Cobalt equivalent
        r[0x68 + i * 3] = (uint8_t) (cd < 0 ? 127 : s);
        r[0x69 + i * 3] = (uint8_t) (cd < 0 ? 127 : cd);
        r[0x6A + i * 3] = (uint8_t) v[P_S1_DEP + i * 3];
    }
}

// Carbon8 MIDI CC implementation chart
int paramForCC (int cc)
{
    switch (cc)
    {
        case 3: return P_LFO3_RATE;   case 5: return P_GLIDE;       case 7: return P_VOLUME;
        case 9: return P_VOICE_MODE;  case 12: return P_LFO3_TRANS; case 13: return P_LFO3_DEPTH;
        case 14: return P_OSC1_TUNE;  case 15: return P_OSC1_FINE;  case 16: return P_CONTOUR1;
        case 17: return P_CONTOUR2;   case 18: return P_XMOD;       case 19: return P_LEVEL1;
        case 20: return P_LEVEL2;     case 21: return P_XCORE;      case 22: return P_LFO3_SHAPE;
        case 23: return P_FEG_D;      case 24: return P_FEG_S;      case 25: return P_FEG_R;
        case 26: return P_AEG_A;      case 27: return P_AEG_D;      case 28: return P_AEG_S;
        case 29: return P_AEG_R;      case 30: return P_OSC2_TUNE;  case 31: return P_OSC2_FINE;
        case 32: return P_FEG_AMT;    case 33: return P_WARP;       case 34: return P_CUTOFF;
        case 35: return P_RESO;       case 36: return P_LFO1_RATE;  case 37: return P_LFO1_DEPTH;
        case 39: return P_LFO1_SHAPE; case 40: return P_OCTAVE;     case 41: return P_FX_MODE;
        case 42: return P_FILTER_TYPE;case 43: return P_MEG_A;      case 44: return P_MEG_D;
        case 45: return P_MEG_S;      case 46: return P_MEG_R;      case 47: return P_LFO2_RATE;
        case 48: return P_LFO2_DEPTH; case 49: return P_MEG_AMT;    case 50: return P_LFO2_SHAPE;
        case 51: return P_AEG_AMT;    case 53: return P_ARP_GATE;   case 56: return P_LFO1_TRANS;
        case 57: return P_LFO2_TRANS; case 58: return P_ARP_ON;     case 59: return P_ARP_OCT;
        case 60: return P_ARP_DIR;    case 61: return P_ARP_DIV;    case 62: return P_CORE1;
        case 63: return P_CORE2;      case 78: return P_ARP_SWING;  case 80: return P_AEG_TYPE;
        case 81: return P_FEG_TYPE;   case 82: return P_MEG_TYPE;   case 119: return P_PATCH_GAIN;
        default: break;
    }
    if (cc >= 88 && cc <= 95) return P_S1_DEP + (cc - 88) * 3;
    if (cc >= 100 && cc <= 107) return P_S1_SRC + (cc - 100) * 3;
    if (cc >= 108 && cc <= 115) return P_S1_DST + (cc - 108) * 3;
    return -1;
}
} // namespace co2
