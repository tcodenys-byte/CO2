// CO2 — by byte
#include "Controls.h"

using namespace juce;

namespace theme
{
Font font (float size, bool bold)
{
    return Font (FontOptions ("Arial", size, bold ? Font::bold : Font::plain)).withExtraKerningFactor (0.03f);
}
}

static Point<float> polar (Point<float> c, float r, float a) { return { c.x + r * std::sin (a), c.y - r * std::cos (a) }; }

static void drawShadow (Graphics& g, Point<float> c, float r)
{
    ColourGradient sh (Colours::black.withAlpha (0.35f), c.x + 2, c.y + 4, Colours::transparentBlack, c.x + 2 + r * 1.25f, c.y + 4, true);
    g.setGradientFill (sh);
    g.fillEllipse (c.x - r * 1.25f + 2, c.y - r * 1.25f + 4, r * 2.5f, r * 2.5f);
}

// =================================================================== look and feel
Co2LookAndFeel::Co2LookAndFeel()
{
    setColour (TooltipWindow::backgroundColourId, Colour (0xff1d1e20));
    setColour (TooltipWindow::textColourId, theme::bayInk);
    setColour (TooltipWindow::outlineColourId, theme::accent);
    setColour (PopupMenu::backgroundColourId, Colour (0xff1d1e20));
    setColour (PopupMenu::textColourId, theme::bayInk);
    setColour (PopupMenu::highlightedBackgroundColourId, theme::accent);
    setColour (PopupMenu::headerTextColourId, theme::amber);
    setColour (Label::textColourId, theme::bayInk);
    setColour (TextEditor::backgroundColourId, Colour (0xff1d1e20));
    setColour (TextEditor::textColourId, theme::bayInk);
    setColour (AlertWindow::backgroundColourId, Colour (0xff24262a));
    setColour (AlertWindow::textColourId, theme::bayInk);
    setColour (TextButton::buttonColourId, Colour (0xff3a3c40));
    setColour (ComboBox::backgroundColourId, Colour (0xff1d1e20));
}

// small matrix knob
void Co2LookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    const Point<float> c ((float) x + w * 0.5f, (float) y + h * 0.5f);
    const float r = jmin (w, h) * 0.5f - 7.0f;
    const float ang = a0 + pos * (a1 - a0);
    const float mid = (a0 + a1) * 0.5f;
    const bool bip = dynamic_cast<SmallKnob*> (&s) ? static_cast<SmallKnob&> (s).bipolar : false;
    g.setColour (Colours::white.withAlpha (0.12f));
    Path track; track.addCentredArc (c.x, c.y, r + 4, r + 4, 0, a0, a1, true);
    g.strokePath (track, PathStrokeType (2.0f));
    Path arc;
    if (bip) arc.addCentredArc (c.x, c.y, r + 4, r + 4, 0, jmin (mid, ang), jmax (mid, ang), true);
    else arc.addCentredArc (c.x, c.y, r + 4, r + 4, 0, a0, ang, true);
    g.setColour (theme::amber);
    g.strokePath (arc, PathStrokeType (2.4f, PathStrokeType::curved, PathStrokeType::rounded));
    ColourGradient body (Colour (0xff45474c), c.x - r * 0.5f, c.y - r * 0.8f, Colour (0xff0e0f11), c.x + r * 0.5f, c.y + r, false);
    g.setGradientFill (body);
    g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
    g.setColour (Colour (0xfff2efe6));
    g.drawLine (Line<float> (polar (c, r * 0.2f, ang), polar (c, r - 1.0f, ang)), 2.0f);
}

// =================================================================== encoder knob
EncoderKnob::EncoderKnob (const layout::KnobDef& d) : def (d)
{
    const int m = d.style == layout::Big ? 16 : 14;
    const int size = (int) (d.r * 2) + m * 2;
    setBounds ((int) (d.x - size / 2.0f), (int) (d.y - size / 2.0f), size, size);
}

void EncoderKnob::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const Point<float> c = b.getCentre();
    const float r = def.r;
    const float a0 = MathConstants<float>::pi * (7.0f / 6.0f), a1 = MathConstants<float>::pi * (17.0f / 6.0f);
    const float pos = jlimit (0.0f, 1.0f, frac);
    const float va = a0 + pos * (a1 - a0);

    // value ring: LED dots, as on the hardware's endless encoders
    if (showValue && def.style != layout::Encoder)
    {
        const int dots = def.style == layout::Big ? 31 : 21;
        for (int i = 0; i < dots; ++i)
        {
            const float a = a0 + (a1 - a0) * i / (float) (dots - 1);
            const float t = (float) i / (float) (dots - 1);
            bool on;
            if (bipolar) on = (t >= 0.5f && t <= pos + 0.001f) || (t <= 0.5f && t >= pos - 0.001f);
            else on = t <= pos + 0.001f;
            const auto p = polar (c, r + (def.style == layout::Big ? 10.0f : 8.5f), a);
            const float dr = on ? 1.9f : 1.2f;
            g.setColour (on ? theme::accent : theme::ink.withAlpha (0.35f));
            g.fillEllipse (p.x - dr, p.y - dr, dr * 2, dr * 2);
        }
    }

    drawShadow (g, c, r);
    if (def.style == layout::Big || def.style == layout::Encoder)
    {
        // machined aluminium skirt with knurling, black cap
        ColourGradient skirt (Colour (0xfff4f4f2), c.x - r * 0.6f, c.y - r * 0.8f, Colour (0xff86888c), c.x + r * 0.7f, c.y + r, false);
        g.setGradientFill (skirt);
        g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
        g.setColour (Colour (0xff505256).withAlpha (0.55f));
        for (int i = 0; i < 60; ++i)
        {
            const float a = i * MathConstants<float>::twoPi / 60.0f + ang;
            g.drawLine (Line<float> (polar (c, r * 0.86f, a), polar (c, r - 0.5f, a)), 0.8f);
        }
        const float cr = r * 0.74f;
        ColourGradient cap (Colour (0xff3b3d42), c.x - cr * 0.5f, c.y - cr * 0.7f, Colour (0xff101114), c.x + cr * 0.5f, c.y + cr, false);
        g.setGradientFill (cap);
        g.fillEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2);
        g.setColour (Colours::white.withAlpha (0.08f));
        g.drawEllipse (c.x - cr + 1, c.y - cr + 1, cr * 2 - 2, cr * 2 - 2, 1.0f);
        g.setColour (theme::accent);
        const float ia = def.style == layout::Encoder ? ang : va;
        g.drawLine (Line<float> (polar (c, cr * 0.25f, ia), polar (c, r - 1.5f, ia)), 3.0f);
    }
    else
    {
        // black phenolic body with a satin top and a copper index dot
        ColourGradient body (Colour (0xff45474c), c.x - r * 0.5f, c.y - r * 0.8f, Colour (0xff0e0f11), c.x + r * 0.5f, c.y + r, false);
        g.setGradientFill (body);
        g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
        const float tr = r * 0.78f;
        ColourGradient top (Colour (0xff2f3135), c.x, c.y - tr, Colour (0xff1a1b1e), c.x, c.y + tr, false);
        g.setGradientFill (top);
        g.fillEllipse (c.x - tr, c.y - tr, tr * 2, tr * 2);
        g.setColour (Colours::white.withAlpha (0.06f));
        g.drawEllipse (c.x - tr, c.y - tr, tr * 2, tr * 2, 1.0f);
        g.setColour (Colour (0xfff2efe6));
        g.drawLine (Line<float> (polar (c, tr * 0.2f, va), polar (c, tr - 1.0f, va)), 2.4f);
        const auto dot = polar (c, r * 0.9f, va);
        g.setColour (theme::accent);
        g.fillEllipse (dot.x - 2.2f, dot.y - 2.2f, 4.4f, 4.4f);
    }
}

void EncoderKnob::mouseDown (const MouseEvent& e)
{
    acc = 0.0f;
    lastY = e.position.y;
    if (onTouch) onTouch();
}

void EncoderKnob::mouseDrag (const MouseEvent& e)
{
    const float dy = lastY - e.position.y;
    lastY = e.position.y;
    acc += dy / (e.mods.isShiftDown() ? pxPerStep * 4.0f : pxPerStep);
    const int steps = (int) acc;
    if (steps != 0)
    {
        acc -= (float) steps;
        ang += steps * 0.12f;
        if (onDelta) onDelta (steps);
        repaint();
    }
}

void EncoderKnob::mouseUp (const MouseEvent&) { if (onRelease) onRelease(); }
void EncoderKnob::mouseDoubleClick (const MouseEvent&) { if (onReset) onReset(); }

void EncoderKnob::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    const int s = w.deltaY > 0 ? 1 : (w.deltaY < 0 ? -1 : 0);
    if (s == 0) return;
    if (onTouch) onTouch();
    ang += s * 0.12f;
    if (onDelta) onDelta (s);
    repaint();
}

// =================================================================== buttons
void PanelButton::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const Point<float> c (b.getCentreX(), b.getBottom() - 17.0f);
    const float r = 14.0f;
    // LED above the button
    {
        const Point<float> l (c.x, c.y - 22.0f);
        g.setColour (Colour (0xff141517));
        g.fillEllipse (l.x - 4.5f, l.y - 4.5f, 9, 9);
        const Colour lc = lit ? ledColour : ledColour.withBrightness (0.2f);
        if (lit) { g.setColour (lc.withAlpha (0.35f)); g.fillEllipse (l.x - 7, l.y - 7, 14, 14); }
        g.setColour (lc);
        g.fillEllipse (l.x - 3, l.y - 3, 6, 6);
    }
    ColourGradient bez (Colour (0xffe6e6e3), c.x, c.y - r, Colour (0xff7d7f83), c.x, c.y + r, false);
    g.setGradientFill (bez);
    g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
    g.setColour (Colours::black.withAlpha (0.25f));
    g.drawEllipse (c.x - r, c.y - r, r * 2, r * 2, 0.8f);
    const float cr = r * 0.74f;
    const float off = down ? 1.0f : 0.0f;
    const Colour capC (def.cap);
    const Colour hi = down ? capC.darker (0.25f) : capC.brighter (0.35f);
    ColourGradient cap (hi, c.x, c.y - cr, capC.darker (0.6f), c.x, c.y + cr, false);
    g.setGradientFill (cap);
    g.fillEllipse (c.x - cr, c.y - cr + off, cr * 2, cr * 2);
    g.setColour (Colours::white.withAlpha (down ? 0.05f : 0.16f));
    g.drawEllipse (c.x - cr + 1, c.y - cr + 1 + off, cr * 2 - 2, cr * 2 - 2, 1.0f);
}

void PanelButton::mouseDown (const MouseEvent&) { down = true; if (onChange) onChange (true); repaint(); }
void PanelButton::mouseUp (const MouseEvent&) { if (! down) return; down = false; if (onChange) onChange (false); repaint(); }

// =================================================================== joystick
void Joystick::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto c = b.getCentre();
    const float R = b.getWidth() * 0.5f - 4.0f;
    // gate plate
    ColourGradient plate (Colour (0xff3a3c40), c.x, c.y - R, Colour (0xff16171a), c.x, c.y + R, false);
    g.setGradientFill (plate);
    g.fillEllipse (c.x - R, c.y - R, R * 2, R * 2);
    g.setColour (Colours::white.withAlpha (0.1f));
    g.drawEllipse (c.x - R + 2, c.y - R + 2, R * 2 - 4, R * 2 - 4, 1.0f);
    g.setColour (Colours::white.withAlpha (0.08f));
    g.drawLine (c.x - R + 8, c.y, c.x + R - 8, c.y, 1.0f);
    g.drawLine (c.x, c.y - R + 8, c.x, c.y + R - 8, 1.0f);
    // stick
    const float travel = R - 16.0f;
    const Point<float> k (c.x + x * travel, c.y - y * travel);
    g.setColour (Colours::black.withAlpha (0.4f));
    g.drawLine (c.x, c.y, k.x, k.y, 7.0f);
    g.setColour (Colour (0xffa9abaf));
    g.drawLine (c.x, c.y, k.x, k.y, 4.0f);
    drawShadow (g, k, 12.0f);
    ColourGradient ball (Colour (0xfff4f4f2), k.x - 5, k.y - 7, Colour (0xff6e7074), k.x + 6, k.y + 9, true);
    g.setGradientFill (ball);
    g.fillEllipse (k.x - 12, k.y - 12, 24, 24);
    if (locked)
    {
        g.setColour (theme::accent);
        g.drawEllipse (k.x - 13, k.y - 13, 26, 26, 1.5f);
    }
}

void Joystick::set (float nx, float ny)
{
    const float len = std::sqrt (nx * nx + ny * ny);
    if (len > 1.0f) { nx /= len; ny /= len; }
    x = nx; y = ny;
    if (onMove) onMove (x, y);
    repaint();
}

void Joystick::fromMouse (Point<float> p)
{
    const auto b = getLocalBounds().toFloat();
    const float travel = b.getWidth() * 0.5f - 20.0f;
    set ((p.x - b.getCentreX()) / travel, (b.getCentreY() - p.y) / travel);
}

void Joystick::mouseDown (const MouseEvent& e) { fromMouse (e.position); }
void Joystick::mouseDrag (const MouseEvent& e) { fromMouse (e.position); }
void Joystick::mouseUp (const MouseEvent&) { if (! locked) set (0, 0); }

// =================================================================== keyboard
void Co2Keyboard::drawWhiteNote (int, Graphics& g, Rectangle<float> area, bool isDown, bool isOver, Colour, Colour)
{
    auto r = area.reduced (0.6f, 0);
    g.setGradientFill (ColourGradient (Colour (isDown ? 0xffd9d2c2 : 0xfff6f3ec), r.getX(), r.getY(),
                                       Colour (isDown ? 0xffc2b9a6 : 0xffe2ddd2), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 2.5f);
    if (isDown) { g.setColour (theme::accent.withAlpha (0.8f)); g.fillRect (r.removeFromBottom (5.0f)); }
    else if (isOver) { g.setColour (theme::accent.withAlpha (0.12f)); g.fillRoundedRectangle (area.reduced (0.6f, 0), 2.5f); }
    g.setColour (Colour (0xff9a958a));
    g.drawRoundedRectangle (area.reduced (0.6f, 0), 2.5f, 0.8f);
}

void Co2Keyboard::drawBlackNote (int, Graphics& g, Rectangle<float> area, bool isDown, bool isOver, Colour)
{
    auto r = area.withTrimmedBottom (2.0f);
    g.setGradientFill (ColourGradient (Colour (isDown ? 0xff4a4b50 : 0xff2e2f33), r.getX(), r.getY(),
                                       Colour (0xff0d0e10), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 2.0f);
    if (isDown) { g.setColour (theme::accent); g.fillRect (r.removeFromBottom (4.0f).reduced (2.0f, 0)); }
    else if (isOver) { g.setColour (Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (area, 2.0f); }
}
