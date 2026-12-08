# CO2 — by byte

An 8-voice experimental digital synthesizer (Windows VST3) modelled on the Modal Carbon8: the same voice architecture, parameter set and 128-byte patch format, so Carbon8 `.syx` patches load directly. It uses the same faceplate, knobs and buttons as **dfam**. Personal project.

## Getting the plugin

Every push to `main` builds the plugin on GitHub Actions:

1. Open the **Actions** tab, then the latest **Build Windows VST3** run.
2. Download the `CO2-vst3-windows` artifact and unzip it.
3. Copy the `CO2.vst3` folder to `C:\Program Files\Common Files\VST3\`.
4. Rescan plugins in your DAW. It appears as **CO2** by **byte** (instrument).

### Building locally

Windows: Visual Studio 2022+ (Desktop C++) and CMake 3.22+.

```
cmake -B build -A x64
cmake --build build --config Release
```

JUCE 8.0.10 is fetched automatically (`-DCO2_JUCE_PATH=...` uses a local checkout). `-DCO2_STANDALONE=ON` also builds a standalone app; `-DCO2_TESTS=ON` builds `render_test`, which renders `.syx` patches to WAV without JUCE (`render_test out_dir presets/Tektwing.syx`).

## Patches

- **Carbon8 SysEx patches** (`F0 00 21 07 1D 02 <bank> <slot> <128 bytes> F7`, 137 bytes) load and save **byte for byte**: every parameter is one byte (or bit field) of the hardware's patch record.
- The **Preset Manager** (bottom right) shows 5 banks x 100 slots, filled automatically from `Documents\byte\CO2\Patches\Bank 0` … `Bank 4` (any folder whose name ends in the bank number). Every `.syx` in a bank folder appears, whatever its name:
  - Files that start with a number (`012 Name.syx`, `012-Name_XYZ.syx`) go to that slot.
  - Bank dumps (many patches in one file) keep their own slot numbers.
  - Everything else fills the free slots in name order. Loose files in `Patches` itself go to Bank 0.
  - Copy patches in while the plugin is open and they appear within a couple of seconds.
- Click a slot to load it; hover to see its file; right-click to save the current patch there, delete it (to the recycle bin) or show its file. **IMPORT** takes single patches or whole bank dumps (every patch dump in the file goes to the selected bank, at its own slot number). **EXPORT** writes the current patch as a `.syx` that a Carbon8 (or MODALapp) accepts.
- **Cobalt8 patches** (model byte `0x19`) load too. They are converted on the way in, following the published Cobalt-to-Carbon mapping:
  - Each oscillator algorithm becomes one of the 40 Cobalt cores (oscillator types 56–95). Contour = Param A, and PATCH + CONTOUR = Param B.
  - Mix stays a real crossfade (Osc Mix Mode = Mix, with an Osc Mix mod destination), so modulating Mix moves both oscillators as on the hardware. These patches save back out as Cobalt8 .syx.
  - The Cobalt filters Reso LP, Balanced LP, Balanced HP and Balanced Phase become types 34–37.
  - Cutoff Scaling "Legacy" keeps the Cobalt cutoff law (20 kHz·y³ plus key tracking).
  - LFO shapes, LFO modes and mod destinations are renumbered; Param B is available as a mod destination.
- Patch dumps sent to the plugin over MIDI SysEx are loaded too.
- Two factory patches (Tektwing, Sea Of Sand) are in Bank 0. The DAW project stores the whole state (patch, sequence, chord, quick recall slots, settings).
- **INIT** loads the init patch, **RAND** a random musical patch.

## Sound engine

- **8 voices**, each: two oscillator **Cores** → **XCore** cross-mod stage → filter → VCA. The voice path runs at 2x the host rate and is decimated with a 63-tap half-band FIR.
- **56 Cores** in the Carbon8's families, each with one **Contour** control: Hard Sync (Saw/Sqr/Tri/Rand), Wave Folding (4), PWM, Window Sync (4), Pinch WT (4), Squash (4), Scrunch (4), Alt Sync (4), Derez (4), Phase Mod (4), Reverse (4), Shaper (4), Lo-fi Fold (2), Clocked Noise, Resonant Noise, Resonance (Sine/Saw/Sqr), Dual Inverter (4). Tables are band-limited per octave.
- **Level** per oscillator uses the Carbon8's own gain curve.
- **XCore** (6 modes, set with **XMod**): RM, Min Mod, Mod LP, Shaper, Single RM (hidden sub-octave sine) and Single Contour (hidden sine drives Osc 2's Contour). The formulas follow the published analysis of the Carbon8 firmware.
- **Tune** uses the hardware's Tune → semitone table. **Fine** is ±100 cents. Also **Drift**, **Free Run**, **Vintage** (per-voice pitch / cutoff / time offsets) and **Voice Width**.
- **34 filters** with **Warp**:
  - SVF LP/BP/HP and SVF LP/Notch/HP: Warp morphs between the outputs.
  - Six Dual types: two SVFs, Warp spreads them up to ±2 octaves.
  - 25 "L" modes: a 4-pole zero-delay ladder with saturating feedback and per-mode pole mixing. Warp is input drive.
  - Adjustable Phaser.
  - Cutoff spans the hardware's 135.5-semitone range. **Cutoff Scaling** is Relative or Bipolar.
- **3 envelopes** (FILT-EG, AMP-EG, MOD-EG), each with 8 types (Expo, Snappy, Soft, Linear and the Long versions).
- **3 LFOs**:
  - LFO1 is global; LFO2 and LFO3 are per voice.
  - 15 shapes with **Transform**, modes Retrigger / Free / Single, free or tempo-synced.
  - The rate law is 0.0001 + 18·(Rate/127)³ Hz.
- **Mod matrix**: 8 slots (12 sources → 58 destinations, bipolar depth), plus the 4 fixed routings (Note→Cutoff, Y+→LFO1 Depth, AftT→Cutoff, Velo→AEG Depth) and per-source depths.
- **Voice modes**: Mono, Poly, Unison 2/4/8, Stack 2/4. **Glide**: right of centre glides on every note, left of centre only on legato notes.
- **FX**: 3 slots in series, 26 types: Chorus, Chorus V2, Phaser, Phaser V2, Flanger ±, Unisoniser, Tremolo, LoFi Redux, Rotary, Stereo / Ping-Pong / X-Over Delay, Reverb, Reverb V2+, EQ, Compressor, Utility, Drive-M ×4, Drive-S+ ×4.
  - "+" types use two slots.
  - Delay Mode is Colour / Clean / Long. FX clock sync locks delay times to the tempo.
  - FX Amount is a mod destination.
- **Arpeggiator**: 15 directions, 1–4 octaves, 16 divisions, Swing, Gate and latch.
- **Chord** memory with the 6 Chord Invert families.
- **Sequencer**:
  - Real-time recording (up to 512 notes, 1–16 bars, quantise) and step entry.
  - Keys can transpose the sequence. Mute.
  - 4 animation lanes record knob moves made while recording.
  - Follows the DAW's tempo and position, or runs on its own tempo.

## The panel

**Legend colours:**
- White legend: the plain function.
- **Blue**: hold **SHIFT** (click to latch).
- **Brown** above a knob: **PATCH** layer (click to latch).

**Knobs:** drag, or use the mouse wheel. Shift-drag adjusts finely. Double-click resets the knob. The OLED shows the parameter you touch, with the oscillator wave, the envelope or the LFO shape. The ring of dots shows the value.

| Section | Plain | SHIFT | PATCH |
|---|---|---|---|
| Volume / FX Level | Volume, FX Level (dry/wet of the FX chain, patch byte +0x37) | | Patch Gain |
| LFO (LFO1 / LFO2/3 select; press LFO2/3 again for LFO3) | Rate, Depth, Shape, Transform | Rate → Sync | Shape → Mode |
| Oscillators | Contour, Tune, Level ×2, XMod | Core, Fine, Glide, XCore, Drift | Vintage, Free Run, Width |
| Screen | PAGE/PARAM scrolls every parameter page; PRESET/EDIT edits it (or steps presets) | | |
| Filter | Cutoff, Reso, Warp | | Type, Cutoff Scaling |
| Envelopes (FILT/AMP/MOD-EG select) | A, D, S, R, Depth | Depth → Type | |
| FX (FX1/2/3 select) | A, B, C, Type | D, E, F, Delay Mode | FX Sync |
| Arp / Seq | Division, Swing, Tempo | Mode, Length | Octave, Gate, Chord Invert |

**Buttons:**
- **Modulation**: click a source (VELO, AFTT, NOTE, EXPR, X+, X−, Y+, Y−; it blinks), then turn any knob to route that source to the knob's parameter and set the depth. Click the source again when done.
- **MODSLOT** steps through the 8 slots, and the DEPTH knob edits the current one. SHIFT + MODSLOT clears the slot.
- The **mod matrix strip** below the panel edits every slot directly: click the destination (top) or the source (bottom).
- **Keyboard / voice**:
  - OCT −/+.
  - TRANSPOSE: press it, then play a key (C3 = 0); press again to reset.
  - CHORD: hold keys and press it to learn a chord, or press it to toggle the chord on and off.
  - SUSTAIN latches notes.
  - MONO, POLY, UNISON (2/4/8) and STACK (2/4) set the voice mode.
- **Sequencer**:
  - RECORD records, PLAY plays, MUTE mutes, REST adds a rest in step entry.
  - PATCH + RECORD toggles step entry. SHIFT + RECORD clears the sequence.
  - SHIFT + MUTE toggles key transpose.
- **ANIM 1–4**: SHIFT + ANIM stores the current patch in a Quick Recall slot, PATCH + ANIM recalls it.
- **PATCH/SEQ** switches the home screen. **EDIT** opens the menu.
- **SAVE** saves to a bank and slot; SHIFT + SAVE saves to any `.syx` file.

**Joystick:** X is pitch bend (range = Pitch Bend parameter) and drives the X+ / X− sources. Y drives Y+ / Y−. The mod wheel also drives Y+. XY LOCK holds the stick where you leave it.

## MIDI

- Notes, velocity, channel and poly aftertouch, pitch bend, CC1 (Y+), CC11 (Expression), CC64 (Sustain), CC116–118 (joystick X+, X−, Y−).
- Every parameter on the Carbon8's CC chart responds on the same CC, so a Carbon8 or a Modal controller template can drive the plugin.
- The MIDI channel is set on the GLOBAL menu page (Omni by default).

## Accuracy notes

- What comes from the hardware:
  - The patch layout, parameter ranges, Tune table, Level curve, LFO rate law, filter structures and XCore formulas come from published reverse-engineering notes on the Carbon8 firmware.
- What is reconstructed by ear and from the manual's descriptions, not copied from the firmware:
  - The Core waveforms; the wavetables WT1–4 are original.
  - The L-mode pole-mix rows and Dual mix rows.
  - Envelope time curves and FX algorithms.
- Expect the same character and behaviour, not sample-identical output.
- **Panel layout:** `Source/ui/Layout.h` holds every control position, grouped as on the Carbon8 (performance, LFO, oscillators, screen, filter, envelopes, FX; then keyboard/voice, modulation, arp/seq, sequencer, modifiers). The positions were reconstructed without a top-down photo of the hardware; tracing one means editing that file only.

## Code layout

- `Source/engine/`: the DSP, voice, arp/sequencer and FX engine in plain C++17 with no JUCE dependency.
  - `Params.*`: patch map and names.
  - `Osc.*`: Cores and XCore.
  - `Filter.*`, `Mod.h` (LFOs and envelopes), `Fx.*`, `Engine.*`.
- `Source/ui/`: faceplate, knobs, buttons, joystick and keyboard. `Layout.h` holds every position.
- `Source/PluginProcessor.*`, `Source/PluginEditor.*`: JUCE VST3 wrapper, OLED and menus, mod-matrix strip, preset manager.
- `tools/render_test.cpp`: engine smoke test.
