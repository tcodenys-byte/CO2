// CO2 — by byte
// Panel geometry (design space 1660 x 840). The top 470 px is the instrument panel, laid out
// after the Carbon8's control groups: performance (volume, joystick), LFOs, oscillators,
// screen with its two encoders, filter, envelopes and FX on the upper tier; keyboard/voice,
// modulation sources, arpeggiator/sequencer, animation and the Shift/Patch modifiers on the
// lower tier. Every position lives in this file, so retracing it from a panel photo means
// editing these tables only. Below the panel: the mod-matrix strip, keyboard and preset manager.
#pragma once

namespace layout
{
constexpr int W = 1660, H = 840;
constexpr int PanelH = 470;
constexpr int MatrixY = 474, MatrixH = 132;
constexpr int DeckY = 612, DeckH = 222;

enum KnobId
{
    K_VOLUME, K_LEVEL,
    K_LFO_RATE, K_LFO_DEPTH, K_LFO_SHAPE, K_LFO_TRANS,
    K_CONTOUR1, K_TUNE1, K_TUNE2, K_CONTOUR2, K_LEVEL1, K_XMOD, K_LEVEL2,
    K_PAGE, K_EDIT,
    K_CUTOFF, K_RESO, K_WARP,
    K_EG_A, K_EG_D, K_EG_S, K_EG_R, K_EG_DEPTH,
    K_FX_A, K_FX_B, K_FX_C, K_FX_TYPE,
    K_MOD_DEPTH,
    K_ARP_DIV, K_SWING, K_TEMPO,
    NumKnobs
};

enum KnobStyle { Ring, Big, Encoder };

struct KnobDef { int id; float x, y, r; KnobStyle style; const char* label; const char* shift; const char* patch; };

inline const KnobDef knobs[NumKnobs] = {
    { K_VOLUME,    62,  92, 25, Ring,   "VOLUME",    "",           "PATCH GAIN" },
    { K_LEVEL,    142,  92, 22, Ring,   "FX LEVEL",  "",           "" },
    { K_LFO_RATE, 285,  86, 22, Ring,   "RATE",      "SYNC",       "" },
    { K_LFO_DEPTH,350,  86, 22, Ring,   "DEPTH",     "",           "" },
    { K_LFO_SHAPE,285, 186, 22, Ring,   "SHAPE",     "",           "MODE" },
    { K_LFO_TRANS,350, 186, 22, Ring,   "TRANSFORM", "",           "" },
    { K_CONTOUR1, 448,  86, 24, Ring,   "CONTOUR",   "CORE",       "PARAM B" },
    { K_TUNE1,    523,  86, 22, Ring,   "TUNE",      "FINE",       "" },
    { K_TUNE2,    603,  86, 22, Ring,   "TUNE",      "FINE",       "" },
    { K_CONTOUR2, 678,  86, 24, Ring,   "CONTOUR",   "CORE",       "PARAM B" },
    { K_LEVEL1,   485, 186, 22, Ring,   "LEVEL",     "GLIDE",      "VINTAGE" },
    { K_XMOD,     563, 186, 24, Ring,   "XMOD",      "XCORE",      "FREE RUN" },
    { K_LEVEL2,   641, 186, 22, Ring,   "LEVEL",     "DRIFT",      "WIDTH" },
    { K_PAGE,     762, 100, 22, Encoder,"PAGE/PARAM", "",          "" },
    { K_EDIT,     998, 100, 22, Encoder,"PRESET/EDIT","",          "" },
    { K_CUTOFF,  1115,  88, 34, Big,    "CUTOFF",    "",           "TYPE" },
    { K_RESO,    1080, 196, 22, Ring,   "RESO",      "",           "SCALING" },
    { K_WARP,    1150, 196, 22, Ring,   "WARP",      "",           "" },
    { K_EG_A,    1283,  86, 22, Ring,   "ATTACK",    "",           "" },
    { K_EG_D,    1345,  86, 22, Ring,   "DECAY",     "",           "" },
    { K_EG_S,    1407,  86, 22, Ring,   "SUSTAIN",   "",           "" },
    { K_EG_R,    1283, 186, 22, Ring,   "RELEASE",   "",           "" },
    { K_EG_DEPTH,1376, 186, 24, Ring,   "DEPTH",     "TYPE",       "" },
    { K_FX_A,    1526,  86, 22, Ring,   "A",         "D",          "" },
    { K_FX_B,    1596,  86, 22, Ring,   "B",         "E",          "" },
    { K_FX_C,    1526, 186, 22, Ring,   "C",         "F",          "" },
    { K_FX_TYPE, 1596, 186, 22, Ring,   "TYPE",      "DLY MODE",   "FX SYNC" },
    { K_MOD_DEPTH, 742, 338, 22, Ring,  "DEPTH",     "",           "" },
    { K_ARP_DIV,  870, 336, 22, Ring,   "DIVISION",  "MODE",       "OCTAVE" },
    { K_SWING,    940, 336, 22, Ring,   "SWING",     "",           "GATE" },
    { K_TEMPO,   1010, 336, 22, Ring,   "TEMPO",     "LENGTH",     "CHORD INV" },
};

enum ButtonId
{
    B_LFO1, B_LFO23,
    B_PATCHSEQ, B_SAVE, B_INIT, B_RAND,
    B_FEG, B_AEG, B_MEG,
    B_FX1, B_FX2, B_FX3,
    B_XYLOCK, B_XP, B_XM, B_YP, B_YM,
    B_OCTM, B_OCTP, B_TRANSPOSE, B_CHORD, B_SUSTAIN,
    B_MONO, B_POLY, B_UNISON, B_STACK,
    B_VELO, B_AFTT, B_NOTE, B_EXPR, B_MODSLOT,
    B_ARP, B_REST, B_RECORD, B_PLAY, B_MUTE,
    B_ANIM1, B_ANIM2, B_ANIM3, B_ANIM4,
    B_SHIFT, B_PATCH, B_EDITBTN,
    NumButtons
};

struct ButtonDef { int id; float x, y; unsigned int cap; const char* label; const char* shift; };
constexpr unsigned int capDark = 0xff2a2b2e, capGrey = 0xff9a9ca0, capAccent = 0xffc8501e, capBlue = 0xff3f7fbf;

inline const ButtonDef buttons[NumButtons] = {
    { B_LFO1,     228,  86, capDark,  "LFO1",      "" },
    { B_LFO23,    228, 186, capDark,  "LFO2/3",    "LFO3" },
    { B_PATCHSEQ, 790, 214, capDark,  "PATCH/SEQ", "" },
    { B_SAVE,     850, 214, capDark,  "SAVE",      "SAVE AS" },
    { B_INIT,     910, 214, capDark,  "INIT",      "" },
    { B_RAND,     970, 214, capDark,  "RAND",      "" },
    { B_FEG,     1226,  70, capDark,  "FILT-EG",   "" },
    { B_AEG,     1226, 136, capDark,  "AMP-EG",    "" },
    { B_MEG,     1226, 202, capDark,  "MOD-EG",    "" },
    { B_FX1,     1470,  70, capDark,  "FX1",       "" },
    { B_FX2,     1470, 136, capDark,  "FX2",       "" },
    { B_FX3,     1470, 202, capDark,  "FX3",       "" },
    { B_XYLOCK,   176, 300, capGrey,  "XY LOCK",   "" },
    { B_XP,       176, 392, capDark,  "X+",        "" },
    { B_XM,        28, 392, capDark,  "X-",        "" },
    { B_YP,        28, 300, capDark,  "Y+",        "" },
    { B_YM,       102, 430, capDark,  "Y-",        "" },
    { B_OCTM,     248, 330, capDark,  "OCT-",      "" },
    { B_OCTP,     306, 330, capDark,  "OCT+",      "" },
    { B_TRANSPOSE,364, 330, capDark,  "TRANSPOSE", "" },
    { B_CHORD,    422, 330, capDark,  "CHORD",     "LEARN" },
    { B_SUSTAIN,  480, 330, capDark,  "SUSTAIN",   "" },
    { B_MONO,     248, 412, capGrey,  "MONO",      "" },
    { B_POLY,     306, 412, capGrey,  "POLY",      "" },
    { B_UNISON,   364, 412, capGrey,  "UNISON",    "" },
    { B_STACK,    422, 412, capGrey,  "STACK",     "" },
    { B_VELO,     580, 330, capDark,  "VELO",      "VELO ON" },
    { B_AFTT,     638, 330, capDark,  "AFTT",      "" },
    { B_NOTE,     580, 412, capDark,  "NOTE",      "" },
    { B_EXPR,     638, 412, capDark,  "EXPR",      "" },
    { B_MODSLOT,  742, 412, capDark,  "MODSLOT",   "CLEAR" },
    { B_ARP,      870, 420, capAccent,"ARP",       "LATCH" },
    { B_REST,     940, 420, capDark,  "REST",      "" },
    { B_RECORD,  1110, 412, capAccent,"RECORD",    "CLEAR" },
    { B_PLAY,    1170, 412, capDark,  "PLAY",      "" },
    { B_MUTE,    1230, 412, capDark,  "MUTE",      "KEY TRANSP" },
    { B_ANIM1,   1110, 330, capGrey,  "ANIM 1",    "QR 1" },
    { B_ANIM2,   1170, 330, capGrey,  "ANIM 2",    "QR 2" },
    { B_ANIM3,   1230, 330, capGrey,  "ANIM 3",    "QR 3" },
    { B_ANIM4,   1290, 330, capGrey,  "ANIM 4",    "QR 4" },
    { B_SHIFT,   1430, 412, capBlue,  "SHIFT",     "" },
    { B_PATCH,   1500, 412, capGrey,  "PATCH",     "" },
    { B_EDITBTN, 1570, 412, capDark,  "EDIT",      "" },
};

constexpr float joyX = 102, joyY = 342, joyR = 46;
// OLED screen
constexpr float oledX = 800, oledY = 40, oledW = 160, oledH = 120;

// section frames { x, y, w, h, title }
struct Frame { float x, y, w, h; const char* title; };
inline const Frame frames[] = {
    { 10, 10, 182, 238, "" },
    { 200, 10, 188, 238, "LFO" },
    { 396, 10, 334, 238, "OSCILLATORS" },
    { 738, 10, 288, 238, "" },
    { 1034, 10, 156, 238, "FILTER" },
    { 1198, 10, 250, 238, "ENVELOPES" },
    { 1456, 10, 194, 238, "FX" },
    { 10, 256, 198, 204, "" },
    { 216, 256, 300, 204, "KEYBOARD / VOICE" },
    { 524, 256, 270, 204, "MODULATION" },
    { 802, 256, 270, 204, "ARP / SEQ" },
    { 1080, 256, 260, 204, "SEQUENCER" },
    { 1348, 256, 302, 204, "" },
};
} // namespace layout
