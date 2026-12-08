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
    {
        const juce::SpinLock::ScopedLockType sl (sysexLock);
        sx.swap (pendingSysex);
    }
    if (sx.size() == 128) applyPatchRecord (sx.data(), "SysEx");
}

// ================================================================ patches
void Co2Processor::initPatch()
{
    for (int p = 0; p < NumParams; ++p)
        if (kParams[p].pack != PK_NOT_IN_PATCH) setValue (p, kParams[p].def);
    currentPresetName = "Init";
    currentSlot = -1;
    if (onPatchChanged) onPatchChanged();
}

void Co2Processor::applyPatchRecord (const uint8_t rec[128], const juce::String& name)
{
    int v[NumParams];
    for (int p = 0; p < NumParams; ++p) v[p] = getValue (p);
    paramsFromPatch (rec, v);
    for (int p = 0; p < NumParams; ++p)
        if (kParams[p].pack != PK_NOT_IN_PATCH) setValue (p, v[p]);
    currentPresetName = name;
    pushCommand (Cmd_AllOff, 0);
    if (onPatchChanged) onPatchChanged();
}

void Co2Processor::makePatchRecord (uint8_t rec[128]) const
{
    int v[NumParams];
    for (int p = 0; p < NumParams; ++p) v[p] = getValue (p);
    patchFromParams (v, rec);
}

static bool findPatchDump (const juce::MemoryBlock& mb, size_t& at, size_t from = 0)
{
    const auto* d = static_cast<const uint8_t*> (mb.getData());
    for (size_t i = from; i + 137 <= mb.getSize(); ++i)
        if (d[i] == 0xF0 && d[i + 1] == 0x00 && d[i + 2] == 0x21 && d[i + 3] == 0x07 && d[i + 5] == 0x02 && d[i + 136] == 0xF7)
        { at = i; return true; }
    return false;
}

bool Co2Processor::loadSyxFile (const juce::File& f)
{
    juce::MemoryBlock mb;
    if (! f.loadFileAsData (mb)) return false;
    size_t at = 0;
    if (! findPatchDump (mb, at)) return false;
    const auto* d = static_cast<const uint8_t*> (mb.getData()) + at;
    if (d[4] != 0x1D)
    {
        DBG ("CO2: patch dump is not from a Carbon8 (model byte " << (int) d[4] << "); loading it anyway");
    }
    auto name = f.getFileNameWithoutExtension();
    // "NNN Name" or "NNN-Name_XYZ" -> "Name"
    if (name.length() > 4 && juce::CharacterFunctions::isDigit (name[0]) && juce::CharacterFunctions::isDigit (name[2])
        && (name[3] == ' ' || name[3] == '-'))
        name = name.substring (4);
    applyPatchRecord (d + 8, name.replaceCharacter ('_', ' ').trim());
    return true;
}

bool Co2Processor::saveSyxFile (const juce::File& f)
{
    uint8_t rec[128];
    makePatchRecord (rec);
    juce::MemoryBlock mb;
    const uint8_t head[8] = { 0xF0, 0x00, 0x21, 0x07, 0x1D, 0x02, (uint8_t) juce::jlimit (0, 4, currentBank),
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
        for (auto& old : getBankFolder (bank).findChildFiles (juce::File::findFiles, false, juce::String (slot).paddedLeft ('0', 3) + " *.syx"))
            old.deleteFile();
        out.replaceWithData (d, 137);
        ++count;
        from = (size_t) (d - static_cast<const uint8_t*> (mb.getData())) + 137;
    }
    return count;
}

juce::File Co2Processor::getRootFolder()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("byte").getChildFile ("CO2");
    dir.createDirectory();
    return dir;
}

juce::File Co2Processor::getBankFolder (int bank) const
{
    auto dir = getRootFolder().getChildFile ("Patches").getChildFile ("Bank " + juce::String (bank));
    dir.createDirectory();
    return dir;
}

juce::File Co2Processor::fileForSlot (int bank, int slot) const
{
    const auto files = getBankFolder (bank).findChildFiles (juce::File::findFiles, false, juce::String (slot).paddedLeft ('0', 3) + " *.syx");
    return files.isEmpty() ? juce::File() : files[0];
}

juce::String Co2Processor::nameForSlot (int bank, int slot) const
{
    const auto f = fileForSlot (bank, slot);
    return f == juce::File() ? juce::String() : f.getFileNameWithoutExtension().substring (4);
}

bool Co2Processor::loadSlot (int bank, int slot)
{
    const auto f = fileForSlot (bank, slot);
    if (f == juce::File()) return false;
    currentBank = bank; currentSlot = slot;
    return loadSyxFile (f);
}

bool Co2Processor::saveSlot (int bank, int slot, const juce::String& name)
{
    for (auto& old : getBankFolder (bank).findChildFiles (juce::File::findFiles, false, juce::String (slot).paddedLeft ('0', 3) + " *.syx"))
        old.deleteFile();
    currentBank = bank; currentSlot = slot; currentPresetName = name;
    const auto ok = saveSyxFile (getBankFolder (bank).getChildFile (juce::String (slot).paddedLeft ('0', 3) + " "
                                                                    + juce::File::createLegalFileName (name) + ".syx"));
    if (onPatchChanged) onPatchChanged();
    return ok;
}

void Co2Processor::ensureFactoryPatches()
{
    const auto dir = getBankFolder (0);
    int slot = 0;
    for (const auto& fp : factory::patches)
    {
        if (fileForSlot (0, slot) == juce::File())
            dir.getChildFile (juce::String (slot).paddedLeft ('0', 3) + " " + fp.name + ".syx").replaceWithData (fp.data, 137);
        ++slot;
    }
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
        if (quickRecall[(size_t) i].size() == 128)
        {
            auto* e = qr->createNewChildElement ("Slot");
            e->setAttribute ("index", i);
            e->setAttribute ("name", quickNames[(size_t) i]);
            e->setAttribute ("data", juce::Base64::toBase64 (quickRecall[(size_t) i].data(), 128));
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
