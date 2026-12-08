// CO2 — by byte
// Patch parameters. Every parameter maps onto a byte (or a bit field) of the
// Carbon8 128-byte patch record, so a .syx patch dump loads 1:1.
//
// Byte map (Carbon8 firmware 1.1), see docs in README:
//   +00 Glide            +01 Voice Mode     +02 Free Run      +03/+04 Osc1 Tune/Fine
//   +05 Drift            +06/+07 Contour1/2 +08 XMod          +09/+0A Level1/2
//   +0B LFO3 Depth       +0C..0F FEG ADSR   +10..13 AEG ADSR  +14/+15 Osc2 Tune/Fine
//   +16 FEG Amount       +17 Warp +18 Cutoff +19 Reso         +1A LFO1 Rate +1B LFO1 Depth
//   +1C AEG Amount       +1D LFO1 Shape     +1E Octave (<<4)  +1F..22 MEG ADSR
//   +23 LFO2 Rate +24 LFO2 Depth +25 MEG Amount +26 LFO2 Shape
//   +27 LFO1/2/3 Sync (bits 0/1/2)  +28 LFO1/2/3 Mode (2 bits each at 0/2/4)
//   +29 FX clock sync    +2A/+2B LFO1/2 Transform
//   +2C Arp On +2D Arp Octave +2E Arp Direction +2F Arp Division +30 Swing
//   +31/+32 Core1/2      +33 Filter Type    +34..36 FEG/AEG/MEG Type
//   +37 FX Level (dry/wet of the FX chain) +38 Chord Invert +39 Patch Gain  +3A FX (delay) Mode
//   +3B..41 FX1 {Type, A..F}  +42..48 FX2  +49..4F FX3
//   +50..57 Note/Velo/AftT/Expr/X+/X-/Y+/Y- depth
//   +58 Note>Cutoff +59 Y+>LFO1 +5A AftT>Cutoff +5B Velo>AEG +5C Arp Gate
//   +5D Pitch Bend +5E Voice Width +5F Linked Sequence +60 LFO3 Rate +61 LFO3 Shape
//   +62 Vintage +63 Cutoff Scaling +64 LFO3 Transform +65 XCore
//   +68..7F mod matrix: 8 slots x {Source, Destination, Depth}
#pragma once
#include <cstdint>

namespace co2
{
enum ParamKind : uint8_t
{
    K_RAW,       // 0..127 unipolar
    K_BI,        // 0..127, centre 63/64 = 0
    K_ENUM,      // small integer list
    K_TUNE,      // osc tune (table)
    K_FINE,      // fine tune, 63 = 0
    K_SWITCH,    // 0 / 1
};

enum Pack : uint8_t
{
    PK_BYTE,     // whole byte = value
    PK_BOOL127,  // 0 / 127 in the byte
    PK_BIT,      // single bit (shift)
    PK_2BIT,     // 2-bit field (shift)
    PK_SHL4,     // value << 4 (octave)
    PK_SCALE7,   // 7-way enum spread over 0..127 (voice mode)
    PK_NONE127,  // 127 in the byte = "none" (mod slot source / destination)
    PK_NOT_IN_PATCH,
};

#define CO2_PARAMS(X) \
    X(GLIDE,        "glide",        "Glide",              K_BI,    127, 64,  0x00, PK_BYTE, 0) \
    X(VOICE_MODE,   "voice_mode",   "Voice Mode",         K_ENUM,    6,  1,  0x01, PK_SCALE7, 0) \
    X(FREE_RUN,     "free_run",     "Free Run",           K_SWITCH,  1,  0,  0x02, PK_BYTE, 0) \
    X(OSC1_TUNE,    "osc1_tune",    "Osc1 Tune",          K_TUNE,  127, 63,  0x03, PK_BYTE, 0) \
    X(OSC1_FINE,    "osc1_fine",    "Osc1 Fine",          K_FINE,  127, 63,  0x04, PK_BYTE, 0) \
    X(DRIFT,        "drift",        "Drift",              K_RAW,   127, 10,  0x05, PK_BYTE, 0) \
    X(CONTOUR1,     "contour1",     "Osc1 Contour",       K_RAW,   127, 0,   0x06, PK_BYTE, 0) \
    X(CONTOUR2,     "contour2",     "Osc2 Contour",       K_RAW,   127, 0,   0x07, PK_BYTE, 0) \
    X(XMOD,         "xmod",         "XMod",               K_RAW,   127, 0,   0x08, PK_BYTE, 0) \
    X(LEVEL1,       "level1",       "Osc1 Level",         K_RAW,   127, 127, 0x09, PK_BYTE, 0) \
    X(LEVEL2,       "level2",       "Osc2 Level",         K_RAW,   127, 0,   0x0A, PK_BYTE, 0) \
    X(LFO3_DEPTH,   "lfo3_depth",   "LFO3 Depth",         K_RAW,   127, 127, 0x0B, PK_BYTE, 0) \
    X(FEG_A,        "feg_a",        "FEG Attack",         K_RAW,   127, 0,   0x0C, PK_BYTE, 0) \
    X(FEG_D,        "feg_d",        "FEG Decay",          K_RAW,   127, 64,  0x0D, PK_BYTE, 0) \
    X(FEG_S,        "feg_s",        "FEG Sustain",        K_RAW,   127, 0,   0x0E, PK_BYTE, 0) \
    X(FEG_R,        "feg_r",        "FEG Release",        K_RAW,   127, 30,  0x0F, PK_BYTE, 0) \
    X(AEG_A,        "aeg_a",        "AEG Attack",         K_RAW,   127, 0,   0x10, PK_BYTE, 0) \
    X(AEG_D,        "aeg_d",        "AEG Decay",          K_RAW,   127, 64,  0x11, PK_BYTE, 0) \
    X(AEG_S,        "aeg_s",        "AEG Sustain",        K_RAW,   127, 127, 0x12, PK_BYTE, 0) \
    X(AEG_R,        "aeg_r",        "AEG Release",        K_RAW,   127, 30,  0x13, PK_BYTE, 0) \
    X(OSC2_TUNE,    "osc2_tune",    "Osc2 Tune",          K_TUNE,  127, 63,  0x14, PK_BYTE, 0) \
    X(OSC2_FINE,    "osc2_fine",    "Osc2 Fine",          K_FINE,  127, 63,  0x15, PK_BYTE, 0) \
    X(FEG_AMT,      "feg_amt",      "FEG Amount",         K_BI,    127, 63,  0x16, PK_BYTE, 0) \
    X(WARP,         "warp",         "Warp",               K_RAW,   127, 0,   0x17, PK_BYTE, 0) \
    X(CUTOFF,       "cutoff",       "Cutoff",             K_RAW,   127, 127, 0x18, PK_BYTE, 0) \
    X(RESO,         "reso",         "Resonance",          K_RAW,   127, 0,   0x19, PK_BYTE, 0) \
    X(LFO1_RATE,    "lfo1_rate",    "LFO1 Rate",          K_RAW,   127, 60,  0x1A, PK_BYTE, 0) \
    X(LFO1_DEPTH,   "lfo1_depth",   "LFO1 Depth",         K_RAW,   127, 127, 0x1B, PK_BYTE, 0) \
    X(AEG_AMT,      "aeg_amt",      "AEG Depth",          K_RAW,   127, 127, 0x1C, PK_BYTE, 0) \
    X(LFO1_SHAPE,   "lfo1_shape",   "LFO1 Shape",         K_ENUM,   14, 0,   0x1D, PK_BYTE, 0) \
    X(OCTAVE,       "octave",       "Octave",             K_ENUM,    7, 3,   0x1E, PK_SHL4, 0) \
    X(MEG_A,        "meg_a",        "MEG Attack",         K_RAW,   127, 0,   0x1F, PK_BYTE, 0) \
    X(MEG_D,        "meg_d",        "MEG Decay",          K_RAW,   127, 64,  0x20, PK_BYTE, 0) \
    X(MEG_S,        "meg_s",        "MEG Sustain",        K_RAW,   127, 0,   0x21, PK_BYTE, 0) \
    X(MEG_R,        "meg_r",        "MEG Release",        K_RAW,   127, 30,  0x22, PK_BYTE, 0) \
    X(LFO2_RATE,    "lfo2_rate",    "LFO2 Rate",          K_RAW,   127, 60,  0x23, PK_BYTE, 0) \
    X(LFO2_DEPTH,   "lfo2_depth",   "LFO2 Depth",         K_RAW,   127, 127, 0x24, PK_BYTE, 0) \
    X(MEG_AMT,      "meg_amt",      "MEG Depth",          K_BI,    127, 127, 0x25, PK_BYTE, 0) \
    X(LFO2_SHAPE,   "lfo2_shape",   "LFO2 Shape",         K_ENUM,   14, 0,   0x26, PK_BYTE, 0) \
    X(LFO1_SYNC,    "lfo1_sync",    "LFO1 Sync",          K_SWITCH,  1, 0,   0x27, PK_BIT, 0) \
    X(LFO2_SYNC,    "lfo2_sync",    "LFO2 Sync",          K_SWITCH,  1, 0,   0x27, PK_BIT, 1) \
    X(LFO3_SYNC,    "lfo3_sync",    "LFO3 Sync",          K_SWITCH,  1, 0,   0x27, PK_BIT, 2) \
    X(LFO1_MODE,    "lfo1_mode",    "LFO1 Mode",          K_ENUM,    2, 1,   0x28, PK_2BIT, 0) \
    X(LFO2_MODE,    "lfo2_mode",    "LFO2 Mode",          K_ENUM,    2, 0,   0x28, PK_2BIT, 2) \
    X(LFO3_MODE,    "lfo3_mode",    "LFO3 Mode",          K_ENUM,    2, 0,   0x28, PK_2BIT, 4) \
    X(FX_SYNC,      "fx_sync",      "FX Clock Sync",      K_SWITCH,  1, 1,   0x29, PK_BOOL127, 0) \
    X(LFO1_TRANS,   "lfo1_trans",   "LFO1 Transform",     K_BI,    127, 63,  0x2A, PK_BYTE, 0) \
    X(LFO2_TRANS,   "lfo2_trans",   "LFO2 Transform",     K_BI,    127, 63,  0x2B, PK_BYTE, 0) \
    X(ARP_ON,       "arp_on",       "Arp",                K_SWITCH,  1, 0,   0x2C, PK_BOOL127, 0) \
    X(ARP_OCT,      "arp_oct",      "Arp Octaves",        K_ENUM,    3, 0,   0x2D, PK_BYTE, 0) \
    X(ARP_DIR,      "arp_dir",      "Arp Direction",      K_ENUM,   14, 0,   0x2E, PK_BYTE, 0) \
    X(ARP_DIV,      "arp_div",      "Arp Division",       K_ENUM,   15, 2,   0x2F, PK_BYTE, 0) \
    X(ARP_SWING,    "arp_swing",    "Swing",              K_BI,    127, 63,  0x30, PK_BYTE, 0) \
    X(CORE1,        "core1",        "Osc1 Core",          K_ENUM,   95, 0,   0x31, PK_BYTE, 0) \
    X(CORE2,        "core2",        "Osc2 Core",          K_ENUM,   95, 0,   0x32, PK_BYTE, 0) \
    X(FILTER_TYPE,  "filter_type",  "Filter Type",        K_ENUM,   37, 8,   0x33, PK_BYTE, 0) \
    X(FEG_TYPE,     "feg_type",     "FEG Type",           K_ENUM,    7, 0,   0x34, PK_BYTE, 0) \
    X(AEG_TYPE,     "aeg_type",     "AEG Type",           K_ENUM,    7, 0,   0x35, PK_BYTE, 0) \
    X(MEG_TYPE,     "meg_type",     "MEG Type",           K_ENUM,    7, 0,   0x36, PK_BYTE, 0) \
    X(OUT_LEVEL,    "out_level",    "FX Level",           K_RAW,   127, 127, 0x37, PK_BYTE, 0) \
    X(CHORD_INV,    "chord_inv",    "Chord Invert",       K_ENUM,   36, 0,   0x38, PK_BYTE, 0) \
    X(PATCH_GAIN,   "patch_gain",   "Patch Gain",         K_RAW,   127, 100, 0x39, PK_BYTE, 0) \
    X(FX_MODE,      "fx_mode",      "Delay Mode",         K_ENUM,    2, 0,   0x3A, PK_BYTE, 0) \
    X(FX1_TYPE,     "fx1_type",     "FX1 Type",           K_ENUM,   26, 0,   0x3B, PK_BYTE, 0) \
    X(FX1_A, "fx1_a", "FX1 A", K_RAW, 127, 64, 0x3C, PK_BYTE, 0) \
    X(FX1_B, "fx1_b", "FX1 B", K_RAW, 127, 64, 0x3D, PK_BYTE, 0) \
    X(FX1_C, "fx1_c", "FX1 C", K_RAW, 127, 64, 0x3E, PK_BYTE, 0) \
    X(FX1_D, "fx1_d", "FX1 D", K_RAW, 127, 64, 0x3F, PK_BYTE, 0) \
    X(FX1_E, "fx1_e", "FX1 E", K_RAW, 127, 64, 0x40, PK_BYTE, 0) \
    X(FX1_F, "fx1_f", "FX1 F", K_RAW, 127, 64, 0x41, PK_BYTE, 0) \
    X(FX2_TYPE,     "fx2_type",     "FX2 Type",           K_ENUM,   26, 0,   0x42, PK_BYTE, 0) \
    X(FX2_A, "fx2_a", "FX2 A", K_RAW, 127, 64, 0x43, PK_BYTE, 0) \
    X(FX2_B, "fx2_b", "FX2 B", K_RAW, 127, 64, 0x44, PK_BYTE, 0) \
    X(FX2_C, "fx2_c", "FX2 C", K_RAW, 127, 64, 0x45, PK_BYTE, 0) \
    X(FX2_D, "fx2_d", "FX2 D", K_RAW, 127, 64, 0x46, PK_BYTE, 0) \
    X(FX2_E, "fx2_e", "FX2 E", K_RAW, 127, 64, 0x47, PK_BYTE, 0) \
    X(FX2_F, "fx2_f", "FX2 F", K_RAW, 127, 64, 0x48, PK_BYTE, 0) \
    X(FX3_TYPE,     "fx3_type",     "FX3 Type",           K_ENUM,   26, 0,   0x49, PK_BYTE, 0) \
    X(FX3_A, "fx3_a", "FX3 A", K_RAW, 127, 64, 0x4A, PK_BYTE, 0) \
    X(FX3_B, "fx3_b", "FX3 B", K_RAW, 127, 64, 0x4B, PK_BYTE, 0) \
    X(FX3_C, "fx3_c", "FX3 C", K_RAW, 127, 64, 0x4C, PK_BYTE, 0) \
    X(FX3_D, "fx3_d", "FX3 D", K_RAW, 127, 64, 0x4D, PK_BYTE, 0) \
    X(FX3_E, "fx3_e", "FX3 E", K_RAW, 127, 64, 0x4E, PK_BYTE, 0) \
    X(FX3_F, "fx3_f", "FX3 F", K_RAW, 127, 64, 0x4F, PK_BYTE, 0) \
    X(DEP_NOTE,     "dep_note",     "Note Depth",         K_RAW,   127, 127, 0x50, PK_BYTE, 0) \
    X(DEP_VELO,     "dep_velo",     "Velo Depth",         K_RAW,   127, 127, 0x51, PK_BYTE, 0) \
    X(DEP_AFTT,     "dep_aftt",     "AftT Depth",         K_RAW,   127, 127, 0x52, PK_BYTE, 0) \
    X(DEP_EXPR,     "dep_expr",     "Expr Depth",         K_RAW,   127, 127, 0x53, PK_BYTE, 0) \
    X(DEP_XP,       "dep_xp",       "X+ Depth",           K_RAW,   127, 127, 0x54, PK_BYTE, 0) \
    X(DEP_XM,       "dep_xm",       "X- Depth",           K_RAW,   127, 127, 0x55, PK_BYTE, 0) \
    X(DEP_YP,       "dep_yp",       "Y+ Depth",           K_RAW,   127, 127, 0x56, PK_BYTE, 0) \
    X(DEP_YM,       "dep_ym",       "Y- Depth",           K_RAW,   127, 127, 0x57, PK_BYTE, 0) \
    X(NOTE_CUTOFF,  "note_cutoff",  "Note > Cutoff",      K_BI,    127, 64,  0x58, PK_BYTE, 0) \
    X(YP_LFO1,      "yp_lfo1",      "Y+ > LFO1 Depth",    K_RAW,   127, 0,   0x59, PK_BYTE, 0) \
    X(AFT_CUTOFF,   "aft_cutoff",   "AftT > Cutoff",      K_BI,    127, 64,  0x5A, PK_BYTE, 0) \
    X(VELO_AEG,     "velo_aeg",     "Velo > AEG Depth",   K_RAW,   127, 64,  0x5B, PK_BYTE, 0) \
    X(ARP_GATE,     "arp_gate",     "Arp Gate",           K_RAW,   127, 63,  0x5C, PK_BYTE, 0) \
    X(BEND,         "bend",         "Pitch Bend Range",   K_RAW,   127, 11,  0x5D, PK_BYTE, 0) \
    X(WIDTH,        "width",        "Voice Width",        K_RAW,   127, 30,  0x5E, PK_BYTE, 0) \
    X(LINKED_SEQ,   "linked_seq",   "Linked Sequence",    K_RAW,   127, 127, 0x5F, PK_BYTE, 0) \
    X(LFO3_RATE,    "lfo3_rate",    "LFO3 Rate",          K_RAW,   127, 60,  0x60, PK_BYTE, 0) \
    X(LFO3_SHAPE,   "lfo3_shape",   "LFO3 Shape",         K_ENUM,   14, 0,   0x61, PK_BYTE, 0) \
    X(VINTAGE,      "vintage",      "Vintage",            K_RAW,   127, 20,  0x62, PK_BYTE, 0) \
    X(CUT_SCALING,  "cut_scaling",  "Cutoff Scaling",     K_ENUM,    2, 0,   0x63, PK_BYTE, 0) \
    X(LFO3_TRANS,   "lfo3_trans",   "LFO3 Transform",     K_BI,    127, 63,  0x64, PK_BYTE, 0) \
    X(XCORE,        "xcore",        "XCore",              K_ENUM,    5, 0,   0x65, PK_BYTE, 0) \
    X(PARAMB1,      "paramb1",      "Osc1 Param B",       K_RAW,   127, 0,   0x66, PK_BYTE, 0) \
    X(PARAMB2,      "paramb2",      "Osc2 Param B",       K_RAW,   127, 0,   0x67, PK_BYTE, 0) \
    X(S1_SRC, "s1_src", "Slot1 Source", K_ENUM, 12, 12, 0x68, PK_NONE127, 0) \
    X(S1_DST, "s1_dst", "Slot1 Dest",   K_ENUM, 62, 58, 0x69, PK_NONE127, 0) \
    X(S1_DEP, "s1_dep", "Slot1 Depth",  K_BI,  127, 63, 0x6A, PK_BYTE, 0) \
    X(S2_SRC, "s2_src", "Slot2 Source", K_ENUM, 12, 12, 0x6B, PK_NONE127, 0) \
    X(S2_DST, "s2_dst", "Slot2 Dest",   K_ENUM, 62, 58, 0x6C, PK_NONE127, 0) \
    X(S2_DEP, "s2_dep", "Slot2 Depth",  K_BI,  127, 63, 0x6D, PK_BYTE, 0) \
    X(S3_SRC, "s3_src", "Slot3 Source", K_ENUM, 12, 12, 0x6E, PK_NONE127, 0) \
    X(S3_DST, "s3_dst", "Slot3 Dest",   K_ENUM, 62, 58, 0x6F, PK_NONE127, 0) \
    X(S3_DEP, "s3_dep", "Slot3 Depth",  K_BI,  127, 63, 0x70, PK_BYTE, 0) \
    X(S4_SRC, "s4_src", "Slot4 Source", K_ENUM, 12, 12, 0x71, PK_NONE127, 0) \
    X(S4_DST, "s4_dst", "Slot4 Dest",   K_ENUM, 62, 58, 0x72, PK_NONE127, 0) \
    X(S4_DEP, "s4_dep", "Slot4 Depth",  K_BI,  127, 63, 0x73, PK_BYTE, 0) \
    X(S5_SRC, "s5_src", "Slot5 Source", K_ENUM, 12, 12, 0x74, PK_NONE127, 0) \
    X(S5_DST, "s5_dst", "Slot5 Dest",   K_ENUM, 62, 58, 0x75, PK_NONE127, 0) \
    X(S5_DEP, "s5_dep", "Slot5 Depth",  K_BI,  127, 63, 0x76, PK_BYTE, 0) \
    X(S6_SRC, "s6_src", "Slot6 Source", K_ENUM, 12, 12, 0x77, PK_NONE127, 0) \
    X(S6_DST, "s6_dst", "Slot6 Dest",   K_ENUM, 62, 58, 0x78, PK_NONE127, 0) \
    X(S6_DEP, "s6_dep", "Slot6 Depth",  K_BI,  127, 63, 0x79, PK_BYTE, 0) \
    X(S7_SRC, "s7_src", "Slot7 Source", K_ENUM, 12, 12, 0x7A, PK_NONE127, 0) \
    X(S7_DST, "s7_dst", "Slot7 Dest",   K_ENUM, 62, 58, 0x7B, PK_NONE127, 0) \
    X(S7_DEP, "s7_dep", "Slot7 Depth",  K_BI,  127, 63, 0x7C, PK_BYTE, 0) \
    X(S8_SRC, "s8_src", "Slot8 Source", K_ENUM, 12, 12, 0x7D, PK_NONE127, 0) \
    X(S8_DST, "s8_dst", "Slot8 Dest",   K_ENUM, 62, 58, 0x7E, PK_NONE127, 0) \
    X(S8_DEP, "s8_dep", "Slot8 Depth",  K_BI,  127, 63, 0x7F, PK_BYTE, 0) \
    X(VOLUME,       "volume",       "Volume",             K_RAW,   127, 100, 0xFF, PK_NOT_IN_PATCH, 0) \
    X(MIX_MODE,     "mix_mode",     "Osc Mix Mode",       K_ENUM,    1, 0,   0xFE, PK_NOT_IN_PATCH, 0) \
    X(OSC_MIX,      "osc_mix",      "Osc Mix",            K_RAW,   127, 64,  0xFE, PK_NOT_IN_PATCH, 0)

enum ParamId : int
{
#define CO2_ENUM(e, id, name, kind, mx, def, off, pack, sh) P_##e,
    CO2_PARAMS (CO2_ENUM)
#undef CO2_ENUM
    NumParams
};

struct ParamInfo
{
    const char* id;
    const char* name;
    ParamKind kind;
    int max;
    int def;
    int offset;
    Pack pack;
    int shift;
};

extern const ParamInfo kParams[NumParams];

// ---------------------------------------------------------------- enumerations
// Cores 0-55 are the Carbon8's, 56-95 the Cobalt8's 40 algorithms (Contour = Param A, plus Param B).
// Filters 0-33 are the Carbon8's, 34-37 the Cobalt8's Reso LP / Balanced LP / Balanced HP / Balanced Phase.
// Destinations 0-57 are the Carbon8's, 58 = none, 61/62 = Osc1/2 Param B (59/60 unused), as in the
// Carbon+Cobalt patch layout ("Iron") so Cobalt8 patches convert without losing their Param B routings.
// 59 = Osc Mix: Cobalt patches keep the Cobalt8's oscillator crossfade (Osc Mix Mode = Mix) instead of two Levels,
// so modulating Mix moves both oscillators as on the hardware; such patches save back as Cobalt8 dumps.
constexpr int NumCores = 96, NumCarbonCores = 56, NumFilters = 38, NumFx = 27, NumSources = 12, NumDests = 63;
constexpr int SRC_NONE = 12, DST_NONE = 58;
constexpr int MODEL_CARBON = 0x1D, MODEL_COBALT = 0x19;
inline bool isDest (int d) { return d >= 0 && d < NumDests && d != DST_NONE && d != 60; }

extern const char* const kCoreNames[NumCores];
extern const char* const kContourNames[NumCores];
extern const char* const kParamBNames[NumCores];   // empty for Carbon cores
extern const char* const kFilterNames[NumFilters];
extern const char* const kXCoreNames[6];
extern const char* const kVoiceModeNames[7];
extern const char* const kLfoShapeNames[15];
extern const char* const kLfoModeNames[3];
extern const char* const kEgTypeNames[8];
extern const char* const kArpDirNames[15];
extern const char* const kArpDivNames[16];
extern const char* const kFxNames[NumFx];
extern const char* const kFxParamNames[NumFx][6];
extern const char* const kSourceNames[NumSources + 1];
extern const char* const kSourceShort[NumSources + 1];
extern const char* const kDestNames[NumDests + 1];
extern const char* const kDestShort[NumDests + 1];
extern const char* const kChordInvNames[6];
extern const char* const kDelayModeNames[3];
extern const int kTuneSemis[128];

// destinations (Carbon8 order)
enum Dest : int
{
    D_CONTOUR1, D_CONTOUR2, D_XMOD, D_LEVEL1, D_LEVEL2, D_PITCH1, D_PITCH2,
    D_LFO1_RATE, D_LFO2_RATE, D_LFO3_RATE, D_LFO1_SHAPE, D_LFO2_SHAPE, D_LFO3_SHAPE,
    D_LFO1_DEPTH, D_LFO2_DEPTH, D_LFO3_DEPTH, D_LFO1_TRANS, D_LFO2_TRANS, D_LFO3_TRANS,
    D_CUTOFF, D_RESO, D_WARP,
    D_FEG_A, D_FEG_D, D_FEG_S, D_FEG_R, D_FEG_AMT,
    D_AEG_A, D_AEG_D, D_AEG_S, D_AEG_R, D_AEG_AMT,
    D_MEG_A, D_MEG_D, D_MEG_S, D_MEG_R, D_MEG_AMT,
    D_GLIDE, D_PITCH, D_FX_AMOUNT,
    D_FX1_A, D_FX1_B, D_FX1_C, D_FX1_D, D_FX1_E, D_FX1_F,
    D_FX2_A, D_FX2_B, D_FX2_C, D_FX2_D, D_FX2_E, D_FX2_F,
    D_FX3_A, D_FX3_B, D_FX3_C, D_FX3_D, D_FX3_E, D_FX3_F,
    D_NONE, D_MIX, D_RES60, D_PARAMB1, D_PARAMB2,
};

enum Source : int { S_LFO1, S_LFO2, S_LFO3, S_MEG, S_NOTE, S_VELO, S_EXPR, S_AFTT, S_XP, S_XM, S_YP, S_YM };

// parameter display
void formatParam (int p, int value, char* out, int outLen);

// patch record <-> parameter values
// model: the dump's model byte (0x1D Carbon8, 0x19 Cobalt8: converted)
void paramsFromPatch (const uint8_t rec[128], int* values, int model = MODEL_CARBON);
void convertCobalt (const uint8_t in[128], uint8_t out[128]);
// values -> a Cobalt8 patch record (for patches in Osc Mix Mode)
void cobaltFromParams (const int* values, uint8_t rec[128]);
bool isCobaltPatch (const int* values);
void patchFromParams (const int* values, uint8_t rec[128]);
int  paramForCC (int cc);   // -1 if none
} // namespace co2
