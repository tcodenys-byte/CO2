// CO2 — by byte
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "FactoryPatches.h"

using namespace co2;

juce::AudioProcessorValueTreeState::ParameterLayout Co2Processor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int p = 0; p < NumParams; ++p)
    {
        const auto& d = kParams[p];
        layout.add (std::make_unique<juce::AudioParameterInt> (
            juce::ParameterID { d.id, 1 }, d.name, 0, d.max, d.def,
            juce::AudioParameterIntAttributes().withStringFromValueFunction ([p] (int v, int)
            {
                char buf[64];
                formatParam (p, v, buf, 64);
                return juce::String (buf);
            })));
    }
    return layout;
}

Co2Processor::Co2Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (int p = 0; p < NumParams; ++p)
        paramPtr[(size_t) p] = apvts.getRawParameterValue (kParams[p].id);
    uiSettings = engine.settings;
    ensureFactoryPatches();
    rescanPatches();
}

bool Co2Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& o = layouts.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono();
}

void Co2Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const juce::SpinLock::ScopedLockType sl (engineLock);
    engine.prepare (sampleRate, samplesPerBlock);
    tmpL.assign ((size_t) samplesPerBlock + 16, 0.0f);
    tmpR.assign ((size_t) samplesPerBlock + 16, 0.0f);
}

void Co2Processor::pushCommand (int type, int value)
{
    const auto scope = cmdFifo.write (1);
    if (scope.blockSize1 > 0) { cmdType[(size_t) scope.startIndex1] = type; cmdValue[(size_t) scope.startIndex1] = value; }
    else if (scope.blockSize2 > 0) { cmdType[(size_t) scope.startIndex2] = type; cmdValue[(size_t) scope.startIndex2] = value; }
}

void Co2Processor::changeSetting (int id, int v)
{
    auto& s = uiSettings;
    switch (id)
    {
        case Set_MidiChannel: s.midiChannel = v; break;
        case Set_Velocity: s.velocityOn = v != 0; break;
        case Set_Latch: s.sustainLatch = v != 0; break;
        case Set_Transpose: s.transpose = v; break;
        case Set_Tempo: s.tempo = (float) v; break;
        case Set_FollowHost: s.followHost = v != 0; break;
        case Set_XYLock: s.xyLock = v != 0; break;
        case Set_SeqLength: s.seqLengthBars = v; break;
        case Set_SeqQuantize: s.seqQuantize = v != 0; break;
        case Set_SeqTranspose: s.seqTranspose = v != 0; break;
        case Set_SeqMute: s.seqMuted = v != 0; break;
        default: break;
    }
    pushCommand (Cmd_Setting, (id << 16) | (v & 0xFFFF));
}

void Co2Processor::setValue (int p, int v)
{
    if (auto* prm = param (p))
    {
        v = juce::jlimit (0, kParams[p].max, v);
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) v));
        prm->endChangeGesture();
    }
}

// ================================================================ audio
void Co2Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0) return;
    if ((int) tmpL.size() < n) { buffer.clear(); return; }

    const juce::SpinLock::ScopedLockType sl (engineLock);
    for (int p = 0; p < NumParams; ++p) engine.pv[(size_t) p] = juce::roundToInt (paramPtr[(size_t) p]->load());

    // UI commands
    {
        const auto scope = cmdFifo.read (cmdFifo.getNumReady());
        auto run = [this] (int start, int size)
        {
            for (int i = start; i < start + size; ++i)
            {
                const int t = cmdType[(size_t) i], v = cmdValue[(size_t) i];
                switch (t)
                {
                    case Cmd_KeyOn:      engine.keyOn (v & 0x7F, (float) ((v >> 8) & 0x7F) / 127.0f); break;
                    case Cmd_KeyOff:     engine.keyOff (v & 0x7F); break;
                    case Cmd_Joystick:   engine.joystick ((float) ((v >> 16) - 1000) / 1000.0f, (float) ((v & 0xFFFF) - 1000) / 1000.0f); break;
                    case Cmd_SeqPlay:    engine.seqPlay (v != 0); break;
                    case Cmd_SeqRecord:  engine.seqRecord (v != 0); break;
                    case Cmd_SeqClear:   engine.seqClear(); break;
                    case Cmd_SeqRest:    engine.seqRest(); break;
                    case Cmd_SeqStep:    engine.seqStepMode (v != 0); break;
                    case Cmd_ChordLearn: engine.chordLearn (true); break;
                    case Cmd_ChordOff:   engine.settings.chordOn = v != 0 && engine.chordSize > 1; break;
                    case Cmd_AllOff:     engine.allNotesOff(); break;
                    case Cmd_Anim:       engine.animWrite (v >> 8, v & 0xFF); break;
                    case Cmd_Sustain:    engine.sustainPedal (v != 0); break;
                    case Cmd_Setting:
                    {
                        const int id = v >> 16; const int sv = (int) (int16_t) (v & 0xFFFF);
                        auto& s = engine.settings;
                        switch (id)
                        {
                            case Set_MidiChannel: s.midiChannel = sv; break;
                            case Set_Velocity: s.velocityOn = sv != 0; break;
                            case Set_Latch: s.sustainLatch = sv != 0; if (! sv) engine.sustainPedal (false); break;
                            case Set_Transpose: engine.allNotesOff(); s.transpose = sv; break;
                            case Set_Tempo: s.tempo = (float) sv; break;
                            case Set_FollowHost: s.followHost = sv != 0; break;
                            case Set_XYLock: s.xyLock = sv != 0; break;
                            case Set_SeqLength: s.seqLengthBars = juce::jlimit (1, 16, sv); break;
                            case Set_SeqQuantize: s.seqQuantize = sv != 0; break;
                            case Set_SeqTranspose: s.seqTranspose = sv != 0; break;
                            case Set_SeqMute: s.seqMuted = sv != 0; break;
                            default: break;
                        }
                        break;
                    }
                    default: break;
                }
            }
        };
        run (scope.startIndex1, scope.blockSize1);
        run (scope.startIndex2, scope.blockSize2);
    }

    // host transport
    bool playing = false; double ppq = 0.0, bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            playing = pos->getIsPlaying();
            if (auto p = pos->getPpqPosition()) ppq = *p;
            if (auto b = pos->getBpm()) bpm = *b;
        }
    engine.setHost (playing, bpm, ppq);

    // MIDI, split at each event
    int pos = 0;
    bool ccQueued = false;
    auto render = [&] (int upTo)
    {
        if (upTo > pos) { engine.process (tmpL.data() + pos, tmpR.data() + pos, upTo - pos); pos = upTo; }
    };
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int ch = engine.settings.midiChannel;
        if (m.isSysEx())
        {
            const auto* d = m.getSysExData();
            const int len = m.getSysExDataSize();
            // 00 21 07 1D 02 <bank> <slot> <128 bytes>
            if (len >= 135 && d[0] == 0x00 && d[1] == 0x21 && d[2] == 0x07 && d[4] == 0x02)
            {
                const juce::SpinLock::ScopedLockType sx (sysexLock);
                pendingSysex.assign (d + 7, d + 7 + 128);
                pendingModel = d[3];
                triggerAsyncUpdate();
            }
            continue;
        }
        if (ch != 0 && m.getChannel() != ch) continue;
        render (juce::jlimit (0, n, meta.samplePosition));
        if (m.isNoteOn()) engine.keyOn (m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff()) engine.keyOff (m.getNoteNumber());
        else if (m.isPitchWheel()) engine.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
        else if (m.isChannelPressure()) engine.aftertouch ((float) m.getChannelPressureValue() / 127.0f);
        else if (m.isAftertouch()) engine.aftertouch ((float) m.getAfterTouchValue() / 127.0f);
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
        else if (m.isController())
        {
            const int cc = m.getControllerNumber(), v = m.getControllerValue();
            switch (cc)
            {
                case 1:   engine.modWheel ((float) v / 127.0f); break;
                case 11:  engine.expression ((float) v / 127.0f); break;
                case 64:  engine.sustainPedal (v >= 64); break;
                case 116: engine.joystick ((float) v / 127.0f, 0.0f); break;
                case 117: engine.joystick (-(float) v / 127.0f, 0.0f); break;
                case 118: engine.joystick (0.0f, -(float) v / 127.0f); break;
                default:
                {
                    const int p = paramForCC (cc);
                    if (p < 0) break;
                    int value = v;
                    if (p == P_VOICE_MODE) value = std::min (6, v / 18);
                    else if (p == P_LFO1_SHAPE || p == P_LFO2_SHAPE || p == P_LFO3_SHAPE) value = std::min (14, v / 9);
                    else if (p == P_OCTAVE) value = v >> 4;
                    else if (p == P_ARP_ON) value = v >= 64;
                    else if (p >= P_S1_SRC && p <= P_S8_DEP && (p - P_S1_SRC) % 3 != 2) value = v >= kParams[p].max ? kParams[p].max : v;
                    value = juce::jlimit (0, kParams[p].max, value);
                    paramPtr[(size_t) p]->store ((float) value);
                    engine.pv[(size_t) p] = value;
                    const auto sc = ccFifo.write (1);
                    if (sc.blockSize1 > 0) { ccParam[(size_t) sc.startIndex1] = p; ccValue[(size_t) sc.startIndex1] = value; }
                    ccQueued = true;
                    break;
                }
            }
        }
    }
    render (n);
    if (ccQueued) triggerAsyncUpdate();

    buffer.copyFrom (0, 0, tmpL.data(), n);
    if (buffer.getNumChannels() > 1) buffer.copyFrom (1, 0, tmpR.data(), n);
    else { buffer.addFrom (0, 0, tmpR.data(), n); buffer.applyGain (0.5f); }
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, n);
}

void Co2Processor::handleAsyncUpdate()
{
    // CC changes: tell the host
    const auto scope = ccFifo.read (ccFifo.getNumReady());
    for (int k = 0; k < 2; ++k)
    {
        const int start = k == 0 ? scope.startIndex1 : scope.startIndex2;
        const int size = k == 0 ? scope.blockSize1 : scope.blockSize2;
        for (int i = start; i < start + size; ++i)
            if (auto* prm = param (ccParam[(size_t) i]))
                prm->setValueNotifyingHost (prm->convertTo0to1 ((float) ccValue[(size_t) i]));
    }
    std::vector<uint8_t> sx;
    int model = MODEL_CARBON;
    {
        const juce::SpinLock::ScopedLockType sl (sysexLock);
        sx.swap (pendingSysex);
        model = pendingModel;
    }
    if (sx.size() == 128) applyPatchRecord (sx.data(), "SysEx", model);
}

// ================================================================ patches
void Co2Processor::initPatch()
{
    for (int p = 0; p < NumParams; ++p)
        if (kParams[p].pack != PK_NOT_IN_PATCH || p == P_MIX_MODE || p == P_OSC_MIX) setValue (p, kParams[p].def);
    currentPresetName = "Init";
    currentSlot = -1;
    if (onPatchChanged) onPatchChanged();
}

void Co2Processor::applyPatchRecord (const uint8_t rec[128], const juce::String& name, int model)
{
    int v[NumParams];
    for (int p = 0; p < NumParams; ++p) v[p] = getValue (p);
    paramsFromPatch (rec, v, model);
    for (int p = 0; p < NumParams; ++p)
        if (kParams[p].pack != PK_NOT_IN_PATCH || p == P_MIX_MODE || p == P_OSC_MIX) setValue (p, v[p]);
    currentPresetName = name;
    pushCommand (Cmd_AllOff, 0);
    if (onPatchChanged) onPatchChanged();
}

int Co2Processor::makePatchRecord (uint8_t rec[128]) const
{
    int v[NumParams];
    for (int p = 0; p < NumParams; ++p) v[p] = getValue (p);
    if (isCobaltPatch (v)) { cobaltFromParams (v, rec); return MODEL_COBALT; }
    patchFromParams (v, rec);
    return MODEL_CARBON;
}

static bool findPatchDump (const juce::MemoryBlock& mb, size_t& at, size_t from = 0)
{
    const auto* d = static_cast<const uint8_t*> (mb.getData());
    for (size_t i = from; i + 137 <= mb.getSize(); ++i)
        if (d[i] == 0xF0 && d[i + 1] == 0x00 && d[i + 2] == 0x21 && d[i + 3] == 0x07 && d[i + 5] == 0x02 && d[i + 136] == 0xF7)
        { at = i; return true; }
    return false;
}

static juce::String cleanPatchName (juce::String n);

bool Co2Processor::loadSyxFile (const juce::File& f)
{
    juce::MemoryBlock mb;
    if (! f.loadFileAsData (mb)) return false;
    size_t at = 0;
    if (! findPatchDump (mb, at)) return false;
    const auto* d = static_cast<const uint8_t*> (mb.getData()) + at;

    applyPatchRecord (d + 8, cleanPatchName (f.getFileNameWithoutExtension()), d[4]);
    return true;
}

bool Co2Processor::saveSyxFile (const juce::File& f)
{
    uint8_t rec[128];
    const int model = makePatchRecord (rec);
    juce::MemoryBlock mb;
    const uint8_t head[8] = { 0xF0, 0x00, 0x21, 0x07, (uint8_t) model, 0x02, (uint8_t) juce::jlimit (0, 4, currentBank),
                              (uint8_t) juce::jlimit (0, 99, std::max (0, currentSlot)) };
    mb.append (head, 8);
    mb.append (rec, 128);
    const uint8_t tail = 0xF7;
    mb.append (&tail, 1);
    return f.replaceWithData (mb.getData(), mb.getSize());
}

int Co2Processor::importSyxBank (const juce::File& f, int bank)
{
    juce::MemoryBlock mb;
    if (! f.loadFileAsData (mb)) return 0;
    int count = 0;
    size_t at = 0, from = 0;
    while (findPatchDump (mb, at, from))
    {
        const auto* d = static_cast<const uint8_t*> (mb.getData()) + at;
        const int slot = d[7] % 100;
        const auto base = f.getFileNameWithoutExtension();
        const auto name = count == 0 && ! findPatchDump (mb, at, at + 137) ? base : base + " " + juce::String (count + 1);
        auto out = getBankFolder (bank).getChildFile (juce::String (slot).paddedLeft ('0', 3) + " " + juce::File::createLegalFileName (name) + ".syx");
        if (hasSlot (bank, slot) && slotRef (bank, slot).dumps == 1) slotRef (bank, slot).file.moveToTrash();
        out.replaceWithData (d, 137);
        ++count;
        from = (size_t) (d - static_cast<const uint8_t*> (mb.getData())) + 137;
    }
    rescanPatches();
    return count;
}

juce::File Co2Processor::getRootFolder()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("byte").getChildFile ("CO2");
    dir.createDirectory();
    return dir;
}

// ---------------------------------------------------------------- patch folders and index
static juce::String cleanPatchName (juce::String n)
{
    // "012 Name", "012-Name", "012_Name" -> "Name"
    int i = 0;
    while (i < n.length() && i < 3 && juce::CharacterFunctions::isDigit (n[i])) ++i;
    if (i > 0 && i < n.length() && (n[i] == ' ' || n[i] == '-' || n[i] == '_' || n[i] == '.')) n = n.substring (i + 1);
    n = n.replaceCharacter ('_', ' ').trim();
    return n.isEmpty() ? juce::String ("Untitled") : n;
}

static int leadingNumber (const juce::String& n)
{
    int i = 0;
    while (i < n.length() && juce::CharacterFunctions::isDigit (n[i])) ++i;
    if (i == 0 || i > 3) return -1;
    if (i < n.length() && juce::CharacterFunctions::isLetter (n[i])) return -1;   // "80s Lead" is a name, not a slot
    return n.substring (0, i).getIntValue();
}

static int trailingNumber (const juce::String& n)
{
    int i = n.length();
    while (i > 0 && juce::CharacterFunctions::isDigit (n[i - 1])) --i;
    return i < n.length() ? n.substring (i).getIntValue() : -1;
}

static juce::Array<juce::File> syxFilesIn (const juce::File& dir, bool recursive)
{
    juce::Array<juce::File> out;
    if (! dir.isDirectory()) return out;
    for (const auto& f : dir.findChildFiles (juce::File::findFiles, recursive, "*"))
        if (f.getFileExtension().equalsIgnoreCase (".syx")) out.add (f);
    return out;
}

static std::vector<size_t> patchDumpsIn (const juce::File& f)
{
    std::vector<size_t> at;
    juce::MemoryBlock mb;
    if (f.getSize() > 4 * 1024 * 1024 || ! f.loadFileAsData (mb)) return at;
    size_t pos = 0, from = 0;
    while (findPatchDump (mb, pos, from)) { at.push_back (pos); from = pos + 137; }
    return at;
}

juce::File Co2Processor::findBankFolder (int bank) const
{
    const auto root = getRootFolder().getChildFile ("Patches");
    for (const auto& d : root.findChildFiles (juce::File::findDirectories, false, "*"))
        if (trailingNumber (d.getFileName()) == bank) return d;
    return {};
}

juce::File Co2Processor::getBankFolder (int bank) const
{
    auto dir = findBankFolder (bank);
    if (dir == juce::File())
    {
        dir = getRootFolder().getChildFile ("Patches").getChildFile ("Bank " + juce::String (bank));
        dir.createDirectory();
    }
    return dir;
}

juce::int64 Co2Processor::patchFolderSignature() const
{
    const auto root = getRootFolder().getChildFile ("Patches");
    juce::int64 sig = 17;
    for (const auto& f : syxFilesIn (root, true))
        sig = sig * 31 + f.getFullPathName().hashCode64() + f.getSize() * 7 + f.getLastModificationTime().toMilliseconds();
    for (const auto& d : root.findChildFiles (juce::File::findDirectories, false, "*"))
        sig = sig * 31 + d.getFileName().hashCode64();
    return sig;
}

void Co2Processor::rescanPatches()
{
    unplacedPatches = 0;
    const auto root = getRootFolder().getChildFile ("Patches");
    for (int bank = 0; bank < NumBanks; ++bank)
    {
        auto& slots = patchIndex[(size_t) bank];
        for (auto& r : slots) r = {};
        const auto dir = findBankFolder (bank);
        auto files = syxFilesIn (dir, true);
        if (bank == 0) files.addArray (syxFilesIn (root, false));   // loose files in Patches go to Bank 0
        std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
                   { return a.getFileName().compareNatural (b.getFileName()) < 0; });

        struct Pending { PatchRef ref; int wanted; };
        std::vector<Pending> numbered, dumps, rest;
        for (const auto& f : files)
        {
            const auto at = patchDumpsIn (f);
            const auto base = f.getFileNameWithoutExtension();
            if (at.size() == 1)
            {
                const int n = leadingNumber (base);
                PatchRef r { f, 0, 1, cleanPatchName (base) };
                if (n >= 0) numbered.push_back ({ r, n % SlotsPerBank }); else rest.push_back ({ r, -1 });
            }
            else if (at.size() > 1)
            {
                juce::MemoryBlock mb;
                f.loadFileAsData (mb);
                const auto* d = static_cast<const uint8_t*> (mb.getData());
                for (size_t k = 0; k < at.size(); ++k)
                    dumps.push_back ({ PatchRef { f, (int) k, (int) at.size(), cleanPatchName (base) + " " + juce::String ((int) k + 1) },
                                       d[at[k] + 7] % SlotsPerBank });
            }
        }
        auto place = [&slots, this] (std::vector<Pending>& list, bool useWanted, std::vector<Pending>* overflow)
        {
            for (auto& p : list)
            {
                int s = -1;
                if (useWanted && p.wanted >= 0 && slots[(size_t) p.wanted].dumps == 0) s = p.wanted;
                if (s < 0 && overflow != nullptr) { overflow->push_back (p); continue; }
                for (int i = 0; i < SlotsPerBank && s < 0; ++i) if (slots[(size_t) i].dumps == 0) s = i;
                if (s < 0) { ++unplacedPatches; continue; }
                slots[(size_t) s] = p.ref;
            }
        };
        std::vector<Pending> later;
        place (numbered, true, &later);   // numbered files keep their number
        place (dumps, true, &later);      // bank dumps keep their slot bytes
        place (later, false, nullptr);    // clashes, then unnumbered files, fill free slots in name order
        place (rest, false, nullptr);
    }
}

bool Co2Processor::loadSyxDump (const juce::File& f, int dump, const juce::String& name)
{
    juce::MemoryBlock mb;
    if (! f.loadFileAsData (mb)) return false;
    size_t at = 0, from = 0;
    for (int k = 0; k <= dump; ++k)
    {
        if (! findPatchDump (mb, at, from)) return false;
        from = at + 137;
    }
    applyPatchRecord (static_cast<const uint8_t*> (mb.getData()) + at + 8, name, static_cast<const uint8_t*> (mb.getData())[at + 4]);
    return true;
}

bool Co2Processor::loadSlot (int bank, int slot)
{
    if (! hasSlot (bank, slot)) return false;
    const auto& r = slotRef (bank, slot);
    currentBank = bank; currentSlot = slot;
    return loadSyxDump (r.file, r.dump, r.name);
}

bool Co2Processor::deleteSlot (int bank, int slot)
{
    if (! hasSlot (bank, slot) || slotRef (bank, slot).dumps != 1) return false;
    const bool ok = slotRef (bank, slot).file.moveToTrash();
    rescanPatches();
    return ok;
}

bool Co2Processor::saveSlot (int bank, int slot, const juce::String& name)
{
    if (hasSlot (bank, slot) && slotRef (bank, slot).dumps == 1) slotRef (bank, slot).file.moveToTrash();
    currentBank = bank; currentSlot = slot; currentPresetName = name;
    const auto ok = saveSyxFile (getBankFolder (bank).getChildFile (juce::String (slot).paddedLeft ('0', 3) + " "
                                                                    + juce::File::createLegalFileName (name) + ".syx"));
    rescanPatches();
    if (onPatchChanged) onPatchChanged();
    return ok;
}

void Co2Processor::ensureFactoryPatches()
{
    // only on a fresh install: an existing Bank 0 (with the user's own patches) is left alone
    if (findBankFolder (0) != juce::File()) return;
    const auto dir = getBankFolder (0);
    int slot = 0;
    for (const auto& fp : factory::patches)
        dir.getChildFile (juce::String (slot++).paddedLeft ('0', 3) + " " + fp.name + ".syx").replaceWithData (fp.data, 137);
}

// A random but musical patch: every voice parameter drawn from a useful range.
void Co2Processor::randomPatch()
{
    juce::Random r;
    auto uniR = [&r] (int lo, int hi) { return lo + r.nextInt (hi - lo + 1); };
    auto chance = [&r] (float p) { return r.nextFloat() < p; };
    setValue (P_CORE1, uniR (0, 55));
    setValue (P_CORE2, uniR (0, 55));
    setValue (P_CONTOUR1, uniR (0, 127));
    setValue (P_CONTOUR2, uniR (0, 127));
    setValue (P_LEVEL1, uniR (80, 127));
    setValue (P_LEVEL2, chance (0.7f) ? uniR (60, 127) : 0);
    setValue (P_XCORE, uniR (0, 5));
    setValue (P_XMOD, chance (0.5f) ? uniR (0, 127) : 0);
    setValue (P_OSC1_TUNE, 63);
    setValue (P_OSC2_TUNE, chance (0.6f) ? 63 : (chance (0.5f) ? 95 : 79));
    setValue (P_OSC2_FINE, uniR (56, 70));
    setValue (P_FILTER_TYPE, chance (0.6f) ? uniR (8, 11) : uniR (0, 33));
    setValue (P_CUTOFF, uniR (40, 120));
    setValue (P_RESO, uniR (0, 100));
    setValue (P_WARP, uniR (0, 90));
    setValue (P_FEG_AMT, uniR (40, 110));
    for (int p : { P_FEG_A, P_AEG_A, P_MEG_A }) setValue (p, chance (0.7f) ? uniR (0, 20) : uniR (20, 90));
    for (int p : { P_FEG_D, P_AEG_D, P_MEG_D, P_FEG_R, P_AEG_R, P_MEG_R }) setValue (p, uniR (20, 100));
    for (int p : { P_FEG_S, P_MEG_S }) setValue (p, uniR (0, 127));
    setValue (P_AEG_S, uniR (60, 127));
    setValue (P_LFO1_RATE, uniR (30, 90)); setValue (P_LFO2_RATE, uniR (30, 90)); setValue (P_LFO3_RATE, uniR (10, 100));
    setValue (P_LFO1_SHAPE, uniR (0, 14)); setValue (P_LFO2_SHAPE, uniR (0, 14)); setValue (P_LFO3_SHAPE, uniR (0, 14));
    for (int s = 0; s < 8; ++s)
    {
        const bool use = s < 3 && chance (0.7f);
        setValue (P_S1_SRC + s * 3, use ? uniR (0, 3) : SRC_NONE);
        setValue (P_S1_DST + s * 3, use ? (chance (0.5f) ? uniR (0, 6) : uniR (19, 21)) : DST_NONE);
        setValue (P_S1_DEP + s * 3, use ? uniR (40, 90) : 63);
    }
    setValue (P_FX1_TYPE, chance (0.5f) ? uniR (1, 7) : 0);
    setValue (P_FX2_TYPE, chance (0.5f) ? uniR (11, 13) : 0);
    setValue (P_FX3_TYPE, chance (0.6f) ? 14 : 0);
    for (int k = 0; k < 6; ++k) { setValue (P_FX1_A + k, uniR (20, 100)); setValue (P_FX2_A + k, uniR (10, 90)); setValue (P_FX3_A + k, uniR (20, 100)); }
    setValue (P_FX2_A, uniR (10, 50)); setValue (P_FX3_A, uniR (10, 60));
    currentPresetName = "Random";
    currentSlot = -1;
    if (onPatchChanged) onPatchChanged();
}

// ================================================================ host state
std::unique_ptr<juce::XmlElement> Co2Processor::createStateXml()
{
    auto root = std::make_unique<juce::XmlElement> ("CO2");
    root->setAttribute ("version", 1);
    root->setAttribute ("preset", currentPresetName);
    root->setAttribute ("bank", currentBank);
    root->setAttribute ("slot", currentSlot);
    if (auto params = apvts.copyState().createXml()) root->addChildElement (params.release());

    auto* st = root->createNewChildElement ("Settings");
    const auto& s = uiSettings;
    st->setAttribute ("midiChannel", s.midiChannel);
    st->setAttribute ("velocity", s.velocityOn);
    st->setAttribute ("latch", s.sustainLatch);
    st->setAttribute ("transpose", s.transpose);
    st->setAttribute ("tempo", (double) s.tempo);
    st->setAttribute ("followHost", s.followHost);
    st->setAttribute ("seqLength", s.seqLengthBars);
    st->setAttribute ("seqQuantize", s.seqQuantize);
    st->setAttribute ("seqTranspose", s.seqTranspose);

    const juce::SpinLock::ScopedLockType sl (engineLock);
    auto* sq = root->createNewChildElement ("Sequence");
    juce::String ev;
    for (int i = 0; i < engine.seqCount; ++i)
    {
        const auto& e = engine.seq[(size_t) i];
        ev << juce::String (e.beat, 4) << "," << juce::String (e.len, 4) << "," << (int) e.note << "," << (int) e.vel << ";";
    }
    sq->setAttribute ("events", ev);
    for (int l = 0; l < 4; ++l)
    {
        auto* ln = sq->createNewChildElement ("Lane");
        ln->setAttribute ("param", engine.animParam[l] >= 0 ? juce::String (kParams[engine.animParam[l]].id) : juce::String());
        juce::String vals;
        for (int k = 0; k < co2::Engine::AnimSteps; ++k) vals << engine.anim[(size_t) l][(size_t) k] << ",";
        ln->setAttribute ("values", vals);
    }
    auto* qr = root->createNewChildElement ("QuickRecall");
    for (int i = 0; i < 4; ++i)
        if (quickRecall[(size_t) i].size() >= 128)
        {
            auto* e = qr->createNewChildElement ("Slot");
            e->setAttribute ("index", i);
            e->setAttribute ("name", quickNames[(size_t) i]);
            e->setAttribute ("data", juce::Base64::toBase64 (quickRecall[(size_t) i].data(), 128));
            e->setAttribute ("model", quickRecall[(size_t) i].size() > 128 ? (int) quickRecall[(size_t) i][128] : MODEL_CARBON);
        }
    auto* ch = root->createNewChildElement ("Chord");
    juce::String iv;
    for (int i = 0; i < engine.chordSize; ++i) iv << engine.chordIntervals[i] << ",";
    ch->setAttribute ("intervals", iv);
    return root;
}

void Co2Processor::restoreStateXml (const juce::XmlElement& xml)
{
    if (! xml.hasTagName ("CO2")) return;
    currentPresetName = xml.getStringAttribute ("preset", "Init");
    currentBank = xml.getIntAttribute ("bank", 0);
    currentSlot = xml.getIntAttribute ("slot", -1);
    if (auto* params = xml.getChildByName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*params));
    if (auto* st = xml.getChildByName ("Settings"))
    {
        changeSetting (Set_MidiChannel, st->getIntAttribute ("midiChannel", 0));
        changeSetting (Set_Velocity, st->getBoolAttribute ("velocity", true));
        changeSetting (Set_Latch, st->getBoolAttribute ("latch", false));
        changeSetting (Set_Transpose, st->getIntAttribute ("transpose", 0));
        changeSetting (Set_Tempo, (int) st->getDoubleAttribute ("tempo", 120.0));
        changeSetting (Set_FollowHost, st->getBoolAttribute ("followHost", true));
        changeSetting (Set_SeqLength, st->getIntAttribute ("seqLength", 1));
        changeSetting (Set_SeqQuantize, st->getBoolAttribute ("seqQuantize", true));
        changeSetting (Set_SeqTranspose, st->getBoolAttribute ("seqTranspose", false));
    }
    if (auto* qr = xml.getChildByName ("QuickRecall"))
        for (auto* e : qr->getChildWithTagNameIterator ("Slot"))
        {
            const int i = e->getIntAttribute ("index", -1);
            if (i < 0 || i > 3) continue;
            juce::MemoryOutputStream mo;
            if (juce::Base64::convertFromBase64 (mo, e->getStringAttribute ("data")) && mo.getDataSize() == 128)
            {
                const auto* d = static_cast<const uint8_t*> (mo.getData());
                quickRecall[(size_t) i].assign (d, d + 128);
                quickRecall[(size_t) i].push_back ((uint8_t) e->getIntAttribute ("model", MODEL_CARBON));
                quickNames[(size_t) i] = e->getStringAttribute ("name");
            }
        }
    const juce::SpinLock::ScopedLockType sl (engineLock);
    if (auto* sq = xml.getChildByName ("Sequence"))
    {
        engine.seqCount = 0;
        for (auto& e : juce::StringArray::fromTokens (sq->getStringAttribute ("events"), ";", ""))
        {
            const auto f = juce::StringArray::fromTokens (e, ",", "");
            if (f.size() != 4 || engine.seqCount >= co2::Engine::MaxSeqEvents) continue;
            engine.seq[(size_t) engine.seqCount++] = { f[0].getFloatValue(), f[1].getFloatValue(),
                                                       (uint8_t) f[2].getIntValue(), (uint8_t) f[3].getIntValue() };
        }
        int l = 0;
        for (auto* ln : sq->getChildWithTagNameIterator ("Lane"))
        {
            if (l >= 4) break;
            const auto id = ln->getStringAttribute ("param");
            engine.animParam[l] = -1;
            for (int p = 0; p < NumParams; ++p) if (id == kParams[p].id) engine.animParam[l] = p;
            const auto vals = juce::StringArray::fromTokens (ln->getStringAttribute ("values"), ",", "");
            for (int k = 0; k < co2::Engine::AnimSteps; ++k)
                engine.anim[(size_t) l][(size_t) k] = (int16_t) (k < vals.size() && vals[k].isNotEmpty() ? vals[k].getIntValue() : -1);
            ++l;
        }
        engine.ui.seqEvents.store (engine.seqCount);
    }
    if (auto* ch = xml.getChildByName ("Chord"))
    {
        const auto iv = juce::StringArray::fromTokens (ch->getStringAttribute ("intervals"), ",", "");
        engine.chordSize = 0;
        for (auto& s : iv) if (s.isNotEmpty() && engine.chordSize < 8) engine.chordIntervals[engine.chordSize++] = s.getIntValue();
    }
}

void Co2Processor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = createStateXml()) copyXmlToBinary (*xml, destData);
}

void Co2Processor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        restoreStateXml (*xml);   // the editor's timer picks up the new name
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Co2Processor(); }
