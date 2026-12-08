// CO2 — by byte
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "engine/Engine.h"

// Commands from the UI (message thread) to the audio thread
enum CmdType : int
{
    Cmd_KeyOn = 1, Cmd_KeyOff, Cmd_Joystick, Cmd_SeqPlay, Cmd_SeqRecord, Cmd_SeqClear, Cmd_SeqRest,
    Cmd_SeqStep, Cmd_ChordLearn, Cmd_ChordOff, Cmd_AllOff, Cmd_Anim, Cmd_Sustain,
    Cmd_Setting,   // value = (setting << 16) | (v & 0xFFFF)
};
enum SettingId : int
{
    Set_MidiChannel, Set_Velocity, Set_Latch, Set_Transpose, Set_Tempo, Set_FollowHost, Set_XYLock,
    Set_SeqLength, Set_SeqQuantize, Set_SeqTranspose, Set_SeqMute,
};

class Co2Processor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    Co2Processor();
    ~Co2Processor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "CO2"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return currentPresetName; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---------------------------------------------------------------- shared with UI
    juce::AudioProcessorValueTreeState apvts;
    static juce::String paramId (int p) { return co2::kParams[p].id; }
    juce::RangedAudioParameter* param (int p) { return apvts.getParameter (paramId (p)); }
    int getValue (int p) const { return juce::roundToInt (paramPtr[(size_t) p]->load()); }
    void setValue (int p, int v);           // message thread, notifies host

    void pushCommand (int type, int value);
    co2::UiState& ui() { return engine.ui; }
    co2::Settings uiSettings;               // mirror for the UI
    void changeSetting (int id, int v);

    // patches
    juce::String currentPresetName { "Init" };
    int currentBank = 0, currentSlot = -1;
    std::function<void()> onPatchChanged;
    void initPatch();
    // model: 0x1D Carbon8 (as is), 0x19 Cobalt8 (converted to CO2's Carbon+Cobalt layout)
    void applyPatchRecord (const uint8_t rec[128], const juce::String& name, int model = co2::MODEL_CARBON);
    int  makePatchRecord (uint8_t rec[128]) const;   // returns the model byte (Cobalt layout for Mix-mode patches)
    bool loadSyxFile (const juce::File& f);                 // first patch in the file
    bool saveSyxFile (const juce::File& f);
    int  importSyxBank (const juce::File& f, int bank);     // every patch dump in the file -> bank folder
    static juce::File getRootFolder();
    juce::File getBankFolder (int bank) const;               // existing "Bank N" folder (any spelling) or a new one
    // Preset index: every .syx in Patches/Bank N, whatever its name; numbered files ("012 Name",
    // "012-Name") keep their number, bank dumps keep their slot bytes, the rest fill free slots.
    struct PatchRef { juce::File file; int dump = 0; int dumps = 0; juce::String name; };
    static constexpr int NumBanks = 5, SlotsPerBank = 100;
    void rescanPatches();
    juce::int64 patchFolderSignature() const;              // changes when files are added / edited / removed
    bool hasSlot (int bank, int slot) const { return patchIndex[(size_t) bank][(size_t) slot].dumps > 0; }
    const PatchRef& slotRef (int bank, int slot) const { return patchIndex[(size_t) bank][(size_t) slot]; }
    juce::String nameForSlot (int bank, int slot) const { return slotRef (bank, slot).name; }
    int unplacedPatches = 0;                               // patches that did not fit in 100 slots
    bool loadSlot (int bank, int slot);
    bool saveSlot (int bank, int slot, const juce::String& name);
    bool deleteSlot (int bank, int slot);                  // single-patch files only
    bool loadSyxDump (const juce::File& f, int dump, const juce::String& name);
    void randomPatch();
    // quick recall slots (Patch + ANIM 1..4 recalls, Shift + ANIM stores)
    std::array<std::vector<uint8_t>, 4> quickRecall;
    std::array<juce::String, 4> quickNames;

    // host state
    std::unique_ptr<juce::XmlElement> createStateXml();
    void restoreStateXml (const juce::XmlElement& xml);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleAsyncUpdate() override;
    void ensureFactoryPatches();
    std::array<std::array<PatchRef, SlotsPerBank>, NumBanks> patchIndex;
    juce::File findBankFolder (int bank) const;

    co2::Engine engine;
    juce::SpinLock engineLock;
    std::array<std::atomic<float>*, co2::NumParams> paramPtr {};
    std::array<int, co2::NumParams> lastSent {};

    juce::AbstractFifo cmdFifo { 1024 };
    std::array<int, 1024> cmdType {}, cmdValue {};

    // incoming SysEx patch dump (audio thread -> message thread)
    juce::SpinLock sysexLock;
    std::vector<uint8_t> pendingSysex;
    int pendingModel = co2::MODEL_CARBON;
    // CC -> parameter (audio thread -> message thread)
    juce::AbstractFifo ccFifo { 512 };
    std::array<int, 512> ccParam {}, ccValue {};

    std::vector<float> tmpL, tmpR;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Co2Processor)
};
