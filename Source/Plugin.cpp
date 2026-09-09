#include <JuceHeader.h>
#include <BinaryData.h>
#include "Gate.h"

using namespace juce;

//==============================================================================
struct ParameterSpec { const char* id; const char* label; float min, max, value, skew; const char* unit; };

static const ParameterSpec specs[] {
    { "threshold",  "THRESHOLD",     -72,     0,    -30, 1.00f, " dB" },
    { "depth",      "DEPTH",           0,    80,     48, 1.00f, " dB" },
    { "attack",     "ATTACK",      0.01f,    30,  0.15f, 0.30f, " ms" },
    { "hold",       "HOLD",            0,   250,     35, 0.60f, " ms" },
    { "release",    "RELEASE",         5,  1500,    140, 0.35f, " ms" },
    { "hysteresis", "HYSTERESIS",      0,    18,      6, 1.00f, " dB" },
    { "retrigger",  "RETRIGGER",       0,   200,     25, 0.60f, " ms" },

    { "lookahead",  "LOOKAHEAD",       0,     5,  1.50f, 1.00f, " ms" },
    { "detLow",     "DETECT LOW",     20, 18000,     60, 0.25f, " Hz" },
    { "detHigh",    "DETECT HIGH",    20, 20000,   8000, 0.25f, " Hz" },
    { "bandLow",    "GATE LOW",       20, 18000,    120, 0.25f, " Hz" },
    { "bandHigh",   "GATE HIGH",      20, 20000,   8000, 0.25f, " Hz" },
    { "mix",        "MIX",             0,   100,    100, 1.00f, " %"  },
    { "output",     "OUTPUT",        -24,    12,      0, 1.00f, " dB" }
};
static constexpr int numKnobs = (int) (sizeof (specs) / sizeof (specs[0]));

static const char* const toggleIds[]   { "band", "external", "listen", "bypass" };
static const char* const toggleNames[] { "Frequency-dependent", "External sidechain", "Audition detector", "Bypass" };

//==============================================================================
class Processor : public AudioProcessor
{
public:
    AudioProcessorValueTreeState state;
    Gate gate;
    std::atomic<float> detector { -100 }, reduction { 0 }, input { -100 }, output { -100 };
    int editorWidth = 1040;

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
          state (*this, nullptr, "DrumGateState", layout())
    {
        gate.reset (48000);
        setLatencySamples (gate.latencySamples());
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

    void getStateInformation (MemoryBlock& b) override
    {
        auto xml = state.copyState().createXml();
        xml->setAttribute ("editorWidth", editorWidth);
        copyXmlToBinary (*xml, b);
    }

    void setStateInformation (const void* data, int size) override
    {
        if (auto xml = getXmlFromBinary (data, size))
            if (xml->hasTagName (state.state.getType()))
            {
                editorWidth = xml->getIntAttribute ("editorWidth", editorWidth);
                state.replaceState (ValueTree::fromXml (*xml));
            }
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
        setColour (ComboBox::backgroundColourId,      Palette::panel);
        setColour (ComboBox::outlineColourId,         Palette::line);
        setColour (ComboBox::textColourId,            Palette::text);
        setColour (ComboBox::arrowColourId,           Palette::muted);
        setColour (PopupMenu::backgroundColourId,     Palette::panel);
        setColour (PopupMenu::textColourId,           Palette::text);
        setColour (PopupMenu::highlightedBackgroundColourId, Palette::accentDim);
        setColour (TextButton::buttonColourId,        Palette::panel);
        setColour (TextButton::buttonOnColourId,      Palette::accent);
        setColour (TextButton::textColourOffId,       Palette::text);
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

    Font getComboBoxFont (ComboBox&) override          { return Font (FontOptions (sans).withHeight (13.5f)); }
    Font getPopupMenuFont() override                   { return Font (FontOptions (sans).withHeight (13.5f)); }
    Font getTextButtonFont (TextButton&, int) override { return Font (FontOptions (sans).withHeight (12.5f)); }

    void drawLabel (Graphics& g, Label& l) override
    {
        if (dynamic_cast<Slider*> (l.getParentComponent()) != nullptr && ! l.isBeingEdited())
        {
            auto r = l.getLocalBounds().toFloat().reduced (12.0f, 1.0f);
            g.setColour (Palette::panelDeep);
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            g.setColour (Palette::line.withAlpha (0.85f));
            g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
            g.setColour (l.getParentComponent()->isEnabled() ? Palette::text : Palette::faint);
            g.setFont (Font (FontOptions (mono).withHeight (12.0f)));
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
        const bool live = s.isEnabled();
        const auto tint = live ? Palette::accent : Palette::faint;

        g.setColour (Palette::line.withAlpha (live ? 0.9f : 0.35f));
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
        if (live)
        {
            g.setColour (tint.withAlpha (0.22f));
            g.strokePath (value, PathStrokeType (9.0f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        g.setColour (tint);
        g.strokePath (value, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));

        auto cap = Rectangle<float> (c.x - radius, c.y - radius, radius * 2, radius * 2).reduced (radius * 0.30f);
        g.setGradientFill (ColourGradient (Colour (0xff232f41), cap.getCentreX(), cap.getY(),
                                           Colour (0xff151e2b), cap.getCentreX(), cap.getBottom(), false));
        g.fillEllipse (cap);
        g.setColour (s.hasKeyboardFocus (true) ? tint : Palette::line);
        g.drawEllipse (cap.reduced (0.5f), 1.0f);

        g.setColour (live ? Palette::text : Palette::faint);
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
class Content : public Component, private Timer
{
public:
    static constexpr int baseWidth = 1040, baseHeight = 760;
    static constexpr int traceLength = 260;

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
            k.setTextBoxStyle (Slider::TextBoxBelow, false, 120, 22);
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

        for (int i = 0; i < 4; ++i)
        {
            auto& t = toggles[(size_t) i];
            t.setButtonText (toggleNames[i]);
            addAndMakeVisible (t);
            toggleAttachments.push_back (std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.state, toggleIds[i], t));
        }
        toggles[0].setTooltip ("Reduce only the selected gate band. Everything outside it passes through untouched.");
        toggles[1].setTooltip ("Trigger from the sidechain input bus instead of the track signal. Enable that bus in your DAW first.");
        toggles[2].setTooltip ("Monitor the filtered trigger signal. This replaces the audio output while active.");
        toggles[3].setTooltip ("Latency-aligned dry path.");

        const char* presetNames[] { "Default / full band", "Kick / tight low end", "Snare / natural body",
                                    "Toms / long resonance", "Hi-hat / tighten", "Cymbal spill / frequency gate",
                                    "Room / ambience control" };
        for (int i = 0; i < 7; ++i) presets.addItem (presetNames[i], i + 1);
        presets.setTextWhenNothingSelected ("Factory presets");
        presets.setTooltip ("Starting points. Selecting one replaces the current settings.");
        presets.onChange = [this] { if (presets.getSelectedId() > 0) p.preset (presets.getSelectedId() - 1); };
        addAndMakeVisible (presets);

        about.onClick = [this] { showAbout(); };
        addAndMakeVisible (about);

        startTimerHz (30);
    }

    ~Content() override { stopTimer(); }

    void timerCallback() override
    {
        const bool bandOn = p.get ("band") > 0.5f;
        knobs[10].setEnabled (bandOn);
        knobs[11].setEnabled (bandOn);

        detectorTrace [(size_t) cursor] = p.detector .load();
        reductionTrace[(size_t) cursor] = p.reduction.load();
        cursor = (cursor + 1) % traceLength;
        repaint (24, 100, 992, 212);
    }

    void resized() override
    {
        presets.setBounds (598, 40, 268, 30);
        about  .setBounds (878, 40, 134, 30);

        const int togX[] { 32, 262, 604, 900 };
        const int togW[] { 220, 220, 190, 120 };
        for (int i = 0; i < 4; ++i) toggles[(size_t) i].setBounds (togX[i], 331, togW[i], 26);

        for (int i = 0; i < numKnobs; ++i)
        {
            const int col = i % 7, row = i / 7;
            const int x = 26 + (int) std::lround (col * 141.14);
            const int y = row == 0 ? 400 : 580;
            labels[(size_t) i].setBounds (x, y, 137, 15);
            knobs [(size_t) i].setBounds (x, y + 17, 137, 126);
        }
    }

    void paint (Graphics& g) override
    {
        g.fillAll (Palette::ink);
        paintHeader (g);
        paintDisplay (g);
        paintSectionRule (g, "DYNAMICS  /  ENVELOPE", 380, 200);
        paintSectionRule (g, "DETECTION  /  SPECTRUM  /  OUTPUT", 560, 268);
        paintFooter (g);
    }

private:
    void paintHeader (Graphics& g)
    {
        g.setColour (Palette::accent);
        for (int i = 0; i < 7; ++i)
        {
            const float h = 12.0f + (float) ((i * 17) % 29);
            g.fillRoundedRectangle (30.0f + i * 6.0f, 56.0f - h * 0.5f, 3.0f, h, 1.5f);
        }
        g.setColour (Palette::muted);
        g.setFont (Font (FontOptions (10.5f)));
        g.drawText ("AMANORSAC STUDIO", 84, 27, 260, 16, Justification::left);
        g.setColour (Palette::text);
        g.setFont (Font (FontOptions (28.0f, Font::bold)));
        g.drawText ("DRUM GATE", 82, 43, 330, 36, Justification::left);
        g.setColour (Palette::faint);
        g.setFont (Font (FontOptions (10.5f)));
        g.drawText ("PRECISION DYNAMICS  /  LINEAR PHASE", 300, 56, 300, 18, Justification::left);
    }

    void paintDisplay (Graphics& g)
    {
        auto panel = Rectangle<float> (24, 100, 992, 210);
        g.setColour (Palette::panel);
        g.fillRoundedRectangle (panel, 10.0f);
        g.setColour (Palette::line);
        g.drawRoundedRectangle (panel.reduced (0.5f), 10.0f, 1.0f);

        g.setColour (Palette::muted);
        g.setFont (Font (FontOptions (10.5f)));
        g.drawText ("DETECTOR  /  GATE ACTIVITY", 44, 112, 300, 16, Justification::left);
        const bool bandOn = p.get ("band") > 0.5f;
        g.setColour (bandOn ? Palette::accent : Palette::faint);
        g.drawText (bandOn ? "FREQUENCY GATE" : "FULL BAND GATE", 400, 112, 596, 16, Justification::right);

        auto graph = Rectangle<float> (44, 140, 596, 156);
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
            g.drawText (String (db), (int) graph.getRight() + 5, (int) y - 7, 28, 14, Justification::left);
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
        g.drawText ("OPEN " + String (p.get ("threshold"), 1), (int) graph.getX() + 6, (int) openY - 14, 160, 13, Justification::left);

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
        auto meter = Rectangle<float> (686, 140, 22, 142);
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
        auto bar = Rectangle<float> (730, (float) y, 266, 7);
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
        g.drawText (String (gr, 1), 730, 140, 266, 48, Justification::centred);
        g.setColour (Palette::muted);
        g.setFont (Font (FontOptions (9.5f)));
        g.drawText ("GATE REDUCTION  /  dB", 730, 190, 266, 14, Justification::centred);

        const bool bypassed = p.get ("bypass") > 0.5f;
        const bool open = p.reduction.load() > -0.5f;
        g.setColour (bypassed ? Palette::warm : open ? Palette::accent : Palette::faint);
        g.drawText (bypassed ? "BYPASSED" : open ? "OPEN" : "CLOSED", 730, 206, 266, 14, Justification::centred);

        paintLevelBar (g, "IN",  p.input .load(), 250);
        paintLevelBar (g, "OUT", p.output.load(), 284);
    }

    void paintSectionRule (Graphics& g, const char* title, int y, int ruleStart)
    {
        g.setColour (Palette::muted);
        g.setFont (Font (FontOptions (10.0f)));
        g.drawText (title, 32, y - 8, ruleStart - 48, 16, Justification::left);
        g.setColour (Palette::lineSoft);
        g.drawHorizontalLine (y, (float) ruleStart, 1008.0f);
    }

    void paintFooter (Graphics& g)
    {
        g.setColour (Palette::lineSoft);
        g.drawHorizontalLine (726, 24.0f, 1016.0f);
        g.setColour (Palette::faint);
        g.setFont (Font (FontOptions (10.0f)));
        g.drawText (String (p.gate.latencySamples()) + " SAMPLES LATENCY  /  STEREO LINKED", 32, 734, 460, 16, Justification::left);
        g.drawText ("FILTER THE TRIGGER.  SHAPE THE TAIL.", 528, 734, 462, 16, Justification::right);
    }

    void showAbout()
    {
        struct AboutPanel : public Component
        {
            void paint (Graphics& g) override
            {
                g.fillAll (Palette::ink);
                auto logo = ImageCache::getFromMemory (BinaryData::amanorsaclogo_png, BinaryData::amanorsaclogo_pngSize);
                g.drawImageWithin (logo, 20, 18, 520, 250, RectanglePlacement::centred);
                g.setColour (Palette::text);
                g.setFont (Font (FontOptions (14.0f)));
                g.drawFittedText ("DRUM GATE 1.1.0  /  AMANORSAC STUDIO\n"
                                  "Linear-phase frequency gate with an independent detector.\n"
                                  "Variable lookahead, retrigger lockout, external sidechain.\n"
                                  "Mono or linked stereo. Offline. No telemetry.\n"
                                  "JUCE 9: AGPLv3 or commercial. Fonts: SIL OFL.",
                                  20, 280, 520, 140, Justification::centred, 6);
            }
        };
        DialogWindow::LaunchOptions o;
        o.dialogTitle = "About Amanorsac Drum Gate";
        o.content.setOwned (new AboutPanel());
        o.content->setSize (560, 440);
        o.dialogBackgroundColour = Palette::ink;
        o.escapeKeyTriggersCloseButton = true;
        o.useNativeTitleBar = true;
        o.resizable = false;
        o.componentToCentreAround = this;
        o.launchAsync();
    }

    Processor& p;
    Skin& skin;
    std::array<Slider, (size_t) numKnobs> knobs;
    std::array<Label,  (size_t) numKnobs> labels;
    std::array<ToggleButton, 4> toggles;
    std::vector<std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment>> knobAttachments;
    std::vector<std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment>> toggleAttachments;
    ComboBox presets;
    TextButton about { "About" };
    std::array<float, (size_t) traceLength> detectorTrace {};
    std::array<float, (size_t) traceLength> reductionTrace {};
    int cursor = 0;
};

//==============================================================================
class Editor : public AudioProcessorEditor
{
public:
    explicit Editor (Processor& proc) : AudioProcessorEditor (proc), p (proc), content (proc, skin)
    {
        setLookAndFeel (&skin);
        addAndMakeVisible (content);
        setResizable (true, true);
        if (auto* c = getConstrainer())
        {
            c->setFixedAspectRatio ((double) Content::baseWidth / (double) Content::baseHeight);
            c->setSizeLimits (832, 608, 1560, 1140);
        }
        const int w = jlimit (832, 1560, p.editorWidth);
        setSize (w, (int) std::lround (w * (double) Content::baseHeight / (double) Content::baseWidth));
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
    Processor& p;
    Skin skin;
    Content content;
    TooltipWindow tips { this, 550 };
};

AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
