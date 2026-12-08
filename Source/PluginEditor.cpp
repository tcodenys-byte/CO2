// CO2 — by byte
#include "PluginEditor.h"
#include "ui/Faceplate.h"
#include "engine/Osc.h"
#include "engine/Mod.h"
#if JucePlugin_Build_Standalone
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

using namespace juce;
using namespace co2;
using namespace layout;

namespace
{
const Colour oledBg (0xff0b0b0c), oledInk (0xffffb43a), oledDim (0xff7a5a22);
Font mono (float size, bool bold = true) { return Font (FontOptions (Font::getDefaultMonospacedFontName(), size, bold ? Font::bold : Font::plain)); }

String valueText (int p, int v) { char b[64]; formatParam (p, v, b, 64); return b; }

const int lfoRate[3] = { P_LFO1_RATE, P_LFO2_RATE, P_LFO3_RATE };
const int lfoDepth[3] = { P_LFO1_DEPTH, P_LFO2_DEPTH, P_LFO3_DEPTH };
const int lfoShape[3] = { P_LFO1_SHAPE, P_LFO2_SHAPE, P_LFO3_SHAPE };
const int lfoTrans[3] = { P_LFO1_TRANS, P_LFO2_TRANS, P_LFO3_TRANS };
const int lfoSync[3] = { P_LFO1_SYNC, P_LFO2_SYNC, P_LFO3_SYNC };
const int lfoMode[3] = { P_LFO1_MODE, P_LFO2_MODE, P_LFO3_MODE };
const int egBase[3] = { P_FEG_A, P_AEG_A, P_MEG_A };
const int egAmt[3] = { P_FEG_AMT, P_AEG_AMT, P_MEG_AMT };
const int egType[3] = { P_FEG_TYPE, P_AEG_TYPE, P_MEG_TYPE };

constexpr int SET_BASE = -2;   // settings are encoded as SET_BASE - id
inline int setCode (int id) { return SET_BASE - id; }
inline bool isSetting (int code) { return code <= SET_BASE; }
inline int setId (int code) { return SET_BASE - code; }
} // namespace

// =================================================================== OLED
void Oled::paint (Graphics& g) { panel.paintOled (g, getLocalBounds().toFloat()); }

// =================================================================== matrix cell
MatrixCell::MatrixCell (Co2Processor& p, int s, int fixed) : proc (p), slot (s), fixedParam (fixed)
{
    addAndMakeVisible (knob);
    const int prm = slot >= 0 ? P_S1_DEP + slot * 3 : fixedParam;
    att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, Co2Processor::paramId (prm), knob);
    knob.bipolar = kParams[prm].kind == K_BI;
    knob.setDoubleClickReturnValue (true, (double) kParams[prm].def);
    knob.setPopupDisplayEnabled (true, true, nullptr, 1000);
    refresh();
}

void MatrixCell::resized()
{
    auto b = getLocalBounds();
    topR = b.removeFromTop (22);
    botR = b.removeFromBottom (22);
    knob.setBounds (b.withSizeKeepingCentre (58, 58));
}

void MatrixCell::refresh()
{
    String t, bo;
    if (slot >= 0)
    {
        t = kDestShort[jlimit (0, NumDests - 1, proc.getValue (P_S1_DST + slot * 3))];
        bo = kSourceShort[jlimit (0, NumSources, proc.getValue (P_S1_SRC + slot * 3))];
    }
    else
    {
        switch (fixedParam)
        {
            case P_NOTE_CUTOFF: t = "Cutoff"; bo = "Note"; break;
            case P_YP_LFO1: t = "LFO1-Depth"; bo = "Y+"; break;
            case P_AFT_CUTOFF: t = "Cutoff"; bo = "AftT"; break;
            default: t = "AEG-Depth"; bo = "Velo"; break;
        }
    }
    if (t != top || bo != bottom) { top = t; bottom = bo; repaint(); }
}

void MatrixCell::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (highlighted ? theme::accent.withAlpha (0.25f) : Colour (0xff17181a));
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (Colours::white.withAlpha (0.08f));
    g.drawRoundedRectangle (b, 6.0f, 1.0f);
    const bool fixed = slot < 0;
    g.setFont (theme::font (11.0f, true));
    g.setColour (fixed ? theme::bayInk.withAlpha (0.65f) : theme::bayInk);
    g.drawText (top, topR.reduced (4, 2), Justification::centred);
    g.setColour (fixed ? theme::amber.withAlpha (0.6f) : theme::amber);
    g.drawText (bottom, botR.reduced (4, 2), Justification::centred);
    if (! fixed)
    {
        g.setColour (Colours::white.withAlpha (0.25f));
        g.setFont (theme::font (8.0f, true));
        g.drawText (String (slot + 1), getLocalBounds().reduced (6, 4), Justification::topLeft);
    }
}

void MatrixCell::mouseDown (const MouseEvent& e)
{
    if (slot < 0) return;
    const bool isTop = topR.contains (e.getPosition());
    const bool isBot = botR.contains (e.getPosition());
    if (! isTop && ! isBot) return;
    PopupMenu m;
    if (isTop)
    {
        m.addSectionHeader ("Slot " + String (slot + 1) + " destination");
        const int cur = proc.getValue (P_S1_DST + slot * 3);
        PopupMenu osc, lfo, filt, env, fxm, other;
        for (int d = 0; d < NumDests; ++d)
        {
            if (! isDest (d)) continue;
            PopupMenu* sub = d <= 6 || d >= 61 ? &osc : d <= 18 ? &lfo : d <= 21 ? &filt : d <= 36 ? &env : d >= 39 && d <= 57 ? &fxm : &other;
            sub->addItem (100 + d, kDestNames[d], true, d == cur);
        }
        m.addSubMenu ("Oscillators", osc); m.addSubMenu ("LFOs", lfo); m.addSubMenu ("Filter", filt);
        m.addSubMenu ("Envelopes", env); m.addSubMenu ("Glide / Pitch", other); m.addSubMenu ("FX", fxm);
        m.addSeparator();
        m.addItem (99, "Clear slot");
    }
    else
    {
        m.addSectionHeader ("Slot " + String (slot + 1) + " source");
        const int cur = proc.getValue (P_S1_SRC + slot * 3);
        for (int s = 0; s < NumSources; ++s) m.addItem (300 + s, kSourceNames[s], true, s == cur);
        m.addSeparator();
        m.addItem (99, "Clear slot");
    }
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this), [this] (int r)
    {
        if (r == 99)
        {
            proc.setValue (P_S1_SRC + slot * 3, SRC_NONE);
            proc.setValue (P_S1_DST + slot * 3, DST_NONE);
            proc.setValue (P_S1_DEP + slot * 3, 63);
        }
        else if (r >= 300) proc.setValue (P_S1_SRC + slot * 3, r - 300);
        else if (r >= 100) proc.setValue (P_S1_DST + slot * 3, r - 100);
        refresh();
    });
}

// =================================================================== preset manager
PresetManager::PresetManager (Co2Processor& p) : proc (p)
{
    signature = proc.patchFolderSignature();
    refresh();
    startTimer (1500);   // pick up patches copied into the folders while the plugin is open
}

void PresetManager::timerCallback()
{
    const auto sig = proc.patchFolderSignature();
    if (sig != signature) rescan();
}

void PresetManager::rescan()
{
    proc.rescanPatches();
    signature = proc.patchFolderSignature();
    refresh();
}

Rectangle<int> PresetManager::bankR (int b) const { return { 8, 26 + b * 38, 74, 30 }; }
Rectangle<int> PresetManager::btnR (int i) const { return { getWidth() - 4 - (4 - i) * 70, 3, 66, 19 }; }
Rectangle<int> PresetManager::slotR (int s) const
{
    const int col = s / 10, row = s % 10;
    const float cw = (float) (getWidth() - 96) / 10.0f;
    return { 92 + (int) (col * cw), 26 + row * 19, (int) cw - 2, 18 };
}

void PresetManager::refresh()
{
    names.clear();
    for (int s = 0; s < 100; ++s) names.add (proc.nameForSlot (bank, s));
    repaint();
}

void PresetManager::paint (Graphics& g)
{
    g.setColour (Colour (0xff17181a));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
    g.setFont (theme::font (11.0f, true));
    g.setColour (theme::bayInk);
    g.drawText ("PRESET MANAGER", 8, 4, 200, 18, Justification::centredLeft);
    g.setColour (theme::bayInk.withAlpha (0.5f));
    g.setFont (theme::font (9.5f, false));
    int count = 0;
    for (int b = 0; b < Co2Processor::NumBanks; ++b) for (int s = 0; s < Co2Processor::SlotsPerBank; ++s) count += proc.hasSlot (b, s) ? 1 : 0;
    String info = String (count) + " patches";
    if (proc.unplacedPatches > 0) info << " (" << proc.unplacedPatches << " did not fit)";
    g.drawText (info + "   click: load   right-click: save / delete", 140, 4, 360, 18, Justification::centredLeft);

    for (int b = 0; b < 5; ++b)
    {
        const auto r = bankR (b).toFloat();
        g.setColour (b == bank ? theme::accent : Colour (0xff2c2e31));
        g.fillRoundedRectangle (r, 9.0f);
        g.setColour (theme::bayInk);
        g.setFont (theme::font (10.5f, true));
        g.drawText ("Bank " + String (b), r, Justification::centred);
    }
    static const char* btn[4] = { "IMPORT", "EXPORT", "SAVE", "FOLDER" };
    for (int i = 0; i < 4; ++i)
    {
        const auto r = btnR (i).toFloat();
        g.setColour (Colour (0xff3a3c40));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (theme::bayInk);
        g.setFont (theme::font (9.5f, true));
        g.drawText (btn[i], r, Justification::centred);
    }
    for (int s = 0; s < 100; ++s)
    {
        const auto r = slotR (s).toFloat();
        const bool cur = proc.currentBank == bank && proc.currentSlot == s;
        g.setColour (cur ? Colour (0xff1e1f22) : (s / 10) % 2 ? Colour (0xff2a5f9e) : Colour (0xff336fb0));
        if (names[s].isEmpty() && ! cur) g.setColour (Colour (0xff23272c));
        g.fillRect (r);
        g.setColour (cur ? theme::amber : Colours::white.withAlpha (names[s].isEmpty() ? 0.25f : 0.92f));
        g.setFont (theme::font (9.5f, cur));
        g.drawText (String (bank * 100 + s).paddedLeft ('0', 3) + "  " + names[s], r.reduced (3, 0), Justification::centredLeft, true);
    }
}

void PresetManager::mouseDown (const MouseEvent& e)
{
    const auto p = e.getPosition();
    for (int b = 0; b < 5; ++b) if (bankR (b).contains (p)) { bank = b; refresh(); return; }
    for (int i = 0; i < 4; ++i)
        if (btnR (i).contains (p))
        {
            if (i == 0) importDialog();
            else if (i == 1) exportDialog();
            else if (i == 2) { if (onSaveRequest) onSaveRequest(); }
            else proc.getBankFolder (bank).startAsProcess();
            return;
        }
    for (int s = 0; s < 100; ++s)
        if (slotR (s).contains (p))
        {
            if (e.mods.isPopupMenu())
            {
                PopupMenu m;
                m.addItem (1, "Save current patch here");
                const bool single = proc.hasSlot (bank, s) && proc.slotRef (bank, s).dumps == 1;
                m.addItem (2, "Delete (to recycle bin)", single);
                if (proc.hasSlot (bank, s)) m.addItem (3, "Show file: " + proc.slotRef (bank, s).file.getFileName());
                m.showMenuAsync (PopupMenu::Options(), [this, s] (int r)
                {
                    if (r == 1) proc.saveSlot (bank, s, proc.currentPresetName);
                    else if (r == 2) proc.deleteSlot (bank, s);
                    else if (r == 3) proc.slotRef (bank, s).file.revealToUser();
                    rescan();
                });
                return;
            }
            if (proc.hasSlot (bank, s)) { proc.loadSlot (bank, s); repaint(); }
            return;
        }
}

void PresetManager::mouseMove (const MouseEvent& e)
{
    String tip;
    for (int s = 0; s < 100; ++s)
        if (slotR (s).contains (e.getPosition()) && proc.hasSlot (bank, s))
        {
            const auto& r = proc.slotRef (bank, s);
            tip = String (bank * 100 + s).paddedLeft ('0', 3) + "  " + r.name + "\n" + r.file.getFileName()
                  + (r.dumps > 1 ? "  (patch " + String (r.dump + 1) + " of " + String (r.dumps) + ")" : String());
        }
    if (tip != getTooltip()) setTooltip (tip);
}

void PresetManager::importDialog()
{
    chooser = std::make_unique<FileChooser> ("Import Carbon8 .syx (patch or bank)", File::getSpecialLocation (File::userHomeDirectory), "*.syx");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectMultipleItems,
        [this] (const FileChooser& fc)
        {
            int total = 0;
            for (const auto& f : fc.getResults())
            {
                MemoryBlock mb;
                f.loadFileAsData (mb);
                if (mb.getSize() <= 140) { if (proc.loadSyxFile (f)) ++total; }   // single patch: load it
                else total += proc.importSyxBank (f, bank);
            }
            rescan();
            if (onMessage) onMessage (total > 0 ? "Imported " + String (total) + " patch" + (total > 1 ? "es" : "") : "No Carbon8 patch found");
        });
}

void PresetManager::exportDialog()
{
    chooser = std::make_unique<FileChooser> ("Export patch as Carbon8 .syx",
                                             File::getSpecialLocation (File::userDocumentsDirectory).getChildFile (proc.currentPresetName + ".syx"), "*.syx");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
        [this] (const FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == File()) return;
            if (! f.hasFileExtension ("syx")) f = f.withFileExtension ("syx");
            const bool ok = proc.saveSyxFile (f);
            if (onMessage) onMessage (ok ? "Exported " + f.getFileName() : "Export failed");
        });
}

// =================================================================== panel
Panel::Panel (Co2Processor& p) : proc (p)
{
    setSize (W, H);
    buildPages();

    for (const auto& d : layout::knobs)
    {
        auto* k = knobs.add (new EncoderKnob (d));
        const int id = d.id;
        k->onDelta = [this, id] (int s) { knobDelta (id, s); };
        k->onReset = [this, id] { knobReset (id); };
        k->onTouch = [this, id] { const int pr = paramFor (id); if (pr != -1) touch (pr); };
        k->setTooltip (String (d.label) + (*d.shift ? String (" | SHIFT: ") + d.shift : String())
                       + (*d.patch ? String (" | PATCH: ") + d.patch : String()) + "   (drag, wheel; shift-drag = fine; double-click = default)");
        if (d.style == Encoder) k->showValue = false;
        addAndMakeVisible (k);
    }
    for (const auto& d : layout::buttons)
    {
        auto* b = buttons.add (new PanelButton (d));
        b->setBounds ((int) d.x - 22, (int) d.y - 39, 44, 56);
        const int id = d.id;
        b->onChange = [this, id] (bool down) { buttonPressed (id, down); };
        b->setTooltip (String (d.label) + (*d.shift ? String (" | SHIFT: ") + d.shift : String()));
        addAndMakeVisible (b);
    }
    joystick.setBounds ((int) (joyX - joyR - 8), (int) (joyY - joyR - 8), (int) (joyR * 2 + 16), (int) (joyR * 2 + 16));
    joystick.onMove = [this] (float x, float y)
    {
        proc.pushCommand (Cmd_Joystick, (((int) std::lround (x * 1000.0f) + 1000) << 16) | ((int) std::lround (y * 1000.0f) + 1000));
    };
    addAndMakeVisible (joystick);
    oled.setBounds ((int) oledX, (int) oledY, (int) oledW, (int) oledH);
    addAndMakeVisible (oled);

    // mod matrix strip: 8 slots + 4 fixed routings
    const int cw = (W - 20) / 12;
    for (int i = 0; i < 12; ++i)
    {
        static const int fixed[4] = { P_NOTE_CUTOFF, P_YP_LFO1, P_AFT_CUTOFF, P_VELO_AEG };
        auto* c = cells.add (new MatrixCell (proc, i < 8 ? i : -1, i < 8 ? -1 : fixed[i - 8]));
        c->setBounds (10 + i * cw + (i >= 8 ? 6 : 0), MatrixY + 14, cw - (i >= 8 ? 6 : 0), MatrixH - 16);
        addAndMakeVisible (c);
    }

    keyboard.setAvailableRange (36, 72);
    keyboard.setBounds (10, DeckY + 22, 880, DeckH - 30);
    keyboard.setKeyWidth (880.0f / 22.0f);
    keyboard.setScrollButtonsVisible (false);
    keyboard.setColour (MidiKeyboardComponent::keyDownOverlayColourId, theme::accent);
    keyboard.setOctaveForMiddleC (4);
    keyboard.setWantsKeyboardFocus (false);
    kbState.addListener (this);
    addAndMakeVisible (keyboard);

    presets.setBounds (900, DeckY + 2, W - 910, DeckH - 6);
    presets.onMessage = [this] (const String& m) { message = m; messageTime = Time::getMillisecondCounter(); };
    presets.onSaveRequest = [this] { saveDialog(); };
    addAndMakeVisible (presets);

    proc.onPatchChanged = [this] { presets.refresh(); for (auto* c : cells) c->refresh(); };
    refreshButtons();
    if (const auto slot = SystemStats::getEnvironmentVariable ("CO2_LOAD_SLOT", {}); slot.isNotEmpty())
        proc.loadSlot (0, slot.getIntValue());
    startTimerHz (30);
}

Panel::~Panel()
{
    proc.onPatchChanged = nullptr;
    kbState.removeListener (this);
}

void Panel::paint (Graphics& g)
{
    if (faceCache.isNull())
    {
        faceCache = Image (Image::ARGB, W * 2, H * 2, true);
        Graphics ig (faceCache);
        ig.addTransform (AffineTransform::scale (2.0f));
        paintFaceplate (ig);
    }
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImage (faceCache, getLocalBounds().toFloat());
    g.setColour (theme::bayInk.withAlpha (0.55f));
    g.setFont (theme::font (10.0f, true));
    g.drawText ("MOD MATRIX  (click a destination or source to change it)", 14, MatrixY + 1, 400, 12, Justification::centredLeft);
    g.drawText ("FIXED ROUTINGS", 10 + 8 * ((W - 20) / 12) + 6, MatrixY + 1, 200, 12, Justification::centredLeft);
    g.drawText ("KEYBOARD  (C2 - C5, OCT -/+ shifts)", 14, DeckY + 4, 400, 14, Justification::centredLeft);
}

// ---------------------------------------------------------------- keyboard
void Panel::handleNoteOn (MidiKeyboardState*, int, int note, float vel)
{
    if (transposeLearn)
    {
        transposeLearn = false;
        proc.changeSetting (Set_Transpose, note - 60);
        message = "Transpose " + String (note - 60);
        messageTime = Time::getMillisecondCounter();
        return;
    }
    proc.pushCommand (Cmd_KeyOn, note | (jlimit (1, 127, (int) (vel * 127.0f)) << 8));
}

void Panel::handleNoteOff (MidiKeyboardState*, int, int note, float)
{
    proc.pushCommand (Cmd_KeyOff, note);
}

// ---------------------------------------------------------------- knob mapping
int Panel::paramFor (int k) const
{
    const int l = lfoSel, e = egSel, f = fxSel;
    switch (k)
    {
        case K_VOLUME:    return patchOn ? P_PATCH_GAIN : P_VOLUME;
        case K_LEVEL:     return P_OUT_LEVEL;
        case K_LFO_RATE:  return shiftOn ? lfoSync[l] : lfoRate[l];
        case K_LFO_DEPTH: return lfoDepth[l];
        case K_LFO_SHAPE: return patchOn ? lfoMode[l] : lfoShape[l];
        case K_LFO_TRANS: return lfoTrans[l];
        case K_CONTOUR1:  return patchOn ? P_PARAMB1 : shiftOn ? P_CORE1 : P_CONTOUR1;
        case K_TUNE1:     return shiftOn ? P_OSC1_FINE : P_OSC1_TUNE;
        case K_TUNE2:     return shiftOn ? P_OSC2_FINE : P_OSC2_TUNE;
        case K_CONTOUR2:  return patchOn ? P_PARAMB2 : shiftOn ? P_CORE2 : P_CONTOUR2;
        case K_LEVEL1:    return patchOn ? P_VINTAGE : shiftOn ? P_GLIDE : P_LEVEL1;
        case K_XMOD:      return patchOn ? P_FREE_RUN : shiftOn ? P_XCORE : P_XMOD;
        case K_LEVEL2:    return patchOn ? P_WIDTH : shiftOn ? P_DRIFT : P_LEVEL2;
        case K_CUTOFF:    return patchOn ? P_FILTER_TYPE : P_CUTOFF;
        case K_RESO:      return patchOn ? P_CUT_SCALING : P_RESO;
        case K_WARP:      return P_WARP;
        case K_EG_A:      return egBase[e] + 0;
        case K_EG_D:      return egBase[e] + 1;
        case K_EG_S:      return egBase[e] + 2;
        case K_EG_R:      return egBase[e] + 3;
        case K_EG_DEPTH:  return shiftOn ? egType[e] : egAmt[e];
        case K_FX_A:      return P_FX1_A + f * 7 + (shiftOn ? 3 : 0);
        case K_FX_B:      return P_FX1_B + f * 7 + (shiftOn ? 3 : 0);
        case K_FX_C:      return P_FX1_C + f * 7 + (shiftOn ? 3 : 0);
        case K_FX_TYPE:   return patchOn ? P_FX_SYNC : shiftOn ? P_FX_MODE : P_FX1_TYPE + f * 7;
        case K_MOD_DEPTH: return P_S1_DEP + slotSel * 3;
        case K_ARP_DIV:   return patchOn ? P_ARP_OCT : shiftOn ? P_ARP_DIR : P_ARP_DIV;
        case K_SWING:     return patchOn ? P_ARP_GATE : P_ARP_SWING;
        case K_TEMPO:     return patchOn ? P_CHORD_INV : shiftOn ? setCode (Set_SeqLength) : setCode (Set_Tempo);
        default:          return -1;   // page / edit encoders
    }
}

int Panel::destForParam (int p)
{
    switch (p)
    {
        case P_CONTOUR1: return D_CONTOUR1; case P_CONTOUR2: return D_CONTOUR2;
        case P_PARAMB1: return D_PARAMB1; case P_PARAMB2: return D_PARAMB2; case P_XMOD: return D_XMOD;
        case P_LEVEL1: return D_LEVEL1; case P_LEVEL2: return D_LEVEL2; case P_OSC_MIX: return D_MIX;
        case P_OSC1_TUNE: case P_OSC1_FINE: return D_PITCH1;
        case P_OSC2_TUNE: case P_OSC2_FINE: return D_PITCH2;
        case P_LFO1_RATE: return D_LFO1_RATE; case P_LFO2_RATE: return D_LFO2_RATE; case P_LFO3_RATE: return D_LFO3_RATE;
        case P_LFO1_SHAPE: return D_LFO1_SHAPE; case P_LFO2_SHAPE: return D_LFO2_SHAPE; case P_LFO3_SHAPE: return D_LFO3_SHAPE;
        case P_LFO1_DEPTH: return D_LFO1_DEPTH; case P_LFO2_DEPTH: return D_LFO2_DEPTH; case P_LFO3_DEPTH: return D_LFO3_DEPTH;
        case P_LFO1_TRANS: return D_LFO1_TRANS; case P_LFO2_TRANS: return D_LFO2_TRANS; case P_LFO3_TRANS: return D_LFO3_TRANS;
        case P_CUTOFF: return D_CUTOFF; case P_RESO: return D_RESO; case P_WARP: return D_WARP;
        case P_FEG_A: return D_FEG_A; case P_FEG_D: return D_FEG_D; case P_FEG_S: return D_FEG_S; case P_FEG_R: return D_FEG_R; case P_FEG_AMT: return D_FEG_AMT;
        case P_AEG_A: return D_AEG_A; case P_AEG_D: return D_AEG_D; case P_AEG_S: return D_AEG_S; case P_AEG_R: return D_AEG_R; case P_AEG_AMT: return D_AEG_AMT;
        case P_MEG_A: return D_MEG_A; case P_MEG_D: return D_MEG_D; case P_MEG_S: return D_MEG_S; case P_MEG_R: return D_MEG_R; case P_MEG_AMT: return D_MEG_AMT;
        case P_GLIDE: return D_GLIDE;
        case P_OUT_LEVEL: return D_FX_AMOUNT;
        default: break;
    }
    for (int s = 0; s < 3; ++s)
        if (p > P_FX1_TYPE + s * 7 && p <= P_FX1_TYPE + s * 7 + 6) return D_FX1_A + s * 6 + (p - P_FX1_TYPE - s * 7 - 1);
    return -1;
}

void Panel::touch (int code)
{
    lastTouched = code;
    touchTime = Time::getMillisecondCounter();
    menuOn = false;
}

void Panel::changeParam (int p, int delta)
{
    const int v = jlimit (0, kParams[p].max, proc.getValue (p) + delta);
    proc.setValue (p, v);
    if (seqRec && v < 256) proc.pushCommand (Cmd_Anim, (p << 8) | v);
    if (p == P_FREE_RUN || (p >= P_S1_SRC && p <= P_S8_DEP)) for (auto* c : cells) c->refresh();
}

void Panel::knobDelta (int k, int steps)
{
    if (k == K_PAGE)
    {
        menuOn = true;
        menuIndex = (menuIndex + steps + flatCount() * 64) % flatCount();
        touchTime = Time::getMillisecondCounter();
        return;
    }
    if (k == K_EDIT)
    {
        if (menuOn)
        {
            int pg, en; flatToPage (menuIndex, pg, en);
            const int code = pages[(size_t) pg].entries[(size_t) en];
            if (isSetting (code)) changeSetting (setId (code), steps);
            else changeParam (code, steps);
            touchTime = Time::getMillisecondCounter();
        }
        else stepPreset (steps > 0 ? 1 : -1);
        return;
    }
    const int code = paramFor (k);
    if (code == -1) return;

    // mod assign: a source is armed and the knob's parameter is a destination
    if (assignSource >= 0 && ! isSetting (code))
    {
        const int dst = destForParam (code);
        if (dst >= 0)
        {
            int slot = -1;
            for (int s = 0; s < 8; ++s)
                if (proc.getValue (P_S1_SRC + s * 3) == assignSource && proc.getValue (P_S1_DST + s * 3) == dst) slot = s;
            for (int s = 0; s < 8 && slot < 0; ++s)
                if (proc.getValue (P_S1_SRC + s * 3) == SRC_NONE || proc.getValue (P_S1_DST + s * 3) == DST_NONE) slot = s;
            if (slot < 0) { message = "All 8 mod slots in use"; messageTime = Time::getMillisecondCounter(); return; }
            proc.setValue (P_S1_SRC + slot * 3, assignSource);
            proc.setValue (P_S1_DST + slot * 3, dst);
            changeParam (P_S1_DEP + slot * 3, steps);
            slotSel = slot;
            touch (P_S1_DEP + slot * 3);
            for (auto* c : cells) c->refresh();
            return;
        }
    }
    touch (code);
    if (isSetting (code)) changeSetting (setId (code), steps);
    else changeParam (code, steps);
}

void Panel::knobReset (int k)
{
    const int code = paramFor (k);
    if (code < 0) return;
    touch (code);
    proc.setValue (code, kParams[code].def);
}

// ---------------------------------------------------------------- settings
int Panel::settingValue (int id) const
{
    const auto& s = proc.uiSettings;
    switch (id)
    {
        case Set_MidiChannel: return s.midiChannel;
        case Set_Velocity: return s.velocityOn;
        case Set_Latch: return s.sustainLatch;
        case Set_Transpose: return s.transpose;
        case Set_Tempo: return (int) s.tempo;
        case Set_FollowHost: return s.followHost;
        case Set_XYLock: return s.xyLock;
        case Set_SeqLength: return s.seqLengthBars;
        case Set_SeqQuantize: return s.seqQuantize;
        case Set_SeqTranspose: return s.seqTranspose;
        case Set_SeqMute: return s.seqMuted;
        default: return 0;
    }
}

void Panel::settingRange (int id, int& lo, int& hi) const
{
    lo = 0; hi = 1;
    if (id == Set_MidiChannel) hi = 16;
    else if (id == Set_Transpose) { lo = -24; hi = 24; }
    else if (id == Set_Tempo) { lo = 30; hi = 300; }
    else if (id == Set_SeqLength) { lo = 1; hi = 16; }
}

void Panel::changeSetting (int id, int delta)
{
    int lo, hi;
    settingRange (id, lo, hi);
    proc.changeSetting (id, jlimit (lo, hi, settingValue (id) + delta));
}

String Panel::settingName (int id) const
{
    static const char* n[] = { "MIDI Channel", "Velocity", "Sustain Latch", "Transpose", "Tempo", "Follow Host",
                               "XY Lock", "Seq Length", "Seq Quantise", "Seq Key Transpose", "Seq Mute" };
    return n[jlimit (0, 10, id)];
}

String Panel::settingText (int id) const
{
    const int v = settingValue (id);
    switch (id)
    {
        case Set_MidiChannel: return v == 0 ? String ("Omni") : String (v);
        case Set_Transpose: return (v > 0 ? "+" : "") + String (v);
        case Set_Tempo: return String (v) + " BPM";
        case Set_SeqLength: return String (v) + (v == 1 ? " bar" : " bars");
        default: return v ? "On" : "Off";
    }
}

// ---------------------------------------------------------------- menu pages
void Panel::buildPages()
{
    auto range = [] (int a, int b) { std::vector<int> v; for (int i = a; i <= b; ++i) v.push_back (i); return v; };
    pages.push_back ({ "OSCILLATORS", { P_MIX_MODE, P_OSC_MIX, P_CORE1, P_CONTOUR1, P_PARAMB1, P_OSC1_TUNE, P_OSC1_FINE, P_LEVEL1, P_CORE2, P_CONTOUR2, P_PARAMB2,
                                         P_OSC2_TUNE, P_OSC2_FINE, P_LEVEL2, P_XCORE, P_XMOD, P_DRIFT, P_FREE_RUN, P_VINTAGE } });
    pages.push_back ({ "FILTER", { P_FILTER_TYPE, P_CUTOFF, P_RESO, P_WARP, P_CUT_SCALING, P_NOTE_CUTOFF, P_AFT_CUTOFF } });
    pages.push_back ({ "FILTER EG", { P_FEG_A, P_FEG_D, P_FEG_S, P_FEG_R, P_FEG_AMT, P_FEG_TYPE } });
    pages.push_back ({ "AMP EG", { P_AEG_A, P_AEG_D, P_AEG_S, P_AEG_R, P_AEG_AMT, P_AEG_TYPE, P_VELO_AEG } });
    pages.push_back ({ "MOD EG", { P_MEG_A, P_MEG_D, P_MEG_S, P_MEG_R, P_MEG_AMT, P_MEG_TYPE } });
    pages.push_back ({ "LFO 1", { P_LFO1_RATE, P_LFO1_SYNC, P_LFO1_DEPTH, P_LFO1_SHAPE, P_LFO1_TRANS, P_LFO1_MODE, P_YP_LFO1 } });
    pages.push_back ({ "LFO 2", { P_LFO2_RATE, P_LFO2_SYNC, P_LFO2_DEPTH, P_LFO2_SHAPE, P_LFO2_TRANS, P_LFO2_MODE } });
    pages.push_back ({ "LFO 3", { P_LFO3_RATE, P_LFO3_SYNC, P_LFO3_DEPTH, P_LFO3_SHAPE, P_LFO3_TRANS, P_LFO3_MODE } });
    pages.push_back ({ "MOD MATRIX", range (P_S1_SRC, P_S8_DEP) });
    pages.push_back ({ "SOURCE DEPTHS", range (P_DEP_NOTE, P_DEP_YM) });
    pages.push_back ({ "VOICE", { P_VOICE_MODE, P_GLIDE, P_OCTAVE, P_BEND, P_WIDTH, P_PATCH_GAIN } });
    pages.push_back ({ "ARP / CHORD", { P_ARP_ON, P_ARP_DIR, P_ARP_OCT, P_ARP_DIV, P_ARP_SWING, P_ARP_GATE, P_CHORD_INV } });
    pages.push_back ({ "FX", [] { std::vector<int> v { P_OUT_LEVEL, P_FX_MODE, P_FX_SYNC }; for (int p = P_FX1_TYPE; p <= P_FX3_F; ++p) v.push_back (p); return v; }() });
    pages.push_back ({ "SEQUENCER", { setCode (Set_Tempo), setCode (Set_FollowHost), setCode (Set_SeqLength), setCode (Set_SeqQuantize),
                                      setCode (Set_SeqTranspose), setCode (Set_SeqMute), P_LINKED_SEQ } });
    pages.push_back ({ "GLOBAL", { setCode (Set_MidiChannel), setCode (Set_Velocity), setCode (Set_Latch), setCode (Set_Transpose),
                                   setCode (Set_XYLock), P_VOLUME } });
}

int Panel::flatCount() const { int n = 0; for (auto& p : pages) n += (int) p.entries.size(); return n; }

void Panel::flatToPage (int flat, int& page, int& entry) const
{
    for (page = 0; page < (int) pages.size(); ++page)
    {
        if (flat < (int) pages[(size_t) page].entries.size()) { entry = flat; return; }
        flat -= (int) pages[(size_t) page].entries.size();
    }
    page = 0; entry = 0;
}

void Panel::stepPreset (int delta)
{
    int bank = proc.currentBank, slot = proc.currentSlot;
    for (int tries = 0; tries < 500; ++tries)
    {
        slot += delta;
        if (slot > 99) { slot = 0; bank = (bank + 1) % 5; }
        if (slot < 0) { slot = 99; bank = (bank + 4) % 5; }
        if (proc.hasSlot (bank, slot)) { proc.loadSlot (bank, slot); presets.bank = bank; presets.refresh(); return; }
    }
}

void Panel::saveDialog()
{
    auto* aw = new AlertWindow ("Save patch", "Name and location (bank 0-4, slot 0-99):", MessageBoxIconType::NoIcon);
    aw->addTextEditor ("name", proc.currentPresetName == "Init" ? String ("My Patch") : proc.currentPresetName, "Name");
    aw->addTextEditor ("bank", String (presets.bank), "Bank");
    int free = proc.currentSlot >= 0 && proc.currentBank == presets.bank ? proc.currentSlot : 0;
    if (proc.currentSlot < 0) while (free < 99 && proc.hasSlot (presets.bank, free)) ++free;
    aw->addTextEditor ("slot", String (free), "Slot");
    aw->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    aw->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    aw->enterModalState (true, ModalCallbackFunction::create ([this, aw] (int r)
    {
        if (r != 1) return;
        auto n = aw->getTextEditorContents ("name").trim();
        if (n.isEmpty()) n = "Untitled";
        const int b = jlimit (0, 4, aw->getTextEditorContents ("bank").getIntValue());
        const int s = jlimit (0, 99, aw->getTextEditorContents ("slot").getIntValue());
        proc.saveSlot (b, s, n.substring (0, 16));
        presets.bank = b;
        presets.rescan();
        message = "Saved " + String (b * 100 + s).paddedLeft ('0', 3);
        messageTime = Time::getMillisecondCounter();
    }), true);
}

// ---------------------------------------------------------------- buttons
void Panel::buttonPressed (int id, bool down)
{
    if (! down) return;
    auto flash = [this] (const String& m) { message = m; messageTime = Time::getMillisecondCounter(); };
    const bool sh = shiftOn, pa = patchOn;
    auto sourceButton = [&] (int src)
    {
        assignSource = assignSource == src ? -1 : src;
        flash (assignSource >= 0 ? String ("Assign ") + kSourceNames[src] + ": turn a knob" : String ("Assign off"));
    };
    switch (id)
    {
        case B_SHIFT: shiftOn = ! shiftOn; break;
        case B_PATCH: patchOn = ! patchOn; break;
        case B_LFO1: lfoSel = 0; touch (lfoRate[0]); break;
        case B_LFO23: lfoSel = sh ? 2 : (lfoSel == 1 ? 2 : 1); touch (lfoRate[lfoSel]); break;
        case B_FEG: egSel = 0; touch (egBase[0]); break;
        case B_AEG: egSel = 1; touch (egBase[1]); break;
        case B_MEG: egSel = 2; touch (egBase[2]); break;
        case B_FX1: case B_FX2: case B_FX3: fxSel = id - B_FX1; touch (P_FX1_TYPE + fxSel * 7); break;
        case B_PATCHSEQ: seqHome = ! seqHome; menuOn = false; lastTouched = -1; break;
        case B_SAVE:
            if (sh)
            {
                chooser = std::make_unique<FileChooser> ("Save patch as .syx", proc.getRootFolder().getChildFile (proc.currentPresetName + ".syx"), "*.syx");
                chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                    [this] (const FileChooser& fc) { auto f = fc.getResult(); if (f != File()) proc.saveSyxFile (f.withFileExtension ("syx")); });
            }
            else saveDialog();
            break;
        case B_INIT: proc.initPatch(); flash ("Init patch"); break;
        case B_RAND: proc.randomPatch(); flash ("Random patch"); break;
        case B_EDITBTN: menuOn = ! menuOn; touchTime = Time::getMillisecondCounter(); break;
        case B_XYLOCK:
            joystick.locked = ! joystick.locked;
            proc.changeSetting (Set_XYLock, joystick.locked);
            if (! joystick.locked) joystick.onMove (0, 0), joystick.x = joystick.y = 0;
            joystick.repaint();
            break;
        case B_XP: sourceButton (S_XP); break;
        case B_XM: sourceButton (S_XM); break;
        case B_YP: sourceButton (S_YP); break;
        case B_YM: sourceButton (S_YM); break;
        case B_AFTT: sourceButton (S_AFTT); break;
        case B_NOTE: sourceButton (S_NOTE); break;
        case B_EXPR: sourceButton (S_EXPR); break;
        case B_VELO:
            if (sh) { proc.changeSetting (Set_Velocity, ! proc.uiSettings.velocityOn); flash (proc.uiSettings.velocityOn ? "Velocity on" : "Velocity off"); }
            else sourceButton (S_VELO);
            break;
        case B_MODSLOT:
            if (sh)
            {
                proc.setValue (P_S1_SRC + slotSel * 3, SRC_NONE);
                proc.setValue (P_S1_DST + slotSel * 3, DST_NONE);
                proc.setValue (P_S1_DEP + slotSel * 3, 63);
                for (auto* c : cells) c->refresh();
                flash ("Slot " + String (slotSel + 1) + " cleared");
            }
            else { slotSel = (slotSel + 1) % 8; touch (P_S1_DEP + slotSel * 3); }
            break;
        case B_OCTM: changeParam (P_OCTAVE, -1); touch (P_OCTAVE); break;
        case B_OCTP: changeParam (P_OCTAVE, 1); touch (P_OCTAVE); break;
        case B_TRANSPOSE:
            if (proc.uiSettings.transpose != 0 && ! transposeLearn) { proc.changeSetting (Set_Transpose, 0); flash ("Transpose 0"); }
            else { transposeLearn = ! transposeLearn; flash (transposeLearn ? "Play a key to transpose (C3 = 0)" : "Transpose cancelled"); }
            break;
        case B_CHORD:
            if (sh || proc.ui().heldKeys.load() > 1) { proc.pushCommand (Cmd_ChordLearn, 1); chordOn = true; flash ("Chord learned"); }
            else { chordOn = ! chordOn; proc.pushCommand (Cmd_ChordOff, chordOn); flash (chordOn ? "Chord on (hold keys + CHORD to learn)" : "Chord off"); }
            break;
        case B_SUSTAIN: proc.changeSetting (Set_Latch, ! proc.uiSettings.sustainLatch); if (! proc.uiSettings.sustainLatch) proc.pushCommand (Cmd_Sustain, 0); break;
        case B_MONO: proc.setValue (P_VOICE_MODE, 0); touch (P_VOICE_MODE); break;
        case B_POLY: proc.setValue (P_VOICE_MODE, 1); touch (P_VOICE_MODE); break;
        case B_UNISON: { const int m = proc.getValue (P_VOICE_MODE); proc.setValue (P_VOICE_MODE, m == 2 ? 3 : m == 3 ? 4 : 2); touch (P_VOICE_MODE); break; }
        case B_STACK: { const int m = proc.getValue (P_VOICE_MODE); proc.setValue (P_VOICE_MODE, m == 5 ? 6 : 5); touch (P_VOICE_MODE); break; }
        case B_ARP:
            if (sh) { proc.changeSetting (Set_Latch, ! proc.uiSettings.sustainLatch); flash (proc.uiSettings.sustainLatch ? "Arp latch on" : "Arp latch off"); }
            else { proc.setValue (P_ARP_ON, proc.getValue (P_ARP_ON) ? 0 : 1); touch (P_ARP_ON); }
            break;
        case B_REST: proc.pushCommand (Cmd_SeqRest, 1); break;
        case B_RECORD:
            if (sh) { proc.pushCommand (Cmd_SeqClear, 1); flash ("Sequence cleared"); }
            else if (pa) { stepModeOn = ! stepModeOn; proc.pushCommand (Cmd_SeqStep, stepModeOn); flash (stepModeOn ? "Step entry: play notes, REST skips" : "Step entry off"); }
            else { seqRec = ! seqRec; proc.pushCommand (Cmd_SeqRecord, seqRec); }
            seqHome = true;
            break;
        case B_PLAY:
        {
            const bool on = ! proc.ui().seqPlaying.load();
            proc.pushCommand (Cmd_SeqPlay, on);
            if (! on) seqRec = false;
            seqHome = true;
            break;
        }
        case B_MUTE:
            if (sh) { proc.changeSetting (Set_SeqTranspose, ! proc.uiSettings.seqTranspose); flash (proc.uiSettings.seqTranspose ? "Keys transpose the sequence" : "Keys play over the sequence"); }
            else proc.changeSetting (Set_SeqMute, ! proc.uiSettings.seqMuted);
            break;
        case B_ANIM1: case B_ANIM2: case B_ANIM3: case B_ANIM4:
        {
            const int i = id - B_ANIM1;
            if (sh)
            {
                std::vector<uint8_t> rec (129);
                rec[128] = (uint8_t) proc.makePatchRecord (rec.data());
                proc.quickRecall[(size_t) i] = rec;
                proc.quickNames[(size_t) i] = proc.currentPresetName;
                flash ("Stored in Quick Recall " + String (i + 1));
            }
            else if (pa)
            {
                if (proc.quickRecall[(size_t) i].size() >= 128) proc.applyPatchRecord (proc.quickRecall[(size_t) i].data(), proc.quickNames[(size_t) i], proc.quickRecall[(size_t) i].size() > 128 ? proc.quickRecall[(size_t) i][128] : MODEL_CARBON);
                else flash ("Quick Recall " + String (i + 1) + " is empty (SHIFT + ANIM stores)");
            }
            else flash ("Anim lane " + String (i + 1) + ": turn knobs while recording");
            break;
        }
        default: break;
    }
    refreshButtons();
}

void Panel::refreshButtons()
{
    const int vm = proc.getValue (P_VOICE_MODE);
    const auto& s = proc.uiSettings;
    const bool blinkOn = (blink / 8) % 2 == 0;
    auto set = [this] (int id, bool on, Colour c = Colour (0xffff4a2a))
    {
        auto* b = buttons[id];
        if (b->lit != on || b->ledColour != c) { b->lit = on; b->ledColour = c; b->repaint(); }
    };
    const Colour green (0xff59e36b), blue (0xff4ab8ff), amberC (0xffffb43a);
    set (B_SHIFT, shiftOn, blue);
    set (B_PATCH, patchOn, amberC);
    set (B_LFO1, lfoSel == 0);
    set (B_LFO23, lfoSel > 0, lfoSel == 2 ? blue : Colour (0xffff4a2a));
    set (B_FEG, egSel == 0); set (B_AEG, egSel == 1); set (B_MEG, egSel == 2);
    set (B_FX1, fxSel == 0); set (B_FX2, fxSel == 1); set (B_FX3, fxSel == 2);
    set (B_PATCHSEQ, seqHome, Colours::white);
    set (B_MONO, vm == 0); set (B_POLY, vm == 1); set (B_UNISON, vm >= 2 && vm <= 4); set (B_STACK, vm >= 5);
    set (B_ARP, proc.getValue (P_ARP_ON) != 0, green);
    set (B_SUSTAIN, s.sustainLatch);
    set (B_TRANSPOSE, transposeLearn ? blinkOn : s.transpose != 0);
    set (B_CHORD, chordOn);
    set (B_VELO, assignSource == S_VELO ? blinkOn : false);
    set (B_AFTT, assignSource == S_AFTT && blinkOn); set (B_NOTE, assignSource == S_NOTE && blinkOn);
    set (B_EXPR, assignSource == S_EXPR && blinkOn);
    set (B_XP, assignSource == S_XP && blinkOn); set (B_XM, assignSource == S_XM && blinkOn);
    set (B_YP, assignSource == S_YP && blinkOn); set (B_YM, assignSource == S_YM && blinkOn);
    set (B_XYLOCK, joystick.locked, amberC);
    set (B_PLAY, proc.ui().seqPlaying.load(), green);
    set (B_RECORD, proc.ui().seqRecording.load() || (stepModeOn && blinkOn));
    set (B_MUTE, s.seqMuted);
    set (B_EDITBTN, menuOn, Colours::white);
    for (int i = 0; i < 4; ++i) set (B_ANIM1 + i, proc.quickRecall[(size_t) i].size() >= 128, amberC);
    set (B_MODSLOT, proc.getValue (P_S1_SRC + slotSel * 3) != SRC_NONE);
}

// ---------------------------------------------------------------- timer
void Panel::timerCallback()
{
    ++blink;
    for (auto* k : knobs)
    {
        const int code = paramFor (k->def.id);
        float f = 0.0f; bool bip = false;
        if (code >= 0) { f = (float) proc.getValue (code) / (float) jmax (1, kParams[code].max); bip = kParams[code].kind == K_BI || kParams[code].kind == K_FINE || kParams[code].kind == K_TUNE; }
        else if (isSetting (code)) { int lo, hi; settingRange (setId (code), lo, hi); f = (float) (settingValue (setId (code)) - lo) / (float) jmax (1, hi - lo); }
        k->pxPerStep = code >= 0 && kParams[code].max < 40 ? 10.0f : 3.0f;
        if (std::abs (f - k->frac) > 1e-4f || bip != k->bipolar) { k->frac = f; k->bipolar = bip; k->repaint(); }
    }
    for (int i = 0; i < cells.size(); ++i) { cells[i]->refresh(); const bool h = i == slotSel; if (cells[i]->highlighted != h) { cells[i]->highlighted = h; cells[i]->repaint(); } }
    refreshButtons();

    if (proc.currentPresetName != lastName) { lastName = proc.currentPresetName; presets.repaint(); }
    oled.repaint();

    // CO2_SNAPSHOT=file.png: render the panel to a PNG and quit (headless UI check)
    static int snap = SystemStats::getEnvironmentVariable ("CO2_SNAPSHOT", {}).isNotEmpty() ? 25 : -1;
    if (snap > 0 && --snap == 0)
    {
        const File f (SystemStats::getEnvironmentVariable ("CO2_SNAPSHOT", {}));
        auto img = createComponentSnapshot (getLocalBounds(), true, 1.0f);
        f.deleteFile();
        FileOutputStream os (f);
        if (os.openedOk()) PNGImageFormat().writeImageToStream (img, os);
        JUCEApplicationBase::quit();
    }
}

// ---------------------------------------------------------------- OLED
void Panel::paintOled (Graphics& g, Rectangle<float> r)
{
    g.setColour (oledBg);
    g.fillRoundedRectangle (r, 3.0f);
    auto a = r.reduced (6.0f, 4.0f);
    const uint32 now = Time::getMillisecondCounter();
    g.setColour (oledInk);

    auto drawWave = [&] (Rectangle<float> box, std::function<float (float)> fn)
    {
        Path p;
        for (int i = 0; i <= 120; ++i)
        {
            const float t = (float) i / 120.0f;
            const float y = jlimit (-1.0f, 1.0f, fn (t));
            const Point<float> pt (box.getX() + t * box.getWidth(), box.getCentreY() - y * box.getHeight() * 0.45f);
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        g.setColour (oledDim);
        g.drawHorizontalLine ((int) box.getCentreY(), box.getX(), box.getRight());
        g.setColour (oledInk);
        g.strokePath (p, PathStrokeType (1.3f));
    };

    // ---- menu
    if (menuOn && now - touchTime < 8000)
    {
        int pg, en; flatToPage (menuIndex, pg, en);
        const auto& page = pages[(size_t) pg];
        g.setFont (mono (10.0f));
        g.drawText ("< " + page.name + " >", a.removeFromTop (13), Justification::centred);
        g.setColour (oledDim); g.drawHorizontalLine ((int) a.getY(), a.getX(), a.getRight()); g.setColour (oledInk);
        a.removeFromTop (3);
        const int rows = 6;
        const int first = jlimit (0, jmax (0, (int) page.entries.size() - rows), en - rows / 2);
        for (int i = first; i < jmin ((int) page.entries.size(), first + rows); ++i)
        {
            const int code = page.entries[(size_t) i];
            auto row = a.removeFromTop (16.0f);
            const String nm = isSetting (code) ? settingName (setId (code)) : String (kParams[code].name);
            const String val = isSetting (code) ? settingText (setId (code)) : valueText (code, proc.getValue (code));
            if (i == en) { g.setColour (oledInk); g.fillRect (row); g.setColour (oledBg); }
            else g.setColour (oledInk);
            g.setFont (mono (8.5f, i == en));
            g.drawText (nm, row.reduced (2, 0), Justification::centredLeft, true);
            g.drawText (val, row.reduced (2, 0), Justification::centredRight, true);
        }
        return;
    }

    // ---- message
    if (now - messageTime < 1800 && message.isNotEmpty())
    {
        g.setFont (mono (10.5f));
        g.drawFittedText (message, a.toNearestInt(), Justification::centred, 4);
        return;
    }

    // ---- parameter view
    if (lastTouched != -1 && now - touchTime < 2200)
    {
        const int code = lastTouched;
        String title, value;
        if (isSetting (code)) { title = settingName (setId (code)); value = settingText (setId (code)); }
        else
        {
            title = kParams[code].name;
            if (code >= P_S1_SRC && code <= P_S8_DEP)
            {
                const int s = (code - P_S1_SRC) / 3;
                title = "Slot " + String (s + 1) + ": " + kSourceShort[proc.getValue (P_S1_SRC + s * 3)] + " > " + kDestShort[proc.getValue (P_S1_DST + s * 3)];
            }
            value = valueText (code, proc.getValue (code));
        }
        g.setFont (mono (9.0f));
        g.drawText (title, a.removeFromTop (12), Justification::centredLeft, true);
        g.setFont (mono (15.0f));
        g.drawText (value, a.removeFromTop (20), Justification::centredLeft, true);
        auto box = a.reduced (0, 4);
        const bool oscP = code == P_CORE1 || code == P_CONTOUR1 || code == P_CORE2 || code == P_CONTOUR2 || code == P_PARAMB1 || code == P_PARAMB2;
        const bool egP = code >= P_FEG_A && code <= P_AEG_R ? true : (code >= P_MEG_A && code <= P_MEG_R) || code == P_FEG_TYPE || code == P_AEG_TYPE || code == P_MEG_TYPE;
        const int lfoI = code == P_LFO1_SHAPE || code == P_LFO1_TRANS ? 0 : code == P_LFO2_SHAPE || code == P_LFO2_TRANS ? 1 : code == P_LFO3_SHAPE || code == P_LFO3_TRANS ? 2 : -1;
        if (oscP)
        {
            const int o = (code == P_CORE2 || code == P_CONTOUR2 || code == P_PARAMB2) ? 1 : 0;
            Osc osc; osc.core = proc.getValue (o ? P_CORE2 : P_CORE1);
            const float c = (float) proc.getValue (o ? P_CONTOUR2 : P_CONTOUR1) / 127.0f;
            const float pb = (float) proc.getValue (o ? P_PARAMB2 : P_PARAMB1) / 127.0f;
            std::vector<float> wv (240);
            osc.reset (true, 0.0f);
            for (int i = 0; i < 480; ++i) { const float y = osc.process (1.0f / 240.0f, c, pb); if (i >= 240) wv[(size_t) (i - 240)] = y; }
            float pk = 0.0f; for (auto v : wv) pk = jmax (pk, std::abs (v));
            const float sc = pk > 0.0f ? 1.0f / pk : 1.0f;
            drawWave (box, [&] (float t) { return wv[(size_t) jlimit (0, 239, (int) (t * 239.0f))] * sc; });
            g.setFont (mono (7.5f, false)); g.setColour (oledDim);
            g.drawText (String (kContourNames[osc.core]) + (*kParamBNames[osc.core] ? String (" / ") + kParamBNames[osc.core] : String()), box.removeFromBottom (9), Justification::bottomRight);
        }
        else if (egP)
        {
            const int e = code >= P_MEG_A ? 2 : code >= P_AEG_A && code <= P_AEG_R ? 1 : code == P_AEG_TYPE ? 1 : code == P_MEG_TYPE ? 2 : 0;
            const int base = egBase[e];
            const float A = egSeconds (proc.getValue (base) / 127.0f, false), D = egSeconds (proc.getValue (base + 1) / 127.0f, false);
            const float S = proc.getValue (base + 2) / 127.0f, R = egSeconds (proc.getValue (base + 3) / 127.0f, false);
            const int type = proc.getValue (egType[e]);
            const float hold = (A + D + R) * 0.3f + 0.05f, total = A + D + hold + R;
            drawWave (box, [&] (float t)
            {
                const float s = t * total;
                float y;
                if (s < A) y = Env::curve (type, s / A, true);
                else if (s < A + D) y = 1.0f + (S - 1.0f) * Env::curve (type, (s - A) / D, false);
                else if (s < A + D + hold) y = S;
                else y = S * (1.0f - Env::curve (type, jmin (1.0f, (s - A - D - hold) / R), false));
                return y * 2.0f - 1.0f;
            });
        }
        else if (lfoI >= 0)
        {
            Lfo l;
            const int sh = proc.getValue (lfoShape[lfoI]);
            const float tr = (proc.getValue (lfoTrans[lfoI]) - 63) / 63.0f;
            drawWave (box, [&] (float t) { return l.eval (sh, frac (t * 2.0f), tr, 0.01f); });
        }
        else if (! isSetting (code))
        {
            // value bar
            const float f = (float) proc.getValue (code) / (float) jmax (1, kParams[code].max);
            auto bar = box.withHeight (8.0f).withCentre (box.getCentre());
            g.setColour (oledDim); g.drawRect (bar, 1.0f);
            g.setColour (oledInk);
            if (kParams[code].kind == K_BI) { const float c0 = bar.getCentreX(), x1 = bar.getX() + f * bar.getWidth(); g.fillRect (Rectangle<float> (jmin (c0, x1), bar.getY(), std::abs (x1 - c0), bar.getHeight())); }
            else g.fillRect (bar.withWidth (f * bar.getWidth()));
        }
        return;
    }

    // ---- home: sequencer view
    auto& u = proc.ui();
    if (seqHome)
    {
        g.setFont (mono (10.0f));
        g.drawText ("SEQUENCER", a.removeFromTop (13), Justification::centredLeft);
        g.setFont (mono (9.0f, false));
        const auto& s = proc.uiSettings;
        g.drawText (String (u.seqPlaying.load() ? "PLAY" : "STOP") + (u.seqRecording.load() ? "  REC" : "") + (stepModeOn ? "  STEP" : "")
                    + (s.seqMuted ? "  MUTE" : ""), a.removeFromTop (12), Justification::centredLeft);
        g.drawText (String (s.followHost ? "Host / " : "") + String ((int) s.tempo) + " BPM  " + String (s.seqLengthBars) + " bar",
                    a.removeFromTop (12), Justification::centredLeft);
        g.drawText (String (u.seqEvents.load()) + " notes" + (s.seqQuantize ? "  quantised" : ""), a.removeFromTop (12), Justification::centredLeft);
        auto bar = a.removeFromBottom (16).reduced (0, 4);
        g.setColour (oledDim);
        for (int i = 0; i < 16; ++i) g.drawRect (bar.getX() + i * bar.getWidth() / 16.0f, bar.getY(), bar.getWidth() / 16.0f - 1.5f, bar.getHeight(), 1.0f);
        const int st = u.seqStep.load();
        if (st >= 0) { g.setColour (oledInk); g.fillRect (bar.getX() + (st / 4) * bar.getWidth() / 16.0f, bar.getY(), bar.getWidth() / 16.0f - 1.5f, bar.getHeight()); }
        return;
    }

    // ---- home: patch view
    g.setFont (mono (9.0f, false));
    const String num = proc.currentSlot >= 0 ? String (proc.currentBank * 100 + proc.currentSlot).paddedLeft ('0', 3) : String ("---");
    g.drawText (num + "  " + kVoiceModeNames[proc.getValue (P_VOICE_MODE)], a.removeFromTop (12), Justification::centredLeft);
    g.setFont (mono (16.0f));
    g.drawFittedText (proc.currentPresetName, a.removeFromTop (40).toNearestInt(), Justification::centredLeft, 2);
    g.setFont (mono (8.5f, false));
    String status;
    if (proc.getValue (P_ARP_ON)) status << "ARP ";
    if (u.seqPlaying.load()) status << "SEQ ";
    if (shiftOn) status << "SHIFT ";
    if (patchOn) status << "PATCH ";
    if (proc.uiSettings.transpose) status << "TR" << (proc.uiSettings.transpose > 0 ? "+" : "") << proc.uiSettings.transpose << " ";
    g.drawText (status, a.removeFromTop (12), Justification::centredLeft);
    // activity: voices and LFOs
    auto row = a.removeFromBottom (14);
    const int act = u.activeVoices.load();
    for (int i = 0; i < 8; ++i)
    {
        auto c = Rectangle<float> (row.getX() + i * 9.0f, row.getY() + 3, 7, 7);
        if (i < act) g.fillRect (c); else { g.setColour (oledDim); g.drawRect (c, 1.0f); g.setColour (oledInk); }
    }
    for (int l = 0; l < 3; ++l)
    {
        const float v = u.lfo[l].load();
        auto c = Rectangle<float> (row.getX() + 84 + l * 22.0f, row.getY() + 2, 18, 9);
        g.setColour (oledDim); g.drawRect (c, 1.0f);
        g.setColour (oledInk);
        g.fillRect (c.withWidth (c.getWidth() * jlimit (0.0f, 1.0f, (v + 1.0f) * 0.5f)));
    }
}

// =================================================================== editor
Co2Editor::Co2Editor (Co2Processor& p) : AudioProcessorEditor (p), panel (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (panel);
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) W / H);
    setResizeLimits (W / 2, H / 2, W * 2, H * 2);
    setSize ((int) (W * 0.8f), (int) (H * 0.8f));
}

Co2Editor::~Co2Editor() { setLookAndFeel (nullptr); }

void Co2Editor::resized()
{
    const float s = jmin ((float) getWidth() / (float) W, (float) getHeight() / (float) H);
    const float ox = ((float) getWidth() - W * s) * 0.5f, oy = ((float) getHeight() - H * s) * 0.5f;
    panel.setTransform (AffineTransform::scale (s).translated (ox, oy));
}

AudioProcessorEditor* Co2Processor::createEditor() { return new Co2Editor (*this); }
