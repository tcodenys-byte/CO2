// CO2 — by byte
#include "Engine.h"
#include <cstring>

namespace co2
{
namespace
{
constexpr int SubBlock = 32;            // host samples per control tick
constexpr int KEY_ARP = 300, KEY_SEQ = 400;
const float kPans[8] = { -1.0f, 1.0f, -0.5f, 0.5f, -0.75f, 0.75f, -0.25f, 0.25f };

// mod slot depth: (d - 63) / 63, linear (measured on the Carbon8)
inline float depthCurve (int v) { return clampf ((float) (v - 63) / 63.0f, -1.0f, 1.0f); }
// LFO Depth byte: 64 = nothing, 0 and 127 full, below 64 inverted, square law
inline float lfoDepth (int v, float mod)
{
    float x = (v >= 127 ? 1.0f : (float) (v - 64) / 64.0f) + mod;
    x = clampf (x, -1.0f, 1.0f);
    return x * std::abs (x);
}
// LFOs modulate one way: 0 .. depth
inline float lfoUni (float bipolarOut) { return 0.5f * (bipolarOut + 1.0f); }
// Note>Cutoff / bipolar bytes with a dead band at 63-64
inline float keyAmount (int v) { return (float) (v > 63 ? v - 64 : v - 63) / 63.0f; }
inline float noteHz (float semi) { return 440.0f * std::exp2 ((semi - 69.0f) * (1.0f / 12.0f)); }

double arpDivBeats (int d)
{
    // order assumed (not documented): straight 1/4..1/64, triplets, dotted, then the long values
    static const double b[16] = { 1.0, 0.5, 0.25, 0.125, 0.0625, 2.0 / 3.0, 1.0 / 3.0, 1.0 / 6.0, 1.0 / 12.0,
                                  1.5, 0.75, 0.375, 2.0, 4.0, 4.0 / 3.0, 3.0 };
    return b[std::clamp (d, 0, 15)];
}
} // namespace

Engine::Engine()
{
    for (int p = 0; p < NumParams; ++p) pv[(size_t) p] = kParams[p].def;
    for (int i = 0; i < MaxVoices; ++i)
    {
        voices[i].id = i;
        voices[i].rng = Rng (0xA5A5u + (uint32_t) i * 7919u);
        voices[i].osc[0].rng = Rng (0x1111u + (uint32_t) i * 31u);
        voices[i].osc[1].rng = Rng (0x2222u + (uint32_t) i * 37u);
        voices[i].lfo2.rng = Rng (0x3333u + (uint32_t) i * 41u);
        voices[i].lfo3.rng = Rng (0x4444u + (uint32_t) i * 43u);
    }
    for (auto& r : recStart) r = -1;
    for (auto& s : seqSounding) s = 0;
    for (auto& lane : anim) lane.fill (-1);
}

void Engine::prepare (double hostRate, int maxBlock)
{
    hostFs = hostRate;
    fs2 = hostRate * 2.0;
    bufL.assign ((size_t) std::max (maxBlock, SubBlock) + 64, 0.0f);
    bufR.assign (bufL.size(), 0.0f);
    dryL.assign (bufL.size(), 0.0f);
    dryR.assign (bufL.size(), 0.0f);
    os.assign ((size_t) SubBlock * 4, 0.0f);
    for (auto& v : voices)
    {
        v.filt.fs = (float) fs2;
        v.osc[0].invFs = v.osc[1].invFs = (float) (1.0 / fs2);
        for (auto* s : { &v.sCont1, &v.sCont2, &v.sLev1, &v.sLev2, &v.sXmod, &v.sWarp, &v.sReso })
            s->setTime (0.004f, (float) fs2);
        v.sCut.setTime (0.002f, (float) fs2);
        v.sAmp.setTime (0.0015f, (float) fs2);
    }
    for (auto& f : fx) f.prepare ((float) hostRate);
    reset();
}

void Engine::reset()
{
    for (auto& v : voices)
    {
        v.active = v.gate = false;
        for (auto& e : v.eg) e.kill();
        v.filt.reset();
        v.dc.reset();
    }
    hbL.reset(); hbR.reset();
    for (auto& f : fx) f.reset();
    heldCount = 0; arpCount = 0; arpPlaying = -1;
}

int Engine::pvA (int p) const
{
    if (seqIsPlaying)
        for (int l = 0; l < 4; ++l)
            if (animParam[l] == p)
            {
                const int step = ui.seqStep.load();
                if (step >= 0 && anim[(size_t) l][(size_t) (step % AnimSteps)] >= 0) return anim[(size_t) l][(size_t) (step % AnimSteps)];
            }
    return pv[(size_t) p];
}

int Engine::stackSize() const
{
    switch (pv[P_VOICE_MODE]) { case 2: return 2; case 3: return 4; case 4: return 8; case 5: return 2; case 6: return 4; default: return 1; }
}

// ================================================================ keys
void Engine::keyOn (int key, float vel)
{
    key = std::clamp (key + settings.transpose, 0, 127);
    if (! settings.velocityOn) vel = 0.8f;
    ui.lastNote.store (key);

    // sequencer record / step entry / transpose
    if (seqIsRecording || stepMode)
    {
        if (stepMode)
        {
            if (seqCount < MaxSeqEvents)
                seq[(size_t) seqCount++] = { (float) (stepPos * 0.25), 0.24f, (uint8_t) key, (uint8_t) (vel * 127.0f) };
            ui.seqEvents.store (seqCount);
        }
        else if (seqIsPlaying)
        {
            double pos = std::fmod (beat - seqStartBeat, loopBeats());
            if (pos < 0) pos += loopBeats();
            if (settings.seqQuantize) pos = std::fmod (std::round (pos * 4.0) / 4.0, loopBeats());
            if (seqCount < MaxSeqEvents)
            {
                recStart[key] = seqCount;
                seq[(size_t) seqCount++] = { (float) pos, 0.25f, (uint8_t) key, (uint8_t) (vel * 127.0f) };
                seqSounding[recStart[key]] = 0;
                ui.seqEvents.store (seqCount);
            }
        }
    }
    else if (seqIsPlaying && settings.seqTranspose)
    {
        seqTransposeSemis = key - 60;
        return;
    }

    if (sustained[key]) { sustained[key] = 0; perfOff (key); }
    if (heldCount < 32) held[heldCount++] = { key, vel };
    ui.heldKeys.store (heldCount);
    lastKey = key;
    perfOn (key, vel, key);
}

void Engine::keyOff (int key)
{
    key = std::clamp (key + settings.transpose, 0, 127);
    for (int i = 0; i < heldCount; ++i)
        if (held[i].key == key) { held[i] = held[--heldCount]; break; }
    ui.heldKeys.store (heldCount);

    if (seqIsRecording && recStart[key] >= 0)
    {
        auto& e = seq[(size_t) recStart[key]];
        double len = std::fmod (beat - seqStartBeat, loopBeats()) - e.beat;
        if (len <= 0) len += loopBeats();
        e.len = (float) std::max (0.05, len);
        recStart[key] = -1;
    }
    if (stepMode && heldCount == 0) stepPos = (stepPos + 1) % AnimSteps;
    if (seqIsPlaying && settings.seqTranspose && ! seqIsRecording) return;

    if (sustain || settings.sustainLatch) { sustained[key] = 1; return; }
    perfOff (key);
}

void Engine::sustainPedal (bool down)
{
    sustain = down;
    if (! down && ! settings.sustainLatch)
        for (int k = 0; k < 128; ++k)
            if (sustained[k]) { sustained[k] = 0; perfOff (k); }
}

void Engine::allNotesOff()
{
    for (int k = 0; k < 128; ++k) sustained[k] = 0;
    heldCount = 0;
    arpCount = 0;
    for (auto& v : voices) { v.gate = false; for (auto& e : v.eg) e.gate (false); }
}

void Engine::chordLearn (bool holding)
{
    if (! holding || heldCount == 0) return;
    int notes[32];
    for (int i = 0; i < heldCount; ++i) notes[i] = held[i].key;
    std::sort (notes, notes + heldCount);
    chordSize = std::min (8, heldCount);
    for (int i = 0; i < chordSize; ++i) chordIntervals[i] = notes[i] - notes[0];
    settings.chordOn = chordSize > 1;
}

// ================================================================ performer: chord -> arp -> voices
void Engine::perfOn (int note, float vel, int srcKey)
{
    int notes[8]; int count = 1; notes[0] = note;
    if (settings.chordOn && chordSize > 1)
    {
        count = chordSize;
        for (int i = 0; i < count; ++i) notes[i] = note + chordIntervals[i];
        const int inv = pvA (P_CHORD_INV);
        if (inv > 0)
        {
            const int type = (inv - 1) / 6, amt = (inv - 1) % 6 + 1;
            static uint32_t shuffle = 12345;
            for (int i = 0; i < count; ++i)
            {
                bool up = false; int oct = 12;
                switch (type)
                {
                    case 0: up = i < amt; break;
                    case 1: up = i < amt; oct = 24; break;
                    case 2: up = (i % 2) == 1 && i / 2 < amt; break;
                    case 3: up = (i % 2) == 0 && i / 2 < amt; break;
                    case 4: shuffle = shuffle * 1664525u + 1013904223u; up = (int) ((shuffle >> 16) % (uint32_t) count) == i; break;
                    default: shuffle = shuffle * 1664525u + 1013904223u; up = (int) ((shuffle >> 16) % 6u) < amt && i > 0; break;
                }
                if (up) notes[i] += oct;
            }
        }
    }
    const bool arp = pvA (P_ARP_ON) != 0;
    for (int i = 0; i < count; ++i)
    {
        const int nn = std::clamp (notes[i], 0, 127);
        if (arp)
        {
            if (arpCount == 0) { arpIndex = 0; arpDir = 1; arpOct = 0; arpStepCount = 0; arpNextBeat = -1.0; }
            if (arpCount < 64) arpNotes[arpCount++] = { nn, vel, srcKey };
        }
        else voiceOn (nn, vel, srcKey);
    }
}

void Engine::perfOff (int srcKey)
{
    // arp notes
    for (int i = 0; i < arpCount;)
        if (arpNotes[i].srcKey == srcKey) { std::memmove (arpNotes + i, arpNotes + i + 1, sizeof (ArpNote) * (size_t) (arpCount - i - 1)); --arpCount; }
        else ++i;
    voiceOff (srcKey);
}

void Engine::startVoice (Voice& v, int note, float vel, int srcKey, float detune, float pan, bool legato)
{
    const int glide = pvA (P_GLIDE);
    const bool glideOn = glide < 63 || glide > 64;
    const bool wasActive = v.active && v.gate;
    float lastPitch = v.active ? v.pitch : (float) (lastKey >= 0 ? lastKey : note);
    v.note = note;
    v.key = srcKey;
    v.velocity = vel;
    v.detune = detune;
    v.pan = pan;
    v.targetPitch = (float) note;
    const bool doGlide = glideOn && (glide > 64 || wasActive);
    v.pitch = doGlide ? lastPitch : (float) note;
    v.gate = true;
    v.age = ++ageCounter;

    const float drift = uni (pvA (P_DRIFT));
    const float vint = uni (pvA (P_VINTAGE));
    if (! legato)
    {
        v.driftNote = v.rng.bip() * drift * 0.15f;
        v.vintPitch = v.rng.bip() * vint * 0.12f;
        v.vintCut = v.rng.bip() * vint * 3.0f;
        v.vintTime = v.rng.bip() * vint * 0.04f;
        const bool freeRun = pvA (P_FREE_RUN) != 0;
        if (! freeRun || ! v.active)
        {
            v.osc[0].reset (true, 0.0f);
            v.osc[1].reset (true, 0.0f);
        }
        if (! v.active) { v.filt.reset(); v.dc.reset(); v.sAmp.reset (0.0f); }
        for (auto& e : v.eg) e.gate (true);
        if (pvA (P_LFO2_MODE) != 1) v.lfo2.retrigger();
        if (pvA (P_LFO3_MODE) != 1) v.lfo3.retrigger();
    }
    else
    {
        const bool legatoGlideMode = glide < 64;
        for (auto& e : v.eg) e.gate (true, legatoGlideMode);
    }
    v.active = true;
    lastKey = note;
}

void Engine::voiceOn (int note, float vel, int srcKey)
{
    const int mode = pvA (P_VOICE_MODE);
    const int stack = stackSize();
    const bool monoMode = mode == 0 || (mode >= 2 && mode <= 4);

    // global LFO1 retrigger when it is the first note
    bool anyGate = false;
    for (auto& v : voices) anyGate |= v.gate;
    if (! anyGate && pvA (P_LFO1_MODE) != 1) lfo1.retrigger();

    if (monoMode)
    {
        for (int i = 0; i < stack; ++i)
        {
            Voice& v = voices[i];
            const float det = stack > 1 ? ((float) i / (float) (stack - 1) - 0.5f) * (0.25f + uni (pvA (P_DRIFT)) * 0.35f) : 0.0f;
            const float pan = stack > 1 ? ((float) i / (float) (stack - 1)) * 2.0f - 1.0f : 0.0f;
            const bool legato = v.active && v.gate;
            startVoice (v, note, vel, srcKey, det, pan, legato);
        }
        for (int i = stack; i < MaxVoices; ++i) if (voices[i].active) { voices[i].gate = false; for (auto& e : voices[i].eg) e.gate (false); }
        return;
    }

    // poly / stack: allocate `stack` voices
    for (int s = 0; s < stack; ++s)
    {
        Voice* best = nullptr;
        for (auto& v : voices) if (! v.active) { best = &v; break; }
        if (best == nullptr)
            for (auto& v : voices)
                if (! v.gate && (best == nullptr || v.age < best->age)) best = &v;
        if (best == nullptr)
            for (auto& v : voices)
                if (best == nullptr || v.age < best->age) best = &v;
        const float det = stack > 1 ? ((float) s - (stack - 1) * 0.5f) * 0.04f : 0.0f;
        const float pan = stack > 1 ? ((float) s / (float) (stack - 1)) * 2.0f - 1.0f : kPans[best->id];
        startVoice (*best, note, vel, srcKey, det, pan, false);
        if (stack > 1) { best->osc[0].phase = s * 0.37; best->osc[1].phase = s * 0.61; }
    }
}

void Engine::voiceOff (int srcKey)
{
    const int mode = pvA (P_VOICE_MODE);
    const bool monoMode = mode == 0 || (mode >= 2 && mode <= 4);
    if (monoMode && srcKey < KEY_ARP)
    {
        // return to the most recent key still held (last-note priority)
        bool owns = false;
        for (auto& v : voices) if (v.gate && v.key == srcKey) owns = true;
        if (owns && heldCount > 0 && ! (pvA (P_ARP_ON)))
        {
            const auto& h = held[heldCount - 1];
            const int stack = stackSize();
            for (int i = 0; i < stack; ++i) startVoice (voices[i], h.key, h.vel, h.key, voices[i].detune, voices[i].pan, true);
            return;
        }
    }
    for (auto& v : voices)
        if (v.gate && v.key == srcKey)
        {
            v.gate = false;
            for (auto& e : v.eg) e.gate (false);
        }
}

// ================================================================ arpeggiator
int Engine::arpPick()
{
    if (arpCount == 0) return -1;
    int order[64];
    for (int i = 0; i < arpCount; ++i) order[i] = i;
    const int dir = pvA (P_ARP_DIR);
    if (dir != 6)
        std::sort (order, order + arpCount, [this] (int a, int b) { return arpNotes[a].note < arpNotes[b].note; });
    const int n = arpCount;
    const int octs = pvA (P_ARP_OCT) + 1;
    const int total = n * octs;
    const int s = arpStepCount++;
    auto noteAt = [&] (int idx) { idx = ((idx % total) + total) % total; return arpNotes[order[idx % n]].note + 12 * (idx / n); };
    int note;
    switch (dir)
    {
        case 0: case 6: note = noteAt (s); break;
        case 1: note = noteAt (total - 1 - s); break;
        case 2: case 3: case 4: case 5:
        {
            const bool incl = dir >= 4;
            const int period = std::max (1, incl ? total * 2 : total * 2 - 2);
            int k = s % period;
            int idx = k < total ? k : (incl ? period - 1 - k : period - k);
            if (dir == 3 || dir == 5) idx = total - 1 - idx;
            note = noteAt (idx);
            break;
        }
        case 7: { static uint32_t r = 777; r = r * 1664525u + 1013904223u; note = noteAt ((int) ((r >> 8) % (uint32_t) total)); break; }
        case 8: case 9:
        {
            const int k = s % total;
            int idx = (k % 2 == 0) ? k / 2 : total - 1 - k / 2;
            if (dir == 9) idx = (k % 2 == 0) ? (total - 1) / 2 - k / 2 : (total - 1) / 2 + (k + 1) / 2;
            note = noteAt (idx);
            break;
        }
        case 10: { const int k = s % std::max (1, (total - 1) * 2); note = (k % 2 == 1) ? noteAt (total - 1) : noteAt (k / 2); break; }
        case 11: { const int k = s % std::max (1, (total - 1) * 2); note = (k % 2 == 0) ? noteAt (0) : noteAt (k / 2 + 1); break; }
        case 12: note = noteAt ((s / 2) + (s % 2) * 2); break;
        case 13: note = noteAt (total - 1 - ((s / 2) + (s % 2) * 2)); break;
        default: note = -2; break;   // 14: chord, handled by caller
    }
    return note;
}

void Engine::arpTick (double b0, double b1)
{
    const bool on = pvA (P_ARP_ON) != 0;
    if (! on)
    {
        if (arpWasOn)
        {
            for (int k = KEY_ARP; k < KEY_ARP + 64; ++k) voiceOff (k);
            // hand held keys back to the voices
            for (int i = 0; i < arpCount; ++i) voiceOn (arpNotes[i].note, arpNotes[i].vel, arpNotes[i].srcKey);
            arpWasOn = false;
        }
        ui.arpRunning.store (false);
        return;
    }
    if (! arpWasOn)
    {
        // keys already held become arp notes
        arpWasOn = true;
        for (int i = 0; i < heldCount; ++i)
        {
            voiceOff (held[i].key);
            if (arpCount < 64) arpNotes[arpCount++] = { held[i].key, held[i].vel, held[i].key };
        }
        arpNextBeat = -1.0;
    }
    ui.arpRunning.store (arpCount > 0);

    const double div = arpDivBeats (pvA (P_ARP_DIV));
    const float gate = uni (pvA (P_ARP_GATE));
    const float swing = bi (pvA (P_ARP_SWING)) * 0.45f;

    if (arpOffBeat >= 0.0 && arpOffBeat < b1 && gate < 0.99f)
    {
        for (int k = KEY_ARP; k < KEY_ARP + 64; ++k) voiceOff (k);
        arpOffBeat = -1.0;
    }
    if (arpCount == 0) { arpNextBeat = -1.0; return; }
    if (arpNextBeat < 0.0) arpNextBeat = std::ceil (b0 / div - 1e-9) * div;   // start on the grid
    while (arpNextBeat < b1)
    {
        for (int k = KEY_ARP; k < KEY_ARP + 64; ++k) voiceOff (k);
        const bool odd = ((long long) std::llround (arpNextBeat / div)) & 1;
        const double len = div * (1.0 + (odd ? -swing : swing));
        if (pvA (P_ARP_DIR) == 14)
        {
            for (int i = 0; i < arpCount && i < 8; ++i) voiceOn (arpNotes[i].note, arpNotes[i].vel, KEY_ARP + i);
        }
        else
        {
            const int note = arpPick();
            if (note >= 0) voiceOn (std::clamp (note, 0, 127), arpNotes[0].vel, KEY_ARP);
        }
        arpOffBeat = arpNextBeat + len * std::max (0.05f, gate);
        arpNextBeat += len;
    }
}

// ================================================================ sequencer
void Engine::seqPlay (bool on)
{
    seqIsPlaying = on;
    ui.seqPlaying.store (on);
    seqStartBeat = settings.followHost && hostPlaying ? 0.0 : beat;
    seqTransposeSemis = 0;
    if (! on)
    {
        for (int i = 0; i < MaxSeqEvents; ++i) if (seqSounding[i]) { perfOff (KEY_SEQ + i); seqSounding[i] = 0; }
        seqIsRecording = false;
        ui.seqRecording.store (false);
        ui.seqStep.store (-1);
    }
}

void Engine::seqRecord (bool on)
{
    seqIsRecording = on;
    ui.seqRecording.store (on);
    if (on && ! seqIsPlaying) seqPlay (true);
}

void Engine::seqClear()
{
    for (int i = 0; i < MaxSeqEvents; ++i) if (seqSounding[i]) { perfOff (KEY_SEQ + i); seqSounding[i] = 0; }
    seqCount = 0;
    for (auto& lane : anim) lane.fill (-1);
    for (auto& a : animParam) a = -1;
    ui.seqEvents.store (0);
}

void Engine::seqRest() { if (stepMode) stepPos = (stepPos + 1) % AnimSteps; }

void Engine::animWrite (int param, int value)
{
    if (! (seqIsRecording && seqIsPlaying)) return;
    int lane = -1;
    for (int l = 0; l < 4; ++l) if (animParam[l] == param) lane = l;
    for (int l = 0; l < 4 && lane < 0; ++l) if (animParam[l] < 0) { lane = l; animParam[l] = param; }
    if (lane < 0) return;
    const int step = ui.seqStep.load();
    if (step >= 0) anim[(size_t) lane][(size_t) (step % AnimSteps)] = (int16_t) value;
}

void Engine::seqTick (double b0, double b1)
{
    if (! seqIsPlaying) return;
    const double L = loopBeats();
    double s = std::fmod (b0 - seqStartBeat, L); if (s < 0) s += L;
    double e = s + (b1 - b0);
    ui.seqStep.store ((int) (s / L * AnimSteps));
    auto inRange = [&] (double t) { return (t >= s && t < e) || (e > L && t + L >= s && t + L < e); };
    for (int i = 0; i < seqCount; ++i)
    {
        const auto& ev = seq[(size_t) i];
        if (seqIsRecording && recStart[ev.note] == i) continue;
        double off = ev.beat + ev.len; off = std::fmod (off, L);
        if (seqSounding[i] && inRange (off)) { perfOff (KEY_SEQ + i); seqSounding[i] = 0; }
        if (! settings.seqMuted && inRange (ev.beat) && ! seqSounding[i])
        {
            perfOn (std::clamp ((int) ev.note + seqTransposeSemis, 0, 127), ev.vel / 127.0f, KEY_SEQ + i);
            seqSounding[i] = 1;
        }
    }
}

// ================================================================ modulation
void Engine::computeGlobalMods (float* gm)
{
    std::fill (gm, gm + NumDests, 0.0f);
    // the most recently started voice stands in for per-voice sources
    const Voice* lv = &voices[0];
    for (auto& v : voices) if (v.age > lv->age) lv = &v;
    float src[NumSources];
    src[S_LFO1] = lfo1v;
    src[S_LFO2] = lv->lfo2v;
    src[S_LFO3] = lv->lfo3v;
    src[S_MEG] = lv->eg[2].level * keyAmount (pvA (P_MEG_AMT));
    src[S_NOTE] = ((float) lv->note - 60.0f) / 60.0f * uni (pvA (P_DEP_NOTE));
    src[S_VELO] = lv->velocity * uni (pvA (P_DEP_VELO));
    src[S_EXPR] = expr * uni (pvA (P_DEP_EXPR));
    src[S_AFTT] = aftt * uni (pvA (P_DEP_AFTT));
    src[S_XP] = std::max (0.0f, joyX) * uni (pvA (P_DEP_XP));
    src[S_XM] = std::max (0.0f, -joyX) * uni (pvA (P_DEP_XM));
    const float yy = std::max (joyYp, std::max (0.0f, joyY));
    src[S_YP] = yy * uni (pvA (P_DEP_YP));
    src[S_YM] = std::max (0.0f, -joyY) * uni (pvA (P_DEP_YM));
    for (int s = 0; s < 8; ++s)
    {
        const int so = pvA (P_S1_SRC + s * 3), d = pvA (P_S1_DST + s * 3);
        if (so >= NumSources || ! isDest (d)) continue;
        gm[d] += src[so] * depthCurve (pvA (P_S1_DEP + s * 3));
    }
}

void Engine::computeVoiceMods (Voice& v)
{
    std::fill (v.mod, v.mod + NumDests, 0.0f);
    float src[NumSources];
    src[S_LFO1] = lfo1v;
    src[S_LFO2] = v.lfo2v;
    src[S_LFO3] = v.lfo3v;
    src[S_MEG] = v.eg[2].level;   // scaled by MEG Amount below
    src[S_NOTE] = ((float) v.note - 60.0f) / 60.0f * uni (pvA (P_DEP_NOTE));
    src[S_VELO] = v.velocity * uni (pvA (P_DEP_VELO));
    src[S_EXPR] = expr * uni (pvA (P_DEP_EXPR));
    src[S_AFTT] = aftt * uni (pvA (P_DEP_AFTT));
    src[S_XP] = std::max (0.0f, joyX) * uni (pvA (P_DEP_XP));
    src[S_XM] = std::max (0.0f, -joyX) * uni (pvA (P_DEP_XM));
    const float yy = std::max (joyYp, std::max (0.0f, joyY));
    src[S_YP] = yy * uni (pvA (P_DEP_YP));
    src[S_YM] = std::max (0.0f, -joyY) * uni (pvA (P_DEP_YM));

    // MEG Amount (and its own modulation) scales the MEG source
    float megAmt = keyAmount (pvA (P_MEG_AMT));
    for (int s = 0; s < 8; ++s)
        if (pvA (P_S1_DST + s * 3) == D_MEG_AMT && pvA (P_S1_SRC + s * 3) < NumSources && pvA (P_S1_SRC + s * 3) != S_MEG)
            megAmt += src[pvA (P_S1_SRC + s * 3)] * depthCurve (pvA (P_S1_DEP + s * 3));
    src[S_MEG] *= clampf (megAmt, -1.0f, 1.0f);

    for (int s = 0; s < 8; ++s)
    {
        const int so = pvA (P_S1_SRC + s * 3), d = pvA (P_S1_DST + s * 3);
        if (so >= NumSources || ! isDest (d)) continue;
        v.mod[d] += src[so] * depthCurve (pvA (P_S1_DEP + s * 3));
    }
}

// ================================================================ render
void Engine::renderVoice (Voice& v, float* L, float* R, int n, const float* gm)
{
    const float* m = v.mod;
    const float inv2 = (float) (1.0 / fs2);
    const float tickSec = (float) n * inv2;

    // ---- per-voice LFOs (control rate)
    auto lfoCycles = [&] (int rateP, int syncP, float rateMod)
    {
        const float r = clamp01 (uni (pvA (rateP)) + rateMod);
        const float hz = pvA (syncP) ? (float) (bpm() / 60.0) / lfoSyncBeats (r) : lfoHz (r);
        return hz * tickSec;
    };
    v.lfo2v = v.lfo2.tick (lfoCycles (P_LFO2_RATE, P_LFO2_SYNC, m[D_LFO2_RATE]),
                           (float) pvA (P_LFO2_SHAPE) + m[D_LFO2_SHAPE] * 14.0f,
                           bi (pvA (P_LFO2_TRANS)) + m[D_LFO2_TRANS] * 2.0f, pvA (P_LFO2_MODE));
    v.lfo2v = lfoUni (v.lfo2v) * lfoDepth (pvA (P_LFO2_DEPTH), m[D_LFO2_DEPTH]);
    v.lfo3v = v.lfo3.tick (lfoCycles (P_LFO3_RATE, P_LFO3_SYNC, m[D_LFO3_RATE]),
                           (float) pvA (P_LFO3_SHAPE) + m[D_LFO3_SHAPE] * 14.0f,
                           bi (pvA (P_LFO3_TRANS)) + m[D_LFO3_TRANS] * 2.0f, pvA (P_LFO3_MODE));
    v.lfo3v = lfoUni (v.lfo3v) * lfoDepth (pvA (P_LFO3_DEPTH), m[D_LFO3_DEPTH]);

    // ---- drift wander
    const float drift = uni (pvA (P_DRIFT));
    if (v.rng.unit() < 0.02f) v.driftTarget = v.rng.bip() * drift * 0.12f;
    v.driftWalk += (v.driftTarget - v.driftWalk) * 0.01f;

    // ---- static parameter reads
    const int core1 = pvA (P_CORE1), core2 = pvA (P_CORE2);
    v.osc[0].core = core1; v.osc[1].core = core2;
    v.filt.type = pvA (P_FILTER_TYPE);
    const int xcore = pvA (P_XCORE);
    const float octave = (float) (pvA (P_OCTAVE) - 3) * 12.0f;
    const float bendSemis = (float) pvA (P_BEND) * 24.0f / 127.0f * clampf (bend + joyX, -1.0f, 1.0f);
    const float globPitch = (m[D_PITCH] + gm[D_PITCH] * 0.0f) * 24.0f;
    const float t1 = (float) kTuneSemis[pvA (P_OSC1_TUNE)] + bi (pvA (P_OSC1_FINE)) + m[D_PITCH1] * 24.0f;
    const float t2 = (float) kTuneSemis[pvA (P_OSC2_TUNE)] + bi (pvA (P_OSC2_FINE)) + m[D_PITCH2] * 24.0f;
    const float c1 = clamp01 (uni (pvA (P_CONTOUR1)) + m[D_CONTOUR1]);
    const float c2b = clamp01 (uni (pvA (P_CONTOUR2)) + m[D_CONTOUR2]);
    const float pb1 = clamp01 (uni (pvA (P_PARAMB1)) + m[D_PARAMB1]);
    const float pb2 = clamp01 (uni (pvA (P_PARAMB2)) + m[D_PARAMB2]);
    const float lv1 = clamp01 (uni (pvA (P_LEVEL1)) + m[D_LEVEL1]);
    const float lv2 = clamp01 (uni (pvA (P_LEVEL2)) + m[D_LEVEL2]);
    const float xm = clamp01 (uni (pvA (P_XMOD)) + m[D_XMOD]);
    const float cutN = uni (pvA (P_CUTOFF)) + m[D_CUTOFF];
    const float reso = clamp01 (uni (pvA (P_RESO)) + m[D_RESO]);
    const float warp = clamp01 (uni (pvA (P_WARP)) + m[D_WARP]);
    const float fegAmt = clampf (keyAmount (pvA (P_FEG_AMT)) * (63.0f / 63.75f) + m[D_FEG_AMT], -1.0f, 1.0f);
    const float aegAmt = clamp01 (uni (pvA (P_AEG_AMT)) + m[D_AEG_AMT]);
    const float kt = keyAmount (pvA (P_NOTE_CUTOFF));
    const bool bipolarScale = pvA (P_CUT_SCALING) == 1;
    const bool legacyScale = pvA (P_CUT_SCALING) == 2;
    const float aftCut = (2.0f * uni (pvA (P_AFT_CUTOFF)) - 1.0f) * aftt;
    const float veloAeg = uni (pvA (P_VELO_AEG));
    const float velGain = 1.0f - veloAeg + veloAeg * v.velocity;
    const float ampGain = aegAmt * aegAmt * velGain / std::sqrt ((float) stackSize());
    const float vt = 1.0f + v.vintTime;

    const int ft = pvA (P_FEG_TYPE), at = pvA (P_AEG_TYPE), mt = pvA (P_MEG_TYPE);
    const float fa = (uni (pvA (P_FEG_A)) + m[D_FEG_A]) * vt, fd = (uni (pvA (P_FEG_D)) + m[D_FEG_D]) * vt;
    const float fs_ = clamp01 (uni (pvA (P_FEG_S)) + m[D_FEG_S]), fr = (uni (pvA (P_FEG_R)) + m[D_FEG_R]) * vt;
    const float aa = (uni (pvA (P_AEG_A)) + m[D_AEG_A]) * vt, ad = (uni (pvA (P_AEG_D)) + m[D_AEG_D]) * vt;
    const float as = clamp01 (uni (pvA (P_AEG_S)) + m[D_AEG_S]), ar = (uni (pvA (P_AEG_R)) + m[D_AEG_R]) * vt;
    const float ma = uni (pvA (P_MEG_A)) + m[D_MEG_A], md = uni (pvA (P_MEG_D)) + m[D_MEG_D];
    const float ms = clamp01 (uni (pvA (P_MEG_S)) + m[D_MEG_S]), mr = uni (pvA (P_MEG_R)) + m[D_MEG_R];

    // glide
    const int gl = pvA (P_GLIDE);
    const float glideAmt = clamp01 ((gl >= 63 && gl <= 64 ? 0.0f : (float) std::abs (gl - 64) / 63.0f) + m[D_GLIDE]);
    const float glideSec = glideAmt * glideAmt * 3.0f;
    const float glideCoef = glideSec < 0.0005f ? 1.0f
                          : 1.0f - std::exp (-inv2 / glideSec);

    const float baseOffset = octave + bendSemis + globPitch + v.detune + v.driftNote + v.driftWalk + v.vintPitch;
    float g1 = levelGain (lv1), g2 = levelGain (lv2);
    if (pvA (P_MIX_MODE))
    {
        // Cobalt8 crossfade: o1 + m (o2 - o1), m = Mix / 127 (126 and up = 1)
        const int mx = pvA (P_OSC_MIX);
        const float mixv = clamp01 ((mx >= 126 ? 1.0f : (float) mx / 127.0f) + m[D_MIX]);
        g1 *= 1.0f - mixv; g2 *= mixv;
    }
    const float panL = std::sqrt (0.5f * (1.0f - v.pan * uni (pvA (P_WIDTH))));
    const float panR = std::sqrt (0.5f * (1.0f + v.pan * uni (pvA (P_WIDTH))));

    for (int i = 0; i < n; ++i)
    {
        v.pitch += (v.targetPitch - v.pitch) * glideCoef;
        const float root = v.pitch + baseOffset;
        const float dt1 = noteHz (root + t1) * inv2;
        const float dt2 = noteHz (root + t2) * inv2;
        const float rootDt = noteHz (root) * inv2;

        const float cc1 = v.sCont1.process (c1);
        float cc2 = v.sCont2.process (c2b);
        const float xx = v.sXmod.process (xm);
        if (xcore == 5)
        {
            v.xc.sub += rootDt; v.xc.sub -= std::floor (v.xc.sub);
            cc2 = clamp01 (cc2 + sineFast (v.xc.sub) * xx);
        }
        const float o1 = v.osc[0].process (dt1, cc1, pb1);
        const float o2 = v.osc[1].process (dt2, cc2, pb2);
        const float mix = v.xc.combine (xcore, o1, o2, xx, g1, g2, rootDt);

        const float feg = v.eg[0].process (ft, fa, fd, fs_, fr, inv2);
        const float aeg = v.eg[1].process (at, aa, ad, as, ar, inv2);
        v.eg[2].process (mt, ma, md, ms, mr, inv2);

        float hz;
        if (legacyScale)
        {
            // Cobalt8 "Legacy" law: 20 kHz * y^3, key tracking added to the coefficient (~ k * note frequency)
            const float y = clamp01 (cutN + feg * fegAmt + aftCut);
            hz = 20000.0f * y * y * y * std::exp2 (v.vintCut * (1.0f / 12.0f)) + kt * noteHz (v.pitch + octave);
        }
        else
        {
            float semi = clampf (cutN + feg * fegAmt + aftCut, -0.5f, 1.5f) * 135.504f + v.vintCut;
            semi += kt * (v.pitch + octave - (bipolarScale ? 67.181f : 0.0f));
            hz = 8.1758f * std::exp2 (std::min (semi, 140.0f) * (1.0f / 12.0f));
        }
        float y = v.filt.process (mix, v.sCut.process (hz), v.sReso.process (reso), v.sWarp.process (warp));
        y = v.dc.process (y);
        const float amp = v.sAmp.process (aeg * ampGain);
        y *= amp;
        L[i] += y * panL;
        R[i] += y * panR;
    }
    if (! v.eg[1].active() && v.sAmp.y < 1e-5f) v.active = false;
    if (! std::isfinite (v.filt.lastY4)) v.filt.reset();
}

void Engine::process (float* outL, float* outR, int n)
{
    const double bps = bpm() / 60.0;
    if (settings.followHost && hostPlaying) beat = hostPpq;
    float gm[NumDests];
    int done = 0;
    float peak = 0.0f;
    while (done < n)
    {
        const int ns = std::min (SubBlock, n - done);
        const double b0 = beat, b1 = beat + ns * bps / hostFs;
        seqTick (b0, b1);
        arpTick (b0, b1);
        beat = b1;
        lastBeat = b1;

        // global LFO1
        computeGlobalMods (gm);
        {
            const float r = clamp01 (uni (pvA (P_LFO1_RATE)) + gm[D_LFO1_RATE]);
            const float hz = pvA (P_LFO1_SYNC) ? (float) bps / lfoSyncBeats (r) : lfoHz (r);
            const float depth = lfoDepth (pvA (P_LFO1_DEPTH), gm[D_LFO1_DEPTH]
                                          + std::max (joyYp, std::max (0.0f, joyY)) * uni (pvA (P_YP_LFO1)));
            lfo1v = lfoUni (lfo1.tick (hz * (float) ns / (float) hostFs, (float) pvA (P_LFO1_SHAPE) + gm[D_LFO1_SHAPE] * 14.0f,
                                       bi (pvA (P_LFO1_TRANS)) + gm[D_LFO1_TRANS] * 2.0f, pvA (P_LFO1_MODE))) * depth;
        }

        // voices at 2x
        const int n2 = ns * 2;
        float* oL = os.data();
        float* oR = os.data() + SubBlock * 2;
        std::fill (oL, oL + n2, 0.0f);
        std::fill (oR, oR + n2, 0.0f);
        int act = 0;
        for (auto& v : voices)
        {
            if (! v.active) continue;
            ++act;
            computeVoiceMods (v);
            renderVoice (v, oL, oR, n2, gm);
        }
        ui.activeVoices.store (act);

        const float gain = 0.26f * (0.5f + (float) pvA (P_PATCH_GAIN) / 200.0f);   // 100 = unity; the hardware law is not documented
        for (int i = 0; i < ns; ++i)
        {
            bufL[(size_t) (done + i)] = hbL.process (oL[2 * i], oL[2 * i + 1]) * gain;
            bufR[(size_t) (done + i)] = hbR.process (oR[2 * i], oR[2 * i + 1]) * gain;
        }
        done += ns;
    }

    // ---- FX (block rate parameters)
    computeGlobalMods (gm);
    // FX Level (+0x37): dry/wet between the FX chain's output and the pre-FX signal; FX Amount modulates it
    const float fxLevel = clamp01 (uni (pvA (P_OUT_LEVEL)) + gm[D_FX_AMOUNT]);
    std::copy (bufL.begin(), bufL.begin() + n, dryL.begin());
    std::copy (bufR.begin(), bufR.begin() + n, dryR.begin());
    const float amount = 1.0f;
    int skipNext = 0;
    for (int s = 0; s < 3; ++s)
    {
        const int base = P_FX1_TYPE + s * 7;
        int type = pvA (base);
        if (skipNext) { skipNext = 0; type = 0; }
        else if (type == 15 || type >= 23) skipNext = 1;    // "+" effects use two slots
        float p[6];
        for (int k = 0; k < 6; ++k) p[k] = clamp01 (uni (pvA (base + 1 + k)) + gm[D_FX1_A + s * 6 + k]);
        fx[s].process (type, p, amount, pvA (P_FX_MODE), pvA (P_FX_SYNC) != 0, (float) bpm(), bufL.data(), bufR.data(), n);
    }

    for (int i = 0; i < n; ++i)
    {
        bufL[(size_t) i] = dryL[(size_t) i] + (bufL[(size_t) i] - dryL[(size_t) i]) * fxLevel;
        bufR[(size_t) i] = dryR[(size_t) i] + (bufR[(size_t) i] - dryR[(size_t) i]) * fxLevel;
    }

    const float vol = uni (pv[P_VOLUME]);
    const float vg = vol * vol;
    for (int i = 0; i < n; ++i)
    {
        float l = bufL[(size_t) i] * vg, r = bufR[(size_t) i] * vg;
        if (! std::isfinite (l) || ! std::isfinite (r)) { l = r = 0.0f; for (auto& f : fx) f.reset(); }
        l = clampf (l, -1.5f, 1.5f); r = clampf (r, -1.5f, 1.5f);
        outL[i] = l; outR[i] = r;
        peak = std::max (peak, std::max (std::abs (l), std::abs (r)));
    }
    ui.outPeak.store (peak);
    ui.lfo[0].store (lfo1v);
    const Voice* lv = &voices[0];
    for (auto& v : voices) if (v.age > lv->age) lv = &v;
    ui.lfo[1].store (lv->lfo2v);
    ui.lfo[2].store (lv->lfo3v);
    for (int e = 0; e < 3; ++e) ui.egLevel[e].store (lv->eg[e].level);
}
} // namespace co2
