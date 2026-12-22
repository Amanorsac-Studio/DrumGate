#pragma once
#include "Displays.h"

//==============================================================================
// Windows inside the window: About and audio settings.
class Sheet : public Component
{
public:
    std::function<void()> onClose;
    explicit Sheet (const String& title)
    {
        setTitle (title); heading = title; setFocusContainerType (FocusContainerType::keyboardFocusContainer); setWantsKeyboardFocus (true);
        close.onClick = [this] { if (onClose) onClose(); }; addAndMakeVisible (close);
    }
    void resized() override { close.setBounds (getWidth() - 108, getHeight() - 50, 88, 30); }
    void paint (Graphics& g) override
    {
        g.setColour (Ink::panel); g.fillAll(); g.setColour (Ink::edge); g.drawRect (getLocalBounds());
    }
    bool keyPressed (const KeyPress& k) override { if (k != KeyPress::escapeKey) return false; if (onClose) onClose(); return true; }
protected:
    void paintHeading (Graphics& g, int y) { g.setColour (Ink::text); g.setFont (Type::ui (18, 650)); g.drawText (heading, 24, y, getWidth() - 48, 26, Justification::centredLeft, false); }
    String heading;
    TextButton close { "Close" };
};

class AboutSheet final : public Sheet
{
public:
    explicit AboutSheet (Processor& proc) : Sheet ("About AFD Gate"), p (proc)
    {
        const std::pair<String, String> links[] { { "Legal", "https://amanorsac.studio/legal" }, { "Privacy", "https://amanorsac.studio/privacy" }, { "hello@amanorsac.studio", "mailto:hello@amanorsac.studio" } };
        for (auto& [name, address] : links)
        {
            auto* b = buttons.add (new TextButton (name)); b->setTooltip (address); b->onClick = [a = address] { URL (a).launchInDefaultBrowser(); }; addAndMakeVisible (b);
        }
        setSize (560, 474);
    }
    void resized() override
    {
        Sheet::resized(); int x = 24; const int widths[] { 66, 74, 190 };
        for (int i = 0; i < buttons.size(); ++i) { buttons[i]->setBounds (x, getHeight() - 50, widths[i], 30); x += widths[i] + 8; }
    }
    void paint (Graphics& g) override
    {
        Sheet::paint (g);
        g.setColour (Colours::black); g.fillRect (1, 1, getWidth() - 2, 176);
        const auto logo = ImageCache::getFromMemory (BinaryData::amanorsaclockup_jpg, BinaryData::amanorsaclockup_jpgSize);
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.drawImage (logo, 160, 14, 240, 147, 110, 250, 800, 490);
        g.setColour (Ink::text); g.setFont (Type::ui (22, 650)); g.drawText ("AFD Gate", 24, 194, 300, 28, Justification::centredLeft, false);
        g.setColour (Ink::quiet); g.setFont (Type::ui (13.5f)); g.drawText ("Amanorsac Frequency Dependent Gate", 24, 222, 400, 20, Justification::centredLeft, false);
        g.setColour (Ink::text); g.setFont (Type::num (13)); g.drawText ("Version " JucePlugin_VersionString, 330, 198, 206, 22, Justification::centredRight, false);
        g.setColour (Ink::rule); g.fillRect (24, 254, getWidth() - 48, 1);

        const int n = p.latencySamples(); const double ms = n / p.rate() * 1000.0;
        const std::pair<String, String> rows[] { { "Latency", String (n) + " samples, " + String (ms, 1) + " ms, reported to your DAW" }, { "Made by", "Amanorsac Studio" }, { "Network", "None. AFD Gate never goes online." } };
        int y = 266;
        for (auto& [k, v] : rows)
        {
            g.setFont (Type::ui (13.5f)); g.setColour (Ink::quiet); g.drawText (k, 24, y, 90, 22, Justification::centredLeft, false); g.setColour (Ink::text); g.drawText (v, 118, y, 418, 22, Justification::centredLeft, false); y += 24;
        }
        g.setColour (Ink::quiet); g.setFont (Type::ui (12.5f));
        g.drawFittedText ("Built with JUCE 9, used under the AGPLv3 or a commercial licence. VST is a trademark of Steinberg Media Technologies GmbH. Inter and JetBrains Mono are used under the SIL Open Font Licence 1.1. Full notices are installed with the product.",
                          24, 350, getWidth() - 48, 58, Justification::topLeft, 4, 1.0f);
    }
private:
    Processor& p; OwnedArray<TextButton> buttons;
};

class AudioSheet final : public Sheet, private ChangeListener
{
public:
    explicit AudioSheet (AudioDeviceManager& m) : Sheet ("Audio settings"), devices (m)
    {
        const char* names[] { "Driver", "Output", "Input", "Sample rate", "Buffer size" };
        for (int i = 0; i < 5; ++i) { auto& b = boxes[(size_t) i]; b.setTitle (names[i]); b.setTextWhenNothingSelected ("None available"); b.onChange = [this, i] { changed (i); }; addAndMakeVisible (b); }
        devices.addChangeListener (this); setSize (520, 352); fill();
    }
    ~AudioSheet() override { devices.removeChangeListener (this); }
    void resized() override { Sheet::resized(); for (int i = 0; i < 5; ++i) boxes[(size_t) i].setBounds (150, 64 + i * 40, 346, 30); }
    void paint (Graphics& g) override
    {
        Sheet::paint (g); paintHeading (g, 20); g.setFont (Type::ui (13.5f)); g.setColour (Ink::quiet);
        for (int i = 0; i < 5; ++i) g.drawText (boxes[(size_t) i].getTitle(), 24, 64 + i * 40, 120, 30, Justification::centredLeft, false);
        g.setColour (Ink::red); g.setFont (Type::ui (12.5f)); g.drawFittedText (problem, 24, 262, getWidth() - 48, 34, Justification::centredLeft, 2, 1.0f);
    }
private:
    AudioDeviceManager& devices; std::array<ComboBox, 5> boxes; String problem; bool filling = false;
    static constexpr int none = 10000;

    void changeListenerCallback (ChangeBroadcaster*) override { fill(); }

    void fill()
    {
        filling = true; for (auto& b : boxes) b.clear (dontSendNotification);
        int i = 1; for (auto* t : devices.getAvailableDeviceTypes()) boxes[0].addItem (t->getTypeName(), i++);
        boxes[0].setText (devices.getCurrentAudioDeviceType(), dontSendNotification);
        const auto setup = devices.getAudioDeviceSetup();
        if (auto* t = devices.getCurrentDeviceTypeObject())
            for (int k = 0; k < 2; ++k)
            {
                auto& b = boxes[(size_t) (k + 1)]; const auto list = t->getDeviceNames (k == 1); if (k == 1) b.addItem ("No input", none);
                for (int n = 0; n < list.size(); ++n) b.addItem (list[n], n + 1);
                const int index = list.indexOf (k == 0 ? setup.outputDeviceName : setup.inputDeviceName);
                b.setSelectedId (index >= 0 ? index + 1 : k == 1 ? none : 0, dontSendNotification);
            }
        if (auto* d = devices.getCurrentAudioDevice())
        {
            for (auto r : d->getAvailableSampleRates()) boxes[3].addItem (String (r / 1000.0, 1) + " kHz", roundToInt (r));
            for (auto s : d->getAvailableBufferSizes()) boxes[4].addItem (String (s) + " samples, " + String (s / d->getCurrentSampleRate() * 1000, 1) + " ms", s);
            boxes[3].setSelectedId (roundToInt (d->getCurrentSampleRate()), dontSendNotification); boxes[4].setSelectedId (d->getCurrentBufferSizeSamples(), dontSendNotification);
        }
        filling = false; repaint();
    }

    void changed (int which)
    {
        if (filling) return; String error;
        if (which == 0) devices.setCurrentAudioDeviceType (boxes[0].getText(), true);
        else
        {
            auto s = devices.getAudioDeviceSetup();
            if (which == 1) s.outputDeviceName = boxes[1].getText();
            if (which == 2) { s.inputDeviceName = boxes[2].getSelectedId() == none ? String() : boxes[2].getText(); s.useDefaultInputChannels = true; }
            if (which == 3) s.sampleRate = boxes[3].getSelectedId();
            if (which == 4) s.bufferSize = boxes[4].getSelectedId();
            error = devices.setAudioDeviceSetup (s, true);
        }
        problem = error.isEmpty() ? String() : "That device would not open. Check it is connected and not in use by another app, then choose it again.";
        fill();
    }
};

//==============================================================================
class Content final : public Component, public FileDragAndDropTarget
{
public:
    static constexpr int baseWidth = 1120, baseHeight = 744;

    Content (Processor& proc, Look& l) : p (proc), look (l), spectrum (proc)
    {
        setSize (baseWidth, baseHeight);
        p.viewers++;

        //-- header
        presetButton.setComponentID ("menu"); presetButton.setTitle ("Preset"); presetButton.setTooltip ("Choose a preset, or open one of your own.");
        presetButton.onClick = [this] { showPresets(); };
        previousButton.onClick = [this] { stepPreset (-1); }; nextButton.onClick = [this] { stepPreset (1); };
        undoButton.onClick = [this] { p.undo(); }; redoButton.onClick = [this] { p.redo(); };
        setups.onPick = [this] (int i) { p.selectSetup (i); };
        copyButton.onClick = [this] { p.copyToOther(); say (p.activeSetup() == 0 ? "Copied A to B." : "Copied B to A."); };
        bypassButton.setClickingTogglesState (false); bypassButton.onClick = [this] { p.set ("bypass", p.get ("bypass") > 0.5f ? 0.0f : 1.0f); };
        menuButton.onClick = [this] { showMenu(); };
        for (Component* c : std::initializer_list<Component*> { &previousButton, &presetButton, &nextButton, &undoButton, &redoButton, &setups, &copyButton, &bypassButton, &menuButton }) addAndMakeVisible (c);

        if (standaloneHost != nullptr)
        {
            playButton.onClick = [] { standaloneHost->setPlaying (! standaloneHost->isPlaying()); };
            fileButton.setComponentID ("left"); fileButton.setTooltip ("Open a drum recording and loop it through the gate."); fileButton.onClick = [this] { chooseAudio(); };
            source.onPick = [] (int i) { standaloneHost->setLive (i == 1); };
            for (Component* c : std::initializer_list<Component*> { &playButton, &fileButton, &source }) addAndMakeVisible (c);
        }

        //-- history
        addAndMakeVisible (history); addAndMakeVisible (threshold); addAndMakeVisible (meters);
        history.emptyText = standaloneHost != nullptr ? "Drop a drum recording here to hear it through the gate." : "Play your track to see each hit here.";
        learnButton.setTooltip ("Listens for four seconds, then puts the threshold between your hits and the bleed."); learnButton.onClick = [this] { learnLeft = learnLeft > 0 ? 0 : learnColumns; };
        freezeButton.setTooltip ("Holds the picture still so you can look at a hit."); freezeButton.onClick = [this] { history.setFrozen (! history.isFrozen()); };
        listen.onPick = [this] (int i) { p.set ("listen", i == 1 ? 1.0f : 0.0f); p.set ("removed", i == 2 ? 1.0f : 0.0f); };
        for (Component* c : std::initializer_list<Component*> { &learnButton, &freezeButton, &listen }) addAndMakeVisible (c);

        //-- spectrum
        addAndMakeVisible (spectrum);
        for (auto* f : { &detLow, &detHigh, &bandLow, &bandHigh }) addAndMakeVisible (f);
        detLow.partner = &detHigh; detHigh.partner = &detLow; bandLow.partner = &bandHigh; bandHigh.partner = &bandLow;
        bandsButton.setTooltip ("Gates low, mid and high separately, so a drum can ring while the cymbals close. Off gates everything together.");
        bandsButton.onClick = [this] { p.set ("band", p.get ("band") > 0.5f ? 0.0f : 1.0f); }; addAndMakeVisible (bandsButton);
        for (auto* c : { &lowDepth, &lowDecay, &midDepth, &highDepth, &highDecay }) addAndMakeVisible (c);
        slope.onPick = [this] (int i) { p.set ("detSlope", (float) i); }; key.onPick = [this] (int i) { p.set ("external", (float) i); };
        addAndMakeVisible (slope); addAndMakeVisible (key);

        //-- knobs
        for (auto* k : { &attack, &hold, &release, &curve, &velocity, &depth, &output, &hysteresis, &retrigger, &lookahead }) addAndMakeVisible (k);
        for (auto* b : { &presetButton, &learnButton, &freezeButton, &bandsButton, &fileButton }) b->setMouseClickGrabsKeyboardFocus (false);
        refresh (0);
    }

    ~Content() override { p.viewers--; }

    void resized() override
    {
        const int hy = 13, hh = 30;
        previousButton.setBounds (214, hy, 26, hh); presetButton.setBounds (242, hy, 232, hh); nextButton.setBounds (476, hy, 26, hh);
        undoButton.setBounds (516, hy, 30, hh); redoButton.setBounds (548, hy, 30, hh);
        setups.setBounds (592, hy, 66, hh); copyButton.setBounds (662, hy, 30, hh);
        playButton.setBounds (716, hy, 30, hh); fileButton.setBounds (748, hy, 146, hh); source.setBounds (900, hy, 116, hh);
        bypassButton.setBounds (1036, hy, 32, hh); menuButton.setBounds (1072, hy, 32, hh);

        learnButton.setBounds (76, 66, 112, 28); freezeButton.setBounds (194, 66, 72, 28); listen.setBounds (826, 66, 222, 28);
        threshold.setBounds (16, 102, 1032, 258); history.setBounds (76, 102, 972, 258); meters.setBounds (1064, 102, 32, 258);

        spectrum.setBounds (76, 378, 972, 176);
        for (auto* f : { &detLow, &detHigh, &bandLow, &bandHigh }) f->setBounds (76, 378, 972, 158);

        const int by = 566, bh = 28;
        bandsButton.setBounds (76, by, 104, bh);
        lowDepth.setBounds (232, by, 116, bh); lowDecay.setBounds (352, by, 108, bh);
        midDepth.setBounds (496, by, 108, bh);
        highDepth.setBounds (650, by, 112, bh); highDecay.setBounds (766, by, 104, bh);
        slope.setBounds (892, by, 158, bh);

        int x = 28; const int ky = 618, kh = 106;
        for (auto* k : { &attack, &hold, &release, &curve, &velocity, &depth }) { k->setBounds (x, ky, 100, kh); x += 104; if (k == &velocity) x += 20; }
        x += 24; for (auto* k : { &hysteresis, &retrigger, &lookahead }) { k->setBounds (x, ky, 88, kh); x += 90; }
        output.setBounds (1000, ky, 100, kh);
        key.setBounds (550, 66, 190, 28);
        if (shade != nullptr) { shade->setBounds (getLocalBounds()); sheet->setCentrePosition (getLocalBounds().getCentre()); }
    }

    void paint (Graphics& g) override
    {
        g.fillAll (Ink::back);
        // wordmark
        g.setColour (Colour (0xff2e7eff)); const float bars[] { 6, 14, 24, 17, 9 };
        for (int i = 0; i < 5; ++i) g.fillRoundedRectangle (18 + (float) i * 5, 28 - bars[i] * 0.5f, 3, bars[i], 1.5f);
        g.setColour (Ink::text); g.setFont (Type::ui (20, 680)); g.drawText ("AFD Gate", 52, 14, 150, 28, Justification::centredLeft, false);
        g.setColour (Ink::rule); g.fillRect (0, 55, getWidth(), 1);

        g.setColour (Ink::panel); g.fillRect (0, 606, getWidth(), getHeight() - 606); g.setColour (Ink::rule); g.fillRect (0, 606, getWidth(), 1);
        for (int x : { 556, 694, 984 }) g.fillRect (x, 624, 1, 94);

        // colour key, which doubles as the names of the three traces
        const std::tuple<Colour, const char*, int> traces[] { { Ink::grey, "In", 286 }, { Ink::ice, "Out", 332 }, { Ink::amber, "Trigger", 388 } };
        g.setFont (Type::ui (12.5f, 500));
        for (auto& [c, name, x] : traces) { g.setColour (c); g.fillRect (x, 75, 10, 10); g.setColour (Ink::text); g.drawText (name, x + 15, 66, 60, 28, Justification::centredLeft, false); }
        g.setColour (Ink::quiet); g.drawText ("Trigger from", 462, 66, 84, 28, Justification::centredRight, false); g.drawText ("Listen to", 756, 66, 62, 28, Justification::centredRight, false);
        g.setColour (p.get ("band") > 0.5f ? Ink::text : Ink::grey); g.setFont (Type::ui (13, 600));
        g.drawText ("Low", 192, 566, 34, 28, Justification::centredRight, false); g.drawText ("Mid", 464, 566, 30, 28, Justification::centredRight, false); g.drawText ("High", 608, 566, 36, 28, Justification::centredRight, false);
        g.setFont (Type::num (11, 450)); g.setColour (Ink::quiet); g.drawText ("IN", 1058, 362, 26, 14, Justification::centred, false); g.drawText ("OUT", 1074, 362, 30, 14, Justification::centred, false);
        for (int db = -12; db > -72; db -= 24) { const float y = dbToY ((float) db, history.getBounds().toFloat()); g.drawText (String (db), 20, (int) y - 8, 50, 16, Justification::centredRight, false); }
    }

    //-- called once per display frame
    void refresh (double seconds)
    {
        int s1, n1, s2, n2; const int ready = p.columnFifo.getNumReady(); p.columnFifo.prepareToRead (ready, s1, n1, s2, n2);
        float in = 0, out = 0;
        auto take = [&] (int s, int n) { for (int i = 0; i < n; ++i) { const auto& c = p.columns[(size_t) (s + i)]; history.push (c); in = jmax (in, c.in); out = jmax (out, c.out); if (learnLeft > 0) { heard.push_back (toDb (c.detector)); if (--learnLeft == 0) finishLearning(); } } };
        take (s1, n1); take (s2, n2); p.columnFifo.finishedRead (n1 + n2);
        meters.push (in, out); history.setCloseLevel (p.get ("threshold") - p.get ("hysteresis"));
        // The eye reads the spectrum more slowly than the hits, so it runs at half rate.
        if ((oddFrame = ! oddFrame) || seconds == 0) { spectrum.update(); spectrum.repaint(); }
        if (messageLeft > 0 && (messageLeft -= seconds) <= 0) history.message = {};
        if (learnLeft > 0) { history.message = "Listening. Play the busiest part."; messageLeft = 0.5; } else heard.clear();
        history.repaint(); meters.repaint();

        if ((sinceControls += seconds) < 0.1 && seconds > 0) return; sinceControls = 0;
        const auto name = p.presetName() + (p.edited() ? " (edited)" : ""); if (presetButton.getButtonText() != name) presetButton.setButtonText (name);
        undoButton.setEnabled (p.canUndo()); redoButton.setEnabled (p.canRedo()); setups.show (p.activeSetup());
        bypassButton.setToggleState (p.get ("bypass") > 0.5f, dontSendNotification); freezeButton.setToggleState (history.isFrozen(), dontSendNotification);
        learnButton.setButtonText (learnLeft > 0 ? "Listening " + String ((learnLeft + Processor::columnsPerSecond - 1) / Processor::columnsPerSecond) : String ("Learn")); learnButton.setToggleState (learnLeft > 0, dontSendNotification);
        listen.show (p.get ("listen") > 0.5f ? 1 : p.get ("removed") > 0.5f ? 2 : 0); key.show (p.get ("external") > 0.5f ? 1 : 0); slope.show (roundToInt (p.get ("detSlope")));
        const bool bands = p.get ("band") > 0.5f;
        if (bandsButton.getToggleState() != bands || seconds == 0)
        {
            bandsButton.setToggleState (bands, dontSendNotification); for (Component* c : std::initializer_list<Component*> { &lowDepth, &lowDecay, &midDepth, &highDepth, &highDecay }) c->setEnabled (bands);
            bandLow.setVisible (bands); bandHigh.setVisible (bands); repaint (180, 560, 480, 40);
        }
        if (standaloneHost != nullptr)
        {
            const auto file = standaloneHost->fileName(); fileButton.setButtonText (file.isEmpty() ? String ("Open recording") : file);
            playButton.setIcon (standaloneHost->isPlaying() ? IconButton::stop : IconButton::play); playButton.setEnabled (file.isNotEmpty() && ! standaloneHost->isLive()); source.show (standaloneHost->isLive() ? 1 : 0);
        }
    }

    void say (const String& text) { history.message = text; messageLeft = 4; }

    void openSheet (std::unique_ptr<Sheet> s)
    {
        closeSheet(); shade = std::make_unique<Shade>(); shade->onClick = [this] { closeSheet(); }; addAndMakeVisible (*shade); shade->setBounds (getLocalBounds());
        // Closed on the next message, because the button being clicked is inside it.
        const SafePointer<Content> safe (this);
        sheet = std::move (s); sheet->onClose = [safe] { MessageManager::callAsync ([safe] { if (safe != nullptr) const_cast<Content*> (safe.getComponent())->closeSheet(); }); };
        addAndMakeVisible (*sheet); sheet->setCentrePosition (getLocalBounds().getCentre()); if (isShowing()) sheet->grabKeyboardFocus();
    }
    void openAbout() { openSheet (std::make_unique<AboutSheet> (p)); }

    bool isInterestedInFileDrag (const StringArray& files) override { return standaloneHost != nullptr && files.size() == 1; }
    void filesDropped (const StringArray& files, int, int) override { openAudio (File (files[0])); }

private:
    struct Shade final : public Component
    {
        std::function<void()> onClick;
        void paint (Graphics& g) override { g.fillAll (Colours::black.withAlpha (0.6f)); }
        void mouseUp (const MouseEvent&) override { if (onClick) onClick(); }
    };
    void closeSheet() { sheet = nullptr; shade = nullptr; }

    void finishLearning()
    {
        const auto r = Learn::threshold (heard, (float) Processor::columnsPerSecond);
        if (! r.ok) { say ("Not enough hits to go on. Play the busiest part, then press Learn again."); return; }
        p.set ("threshold", r.threshold); say ("Threshold set to " + String (r.threshold, 1) + " dB from " + String (r.hits) + " hits.");
    }

    //-- presets
    static Array<File> userPresets()
    {
        auto files = Processor::presetFolder().findChildFiles (File::findFiles, false, "*.afdset"); files.sort();
        if (files.size() > 200) files.removeRange (200, files.size() - 200);
        return files;
    }

    void showPresets()
    {
        PopupMenu m; m.setLookAndFeel (&look); const auto& list = factoryPresets(); const auto current = p.presetName(); String group;
        for (size_t i = 0; i < list.size(); ++i)
        {
            if (group != list[i].group) { group = list[i].group; m.addSectionHeader (group); }
            m.addItem ((int) i + 1, list[i].name, true, current == list[i].name);
        }
        const auto files = userPresets();
        if (! files.isEmpty()) { m.addSeparator(); m.addSectionHeader ("Your presets"); for (int i = 0; i < files.size(); ++i) m.addItem (1000 + i, files[i].getFileNameWithoutExtension(), true, current == files[i].getFileNameWithoutExtension()); }
        m.addSeparator(); m.addItem (5000, "Save preset..."); m.addItem (5001, "Open preset...");
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (presetButton).withMinimumWidth (232), [safe = SafePointer<Content> (this), files] (int id)
        {
            if (safe == nullptr || id == 0) return;
            if (id == 5000) safe->savePreset(); else if (id == 5001) safe->choosePreset(); else if (id >= 1000) safe->openPreset (files[id - 1000]); else safe->p.loadPreset (factoryPresets()[(size_t) id - 1]);
        });
    }

    void stepPreset (int by)
    {
        const auto& list = factoryPresets(); const auto files = userPresets(); const int total = (int) list.size() + files.size(); const auto current = p.presetName(); int index = 0;
        for (int i = 0; i < total; ++i) if (current == (i < (int) list.size() ? String (list[(size_t) i].name) : files[i - (int) list.size()].getFileNameWithoutExtension())) index = i;
        index = (index + by + total) % total;
        if (index < (int) list.size()) p.loadPreset (list[(size_t) index]); else openPreset (files[index - (int) list.size()]);
    }

    void openPreset (const File& f) { if (! p.openPreset (f)) say ("That file is not an AFD Gate preset, or it is damaged. Nothing was changed."); }

    void savePreset()
    {
        const auto folder = Processor::presetFolder(); folder.createDirectory();
        chooser = std::make_unique<FileChooser> ("Save preset", folder.getChildFile ("My preset.afdset"), "*.afdset");
        chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, [safe = SafePointer<Content> (this)] (const FileChooser& c)
        {
            const auto f = c.getResult(); if (safe == nullptr || f == File()) return;
            safe->say (safe->p.savePreset (f.withFileExtension ("afdset")) ? "Preset saved." : "The preset could not be saved there. Choose another folder and try again.");
        });
    }

    void choosePreset()
    {
        chooser = std::make_unique<FileChooser> ("Open preset", Processor::presetFolder(), "*.afdset");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [safe = SafePointer<Content> (this)] (const FileChooser& c) { if (safe != nullptr && c.getResult() != File()) safe->openPreset (c.getResult()); });
    }

    void showMenu()
    {
        PopupMenu m; m.setLookAndFeel (&look); m.addItem (1, "Save preset..."); m.addItem (2, "Open preset..."); m.addItem (3, "Show presets folder"); m.addSeparator();
        if (standaloneHost != nullptr) m.addItem (4, "Audio settings"); m.addItem (5, "About AFD Gate");
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (menuButton), [safe = SafePointer<Content> (this)] (int id)
        {
            if (safe == nullptr) return;
            if (id == 1) safe->savePreset(); if (id == 2) safe->choosePreset(); if (id == 5) safe->openAbout();
            if (id == 3) { Processor::presetFolder().createDirectory(); Processor::presetFolder().revealToUser(); }
            if (id == 4 && standaloneHost != nullptr) safe->openSheet (std::make_unique<AudioSheet> (standaloneHost->devices()));
        });
    }

    void chooseAudio()
    {
        chooser = std::make_unique<FileChooser> ("Open recording", File::getSpecialLocation (File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [safe = SafePointer<Content> (this)] (const FileChooser& c) { if (safe != nullptr && c.getResult() != File()) safe->openAudio (c.getResult()); });
    }
    void openAudio (const File& f) { const auto problem = standaloneHost->openFile (f); if (problem.isNotEmpty()) say (problem); }

    static constexpr int learnColumns = 4 * Processor::columnsPerSecond;
    Processor& p; Look& look;

    IconButton previousButton { IconButton::previous, "Previous preset", "Previous preset" }, nextButton { IconButton::next, "Next preset", "Next preset" };
    TextButton presetButton;
    IconButton undoButton { IconButton::undo, "Undo", "Undo the last change" }, redoButton { IconButton::redo, "Redo", "Redo" };
    Segments setups { { "A", "B" }, "Setup", { "Setup A. Switch between A and B to compare two sets of settings.", "Setup B. Switch between A and B to compare two sets of settings." } };
    IconButton copyButton { IconButton::copy, "Copy to the other setup", "Copy these settings to the other setup" };
    IconButton playButton { IconButton::play, "Play or stop the recording", "Play or stop the recording" };
    TextButton fileButton; Segments source { { "File", "Live" }, "Source", { "Listen to the recording you opened.", "Listen to your audio input. Use headphones if that input is a microphone." } };
    IconButton bypassButton { IconButton::power, "Bypass", "Bypass, with matching delay" }, menuButton { IconButton::menu, "Menu", "Presets folder, settings and About" };

    History history; ThresholdLine threshold { p }; Meters meters;
    TextButton learnButton { "Learn" }, freezeButton { "Freeze" };
    Segments listen { { "Output", "Trigger", "Removed" }, "Listen to", { "The gated sound.", "Only what the trigger filter hears.", "Only what the gate is taking away. If you hear drum in here, close the gate less." } };
    Segments key { { "This track", "Sidechain" }, "Trigger from", { "This track opens the gate.", "Another track opens the gate. Send it to the AFD Gate sidechain in your DAW." } };

    Spectrum spectrum;
    FreqLine detLow   { p, "detLow",   true,  true,  "The trigger ignores everything below this. It does not change the sound." };
    FreqLine detHigh  { p, "detHigh",  true,  false, "The trigger ignores everything above this. It does not change the sound." };
    FreqLine bandLow  { p, "bandLow",  false, true,  "Where Low ends and Mid begins." };
    FreqLine bandHigh { p, "bandHigh", false, false, "Where Mid ends and High begins." };
    TextButton bandsButton { "Three bands" };
    Cell lowDepth  { p, "lowAmt",   "Depth", "How much of Depth the low band gets. At 0 % the lows are never gated." };
    Cell lowDecay  { p, "lowDecay", "Decay", "How long the lows ring compared with Release. Above 1 lets a drum keep its note." };
    Cell midDepth  { p, "midAmt",   "Depth", "How much of Depth the mid band gets. The mid band follows Release exactly." };
    Cell highDepth { p, "highAmt",  "Depth", "How much of Depth the high band gets." };
    Cell highDecay { p, "highDecay", "Decay", "How long the highs ring compared with Release. Below 1 clears cymbals quickly." };
    Segments slope { { "12 dB", "24 dB", "48 dB" }, "Trigger filter slope", { "Trigger filter: 12 dB per octave.", "Trigger filter: 24 dB per octave.", "Trigger filter: 48 dB per octave, for tight separation." } };

    Knob attack     { p, "attack",     "How fast the gate opens. Keep it short for drums." };
    Knob hold       { p, "hold",       "How long the gate stays fully open after the last loud moment." };
    Knob release    { p, "release",    "How long the gate takes to close." };
    Knob curve      { p, "curve",      "Shape of the close. 0 drops quickly then trails off. 100 falls evenly, like a drum's own decay." };
    Knob velocity   { p, "velocity",   "Closes sooner after soft hits, so ghost notes stay short and loud hits ring." };
    Knob depth      { p, "depth",      "How far the gate turns down. Lower values keep some natural bleed." };
    Knob hysteresis { p, "hysteresis", "How far below the threshold the level must fall before the gate closes. The dashed line shows it." };
    Knob retrigger  { p, "retrigger",  "After closing, the gate ignores new hits for this long. Set it to 0 for fast rolls." };
    Knob lookahead  { p, "lookahead",  "Opens the gate ahead of the hit so the front is never clipped. It does not change latency." };
    Knob output     { p, "output",     "Output level.", true };

    std::unique_ptr<Shade> shade; std::unique_ptr<Sheet> sheet; std::unique_ptr<FileChooser> chooser;
    std::vector<float> heard; int learnLeft = 0; double messageLeft = 0, sinceControls = 0; bool oddFrame = false;
};

//==============================================================================
class Editor final : public AudioProcessorEditor
{
public:
    static constexpr int minWidth = 896, maxWidth = 2240;
    static int heightFor (int w) { return roundToInt (w * (double) Content::baseHeight / Content::baseWidth); }

    explicit Editor (Processor& proc) : AudioProcessorEditor (proc), p (proc), content (proc, look)
    {
        setLookAndFeel (&look); addAndMakeVisible (content); setResizable (true, true);
        getConstrainer()->setFixedAspectRatio ((double) Content::baseWidth / Content::baseHeight);
        getConstrainer()->setSizeLimits (minWidth, heightFor (minWidth), maxWidth, heightFor (maxWidth));
        const int w = jlimit (minWidth, maxWidth, p.editorWidth); setSize (w, heightFor (w));
    }
    ~Editor() override { setLookAndFeel (nullptr); }

    void paint (Graphics& g) override { g.fillAll (Ink::back); }
    void resized() override { content.setTransform (AffineTransform::scale ((float) getWidth() / (float) Content::baseWidth)); p.editorWidth = getWidth(); }
    Content& view() { return content; }

private:
    Processor& p; Look look; Content content; TooltipWindow tips { this, 600 };
    double last = 0;
    // Tied to the screen's own refresh, and silent while the window is hidden.
    VBlankAttachment frames { this, [this] (double now) { const double gap = now - last; if (gap < 1.0 / 31.0) return; last = now; content.refresh (jlimit (0.001, 0.25, gap)); } };
};
