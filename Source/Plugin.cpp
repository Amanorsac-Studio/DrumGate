#include <JuceHeader.h>
#include <BinaryData.h>
#include "Gate.h"

using namespace juce;

// Set by the standalone host window, so the editor can offer audio settings there.
// Stays null in every plugin format.
AudioDeviceManager* standaloneDeviceManager = nullptr;

//==============================================================================
struct ParameterSpec { const char* id; const char* label; float min, max, value, skew; const char* unit; };

// The first ten are knobs, in display order. The last four are the two frequency
// bands, which are edited on the band strips rather than with a knob.
static const ParameterSpec specs[] {
    { "threshold",  "THRESHOLD",     -72,     0,    -30, 1.00f, " dB" },
    { "hysteresis", "HYSTERESIS",      0,    18,      6, 1.00f, " dB" },
    { "retrigger",  "RETRIGGER",       0,   200,     25, 0.60f, " ms" },
    { "lookahead",  "LOOKAHEAD",       0,     5,  1.50f, 1.00f, " ms" },

    { "attack",     "ATTACK",      0.01f,    30,  0.15f, 0.30f, " ms" },
    { "hold",       "HOLD",            0,   250,     35, 0.60f, " ms" },
    { "release",    "RELEASE",         5,  1500,    140, 0.35f, " ms" },
    { "depth",      "DEPTH",           0,    80,     48, 1.00f, " dB" },

    { "mix",        "MIX",             0,   100,    100, 1.00f, " %"  },
    { "output",     "OUTPUT",        -24,    12,      0, 1.00f, " dB" },

    { "detLow",     "DETECT LOW",     20, 18000,     60, 0.25f, " Hz" },
    { "detHigh",    "DETECT HIGH",    20, 20000,   8000, 0.25f, " Hz" },
    { "bandLow",    "GATE LOW",       20, 18000,    120, 0.25f, " Hz" },
    { "bandHigh",   "GATE HIGH",      20, 20000,   8000, 0.25f, " Hz" }
};
static constexpr int numKnobs = 10;

struct KnobGroup { const char* name; int first; };
static const KnobGroup knobGroups[] { { "TRIGGER", 0 }, { "ENVELOPE", 4 }, { "OUTPUT", 8 } };

static const char* const toggleIds[]   { "band", "external", "listen", "bypass" };
static const char* const toggleNames[] { "Frequency-dependent", "External sidechain", "Audition detector", "Bypass" };

static const char* const presetNames[] { "Default / full band", "Kick / tight low end", "Snare / natural body",
                                         "Toms / long resonance", "Hi-hat / tighten", "Cymbal spill / frequency gate",
                                         "Room / ambience control" };
static constexpr int numPresets = 7;

//==============================================================================
class Processor : public AudioProcessor
{
public:
    UndoManager undo;
    AudioProcessorValueTreeState state;
    Gate gate;
    std::atomic<float> detector { -100 }, reduction { 0 }, input { -100 }, output { -100 };
    int editorWidth = 1180, presetIndex = 0, currentSetup = 0;
    std::vector<float> setups[2];
    // What the current preset looked like when it was loaded, so the editor can
    // mark the name as edited. Lives here so it survives the editor closing.
    std::vector<float> presetSnapshot;

    static String formatValue (const String& unit, float v)
    {
        if (unit == " Hz" || unit == " %") return String (roundToInt (v));
        if (unit == " dB") return String (v, 1);
        const float m = std::abs (v);
        return String (v, m < 10.0f ? 2 : m < 100.0f ? 1 : 0);
    }

    static AudioProcessorValueTreeState::ParameterLayout layout()
    {
        AudioProcessorValueTreeState::ParameterLayout l;
        for (auto& s : specs)
        {
            const String unit (s.unit);
            auto attributes = AudioParameterFloatAttributes()
                                  .withLabel (unit.trim())
                                  .withStringFromValueFunction ([unit] (float v, int) { return formatValue (unit, v); })
                                  .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue(); });
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { s.id, 1 }, s.label,
                                                          NormalisableRange<float> (s.min, s.max, 0.01f, s.skew), s.value,
                                                          attributes));
        }
        for (int i = 0; i < 4; ++i)
            l.add (std::make_unique<AudioParameterBool> (ParameterID { toggleIds[i], 1 }, toggleNames[i], false));
        return l;
    }

    Processor()
        : AudioProcessor (BusesProperties().withInput  ("Input",     AudioChannelSet::stereo(), true)
                                           .withOutput ("Output",    AudioChannelSet::stereo(), true)
                                           .withInput  ("Sidechain", AudioChannelSet::stereo(), false)),
          state (*this, &undo, "DrumGateState", layout())
    {
        gate.reset (48000);
        setLatencySamples (gate.latencySamples());
        setups[0] = setups[1] = presetSnapshot = captureParameters();
    }

    const String getName() const override                 { return "Amanorsac Drum Gate"; }
    bool acceptsMidi() const override                     { return false; }
    bool producesMidi() const override                    { return false; }
    double getTailLengthSeconds() const override          { return gate.latencySamples() / jmax (1.0, getSampleRate()); }
    int getNumPrograms() override                         { return 1; }
    int getCurrentProgram() override                      { return 0; }
    void setCurrentProgram (int) override                 {}
    const String getProgramName (int) override            { return "Session"; }
    void changeProgramName (int, const String&) override  {}
    void releaseResources() override                      {}
    AudioProcessorParameter* getBypassParameter() const override { return state.getParameter ("bypass"); }

    void prepareToPlay (double sr, int) override
    {
        gate.reset (sr);
        setLatencySamples (gate.latencySamples());
    }

    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        const auto main = l.getMainInputChannelSet();
        if (main != AudioChannelSet::mono() && main != AudioChannelSet::stereo()) return false;
        if (main != l.getMainOutputChannelSet()) return false;
        const auto side = l.getNumChannels (true, 1) > 0 ? l.getChannelSet (true, 1) : AudioChannelSet::disabled();
        return side.isDisabled() || side == AudioChannelSet::mono() || side == AudioChannelSet::stereo();
    }

    float get (const char* id) const { return state.getRawParameterValue (id)->load(); }

    void set (const char* id, float v)
    {
        auto* p = state.getParameter (id);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (v));
        p->endChangeGesture();
    }

    std::vector<float> captureParameters() const
    {
        std::vector<float> values;
        for (auto* q : getParameters()) values.push_back (q->getValue());
        return values;
    }

    void applyParameters (const std::vector<float>& values)
    {
        auto& all = getParameters();
        if ((int) values.size() != all.size()) return;
        for (int i = 0; i < all.size(); ++i)
        {
            auto* q = all.getUnchecked (i);
            q->beginChangeGesture();
            q->setValueNotifyingHost (values[(size_t) i]);
            q->endChangeGesture();
        }
    }

    void selectSetup (int which)
    {
        which = jlimit (0, 1, which);
        if (which == currentSetup) return;
        setups[currentSetup] = captureParameters();
        currentSetup = which;
        applyParameters (setups[currentSetup]);
    }

    void copySetupAcross()
    {
        setups[currentSetup] = captureParameters();
        setups[1 - currentSetup] = setups[currentSetup];
    }

    void preset (int n)
    {
        for (auto& s : specs) set (s.id, s.value);
        for (auto* id : toggleIds) set (id, 0);

        switch (n)
        {
            case 1: // Kick / tight low end
                set ("detLow", 35);   set ("detHigh", 180);   set ("threshold", -26); set ("depth", 60);
                set ("hold", 45);     set ("release", 170);   set ("retrigger", 60);  break;
            case 2: // Snare / natural body
                set ("detLow", 180);  set ("detHigh", 3500);  set ("threshold", -30); set ("depth", 36);
                set ("hold", 35);     set ("release", 130);   set ("retrigger", 25);  break;
            case 3: // Toms / long resonance
                set ("detLow", 65);   set ("detHigh", 700);   set ("threshold", -32); set ("depth", 40);
                set ("hold", 80);     set ("release", 320);   set ("retrigger", 80);  set ("hysteresis", 8); break;
            case 4: // Hi-hat / tighten
                set ("detLow", 3000); set ("detHigh", 12000); set ("threshold", -34); set ("depth", 30);
                set ("attack", 0.05f); set ("hold", 12);      set ("release", 45);    set ("retrigger", 8);  break;
            case 5: // Cymbal spill / frequency gate
                set ("band", 1);      set ("bandLow", 1500);  set ("bandHigh", 20000);
                set ("detLow", 160);  set ("detHigh", 3000);  set ("depth", 18);      set ("release", 90);   break;
            case 6: // Room / ambience control
                set ("detLow", 80);   set ("detHigh", 6000);  set ("threshold", -24); set ("depth", 24);
                set ("hold", 120);    set ("release", 500);   set ("retrigger", 100); set ("lookahead", 3);  break;
            default: break;
        }
        presetIndex = jlimit (0, numPresets - 1, n);
        presetSnapshot = captureParameters();
    }

    void processBlock (AudioBuffer<float>& buffer, MidiBuffer&) override
    {
        ScopedNoDenormals guard;

        Gate::Settings s;
        s.threshold   = get ("threshold"); s.depth        = get ("depth");
        s.attack      = get ("attack");    s.hold         = get ("hold");
        s.release     = get ("release");   s.hysteresis   = get ("hysteresis");
        s.retrigger   = get ("retrigger"); s.lookahead    = get ("lookahead");
        s.detectorLow = get ("detLow");    s.detectorHigh = get ("detHigh");
        s.bandLow     = get ("bandLow");   s.bandHigh     = get ("bandHigh");
        s.mix         = get ("mix");       s.output       = get ("output");
        s.band   = get ("band")   > 0.5f;
        s.listen = get ("listen") > 0.5f;
        s.bypass = get ("bypass") > 0.5f;
        gate.update (s);

        auto main = getBusBuffer (buffer, true, 0);
        const int channels = jmin (2, main.getNumChannels());
        if (channels < 1) return;
        auto* sidechainBus = getBus (true, 1);
        const bool external = get ("external") > 0.5f && sidechainBus != nullptr && sidechainBus->isEnabled();
        auto sideBuffer = external ? getBusBuffer (buffer, true, 1) : main;
        const int sideChannels = jmin (2, jmax (1, sideBuffer.getNumChannels()));

        float peakIn = 0, peakOut = 0;
        for (int i = 0; i < main.getNumSamples(); ++i)
        {
            float frame[2] { main.getSample (0, i), channels == 2 ? main.getSample (1, i) : main.getSample (0, i) };
            float side[2]  { sideBuffer.getSample (0, i), sideChannels == 2 ? sideBuffer.getSample (1, i) : sideBuffer.getSample (0, i) };
            peakIn = jmax (peakIn, std::abs (frame[0]), std::abs (frame[1]));

            gate.tick (frame, side, 2);

            main.setSample (0, i, frame[0]);
            if (channels == 2) main.setSample (1, i, frame[1]);
            peakOut = jmax (peakOut, std::abs (frame[0]), std::abs (frame[1]));
        }

        detector .store (Decibels::gainToDecibels (gate.env,  -100.0f));
        reduction.store (s.bypass ? 0.0f : Decibels::gainToDecibels (gate.gain, -100.0f));
        input    .store (Decibels::gainToDecibels (peakIn,    -100.0f));
        output   .store (Decibels::gainToDecibels (peakOut,   -100.0f));
    }

    bool hasEditor() const override { return true; }
    AudioProcessorEditor* createEditor() override;

    static String pack (const std::vector<float>& values)
    {
        StringArray tokens;
        for (auto v : values) tokens.add (String (v, 6));
        return tokens.joinIntoString (" ");
    }

    static std::vector<float> unpack (const String& packed)
    {
        std::vector<float> values;
        for (auto& token : StringArray::fromTokens (packed, " ", {}))
            if (token.isNotEmpty()) values.push_back (token.getFloatValue());
        return values;
    }

    void getStateInformation (MemoryBlock& b) override
    {
        setups[currentSetup] = captureParameters();
        auto xml = state.copyState().createXml();
        xml->setAttribute ("editorWidth", editorWidth);
        xml->setAttribute ("presetIndex", presetIndex);
        xml->setAttribute ("currentSetup", currentSetup);
        xml->setAttribute ("setupA", pack (setups[0]));
        xml->setAttribute ("setupB", pack (setups[1]));
        xml->setAttribute ("presetSnapshot", pack (presetSnapshot));
        copyXmlToBinary (*xml, b);
    }

    void setStateInformation (const void* data, int size) override
    {
        if (auto xml = getXmlFromBinary (data, size))
            if (xml->hasTagName (state.state.getType()))
                restoreFrom (*xml);
    }

    void restoreFrom (const XmlElement& xml)
    {
        editorWidth  = xml.getIntAttribute ("editorWidth", editorWidth);
        presetIndex  = jlimit (0, numPresets - 1, xml.getIntAttribute ("presetIndex", presetIndex));
        currentSetup = jlimit (0, 1, xml.getIntAttribute ("currentSetup", currentSetup));
        state.replaceState (ValueTree::fromXml (xml));

        auto a = unpack (xml.getStringAttribute ("setupA"));
        auto b = unpack (xml.getStringAttribute ("setupB"));
        auto snapshot = unpack (xml.getStringAttribute ("presetSnapshot"));
        const auto live = captureParameters();
        setups[0] = a.size() == live.size() ? a : live;
        setups[1] = b.size() == live.size() ? b : live;
        presetSnapshot = snapshot.size() == live.size() ? snapshot : live;
        undo.clearUndoHistory();
    }
};

//==============================================================================
namespace Palette
{
    const Colour ink       { 0xff0c1017 };
    const Colour panel     { 0xff131b27 };
    const Colour panelDeep { 0xff0f1621 };
    const Colour line      { 0xff23304a };
    const Colour lineSoft  { 0xff1a2333 };
    const Colour accent    { 0xff3d8bff };
    const Colour accentDim { 0xff23507f };
    const Colour warm      { 0xfff0b45f };
    const Colour text      { 0xffe8eefb };
    const Colour muted     { 0xff8494ab };
    const Colour faint     { 0xff5c6b81 };
}

static String frequencyText (float hz)
{
    if (hz >= 10000.0f) return String (hz / 1000.0f, 0) + " kHz";
    if (hz >= 1000.0f)  return String (hz / 1000.0f, 1) + " kHz";
    return String (roundToInt (hz)) + " Hz";
}

//==============================================================================
class Skin : public LookAndFeel_V4
{
public:
    Typeface::Ptr sans = Typeface::createSystemTypefaceFor (BinaryData::Inter_ttf, BinaryData::Inter_ttfSize);
    Typeface::Ptr mono = Typeface::createSystemTypefaceFor (BinaryData::JetBrainsMono_ttf, BinaryData::JetBrainsMono_ttfSize);

    Skin()
    {
        setDefaultSansSerifTypeface (sans);
        setColour (Slider::textBoxTextColourId,       Palette::text);
        setColour (Slider::textBoxOutlineColourId,    Colours::transparentBlack);
        setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
        setColour (Slider::textBoxHighlightColourId,  Palette::accent.withAlpha (0.35f));
        setColour (PopupMenu::backgroundColourId,     Palette::panel);
        setColour (PopupMenu::textColourId,           Palette::text);
        setColour (PopupMenu::headerTextColourId,     Palette::muted);
        setColour (PopupMenu::highlightedBackgroundColourId, Palette::accentDim);
        setColour (PopupMenu::highlightedTextColourId, Colours::white);
        setColour (TextButton::buttonColourId,        Palette::panel);
        setColour (TextButton::textColourOffId,       Palette::text);
        setColour (TextButton::textColourOnId,        Colours::white);
        setColour (ToggleButton::textColourId,        Palette::text);
        setColour (TooltipWindow::backgroundColourId, Palette::panel);
        setColour (TooltipWindow::textColourId,       Palette::text);
        setColour (TooltipWindow::outlineColourId,    Palette::line);
    }

    Font getLabelFont (Label& l) override
    {
        if (dynamic_cast<Slider*> (l.getParentComponent()) != nullptr)
            return Font (FontOptions (mono).withHeight (12.0f));
        return LookAndFeel_V4::getLabelFont (l);
    }

    Font getPopupMenuFont() override                   { return Font (FontOptions (sans).withHeight (13.5f)); }
    Font getTextButtonFont (TextButton&, int) override { return Font (FontOptions (sans).withHeight (12.5f)); }

    void drawLabel (Graphics& g, Label& l) override
    {
        if (dynamic_cast<Slider*> (l.getParentComponent()) != nullptr && ! l.isBeingEdited())
        {
            auto r = l.getLocalBounds().toFloat().reduced (8.0f, 1.0f);
            g.setColour (Palette::panelDeep);
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            g.setColour (Palette::line.withAlpha (0.85f));
            g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
            g.setColour (Palette::text);
            g.setFont (Font (FontOptions (mono).withHeight (11.5f)));
            g.drawText (l.getText(), l.getLocalBounds(), Justification::centred, false);
            return;
        }
        LookAndFeel_V4::drawLabel (g, l);
    }

    void drawRotarySlider (Graphics& g, int x, int y, int w, int h,
                           float pos, float start, float end, Slider& s) override
    {
        auto area = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (9.0f);
        const float radius = jmin (area.getWidth(), area.getHeight()) * 0.5f;
        const auto c = area.getCentre();
        const float angle = start + pos * (end - start);

        g.setColour (Palette::line.withAlpha (0.9f));
        for (int i = 0; i <= 10; ++i)
        {
            const float a = start + (float) i / 10.0f * (end - start);
            const float sa = std::sin (a), ca = std::cos (a);
            g.drawLine (c.x + sa * (radius + 4.0f), c.y - ca * (radius + 4.0f),
                        c.x + sa * (radius + 7.5f), c.y - ca * (radius + 7.5f), 1.0f);
        }

        Path track;
        track.addCentredArc (c.x, c.y, radius, radius, 0, start, end, true);
        g.setColour (Palette::lineSoft.brighter (0.18f));
        g.strokePath (track, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));

        Path value;
        value.addCentredArc (c.x, c.y, radius, radius, 0, start, angle, true);
        g.setColour (Palette::accent.withAlpha (0.22f));
        g.strokePath (value, PathStrokeType (9.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (Palette::accent);
        g.strokePath (value, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));

        auto cap = Rectangle<float> (c.x - radius, c.y - radius, radius * 2, radius * 2).reduced (radius * 0.30f);
        g.setGradientFill (ColourGradient (Colour (0xff232f41), cap.getCentreX(), cap.getY(),
                                           Colour (0xff151e2b), cap.getCentreX(), cap.getBottom(), false));
        g.fillEllipse (cap);
        g.setColour (s.hasKeyboardFocus (true) ? Palette::accent : Palette::line);
        g.drawEllipse (cap.reduced (0.5f), 1.0f);

        g.setColour (Palette::text);
        g.drawLine (c.x + std::sin (angle) * radius * 0.40f, c.y - std::cos (angle) * radius * 0.40f,
                    c.x + std::sin (angle) * radius * 0.68f, c.y - std::cos (angle) * radius * 0.68f, 2.2f);
    }

    void drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool) override
    {
        auto r = b.getLocalBounds().toFloat();
        auto sw = Rectangle<float> (r.getX(), r.getCentreY() - 9.0f, 34.0f, 18.0f);
        const bool on = b.getToggleState();

        g.setColour (on ? Palette::accent.withAlpha (0.85f) : Palette::panelDeep);
        g.fillRoundedRectangle (sw, 9.0f);
        g.setColour (on ? Palette::accent : Palette::line);
        g.drawRoundedRectangle (sw.reduced (0.5f), 9.0f, 1.0f);
        g.setColour (on ? Colours::white : Palette::muted.withAlpha (highlighted ? 1.0f : 0.7f));
        g.fillEllipse (on ? sw.getRight() - 15.0f : sw.getX() + 3.0f, sw.getY() + 3.0f, 12.0f, 12.0f);

        g.setColour (on ? Palette::text : Palette::muted);
        g.setFont (Font (FontOptions (sans).withHeight (13.0f)));
        g.drawText (b.getButtonText(), r.withTrimmedLeft (44.0f), Justification::centredLeft, false);
    }

    void drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (down ? Palette::accentDim : highlighted ? Palette::panel.brighter (0.20f) : Palette::panel);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (Palette::line);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
    }
};

//==============================================================================
// Flat, square-shouldered controls for the toolbar strip along the top.
class BarSkin : public Skin
{
public:
    Font getTextButtonFont (TextButton&, int) override { return Font (FontOptions (sans).withHeight (10.5f)); }

    void drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool on = b.getToggleState();
        const bool field = b.getComponentID() == "field";

        if (field)
        {
            g.setColour (Colour (0xff0a0e15));
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (highlighted ? Palette::accent.withAlpha (0.7f) : Palette::line);
            g.drawRoundedRectangle (r, 3.0f, 1.0f);
            return;
        }

        Colour top = on ? Palette::accent : Colour (0xff1e2836);
        Colour bottom = on ? Palette::accentDim : Colour (0xff141c28);
        if (down) { top = Palette::accentDim; bottom = Palette::accentDim.darker (0.25f); }
        else if (highlighted && ! on) { top = top.brighter (0.20f); bottom = bottom.brighter (0.20f); }

        g.setGradientFill (ColourGradient (top, r.getCentreX(), r.getY(), bottom, r.getCentreX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (on ? Palette::accent : Palette::line);
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
    }

    void drawButtonText (Graphics& g, TextButton& b, bool, bool) override
    {
        const bool field = b.getComponentID() == "field";
        g.setColour (! b.isEnabled() ? Palette::faint
                                     : b.getToggleState() ? Colours::white : Palette::text);
        g.setFont (field ? Font (FontOptions (sans).withHeight (12.5f)) : getTextButtonFont (b, 0));

        if (field)
        {
            g.drawText (b.getButtonText(), b.getLocalBounds().reduced (10, 0), Justification::centredLeft, true);
            Path arrow;
            const float cx = (float) b.getWidth() - 14.0f, cy = (float) b.getHeight() * 0.5f;
            arrow.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
            g.setColour (Palette::muted);
            g.fillPath (arrow);
            return;
        }
        g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred, false);
    }
};

//==============================================================================
// Audio device chooser for the standalone build, dressed in the plugin's own skin
// rather than the stock grey panel.
class AudioSettingsPanel final : public Component
{
public:
    explicit AudioSettingsPanel (AudioDeviceManager& manager)
        : selector (manager, 0, 2, 0, 2, false, false, true, false)
    {
        setLookAndFeel (&laf);
        addAndMakeVisible (selector);
        addAndMakeVisible (close);
        close.onClick = [this]
        {
            if (auto* dialog = findParentComponentOfClass<DialogWindow>())
                dialog->exitModalState (0);
        };
        setSize (540, 480);
    }

    ~AudioSettingsPanel() override { setLookAndFeel (nullptr); }

    void paint (Graphics& g) override
    {
        g.fillAll (Palette::ink);
        g.setColour (Palette::muted);
        g.setFont (Font (FontOptions (11.0f)));
        g.drawText ("AUDIO DEVICE", 20, 14, 300, 16, Justification::centredLeft);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (20).withTrimmedTop (18);
        close.setBounds (r.removeFromBottom (30).removeFromRight (108));
        selector.setBounds (r.withTrimmedBottom (12));
    }

private:
    Skin laf;
    AudioDeviceSelectorComponent selector;
    TextButton close { "Close" };
};

//==============================================================================
// A log-scaled frequency range you drag directly: an edge moves one end, the
// middle shifts the whole band. This is where the trigger band is chosen.
class BandStrip : public Component,
                  public SettableTooltipClient
{
public:
    BandStrip (AudioProcessorValueTreeState& s, const char* lowId, const char* highId,
               String headingIn, String captionIn, Colour tintIn)
        : lowParam  (*s.getParameter (lowId)),
          highParam (*s.getParameter (highId)),
          lowAttach  (lowParam,  [this] (float v) { low  = v; repaint(); }),
          highAttach (highParam, [this] (float v) { high = v; repaint(); }),
          heading (std::move (headingIn)), caption (std::move (captionIn)), tint (tintIn)
    {
        for (auto& spec : specs)
        {
            if (String (spec.id) == lowId)  defaultLow  = spec.value;
            if (String (spec.id) == highId) defaultHigh = spec.value;
        }
        lowAttach.sendInitialUpdate();
        highAttach.sendInitialUpdate();
        setTitle (heading);
    }

    void setActive (bool shouldBeActive)
    {
        if (active == shouldBeActive) return;
        active = shouldBeActive;
        setInterceptsMouseClicks (active, active);
        repaint();
    }

    void paint (Graphics& g) override
    {
        const float dim = active ? 1.0f : 0.35f;
        auto plot = plotArea();
        auto map = mapArea();

        g.setColour (Palette::muted.withMultipliedAlpha (dim));
        g.setFont (Font (FontOptions (10.5f)));
        g.drawText (heading, 0, 0, 200, 15, Justification::centredLeft);
        g.setColour (Palette::faint.withMultipliedAlpha (dim));
        g.setFont (Font (FontOptions (10.0f)));
        g.drawText (caption, 200, 0, getWidth() - 500, 15, Justification::centredLeft);

        g.setColour (tint.withMultipliedAlpha (dim));
        g.setFont (Font (FontOptions (11.5f)));
        g.drawText (frequencyText (low) + "   to   " + frequencyText (high),
                    getWidth() - 280, 0, 280, 15, Justification::centredRight);

        g.setColour (Palette::panelDeep);
        g.fillRoundedRectangle (plot, 5.0f);

        const float ticks[] { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 };
        g.setFont (Font (FontOptions (9.0f)));
        for (auto hz : ticks)
        {
            const float x = toX (hz, map);
            g.setColour (Palette::lineSoft.withMultipliedAlpha (dim));
            g.drawVerticalLine ((int) x, plot.getY() + 3.0f, plot.getBottom() - 13.0f);
            g.setColour (Palette::faint.withMultipliedAlpha (dim));
            g.drawText (hz >= 1000 ? String (hz / 1000, 0) + "k" : String (hz, 0),
                        (int) x - 20, (int) plot.getBottom() - 14, 40, 12, Justification::centred);
        }

        const float xa = toX (low, map), xb = toX (jmax (low, high), map);
        auto region = Rectangle<float> (xa, plot.getY() + 2.0f, jmax (2.0f, xb - xa), plot.getHeight() - 16.0f);
        g.setGradientFill (ColourGradient (tint.withAlpha (0.30f * dim), region.getCentreX(), region.getY(),
                                           tint.withAlpha (0.07f * dim), region.getCentreX(), region.getBottom(), false));
        g.fillRect (region);
        g.setColour (tint.withMultipliedAlpha (dim));
        g.drawRect (region, 1.0f);

        for (auto x : { xa, xb })
        {
            g.setColour (tint.withMultipliedAlpha (dim));
            g.fillRoundedRectangle (x - 2.0f, plot.getY() + 2.0f, 4.0f, plot.getHeight() - 16.0f, 2.0f);
            g.setColour (Palette::ink.withMultipliedAlpha (dim));
            for (int i = -1; i <= 1; ++i)
                g.drawVerticalLine ((int) x, region.getCentreY() + i * 4.0f - 1.5f, region.getCentreY() + i * 4.0f + 1.5f);
        }

        g.setColour (Palette::line.withMultipliedAlpha (dim));
        g.drawRoundedRectangle (plot.reduced (0.5f), 5.0f, 1.0f);
    }

    void mouseMove (const MouseEvent& e) override
    {
        setMouseCursor (grabTarget (e.position.x) == Target::band ? MouseCursor::DraggingHandCursor
                                                                  : MouseCursor::LeftRightResizeCursor);
    }

    void mouseDown (const MouseEvent& e) override
    {
        target = grabTarget (e.position.x);
        anchorLow = low; anchorHigh = high; anchorX = e.position.x;
        lowAttach.beginGesture();
        highAttach.beginGesture();
        apply (e);
    }

    void mouseDrag (const MouseEvent& e) override { apply (e); }

    void mouseUp (const MouseEvent&) override
    {
        lowAttach.endGesture();
        highAttach.endGesture();
        target = Target::none;
    }

    void mouseDoubleClick (const MouseEvent&) override
    {
        lowAttach .setValueAsCompleteGesture (defaultLow);
        highAttach.setValueAsCompleteGesture (defaultHigh);
    }

private:
    enum class Target { none, low, high, band };

    Rectangle<float> plotArea() const
    {
        return getLocalBounds().toFloat().withTrimmedTop (19.0f).reduced (1.0f, 0.0f);
    }

    // The scale is inset so the 20 Hz and 20 kHz tick labels stay inside the box.
    Rectangle<float> mapArea() const { return plotArea().reduced (24.0f, 0.0f); }

    static float toX (float hz, Rectangle<float> r)
    {
        const float t = std::log (jlimit (20.0f, 20000.0f, hz) / 20.0f) / std::log (1000.0f);
        return r.getX() + t * r.getWidth();
    }

    static float toHz (float x, Rectangle<float> r)
    {
        const float t = jlimit (0.0f, 1.0f, (x - r.getX()) / r.getWidth());
        return 20.0f * std::exp (t * std::log (1000.0f));
    }

    Target grabTarget (float x) const
    {
        auto map = mapArea();
        const float xa = toX (low, map), xb = toX (jmax (low, high), map);
        if (std::abs (x - xa) <= 7.0f) return Target::low;
        if (std::abs (x - xb) <= 7.0f) return Target::high;
        if (x > xa && x < xb)          return Target::band;
        return std::abs (x - xa) < std::abs (x - xb) ? Target::low : Target::high;
    }

    void apply (const MouseEvent& e)
    {
        auto map = mapArea();
        const float hz = toHz (e.position.x, map);

        if (target == Target::band)
        {
            const float ratio = toHz (e.position.x, map) / jmax (1.0f, toHz (anchorX, map));
            store (lowAttach,  lowParam,  anchorLow  * ratio);
            store (highAttach, highParam, anchorHigh * ratio);
        }
        else if (target == Target::low)  store (lowAttach,  lowParam,  jmin (hz, high));
        else if (target == Target::high) store (highAttach, highParam, jmax (hz, low));
    }

    static void store (ParameterAttachment& attachment, RangedAudioParameter& param, float value)
    {
        const auto& range = param.getNormalisableRange();
        attachment.setValueAsPartOfGesture (jlimit (range.start, range.end, value));
    }

    RangedAudioParameter& lowParam;
    RangedAudioParameter& highParam;
    ParameterAttachment lowAttach, highAttach;
    String heading, caption;
    Colour tint;
    float low = 20, high = 20000, defaultLow = 20, defaultHigh = 20000;
    float anchorLow = 0, anchorHigh = 0, anchorX = 0;
    Target target = Target::none;
    bool active = true;
};

//==============================================================================
class AboutPanel : public Component
{
public:
    AboutPanel()
    {
        setLookAndFeel (&laf);

        close.onClick = [this]
        {
            if (auto* dialog = findParentComponentOfClass<DialogWindow>())
                dialog->exitModalState (0);
        };
        addAndMakeVisible (close);
        setSize (580, 440);
    }

    ~AboutPanel() override { setLookAndFeel (nullptr); }

    void resized() override { close.setBounds (getWidth() - 136, getHeight() - 52, 108, 30); }

    void paint (Graphics& g) override
    {
        g.fillAll (Palette::ink);

        // The supplied mark is dark artwork on white, so it gets a light card of its
        // own rather than being dropped straight onto the dark panel.
        auto card = Rectangle<float> (28, 28, 212, 104);
        g.setColour (Colours::white);
        g.fillRoundedRectangle (card, 8.0f);
        auto logo = ImageCache::getFromMemory (BinaryData::amanorsaclogo_png, BinaryData::amanorsaclogo_pngSize);
        g.drawImageWithin (logo, (int) card.getX() + 14, (int) card.getY() + 12,
                           (int) card.getWidth() - 28, (int) card.getHeight() - 24, RectanglePlacement::centred);

        g.setColour (Palette::text);
        g.setFont (Font (FontOptions (sans).withHeight (27.0f)).boldened());
        g.drawText ("DRUM GATE", 264, 44, 300, 32, Justification::topLeft);
        g.setColour (Palette::muted);
        g.setFont (Font (FontOptions (sans).withHeight (11.0f)));
        g.drawText ("AMANORSAC STUDIO", 266, 78, 300, 16, Justification::topLeft);
        g.setColour (Palette::accent);
        g.setFont (Font (FontOptions (mono).withHeight (11.5f)));
        g.drawText ("VERSION 1.2.0", 266, 98, 300, 16, Justification::topLeft);

        rule (g, 152);

        const char* rows[][2] {
            { "Format",     "VST3 and standalone, Windows x64" },
            { "Channels",   "Mono or linked stereo" },
            { "Latency",    "368 samples at 48 kHz, reported to the host" },
            { "Detector",   "12 dB/oct band-pass, external sidechain" },
            { "Band split", "257-tap linear phase, complementary" },
            { "Engine",     "JUCE 9.0.0" }
        };
        int y = 170;
        for (auto& row : rows)
        {
            g.setColour (Palette::faint);
            g.setFont (Font (FontOptions (sans).withHeight (11.5f)));
            g.drawText (row[0], 28, y, 120, 16, Justification::centredLeft);
            g.setColour (Palette::text);
            g.setFont (Font (FontOptions (mono).withHeight (11.0f)));
            g.drawText (row[1], 148, y, 404, 16, Justification::centredRight);
            y += 21;
        }

        rule (g, y + 8);

        g.setColour (Palette::faint);
        g.setFont (Font (FontOptions (sans).withHeight (11.0f)));
        g.drawFittedText ("JUCE 9 is used under the AGPLv3 or a commercial licence. Inter and JetBrains Mono "
                          "are used under the SIL Open Font License 1.1.\n"
                          "Runs entirely offline. No telemetry, activation or network access.",
                          28, y + 22, 524, 50, Justification::topLeft, 4);
    }

private:
    void rule (Graphics& g, int y)
    {
        g.setColour (Palette::line);
        g.drawHorizontalLine (y, 28.0f, 552.0f);
    }

    Typeface::Ptr sans = Typeface::createSystemTypefaceFor (BinaryData::Inter_ttf, BinaryData::Inter_ttfSize);
    Typeface::Ptr mono = Typeface::createSystemTypefaceFor (BinaryData::JetBrainsMono_ttf, BinaryData::JetBrainsMono_ttfSize);
    Skin laf;
    TextButton close { "Close" };
};

//==============================================================================
class Content : public Component, private Timer
{
public:
    static constexpr int baseWidth = 1180, baseHeight = 770;
    static constexpr int traceLength = 280;

    Content (Processor& proc, Skin& s) : p (proc), skin (s)
    {
        setSize (baseWidth, baseHeight);
        detectorTrace.fill (-100.0f);
        reductionTrace.fill (0.0f);

        for (int i = 0; i < numKnobs; ++i)
        {
            const auto& spec = specs[i];
            auto& k = knobs[(size_t) i];
            addAndMakeVisible (k);
            k.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle (Slider::TextBoxBelow, false, 104, 21);
            k.setTextValueSuffix (spec.unit);
            k.setDoubleClickReturnValue (true, spec.value);
            k.setWantsKeyboardFocus (true);
            k.setTitle (spec.label);
            k.setTooltip (String (spec.label) + ": drag to adjust, hold Shift for fine control, "
                                                "double-click to reset, click the value to type.");

            auto& l = labels[(size_t) i];
            l.setText (spec.label, dontSendNotification);
            l.setJustificationType (Justification::centred);
            l.setColour (Label::textColourId, Palette::muted);
            l.setFont (Font (FontOptions (10.5f)));
            addAndMakeVisible (l);

            knobAttachments.push_back (std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.state, spec.id, k));
        }

        addAndMakeVisible (triggerBand);
        addAndMakeVisible (gateBand);
        triggerBand.setTooltip ("Only this frequency range decides when the gate opens. Drag an edge to move it, "
                                "drag the middle to shift the whole band, double-click to reset. It does not EQ the output.");
        gateBand.setTooltip ("With Frequency-dependent on, only this range is turned down and the rest passes through. "
                             "Drag an edge, drag the middle to shift, double-click to reset.");

        for (int i = 0; i < 4; ++i)
        {
            auto& t = toggles[(size_t) i];
            t.setButtonText (toggleNames[i]);
            addAndMakeVisible (t);
            toggleAttachments.push_back (std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.state, toggleIds[i], t));
        }
        toggles[0].setTooltip ("Reduce only the gated band below. Everything outside it passes through untouched.");
        toggles[1].setTooltip ("Trigger from the sidechain input bus instead of the track signal. Enable that bus in your DAW first.");
        toggles[2].setTooltip ("Monitor the trigger band on its own. This replaces the audio output while active.");
        toggles[3].setTooltip ("Latency-aligned dry path.");

        setUpToolbar();
        startTimerHz (30);
    }

    ~Content() override
    {
        stopTimer();
        for (auto* b : barButtons) b->setLookAndFeel (nullptr);
    }

    void timerCallback() override
    {
        gateBand.setActive (p.get ("band") > 0.5f);

        if (++transactionTicks >= 15)
        {
            transactionTicks = 0;
            p.undo.beginNewTransaction();
        }
        undoButton.setEnabled (p.undo.canUndo());
        redoButton.setEnabled (p.undo.canRedo());
        setupA.setToggleState (p.currentSetup == 0, dontSendNotification);
        setupB.setToggleState (p.currentSetup == 1, dontSendNotification);
        refreshPresetName();

        detectorTrace [(size_t) cursor] = p.detector .load();
        reductionTrace[(size_t) cursor] = p.reduction.load();
        cursor = (cursor + 1) % traceLength;
        repaint (24, 124, 1132, 188);
    }

    void resized() override
    {
        const int y = 86, h = 24;
        undoButton.setBounds (34, y, 58, h);
        redoButton.setBounds (94, y, 58, h);
        setupA    .setBounds (172, y, 34, h);
        setupB    .setBounds (208, y, 34, h);
        copyAcross.setBounds (246, y, 84, h);
        previous  .setBounds (352, y, 26, h);
        presetName.setBounds (382, y, 460, h);
        next      .setBounds (846, y, 26, h);
        loadSetup .setBounds (894, y, 54, h);
        saveSetup .setBounds (952, y, 54, h);

        const bool standalone = standaloneDeviceManager != nullptr;
        audioButton.setVisible (standalone);
        if (standalone)
        {
            audioButton.setBounds (1030, y, 54, h);
            aboutButton.setBounds (1088, y, 58, h);
        }
        else
        {
            aboutButton.setBounds (1030, y, 116, h);
        }

        triggerBand.setBounds (44, 332, 1092, 66);
        gateBand   .setBounds (44, 404, 1092, 66);

        const int togX[] { 32, 300, 620, 1030 };
        const int togW[] { 250, 250, 220, 120 };
        for (int i = 0; i < 4; ++i) toggles[(size_t) i].setBounds (togX[i], 492, togW[i], 26);

        for (int i = 0; i < numKnobs; ++i)
        {
            const int x = cellX (i);
            labels[(size_t) i].setBounds (x, 566, cellWidth, 15);
            knobs [(size_t) i].setBounds (x, 582, cellWidth, 118);
        }
    }

    void paint (Graphics& g) override
    {
        g.fillAll (Palette::ink);
        paintHeader (g);
        paintToolbar (g);
        paintDisplay (g);
        paintPanel (g, { 24, 320, 1132, 158 }, nullptr);
        paintControls (g);
        paintFooter (g);
    }

private:
    static constexpr int cellWidth = 104;
    static int cellX (int i) { return 36 + (int) std::lround (i * 110.8); }

    void setUpToolbar()
    {
        for (auto* b : barButtons)
        {
            b->setLookAndFeel (&barSkin);
            addAndMakeVisible (*b);
        }
        presetName.setComponentID ("field");

        undoButton.setTooltip ("Undo the last control change.");
        redoButton.setTooltip ("Redo the change you just undid.");
        setupA.setTooltip ("Switch to setup A. The current settings are kept in the setup you leave.");
        setupB.setTooltip ("Switch to setup B for an A/B comparison.");
        copyAcross.setTooltip ("Copy the current settings into the other setup, so both start from the same place.");
        previous.setTooltip ("Previous factory preset.");
        next.setTooltip ("Next factory preset.");
        presetName.setTooltip ("Click to choose a factory preset. An asterisk means the settings have been changed since it was loaded.");
        loadSetup.setTooltip ("Load a setup file from disk.");
        saveSetup.setTooltip ("Save the current settings to a file.");
        audioButton.setTooltip ("Choose the audio device and inputs for the standalone application.");

        undoButton.onClick  = [this] { p.undo.undo(); };
        redoButton.onClick  = [this] { p.undo.redo(); };
        setupA.onClick      = [this] { p.selectSetup (0); };
        setupB.onClick      = [this] { p.selectSetup (1); };
        copyAcross.onClick  = [this] { p.copySetupAcross(); };
        previous.onClick    = [this] { loadPreset ((p.presetIndex + numPresets - 1) % numPresets); };
        next.onClick        = [this] { loadPreset ((p.presetIndex + 1) % numPresets); };
        presetName.onClick  = [this] { showPresetMenu(); };
        loadSetup.onClick   = [this] { openSetupFile(); };
        saveSetup.onClick   = [this] { writeSetupFile(); };
        audioButton.onClick = [this] { showAudioSettings(); };
        aboutButton.onClick = [this] { showAbout(); };

        refreshPresetName();
    }

    void loadPreset (int n)
    {
        p.preset (n);
        refreshPresetName();
    }

    void showPresetMenu()
    {
        PopupMenu menu;
        menu.setLookAndFeel (&barSkin);
        menu.addSectionHeader ("Factory presets");
        for (int i = 0; i < numPresets; ++i)
            menu.addItem (i + 1, presetNames[i], true, i == p.presetIndex && ! modified);
        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (presetName).withMinimumWidth (presetName.getWidth()),
                            [this] (int result) { if (result > 0) loadPreset (result - 1); });
    }

    void refreshPresetName()
    {
        const auto live = p.captureParameters();
        bool changed = live.size() != p.presetSnapshot.size();
        for (size_t i = 0; ! changed && i < live.size(); ++i)
            changed = std::abs (live[i] - p.presetSnapshot[i]) > 1.0e-5f;

        const String wanted = String (presetNames[p.presetIndex]) + (changed ? "  *" : "");
        if (wanted != presetName.getButtonText()) presetName.setButtonText (wanted);
        modified = changed;
    }

    // Company data-path convention: Documents/Amanorsac Studio/<Product>/
    static File setupFolder()
    {
        return File::getSpecialLocation (File::userDocumentsDirectory)
                   .getChildFile ("Amanorsac Studio")
                   .getChildFile ("Drum Gate");
    }

    void writeSetupFile()
    {
        auto folder = setupFolder();
        folder.createDirectory();
        chooser = std::make_unique<FileChooser> ("Save setup", folder.getChildFile ("Setup.dgset"), "*.dgset");
        chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles
                                  | FileBrowserComponent::warnAboutOverwriting,
                              [this] (const FileChooser& fc)
                              {
                                  auto file = fc.getResult();
                                  if (file == File()) return;
                                  if (auto xml = p.state.copyState().createXml())
                                  {
                                      xml->setAttribute ("presetIndex", p.presetIndex);
                                      xml->writeTo (file.withFileExtension ("dgset"));
                                  }
                              });
    }

    void openSetupFile()
    {
        auto folder = setupFolder();
        chooser = std::make_unique<FileChooser> ("Load setup", folder, "*.dgset");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                              [this] (const FileChooser& fc)
                              {
                                  auto file = fc.getResult();
                                  if (! file.existsAsFile()) return;
                                  if (auto xml = parseXML (file))
                                      if (xml->hasTagName (p.state.state.getType()))
                                      {
                                          p.restoreFrom (*xml);
                                          refreshPresetName();
                                      }
                              });
    }

    void paintPanel (Graphics& g, Rectangle<float> r, const char* caption)
    {
        g.setColour (Palette::panel);
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (Palette::line);
        g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);
        if (caption != nullptr)
        {
            g.setColour (Palette::faint);
            g.setFont (Font (FontOptions (9.5f)));
            g.drawText (caption, (int) r.getRight() - 140, (int) r.getY() + 8, 120, 14, Justification::centredRight);
        }
    }

    void paintHeader (Graphics& g)
    {
        g.setColour (Palette::accent);
        for (int i = 0; i < 7; ++i)
        {
            const float h = 12.0f + (float) ((i * 17) % 29);
            g.fillRoundedRectangle (30.0f + i * 6.0f, 38.0f - h * 0.5f, 3.0f, h, 1.5f);
        }
        g.setColour (Palette::muted);
        g.setFont (Font (FontOptions (10.5f)));
        g.drawText ("AMANORSAC STUDIO", 84, 10, 260, 16, Justification::left);
        g.setColour (Palette::text);
        g.setFont (Font (FontOptions (27.0f, Font::bold)));
        g.drawText ("DRUM GATE", 82, 25, 330, 34, Justification::left);
        g.setColour (Palette::faint);
        g.setFont (Font (FontOptions (10.5f)));
        g.drawText ("PRECISION DYNAMICS  /  LINEAR PHASE", 312, 38, 340, 18, Justification::left);
    }

    void paintToolbar (Graphics& g)
    {
        auto bar = Rectangle<float> (24, 80, 1132, 36);
        g.setColour (Palette::panelDeep);
        g.fillRoundedRectangle (bar, 6.0f);
        g.setColour (Palette::line);
        g.drawRoundedRectangle (bar.reduced (0.5f), 6.0f, 1.0f);

        g.setColour (Palette::lineSoft);
        for (int x : { 162, 340, 884, 1020 })
            g.drawVerticalLine (x, 88.0f, 108.0f);

        g.setColour (Palette::faint);
        g.setFont (Font (FontOptions (9.0f)));
        g.drawText ("SETUP", 172, 64, 60, 12, Justification::left);
        g.drawText ("PRESET", 352, 64, 60, 12, Justification::left);
    }

    void paintDisplay (Graphics& g)
    {
        paintPanel (g, { 24, 124, 1132, 186 }, nullptr);

        g.setColour (Palette::muted);
        g.setFont (Font (FontOptions (10.5f)));
        g.drawText ("DETECTOR  /  GATE ACTIVITY", 44, 134, 300, 16, Justification::left);
        const bool bandOn = p.get ("band") > 0.5f;
        g.setColour (bandOn ? Palette::accent : Palette::faint);
        g.drawText (bandOn ? "FREQUENCY GATE" : "FULL BAND GATE", 500, 134, 636, 16, Justification::right);

        auto graph = Rectangle<float> (44, 158, 700, 140);
        g.setColour (Palette::panelDeep);
        g.fillRoundedRectangle (graph, 6.0f);

        auto toY = [&graph] (float db) { return graph.getBottom() - jlimit (0.0f, 1.0f, (db + 72.0f) / 72.0f) * graph.getHeight(); };

        g.setFont (Font (FontOptions (9.0f)));
        for (int db = 0; db >= -72; db -= 18)
        {
            const float y = toY ((float) db);
            g.setColour (Palette::lineSoft);
            g.drawHorizontalLine ((int) y, graph.getX(), graph.getRight());
            g.setColour (Palette::faint);
            g.drawText (String (db), (int) graph.getRight() + 6, (int) y - 7, 28, 14, Justification::left);
        }

        const float step = graph.getWidth() / (float) (traceLength - 1);

        Path fill;
        fill.startNewSubPath (graph.getX(), graph.getY());
        for (int i = 0; i < traceLength; ++i)
        {
            const float r = reductionTrace[(size_t) ((cursor + i) % traceLength)];
            fill.lineTo (graph.getX() + i * step, graph.getY() + jlimit (0.0f, 1.0f, -r / 72.0f) * graph.getHeight());
        }
        fill.lineTo (graph.getRight(), graph.getY());
        fill.closeSubPath();
        g.setColour (Palette::warm.withAlpha (0.15f));
        g.fillPath (fill);

        const float openY  = toY (p.get ("threshold"));
        const float closeY = toY (p.get ("threshold") - p.get ("hysteresis"));
        g.setColour (Palette::warm.withAlpha (0.30f));
        g.drawLine (graph.getX(), closeY, graph.getRight(), closeY, 1.0f);
        g.setColour (Palette::warm);
        g.drawLine (graph.getX(), openY, graph.getRight(), openY, 1.2f);
        g.setFont (Font (FontOptions (9.5f)));
        g.drawText ("OPENS AT " + String (p.get ("threshold"), 1) + " dB",
                    (int) graph.getX() + 6, (int) openY - 14, 200, 13, Justification::left);

        Path trace;
        for (int i = 0; i < traceLength; ++i)
        {
            const float x = graph.getX() + i * step;
            const float y = toY (detectorTrace[(size_t) ((cursor + i) % traceLength)]);
            if (i == 0) trace.startNewSubPath (x, y); else trace.lineTo (x, y);
        }
        g.setColour (Palette::accent);
        g.strokePath (trace, PathStrokeType (1.6f));

        g.setColour (Palette::line);
        g.drawRoundedRectangle (graph.reduced (0.5f), 6.0f, 1.0f);

        paintReductionMeter (g);
        paintReadout (g);
    }

    void paintReductionMeter (Graphics& g)
    {
        auto meter = Rectangle<float> (792, 158, 22, 126);
        g.setColour (Palette::panelDeep);
        g.fillRoundedRectangle (meter, 4.0f);

        const float depth  = jmax (6.0f, p.get ("depth"));
        const float amount = jlimit (0.0f, 1.0f, -p.reduction.load() / depth);
        if (amount > 0.001f)
        {
            auto bar = meter.reduced (3.0f).withHeight (amount * (meter.getHeight() - 6.0f));
            g.setGradientFill (ColourGradient (Palette::warm, bar.getCentreX(), meter.getY(),
                                               Palette::warm.withAlpha (0.4f), bar.getCentreX(), meter.getBottom(), false));
            g.fillRoundedRectangle (bar, 3.0f);
        }
        g.setColour (Palette::line);
        g.drawRoundedRectangle (meter.reduced (0.5f), 4.0f, 1.0f);
        g.setColour (Palette::faint);
        g.setFont (Font (FontOptions (8.5f)));
        g.drawText ("GR", (int) meter.getX() - 4, (int) meter.getBottom() + 3, 30, 12, Justification::centred);
    }

    void paintLevelBar (Graphics& g, const char* name, float db, int y)
    {
        auto bar = Rectangle<float> (840, (float) y, 296, 7);
        g.setColour (Palette::faint);
        g.setFont (Font (FontOptions (9.5f)));
        g.drawText (name, (int) bar.getX(), y - 15, 60, 13, Justification::left);
        g.drawText (String (db, 1) + " dB", (int) bar.getRight() - 90, y - 15, 90, 13, Justification::right);
        g.setColour (Palette::panelDeep);
        g.fillRoundedRectangle (bar, 3.5f);
        const float fraction = jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        if (fraction > 0.0f)
        {
            g.setColour (db > -1.0f ? Palette::warm : Palette::accent);
            g.fillRoundedRectangle (bar.withWidth (jmax (5.0f, bar.getWidth() * fraction)), 3.5f);
        }
    }

    void paintReadout (Graphics& g)
    {
        const float gr = jmax (0.0f, -p.reduction.load());
        g.setColour (Palette::text);
        g.setFont (Font (FontOptions (skin.mono).withHeight (42.0f)));
        g.drawText (String (gr, 1), 840, 154, 296, 48, Justification::centred);
        g.setColour (Palette::muted);
        g.setFont (Font (FontOptions (9.5f)));
        g.drawText ("GATE REDUCTION  /  dB", 840, 202, 296, 14, Justification::centred);

        const bool bypassed = p.get ("bypass") > 0.5f;
        const bool open = p.reduction.load() > -0.5f;
        g.setColour (bypassed ? Palette::warm : open ? Palette::accent : Palette::faint);
        g.drawText (bypassed ? "BYPASSED" : open ? "OPEN" : "CLOSED", 840, 218, 296, 14, Justification::centred);

        paintLevelBar (g, "IN",  p.input .load(), 258);
        paintLevelBar (g, "OUT", p.output.load(), 290);
    }

    void paintControls (Graphics& g)
    {
        paintPanel (g, { 24, 530, 1132, 190 }, nullptr);

        for (auto& group : knobGroups)
        {
            const int x = cellX (group.first);
            g.setColour (Palette::muted);
            g.setFont (Font (FontOptions (9.5f)));
            g.drawText (group.name, x + 2, 542, 200, 14, Justification::left);

            if (group.first > 0)
            {
                g.setColour (Palette::lineSoft);
                g.drawVerticalLine (x - 7, 540.0f, 710.0f);
            }
        }
    }

    void paintFooter (Graphics& g)
    {
        g.setColour (Palette::faint);
        g.setFont (Font (FontOptions (10.0f)));
        g.drawText (String (p.gate.latencySamples()) + " SAMPLES LATENCY  /  STEREO LINKED", 32, 734, 500, 16, Justification::left);
        g.drawText ("FILTER THE TRIGGER.  SHAPE THE TAIL.", 640, 734, 480, 16, Justification::right);
    }

    void showAudioSettings()
    {
        if (standaloneDeviceManager == nullptr) return;
        DialogWindow::LaunchOptions o;
        o.dialogTitle = "Audio Settings";
        o.content.setOwned (new AudioSettingsPanel (*standaloneDeviceManager));
        o.dialogBackgroundColour = Palette::ink;
        o.escapeKeyTriggersCloseButton = true;
        o.useNativeTitleBar = true;
        o.resizable = false;
        o.componentToCentreAround = this;
        o.launchAsync();
    }

    void showAbout()
    {
        DialogWindow::LaunchOptions o;
        o.dialogTitle = "About Amanorsac Drum Gate";
        o.content.setOwned (new AboutPanel());
        o.dialogBackgroundColour = Palette::ink;
        o.escapeKeyTriggersCloseButton = true;
        o.useNativeTitleBar = true;
        o.resizable = false;
        o.componentToCentreAround = this;
        o.launchAsync();
    }

    Processor& p;
    Skin& skin;
    BarSkin barSkin;

    TextButton undoButton { "UNDO" }, redoButton { "REDO" };
    TextButton setupA { "A" }, setupB { "B" }, copyAcross { "COPY A>B" };
    TextButton previous { "<" }, next { ">" }, presetName { "" };
    TextButton loadSetup { "LOAD" }, saveSetup { "SAVE" }, audioButton { "AUDIO" }, aboutButton { "ABOUT" };
    std::vector<TextButton*> barButtons { &undoButton, &redoButton, &setupA, &setupB, &copyAcross,
                                          &previous, &presetName, &next, &loadSetup, &saveSetup,
                                          &audioButton, &aboutButton };

    std::array<Slider, (size_t) numKnobs> knobs;
    std::array<Label,  (size_t) numKnobs> labels;
    std::array<ToggleButton, 4> toggles;
    std::vector<std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment>> knobAttachments;
    std::vector<std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment>> toggleAttachments;
    BandStrip triggerBand { p.state, "detLow", "detHigh", "TRIGGER BAND",
                            "what the gate listens to", Palette::accent };
    BandStrip gateBand    { p.state, "bandLow", "bandHigh", "GATED BAND",
                            "what gets turned down, in frequency mode", Palette::warm };

    std::unique_ptr<FileChooser> chooser;
    bool modified = false;
    int transactionTicks = 0;

    std::array<float, (size_t) traceLength> detectorTrace {};
    std::array<float, (size_t) traceLength> reductionTrace {};
    int cursor = 0;
};

//==============================================================================
class Editor : public AudioProcessorEditor
{
public:
    static constexpr double aspect = (double) Content::baseWidth / (double) Content::baseHeight;
    static int heightFor (int w) { return (int) std::lround (w / aspect); }

    explicit Editor (Processor& proc) : AudioProcessorEditor (proc), p (proc), content (proc, skin)
    {
        setLookAndFeel (&skin);
        addAndMakeVisible (content);

       #if JUCE_IOS
        // The host owns the view size on iOS, so there is no corner resizer. Start
        // from whatever the screen can show, within the range the layout survives.
        setResizable (false, false);
        int w = Content::baseWidth;
        if (auto* display = Desktop::getInstance().getDisplays().getPrimaryDisplay())
        {
            const auto area = display->userArea;
            w = jmin (area.getWidth(), (int) std::lround (area.getHeight() * aspect));
        }
        setSize (jlimit (minWidth, maxWidth, w), heightFor (jlimit (minWidth, maxWidth, w)));
       #else
        setResizable (true, true);
        if (auto* c = getConstrainer())
        {
            c->setFixedAspectRatio (aspect);
            c->setSizeLimits (minWidth, heightFor (minWidth), maxWidth, heightFor (maxWidth));
        }
        const int w = jlimit (minWidth, maxWidth, p.editorWidth);
        setSize (w, heightFor (w));
       #endif
    }

    ~Editor() override { setLookAndFeel (nullptr); }

    void paint (Graphics& g) override { g.fillAll (Palette::ink); }

    void resized() override
    {
        const double scale = (double) getWidth() / (double) Content::baseWidth;
        content.setBounds (0, 0, Content::baseWidth, Content::baseHeight);
        content.setTransform (AffineTransform::scale ((float) scale));
        p.editorWidth = getWidth();
    }

    void refreshMeters() { content.timerCallback(); }

private:
   #if JUCE_IOS
    static constexpr int minWidth = 640, maxWidth = 1770;
   #else
    static constexpr int minWidth = 944, maxWidth = 1770;
   #endif

    Processor& p;
    Skin skin;
    Content content;
    TooltipWindow tips { this, 550 };
};

AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
