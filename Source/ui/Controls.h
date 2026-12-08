// CO2 — by byte
// Panel controls in the byte design language (shared with dfam): enamel panel, black
// phenolic knobs with a copper index, knurled push buttons, amber display.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Layout.h"

namespace theme
{
const juce::Colour panelTop   { 0xffdedad0 };
const juce::Colour panelBot   { 0xffcbc6b8 };
const juce::Colour ink        { 0xff24252a };
const juce::Colour inkSoft    { 0xff5a5a58 };
const juce::Colour accent     { 0xffc8501e };
const juce::Colour shiftInk   { 0xff2f6fa8 };   // shift legends (the Carbon8 prints them light blue)
const juce::Colour patchInk   { 0xff8a5a1e };   // Patch+knob legends
const juce::Colour bayPlate   { 0xff2a2c2e };
const juce::Colour bayInk     { 0xffe9e4d6 };
const juce::Colour amber      { 0xffffb43a };

juce::Font font (float size, bool bold = true);
}

class Co2LookAndFeel : public juce::LookAndFeel_V4
{
public:
    Co2LookAndFeel();
    juce::Font getPopupMenuFont() override { return theme::font (14.0f, false); }
    juce::Font getLabelFont (juce::Label&) override { return theme::font (13.0f, false); }
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
};

// endless encoder with a printed value ring
class EncoderKnob : public juce::Component, public juce::SettableTooltipClient
{
public:
    EncoderKnob (const layout::KnobDef& d);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    std::function<void (int)> onDelta;       // steps
    std::function<void()> onReset, onTouch, onRelease;
    float frac = 0.0f;                        // value 0..1 for the ring
    bool bipolar = false, showValue = true;
    float pxPerStep = 3.0f;
    const layout::KnobDef def;

private:
    float acc = 0.0f, lastY = 0.0f;
    float ang = 0.0f;                         // visual rotation of the endless knob
};

// small rotary used in the mod matrix strip
class SmallKnob : public juce::Slider
{
public:
    SmallKnob() : juce::Slider (juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox)
    {
        setRotaryParameters (juce::MathConstants<float>::pi * (7.0f / 6.0f), juce::MathConstants<float>::pi * (17.0f / 6.0f), true);
        setMouseDragSensitivity (200);
    }
    bool bipolar = true;
};

class PanelButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    PanelButton (const layout::ButtonDef& d) : def (d) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    std::function<void (bool)> onChange;     // true = pressed
    bool lit = false;
    juce::Colour ledColour { 0xffff4a2a };
    const layout::ButtonDef def;
private:
    bool down = false;
};

// spring-loaded XY joystick
class Joystick : public juce::Component, public juce::SettableTooltipClient
{
public:
    Joystick() { setTooltip ("Joystick: X = pitch bend and X+/X- sources, Y = Y+/Y- sources (Y+ also from the mod wheel). Double-click to centre"); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override { set (0, 0); }
    bool locked = false;
    float x = 0, y = 0;
    std::function<void (float, float)> onMove;
private:
    void set (float nx, float ny);
    void fromMouse (juce::Point<float> p);
};

// keyboard styled for the panel
class Co2Keyboard : public juce::MidiKeyboardComponent
{
public:
    Co2Keyboard (juce::MidiKeyboardState& s) : juce::MidiKeyboardComponent (s, horizontalKeyboard) {}
protected:
    void drawWhiteNote (int, juce::Graphics&, juce::Rectangle<float>, bool, bool, juce::Colour, juce::Colour) override;
    void drawBlackNote (int, juce::Graphics&, juce::Rectangle<float>, bool, bool, juce::Colour) override;
};
