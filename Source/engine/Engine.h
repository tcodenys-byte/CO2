// CO2 — by byte
// The synth engine: 8 voices x (2 Cores -> XCore -> filter -> VCA), 3 envelopes,
// 3 LFOs, 8-slot mod matrix + fixed routings, voice modes, glide, arpeggiator, chord
// memory, sequencer with 4 animation lanes, and 3 FX slots. Plain C++17, no JUCE.
#pragma once
#include "Params.h"
#include "Osc.h"
#include "Filter.h"
#include "Mod.h"
#include "Fx.h"
#include <atomic>
#include <array>

namespace co2
{
constexpr int MaxVoices = 8;

struct Voice
{
    int id = 0;
    bool active = false;
    bool gate = false;
    int note = 60;
    int key = -1;           // key that started it (for note-off)
    float velocity = 1.0f;
    float pitch = 60.0f, targetPitch = 60.0f;   // semitones (glide domain)
    float detune = 0.0f;    // unison / stack offset (semitones)
    float pan = 0.0f;       // -1..1
    float driftNote = 0.0f, driftWalk = 0.0f, driftTarget = 0.0f;
    float vintPitch = 0.0f, vintCut = 0.0f, vintTime = 0.0f;
    uint32_t age = 0;

    Osc osc[2];
    XCore xc;
    Filter filt;
    Env eg[3];              // FEG, AEG, MEG
    Lfo lfo2, lfo3;
    DcBlock dc;
    Smooth sCont1, sCont2, sLev1, sLev2, sXmod, sCut, sReso, sWarp, sAmp;
    float mod[NumDests] {};
    float lfo2v = 0.0f, lfo3v = 0.0f;
    Rng rng;
};

struct UiState
{
    std::atomic<int> activeVoices { 0 };
    std::atomic<int> seqStep { -1 };
    std::atomic<int> seqEvents { 0 };
    std::atomic<bool> seqPlaying { false }, seqRecording { false }, arpRunning { false };
    std::atomic<float> lfo[3] { {0}, {0}, {0} };
    std::atomic<float> egLevel[3] { {0}, {0}, {0} };
    std::atomic<float> outPeak { 0.0f };
    std::atomic<int> lastNote { -1 };
    std::atomic<int> heldKeys { 0 };
    std::atomic<float> joyX { 0 }, joyY { 0 };
};

// performance / global settings (not stored in the patch)
struct Settings
{
    int midiChannel = 0;      // 0 = omni
    bool velocityOn = true;
    bool sustainLatch = false;
    int transpose = 0;        // semitones
    float tempo = 120.0f;     // internal clock
    bool followHost = true;
    bool xyLock = false;
    bool chordOn = false;
    int seqLengthBars = 1;    // 1..16
    bool seqQuantize = true;
    bool seqTranspose = false;
    bool seqMuted = false;
};

class Engine
{
public:
    Engine();
    void prepare (double hostRate, int maxBlock);
    void reset();

    // parameters: values in the patch units (see Params.h)
    std::array<int, NumParams> pv {};
    void setParam (int p, int v) { pv[(size_t) p] = v; }

    Settings settings;
    UiState ui;

    // events (audio thread)
    void keyOn (int key, float vel);          // from MIDI / panel keyboard
    void keyOff (int key);
    void sustainPedal (bool down);
    void pitchBend (float v)  { bend = v; }   // -1..1
    void modWheel (float v)   { if (! settings.xyLock) joyYp = v; }
    void expression (float v) { expr = v; }
    void aftertouch (float v) { aftt = v; }
    void joystick (float x, float y) { joyX = x; joyY = y; joyYp = 0; }
    void allNotesOff();

    // host transport
    void setHost (bool playing, double bpm, double ppq) { hostPlaying = playing; hostBpm = bpm; hostPpq = ppq; }

    // sequencer controls (audio thread)
    void seqPlay (bool on);
    void seqRecord (bool on);
    void seqClear();
    void seqRest();
    void seqStepMode (bool on) { stepMode = on; stepPos = 0; }
    void animWrite (int param, int value);    // a knob moved while recording
    void chordLearn (bool holding);

    void process (float* outL, float* outR, int n);

    // sequence storage (for host state)
    struct SeqEvent { float beat; float len; uint8_t note, vel; };
    static constexpr int MaxSeqEvents = 512, AnimSteps = 64;
    std::array<SeqEvent, MaxSeqEvents> seq {};
    int seqCount = 0;
    int animParam[4] { -1, -1, -1, -1 };
    std::array<std::array<int16_t, AnimSteps>, 4> anim {};
    int chordIntervals[8] { 0 };
    int chordSize = 0;

private:
    double hostFs = 48000.0, fs2 = 96000.0;
    Voice voices[MaxVoices];
    uint32_t ageCounter = 0;
    Lfo lfo1;
    float lfo1v = 0.0f;
    Halfband hbL, hbR;
    FxSlot fx[3];
    std::vector<float> bufL, bufR, os, dryL, dryR;

    // controllers
    float bend = 0, expr = 0, aftt = 0, joyX = 0, joyY = 0, joyYp = 0;
    bool sustain = false;

    // keys
    struct Held { int key; float vel; };
    Held held[32]; int heldCount = 0;       // physical keys (after transpose)
    int sustained[128] {};                  // keys held by sustain
    int lastKey = -1;

    // performer (chord -> arp -> voices)
    void perfOn (int note, float vel, int srcKey);
    void perfOff (int srcKey);
    void voiceOn (int note, float vel, int srcKey);
    void voiceOff (int srcKey);
    void startVoice (Voice& v, int note, float vel, int srcKey, float detune, float pan, bool legato);
    int  stackSize() const;

    // arp
    struct ArpNote { int note; float vel; int srcKey; };
    ArpNote arpNotes[64]; int arpCount = 0;
    int arpIndex = 0, arpDir = 1, arpOct = 0;
    double arpNextBeat = 0.0, arpOffBeat = -1.0;
    int arpPlaying = -1;
    int arpStepCount = 0;
    bool arpWasOn = false;
    void arpTick (double beatStart, double beatEnd);
    int  arpPick();

    // sequencer
    bool seqIsPlaying = false, seqIsRecording = false, stepMode = false;
    int stepPos = 0;
    double seqStartBeat = 0.0;
    int recStart[128];
    double lastBeat = 0.0;
    int seqTransposeSemis = 0;
    int seqSounding[MaxSeqEvents];
    void seqTick (double beatStart, double beatEnd);
    double loopBeats() const { return 4.0 * std::max (1, settings.seqLengthBars); }

    // clock
    double beat = 0.0;  // running beat position
    bool hostPlaying = false; double hostBpm = 120.0, hostPpq = 0.0;
    double bpm() const { return settings.followHost && hostPlaying ? hostBpm : (double) settings.tempo; }

    // block helpers
    void computeGlobalMods (float* gm);
    void computeVoiceMods (Voice& v);
    void renderVoice (Voice& v, float* L, float* R, int n, const float* gm);
    int  pvA (int p) const;   // animation-lane override
};
} // namespace co2
