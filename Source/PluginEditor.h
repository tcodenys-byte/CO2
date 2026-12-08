// CO2 — by byte
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "ui/Controls.h"

class Panel;

// the OLED screen (painted by the panel)
class Oled : public juce::Component
{
public:
    explicit Oled (Panel& p) : panel (p) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
private:
    Panel& panel;
};

// one cell of the mod-matrix strip: destination (top), depth knob, source (bottom)
class MatrixCell : public juce::Component
{
public:
    MatrixCell (Co2Processor& p, int slot, int fixedParam);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh();
    bool highlighted = false;
private:
    Co2Processor& proc;
    const int slot;          // 0..7, or -1 for a fixed routing
    const int fixedParam;
    SmallKnob knob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    juce::String top, bottom;
    juce::Rectangle<int> topR, botR;
};

class PresetManager : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit PresetManager (Co2Processor& p);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void refresh();              // redraw from the index
    void rescan();               // re-read the folders, then refresh
    int bank = 0;
    std::function<void (const juce::String&)> onMessage;
    std::function<void()> onSaveRequest;
    void importDialog();
    void exportDialog();
private:
    Co2Processor& proc;
    juce::StringArray names;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::int64 signature = 0;
    void timerCallback() override;
    juce::Rectangle<int> bankR (int b) const;
    juce::Rectangle<int> btnR (int i) const;
    juce::Rectangle<int> slotR (int s) const;
};

class Panel : public juce::Component, private juce::Timer, private juce::MidiKeyboardState::Listener
{
public:
    explicit Panel (Co2Processor&);
    ~Panel() override;
    void paint (juce::Graphics&) override;
    void paintOled (juce::Graphics&, juce::Rectangle<float>);

private:
    friend class Oled;
    void timerCallback() override;
    void handleNoteOn (juce::MidiKeyboardState*, int ch, int note, float vel) override;
    void handleNoteOff (juce::MidiKeyboardState*, int ch, int note, float vel) override;

    // knob logic
    int  paramFor (int knob) const;          // >= 0 param, <= -2 a setting (see below)
    void knobDelta (int knob, int steps);
    void knobReset (int knob);
    void touch (int paramOrSetting);
    void changeParam (int p, int delta);
    static int destForParam (int p);
    void buttonPressed (int id, bool down);
    void refreshButtons();

    // settings shown as encoder targets / menu entries: code = -(setting + 2)
    int  settingValue (int id) const;
    void settingRange (int id, int& lo, int& hi) const;
    void changeSetting (int id, int delta);
    juce::String settingName (int id) const;
    juce::String settingText (int id) const;

    // menu
    struct Page { juce::String name; std::vector<int> entries; };
    std::vector<Page> pages;
    int menuIndex = 0;                      // flat index over all entries
    bool menuOn = false;
    void buildPages();
    int  flatCount() const;
    void flatToPage (int flat, int& page, int& entry) const;
    void stepPreset (int delta);
    void saveDialog();

    Co2Processor& proc;
    juce::Image faceCache;
    juce::OwnedArray<EncoderKnob> knobs;
    juce::OwnedArray<PanelButton> buttons;
    Joystick joystick;
    Oled oled { *this };
    juce::OwnedArray<MatrixCell> cells;
    juce::MidiKeyboardState kbState;
    Co2Keyboard keyboard { kbState };
    PresetManager presets { proc };
    std::unique_ptr<juce::FileChooser> chooser;

    bool shiftOn = false, patchOn = false, seqHome = false, transposeLearn = false, chordOn = false, stepModeOn = false;
    bool seqRec = false;
    int lfoSel = 0, egSel = 0, fxSel = 0, slotSel = 0;
    int assignSource = -1;
    int lastTouched = -1;
    juce::uint32 touchTime = 0;
    int lastNoteSeen = -1;
    juce::String message; juce::uint32 messageTime = 0;
    int blink = 0;
    juce::String lastName;
};

class Co2Editor : public juce::AudioProcessorEditor
{
public:
    explicit Co2Editor (Co2Processor&);
    ~Co2Editor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff1d1e20)); }
private:
    Co2LookAndFeel lnf;
    Panel panel;
    juce::TooltipWindow tooltips { this, 600 };
};
