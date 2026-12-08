// CO2 — by byte
// Faceplate artwork: enamel panel, section frames, legends (white = plain, blue = SHIFT,
// brown = PATCH layer), the dark lower deck and the brand strip.
#include "Faceplate.h"
#include "Controls.h"

using namespace juce;

namespace
{
void txt (Graphics& g, const String& s, float cx, float cy, float size, Colour c, bool bold = true,
          Justification j = Justification::centred, float w = 160.0f)
{
    g.setColour (c);
    g.setFont (theme::font (size, bold));
    Rectangle<float> r;
    if (j == Justification::centredLeft) r = { cx, cy - size, w, size * 2 };
    else if (j == Justification::centredRight) r = { cx - w, cy - size, w, size * 2 };
    else r = { cx - w / 2, cy - size, w, size * 2 };
    g.drawText (s, r, j, false);
}

void frame (Graphics& g, Rectangle<float> r, const String& title)
{
    g.setColour (Colours::white.withAlpha (0.35f));
    g.drawRoundedRectangle (r.translated (0.8f, 0.8f), 9.0f, 1.2f);
    g.setColour (theme::ink.withAlpha (0.45f));
    g.drawRoundedRectangle (r, 9.0f, 1.2f);
    if (title.isNotEmpty())
    {
        g.setFont (theme::font (9.5f, true));
        const float tw = (float) GlyphArrangement::getStringWidthInt (g.getCurrentFont(), title) + 14.0f;
        const Rectangle<float> tab (r.getCentreX() - tw / 2, r.getY() - 6.0f, tw, 12.0f);
        g.setGradientFill (ColourGradient (theme::panelTop, 0, 0, theme::panelBot, 0, (float) layout::PanelH, false));
        g.fillRect (tab);
        txt (g, title, r.getCentreX(), r.getY(), 9.5f, theme::ink);
    }
}
} // namespace

void paintFaceplate (Graphics& g)
{
    const float W = (float) layout::W, PH = (float) layout::PanelH;

    // ---- enamel panel
    g.setGradientFill (ColourGradient (theme::panelTop, 0, 0, theme::panelBot, 0, PH, false));
    g.fillRect (0.0f, 0.0f, W, PH);
    Random rnd (7);
    for (int i = 0; i < 1100; ++i)
    {
        g.setColour ((rnd.nextBool() ? Colours::white : Colours::black).withAlpha (0.025f));
        const float y = rnd.nextFloat() * PH;
        g.drawHorizontalLine ((int) y, rnd.nextFloat() * W, rnd.nextFloat() * W);
    }
    g.setColour (Colour (0xff6e6a60));
    g.drawRect (0.0f, 0.0f, W, PH, 2.0f);

    for (const auto& f : layout::frames) frame (g, { f.x, f.y, f.w, f.h }, f.title);

    // ---- knob legends
    for (const auto& k : layout::knobs)
    {
        const float ly = k.y + k.r + (k.style == layout::Big ? 22.0f : 18.0f);
        txt (g, k.label, k.x, ly, 8.8f, theme::ink);
        if (*k.shift) txt (g, k.shift, k.x, ly + 10.5f, 7.6f, theme::shiftInk);
        if (*k.patch) txt (g, k.patch, k.x, k.y - k.r - (k.style == layout::Big ? 19.0f : 16.0f), 7.2f, theme::patchInk);
    }
    // ---- button legends
    for (const auto& b : layout::buttons)
    {
        txt (g, b.label, b.x, b.y + 23.0f, 7.8f, theme::ink, true, Justification::centred, 80.0f);
        if (*b.shift) txt (g, b.shift, b.x, b.y + 32.5f, 7.0f, theme::shiftInk, true, Justification::centred, 80.0f);
    }

    // group captions
    txt (g, "OSC 1", 485, 24, 8.5f, theme::inkSoft);
    txt (g, "OSC 2", 641, 24, 8.5f, theme::inkSoft);
    g.setColour (theme::ink.withAlpha (0.3f));
    g.drawLine (563, 30, 563, 60, 1.0f);
    txt (g, "MOD SLOT", 742, 290, 8.0f, theme::inkSoft);
    txt (g, "SOURCES: HOLD + TURN A KNOB", 610, 278, 6.8f, theme::inkSoft, true, Justification::centred, 220.0f);
    txt (g, "JOYSTICK", 102, 270, 8.0f, theme::inkSoft);
    txt (g, "ANIM / QUICK RECALL", 1200, 290, 7.5f, theme::inkSoft, true, Justification::centred, 200.0f);

    // OLED bezel
    {
        const Rectangle<float> o (layout::oledX - 8, layout::oledY - 8, layout::oledW + 16, layout::oledH + 16);
        g.setColour (Colours::black.withAlpha (0.25f));
        g.fillRoundedRectangle (o.translated (1.5f, 2.5f), 6.0f);
        g.setGradientFill (ColourGradient (Colour (0xff34373a), o.getX(), o.getY(), Colour (0xff1b1c1e), o.getX(), o.getBottom(), false));
        g.fillRoundedRectangle (o, 6.0f);
    }

    // ---- brand (lower right frame)
    {
        const float bx = 1362, by = 282;
        g.setColour (theme::ink);
        g.setFont (theme::font (40.0f, true));
        g.drawText ("CO", Rectangle<float> (bx, by - 16, 66, 44), Justification::centredLeft);
        g.setFont (theme::font (20.0f, true));
        g.drawText ("2", Rectangle<float> (bx + 60, by + 2, 20, 30), Justification::centredLeft);
        g.fillRect (bx + 86, by - 8, 2.0f, 34.0f);
        txt (g, "8-VOICE EXPERIMENTAL", bx + 96, by + 1, 8.5f, theme::ink, true, Justification::centredLeft);
        txt (g, "DIGITAL SYNTHESIZER", bx + 96, by + 13, 8.5f, theme::ink, true, Justification::centredLeft);
        const Rectangle<float> m (1550, by + 32, 90, 24);
        g.fillRoundedRectangle (m, 5.0f);
        g.setColour (theme::panelTop);
        g.setFont (Font (FontOptions (Font::getDefaultMonospacedFontName(), 14.0f, Font::bold)));
        g.drawText ("[byte]", m, Justification::centred);
    }

    // ---- lower deck (dark plate)
    const Rectangle<float> deck (0, PH, W, (float) layout::H - PH);
    g.setGradientFill (ColourGradient (Colour (0xff34373a), 0, PH, Colour (0xff1f2123), 0, (float) layout::H, false));
    g.fillRect (deck);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawLine (0, PH + 1, W, PH + 1, 2.0f);
}
