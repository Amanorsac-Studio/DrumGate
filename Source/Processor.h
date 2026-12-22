#pragma once
#include <JuceHeader.h>
#include "Gate.h"
#include "Learn.h"

using namespace juce;

//==============================================================================
// Identifiers and order are permanent: sessions and stored setups depend on
// both. New parameters go at the end.
struct ParameterSpec { const char* id; const char* name; float min, max, value, skew; const char* unit; };

static const ParameterSpec specs[] {
    { "threshold",  "Threshold",        -72,     0,   -30, 1.00f, "dB" },
    { "hysteresis", "Hysteresis",         0,    18,     6, 1.00f, "dB" },
    { "retrigger",  "Retrigger",          0,   200,    25, 0.60f, "ms" },
    { "lookahead",  "Lookahead",          0,     5, 1.50f, 1.00f, "ms" },
    { "attack",     "Attack",         0.01f,    30, 0.15f, 0.30f, "ms" },
    { "hold",       "Hold",               0,   250,    35, 0.60f, "ms" },
    { "release",    "Release",            5,  1500,   140, 0.35f, "ms" },
    { "depth",      "Depth",              0,    80,    48, 1.00f, "dB" },
    { "mix",        "Mix",                0,   100,   100, 1.00f, "%"  },
    { "output",     "Output",           -24,    12,     0, 1.00f, "dB" },
    { "detLow",     "Trigger low cut",   20, 18000,    60, 0.25f, "Hz" },
    { "detHigh",    "Trigger high cut",  20, 20000,  8000, 0.25f, "Hz" },
    { "bandLow",    "Low crossover",     20, 18000,   300, 0.25f, "Hz" },
    { "bandHigh",   "High crossover",    20, 20000,  3000, 0.25f, "Hz" }
};
static const char* const switchIds[]   { "band", "external", "listen", "bypass" };
static const char* const switchNames[] { "Three bands", "Sidechain trigger", "Listen to trigger", "Bypass" };

// Added in 2.0.0.
static const ParameterSpec newSpecs[] {
    { "curve",     "Curve",         0, 100,  35, 1.00f, "%" },
    { "velocity",  "Velocity",      0, 100,   0, 1.00f, "%" },
    { "lowAmt",    "Low depth",     0, 100, 100, 1.00f, "%" },
    { "midAmt",    "Mid depth",     0, 100, 100, 1.00f, "%" },
    { "highAmt",   "High depth",    0, 100, 100, 1.00f, "%" },
    { "lowDecay",  "Low decay",  0.1f,   4,   2, 0.45f, "x" },
    { "highDecay", "High decay", 0.1f,   4, 0.5f, 0.45f, "x" }
};
static constexpr int legacyCount = 18;      // how many parameters 1.0.0 had

struct Preset { const char* group; const char* name; std::vector<std::pair<const char*, float>> values; };

static const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> list {
        { "Start here", "Default", {} },
        { "Start here", "Plain gate", { { "band", 0 }, { "curve", 0 } } },
        { "Kick", "Kick, tight", { { "threshold", -24 }, { "detLow", 35 }, { "detHigh", 160 }, { "detSlope", 2 }, { "hold", 45 }, { "release", 110 }, { "retrigger", 60 },
                                   { "bandLow", 180 }, { "bandHigh", 2500 }, { "lowDecay", 1.6f }, { "highDecay", 0.6f }, { "depth", 60 } } },
        { "Kick", "Kick, open boom", { { "threshold", -26 }, { "detLow", 35 }, { "detHigh", 160 }, { "detSlope", 2 }, { "hold", 60 }, { "release", 180 }, { "retrigger", 60 },
                                       { "bandLow", 150 }, { "bandHigh", 2000 }, { "lowDecay", 3 }, { "highDecay", 0.35f }, { "curve", 60 } } },
        { "Snare", "Snare top, natural", { { "threshold", -28 }, { "detLow", 150 }, { "detHigh", 2500 }, { "hold", 40 }, { "release", 150 }, { "depth", 30 },
                                           { "bandLow", 350 }, { "bandHigh", 4500 }, { "lowDecay", 1.8f }, { "highDecay", 0.45f }, { "curve", 50 } } },
        { "Snare", "Snare top, hat bleed", { { "threshold", -26 }, { "detLow", 140 }, { "detHigh", 1200 }, { "detSlope", 2 }, { "hold", 25 }, { "release", 120 }, { "depth", 42 },
                                             { "bandLow", 400 }, { "bandHigh", 3500 }, { "lowDecay", 1.6f }, { "highDecay", 0.2f } } },
        { "Snare", "Snare bottom, wires", { { "threshold", -30 }, { "detLow", 250 }, { "detHigh", 6000 }, { "hold", 25 }, { "release", 90 }, { "depth", 36 },
                                            { "bandLow", 300 }, { "bandHigh", 5000 }, { "lowDecay", 0.6f }, { "highDecay", 1 }, { "velocity", 40 } } },
        { "Toms", "Rack tom, long note", { { "threshold", -26 }, { "detLow", 80 }, { "detHigh", 500 }, { "detSlope", 2 }, { "hysteresis", 8 }, { "hold", 90 }, { "release", 260 }, { "retrigger", 70 },
                                           { "bandLow", 350 }, { "bandHigh", 2500 }, { "lowDecay", 2.4f }, { "highDecay", 0.3f }, { "curve", 60 }, { "depth", 54 } } },
        { "Toms", "Floor tom, long note", { { "threshold", -26 }, { "detLow", 50 }, { "detHigh", 350 }, { "detSlope", 2 }, { "hysteresis", 8 }, { "hold", 110 }, { "release", 320 }, { "retrigger", 90 },
                                            { "bandLow", 250 }, { "bandHigh", 2000 }, { "lowDecay", 2.6f }, { "highDecay", 0.25f }, { "curve", 60 }, { "depth", 54 } } },
        { "Cymbals and room", "Hi-hat, tighten", { { "threshold", -32 }, { "detLow", 3000 }, { "detHigh", 14000 }, { "attack", 0.05f }, { "hold", 12 }, { "release", 45 }, { "retrigger", 8 }, { "depth", 30 },
                                                   { "bandLow", 600 }, { "bandHigh", 5000 }, { "lowDecay", 0.4f }, { "highDecay", 1.4f } } },
        { "Cymbals and room", "Cymbal bleed only", { { "threshold", -28 }, { "detLow", 120 }, { "detHigh", 2500 }, { "depth", 24 }, { "release", 110 },
                                                     { "bandLow", 400 }, { "bandHigh", 3000 }, { "lowAmt", 0 }, { "midAmt", 0 }, { "highDecay", 0.6f } } },
        { "Cymbals and room", "Room, shorten", { { "threshold", -26 }, { "detLow", 60 }, { "detHigh", 4000 }, { "depth", 18 }, { "hold", 120 }, { "release", 420 }, { "retrigger", 0 }, { "lookahead", 4 },
                                                 { "bandLow", 200 }, { "bandHigh", 3500 }, { "lowDecay", 1.2f }, { "highDecay", 0.7f }, { "curve", 80 } } }
    };
    return list;
}

//==============================================================================
// What the standalone application offers the editor. Null inside a plug-in.
struct StandaloneHost
{
    virtual ~StandaloneHost() = default;
    virtual AudioDeviceManager& devices() = 0;
    virtual String openFile (const File&) = 0;      // empty on success, else a message
    virtual String fileName() const = 0;
    virtual void setPlaying (bool) = 0;
    virtual bool isPlaying() const = 0;
    virtual void setLive (bool) = 0;
    virtual bool isLive() const = 0;
};
extern StandaloneHost* standaloneHost;

//==============================================================================
class Processor : public AudioProcessor, private AudioProcessorParameter::Listener
{
public:
    static constexpr int columnsPerSecond = 150;
    static constexpr int maxSettingsBytes = 256 * 1024;

    struct Column { float in = 0, out = 0, outRms = 0, detector = 0; bool opened = false, missed = false; };
    struct Setup { std::vector<float> values, reference; String name; };

    AudioProcessorValueTreeState state;

    // Display feed, filled only while an editor is open.
    std::atomic<int> viewers { 0 };
    std::atomic<float> zoneGain[Gate::numZones] {};
    AbstractFifo columnFifo { 2048 }, scopeFifo { 32768 };
    std::vector<Column> columns { 2048 };
    std::vector<float> scopeIn { std::vector<float> (32768) }, scopeOut { std::vector<float> (32768) };
    int editorWidth = 1120;

    static String formatValue (const String& unit, float v)
    {
        if (unit == "Hz") return v >= 10000 ? String (v / 1000, 1) + " kHz" : v >= 1000 ? String (v / 1000, 2) + " kHz" : String (roundToInt (v)) + " Hz";
        if (unit == "%")  return String (roundToInt (v)) + " %";
        if (unit == "x")  return String (v, 2) + String (CharPointer_UTF8 ("\xc3\x97"));
        if (unit == "dB") return String (std::abs (v) < 0.05f ? 0.0f : v, 1) + " dB";
        return String (v, v < 10 ? 2 : v < 100 ? 1 : 0) + " ms";
    }

    static float parseValue (const String& unit, const String& text)
    {
        const auto t = text.trim().toLowerCase().substring (0, 24);
        const float v = t.getFloatValue();
        return unit == "Hz" && t.contains ("k") ? v * 1000 : unit == "ms" && t.endsWith ("s") && ! t.contains ("ms") ? v * 1000 : v;
    }

    static AudioProcessorValueTreeState::ParameterLayout layout()
    {
        AudioProcessorValueTreeState::ParameterLayout l;
        auto addFloat = [&l] (const ParameterSpec& s)
        {
            const String unit (s.unit);
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { s.id, 1 }, s.name, NormalisableRange<float> (s.min, s.max, 0.01f, s.skew), s.value,
                AudioParameterFloatAttributes().withStringFromValueFunction ([unit] (float v, int) { return formatValue (unit, v); })
                                               .withValueFromStringFunction ([unit] (const String& t) { return parseValue (unit, t); })));
        };
        for (auto& s : specs) addFloat (s);
        for (int i = 0; i < 4; ++i) l.add (std::make_unique<AudioParameterBool> (ParameterID { switchIds[i], 1 }, switchNames[i], i == 0));
        for (auto& s : newSpecs) addFloat (s);
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "detSlope", 1 }, "Trigger filter slope", StringArray { "12 dB/oct", "24 dB/oct", "48 dB/oct" }, 1));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "removed", 1 }, "Listen to what is removed", false));
        return l;
    }

    Processor()
        : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true).withOutput ("Output", AudioChannelSet::stereo(), true)
                                           .withInput ("Sidechain", AudioChannelSet::stereo(), false)),
          state (*this, nullptr, "DrumGateState", layout())
    {
        for (auto* p : getParameters()) p->addListener (this);
        for (size_t i = 0; i < raw.size(); ++i) raw[i] = state.getRawParameterValue (rawIds[i]);
        gate.reset (48000);
        setLatencySamples (gate.latencySamples());
        const auto now = capture();
        setups[0] = setups[1] = { now, now, "Default" };
        for (auto& g : zoneGain) g = 1.0f;
    }

    ~Processor() override { for (auto* p : getParameters()) p->removeListener (this); }

    const String getName() const override                 { return JucePlugin_Name; }
    bool acceptsMidi() const override                     { return false; }
    bool producesMidi() const override                    { return false; }
    double getTailLengthSeconds() const override          { return gate.latencySamples() / gate.sr; }
    int getNumPrograms() override                         { return 1; }
    int getCurrentProgram() override                      { return 0; }
    void setCurrentProgram (int) override                 {}
    const String getProgramName (int) override            { return "Session"; }
    void changeProgramName (int, const String&) override  {}
    void releaseResources() override                      {}
    AudioProcessorParameter* getBypassParameter() const override { return state.getParameter ("bypass"); }
    bool hasEditor() const override                       { return true; }
    AudioProcessorEditor* createEditor() override;

    double rate() const { return displayRate.load(); }
    int latencySamples() const { return Gate::delayFor (rate()); }

    void prepareToPlay (double sr, int) override
    {
        gate.reset (sr);
        displayRate = gate.sr;
        columnLength = jmax (1, roundToInt (gate.sr / columnsPerSecond));
        columnFill = 0; sumSquares = 0; pending = {};
        seenOpen = seenMiss = 0;
        setLatencySamples (gate.latencySamples());
    }

    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        const auto main = l.getMainInputChannelSet();
        if ((main != AudioChannelSet::mono() && main != AudioChannelSet::stereo()) || main != l.getMainOutputChannelSet()) return false;
        const auto key = l.inputBuses.size() > 1 ? l.getChannelSet (true, 1) : AudioChannelSet::disabled();
        return key.isDisabled() || key == AudioChannelSet::mono() || key == AudioChannelSet::stereo();
    }

    //==========================================================================
    void processBlock (AudioBuffer<float>& buffer, MidiBuffer&) override
    {
        ScopedNoDenormals guard;
        auto main = getBusBuffer (buffer, true, 0);
        const int channels = jmin (2, main.getNumChannels());
        if (channels < 1) return;

        gate.update (readSettings());

        auto* keyBus = getBus (true, 1);
        const bool external = value (rExternal) > 0.5f && keyBus != nullptr && keyBus->isEnabled();
        auto key = external ? getBusBuffer (buffer, true, 1) : main;
        float* l = main.getWritePointer (0);
        float* r = channels == 2 ? main.getWritePointer (1) : nullptr;
        const float* kl = key.getReadPointer (0);
        const float* kr = key.getNumChannels() > 1 ? key.getReadPointer (1) : kl;
        const bool watched = viewers.load (std::memory_order_relaxed) > 0;

        for (int i = 0; i < main.getNumSamples(); ++i)
        {
            const float side[2] { kl[i], kr[i] };
            float frame[2] { l[i], r != nullptr ? r[i] : l[i] };
            gate.tick (frame, side);
            l[i] = frame[0];
            if (r != nullptr) r[i] = frame[1];
            if (watched) watch();
        }
        for (int z = 0; z < Gate::numZones; ++z) zoneGain[z].store (gate.gain[z], std::memory_order_relaxed);
    }

    void processBlockBypassed (AudioBuffer<float>& buffer, MidiBuffer& midi) override
    {
        // Hosts that ignore the bypass parameter still get delay-matched audio.
        forceBypass = true; processBlock (buffer, midi); forceBypass = false;
    }

    //==========================================================================
    // Values, setups and history. Message thread, except where the host restores
    // a session from its own thread, hence the lock. The audio thread never
    // touches it.
    float get (const char* id) const { return state.getRawParameterValue (id)->load(); }

    void set (const char* id, float v)
    {
        auto* p = state.getParameter (id);
        p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); p->endChangeGesture();
    }

    std::vector<float> capture() const
    {
        std::vector<float> v;
        for (auto* p : getParameters()) v.push_back (p->getValue());
        return v;
    }

    void loadPreset (const Preset& preset)
    {
        std::vector<float> v;
        for (auto* p : getParameters()) v.push_back (p->getDefaultValue());
        for (auto& [id, val] : preset.values)
        {
            auto* p = state.getParameter (id);
            v[(size_t) p->getParameterIndex()] = p->convertTo0to1 (val);
        }
        // Bypass belongs to the session, not to a sound.
        const auto index = (size_t) state.getParameter ("bypass")->getParameterIndex();
        v[index] = getParameters()[(int) index]->getValue();
        change (v, preset.name);
    }

    String presetName() const { const ScopedLock sl (lock); return setups[active].name; }
    int activeSetup() const   { return active; }

    bool edited() const
    {
        const auto now = capture();
        const ScopedLock sl (lock);
        const auto& ref = setups[active].reference;
        if (ref.size() != now.size()) return true;
        const auto skip = (size_t) state.getParameter ("bypass")->getParameterIndex();
        for (size_t i = 0; i < now.size(); ++i) if (i != skip && std::abs (now[i] - ref[i]) > 1.0e-5f) return true;
        return false;
    }

    void selectSetup (int which)
    {
        if (which == active) return;
        const auto now = capture();
        std::vector<float> next;
        { const ScopedLock sl (lock); setups[active].values = now; active = which; next = setups[which].values; undoStack.clear(); redoStack.clear(); }
        apply (next);
    }

    void copyToOther()
    {
        const auto now = capture();
        const ScopedLock sl (lock);
        setups[active].values = now; setups[1 - active] = setups[active];
    }

    bool canUndo() const { const ScopedLock sl (lock); return ! undoStack.empty(); }
    bool canRedo() const { const ScopedLock sl (lock); return ! redoStack.empty(); }
    void undo() { step (undoStack, redoStack); }
    void redo() { step (redoStack, undoStack); }

    //==========================================================================
    void getStateInformation (MemoryBlock& block) override { copyXmlToBinary (*toXml(), block); }

    void setStateInformation (const void* data, int size) override
    {
        if (size > maxSettingsBytes) return;
        if (auto xml = getXmlFromBinary (data, size)) fromXml (*xml);
    }

    bool savePreset (const File& file)
    {
        const auto name = file.getFileNameWithoutExtension();
        const auto now = capture();
        { const ScopedLock sl (lock); setups[active] = { now, now, name }; }
        return toXml()->writeTo (file);
    }

    // Preset files come from anywhere, so they are size-checked and every value
    // is range-checked before it reaches a parameter.
    bool openPreset (const File& file)
    {
        if (! file.existsAsFile() || file.getSize() > maxSettingsBytes) return false;
        auto xml = parseXML (file);
        std::vector<float> v;
        if (xml == nullptr || ! readValues (*xml, v)) return false;
        const auto index = (size_t) state.getParameter ("bypass")->getParameterIndex();
        v[index] = getParameters()[(int) index]->getValue();
        change (v, file.getFileNameWithoutExtension().substring (0, 60));
        return true;
    }

    static File presetFolder()
    {
        return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Amanorsac Studio").getChildFile ("AFD Gate");
    }

private:
    enum Raw { rThreshold, rHysteresis, rRetrigger, rLookahead, rAttack, rHold, rRelease, rDepth, rMix, rOutput, rDetLow, rDetHigh, rBandLow, rBandHigh,
               rBand, rExternal, rListen, rBypass, rCurve, rVelocity, rLowAmt, rMidAmt, rHighAmt, rLowDecay, rHighDecay, rSlope, rRemoved, numRaw };
    static constexpr const char* rawIds[] { "threshold", "hysteresis", "retrigger", "lookahead", "attack", "hold", "release", "depth", "mix", "output", "detLow", "detHigh",
        "bandLow", "bandHigh", "band", "external", "listen", "bypass", "curve", "velocity", "lowAmt", "midAmt", "highAmt", "lowDecay", "highDecay", "detSlope", "removed" };

    Gate gate;
    std::array<std::atomic<float>*, numRaw> raw {};
    std::atomic<double> displayRate { 48000 };
    bool forceBypass = false;

    int columnLength = 320, columnFill = 0;
    unsigned seenOpen = 0, seenMiss = 0;
    double sumSquares = 0;
    Column pending;

    CriticalSection lock;
    Setup setups[2];
    std::atomic<int> active { 0 };
    std::vector<Setup> undoStack, redoStack;
    std::atomic<bool> applying { false };
    int gestures = 0;
    Setup beforeGesture;

    float value (Raw r) const { return raw[r]->load (std::memory_order_relaxed); }

    Gate::Settings readSettings() const
    {
        Gate::Settings s;
        s.threshold = value (rThreshold); s.hysteresis = value (rHysteresis); s.retrigger = value (rRetrigger); s.lookahead = value (rLookahead);
        s.attack = value (rAttack); s.hold = value (rHold); s.release = value (rRelease); s.depth = value (rDepth);
        s.curve = value (rCurve); s.velocity = value (rVelocity); s.mix = value (rMix); s.output = value (rOutput);
        s.detectorLow = value (rDetLow); s.detectorHigh = value (rDetHigh); s.bandLow = value (rBandLow); s.bandHigh = value (rBandHigh);
        s.lowAmount = value (rLowAmt); s.midAmount = value (rMidAmt); s.highAmount = value (rHighAmt); s.lowDecay = value (rLowDecay); s.highDecay = value (rHighDecay);
        s.slope = roundToInt (value (rSlope)); s.split = value (rBand) > 0.5f; s.listen = value (rListen) > 0.5f; s.removed = value (rRemoved) > 0.5f;
        s.bypass = forceBypass || value (rBypass) > 0.5f;
        return s;
    }

    // Audio thread: one column per 1/150 s for the history, every sample for the
    // spectrum. If the editor falls behind, data is dropped, never waited for.
    void watch()
    {
        const float in = jmax (std::abs (gate.dryFrame[0]), std::abs (gate.dryFrame[1]));
        const float out = jmax (std::abs (gate.outFrame[0]), std::abs (gate.outFrame[1]));
        pending.in = jmax (pending.in, in); pending.out = jmax (pending.out, out); pending.detector = jmax (pending.detector, gate.env);
        sumSquares += 0.5 * ((double) gate.outFrame[0] * gate.outFrame[0] + (double) gate.outFrame[1] * gate.outFrame[1]);

        int s1, n1, s2, n2;
        scopeFifo.prepareToWrite (1, s1, n1, s2, n2);
        if (n1 > 0)
        {
            scopeIn[(size_t) s1] = 0.5f * (gate.dryFrame[0] + gate.dryFrame[1]);
            scopeOut[(size_t) s1] = 0.5f * (gate.outFrame[0] + gate.outFrame[1]);
            scopeFifo.finishedWrite (1);
        }
        if (++columnFill < columnLength) return;

        pending.outRms = (float) std::sqrt (sumSquares / columnFill);
        pending.opened = gate.openCount != seenOpen; pending.missed = gate.missCount != seenMiss;
        seenOpen = gate.openCount; seenMiss = gate.missCount;
        columnFifo.prepareToWrite (1, s1, n1, s2, n2);
        if (n1 > 0) { columns[(size_t) s1] = pending; columnFifo.finishedWrite (1); }
        pending = {}; columnFill = 0; sumSquares = 0;
    }

    //==========================================================================
    void parameterValueChanged (int, float) override {}

    void parameterGestureChanged (int, bool starting) override
    {
        if (applying || ! MessageManager::existsAndIsCurrentThread()) return;
        if (starting) { if (gestures++ == 0) beforeGesture = snapshot(); return; }
        if (gestures == 0 || --gestures > 0) return;
        if (beforeGesture.values != capture()) remember (beforeGesture);
    }

    Setup snapshot() const { auto now = capture(); const ScopedLock sl (lock); auto s = setups[active]; s.values = std::move (now); return s; }

    void remember (const Setup& s)
    {
        const ScopedLock sl (lock);
        undoStack.push_back (s); redoStack.clear();
        if (undoStack.size() > 100) undoStack.erase (undoStack.begin());
    }

    void change (const std::vector<float>& values, const String& name)
    {
        remember (snapshot());
        { const ScopedLock sl (lock); setups[active] = { values, values, name }; }
        apply (values);
        // Reference what the parameters actually hold, after rounding.
        const auto now = capture();
        const ScopedLock sl (lock); setups[active].reference = now;
    }

    void step (std::vector<Setup>& from, std::vector<Setup>& to)
    {
        auto now = snapshot(); Setup next;
        {
            const ScopedLock sl (lock);
            if (from.empty()) return;
            next = from.back(); from.pop_back(); to.push_back (std::move (now)); setups[active] = next;
        }
        apply (next.values);
    }

    void apply (const std::vector<float>& values)
    {
        auto& all = getParameters();
        if ((int) values.size() != all.size()) return;
        applying = true;
        for (int i = 0; i < all.size(); ++i)
        {
            auto* p = all.getUnchecked (i);
            if (p->getValue() == values[(size_t) i]) continue;
            p->beginChangeGesture(); p->setValueNotifyingHost (values[(size_t) i]); p->endChangeGesture();
        }
        applying = false;
    }

    //==========================================================================
    static String pack (const std::vector<float>& v) { StringArray t; for (auto x : v) t.add (String (x, 6)); return t.joinIntoString (" "); }

    // Returns an empty list unless every value is usable.
    std::vector<float> unpack (const String& text, bool legacy) const
    {
        std::vector<float> v;
        for (auto& t : StringArray::fromTokens (text.substring (0, 4096), " ", {}))
            if (t.isNotEmpty()) { const float x = t.getFloatValue(); if (! std::isfinite (x)) return {}; v.push_back (jlimit (0.0f, 1.0f, x)); }
        const auto wanted = (size_t) getParameters().size();
        if (legacy && v.size() == (size_t) legacyCount) { v.resize (wanted); migrate (v); }
        return v.size() == wanted ? v : std::vector<float>();
    }

    // A 1.0.0 session keeps its sound: one gated band or none, the old release
    // shape and filter slope. Mix folds into Depth, which it duplicated.
    void migrate (std::vector<float>& v) const
    {
        auto put  = [&] (const char* id, float x) { auto* p = state.getParameter (id); v[(size_t) p->getParameterIndex()] = p->convertTo0to1 (x); };
        auto take = [&] (const char* id) { auto* p = state.getParameter (id); return p->convertFrom0to1 (v[(size_t) p->getParameterIndex()]); };
        const bool band = take ("band") > 0.5f;
        put ("curve", 0); put ("velocity", 0); put ("lowDecay", 1); put ("highDecay", 1); put ("detSlope", 0); put ("removed", 0);
        put ("lowAmt", band ? 0.0f : 100.0f); put ("midAmt", 100); put ("highAmt", band ? 0.0f : 100.0f);
        const float mix = take ("mix") * 0.01f;
        if (mix < 0.9999f) { put ("depth", -Decibels::gainToDecibels (1 - mix + mix * Decibels::decibelsToGain (-take ("depth"), -200.0f), -80.0f)); put ("mix", 100); }
    }

    bool readValues (const XmlElement& xml, std::vector<float>& v) const
    {
        if (! xml.hasTagName ("DrumGateState")) return false;
        v.clear();
        for (auto* p : getParameters()) v.push_back (p->getDefaultValue());
        for (auto* child : xml.getChildIterator())
        {
            auto* p = state.getParameter (child->getStringAttribute ("id").substring (0, 32));
            const double x = child->getDoubleAttribute ("value", std::numeric_limits<double>::quiet_NaN());
            if (p != nullptr && std::isfinite (x)) v[(size_t) p->getParameterIndex()] = jlimit (0.0f, 1.0f, p->convertTo0to1 ((float) jlimit (-1.0e6, 1.0e6, x)));
        }
        if (xml.getIntAttribute ("schema", 1) < 2) migrate (v);
        return true;
    }

    std::unique_ptr<XmlElement> toXml()
    {
        auto xml = state.copyState().createXml();
        const auto now = capture();
        const ScopedLock sl (lock);
        setups[active].values = now;
        xml->setAttribute ("schema", 2);
        xml->setAttribute ("editorWidth", editorWidth);
        xml->setAttribute ("currentSetup", active.load());
        for (int i = 0; i < 2; ++i)
        {
            const String s (i == 0 ? "A" : "B");
            xml->setAttribute ("setup" + s, pack (setups[i].values));
            xml->setAttribute ("reference" + s, pack (setups[i].reference));
            xml->setAttribute ("name" + s, setups[i].name);
        }
        return xml;
    }

    void fromXml (const XmlElement& xml)
    {
        std::vector<float> v;
        if (! readValues (xml, v)) return;
        const bool legacy = xml.getIntAttribute ("schema", 1) < 2;
        apply (v);
        const auto live = capture();
        static const char* const oldNames[] { "Default / full band", "Kick / tight low end", "Snare / natural body", "Toms / long resonance", "Hi-hat / tighten", "Cymbal spill / frequency gate", "Room / ambience control" };

        const ScopedLock sl (lock);
        editorWidth = jlimit (896, 2240, xml.getIntAttribute ("editorWidth", editorWidth));
        active = jlimit (0, 1, xml.getIntAttribute ("currentSetup", 0));
        for (int i = 0; i < 2; ++i)
        {
            const String s (i == 0 ? "A" : "B");
            auto& setup = setups[i];
            setup.values = unpack (xml.getStringAttribute ("setup" + s), legacy);
            setup.reference = unpack (xml.getStringAttribute (legacy ? String ("presetSnapshot") : "reference" + s), legacy);
            setup.name = legacy ? String (oldNames[jlimit (0, 6, xml.getIntAttribute ("presetIndex", 0))]) : xml.getStringAttribute ("name" + s, "Default").substring (0, 60);
            if (setup.values.empty()) setup.values = live;
            if (setup.reference.empty()) setup.reference = live;
        }
        setups[active].values = live;
        undoStack.clear(); redoStack.clear();
    }
};
