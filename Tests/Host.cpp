#include "../Source/Plugin.cpp"
#include "../Source/Recording.h"
#include <iostream>

// Checks the whole plug-in in process, and renders the pictures used in the docs
// so they can never show an interface that does not exist.
static int checks = 0, failures = 0;
static void check (bool ok, const String& name) { ++checks; if (! ok) { ++failures; std::cerr << "FAIL: " << name << std::endl; } }

//==============================================================================
// A made-up but drum-shaped track: snare hits, a few ghosts, and cymbal wash.
struct Drums
{
    Random rng { 7 }; double phase = 0; float wash = 0, last = 0; int n = 0;
    float next (double sr)
    {
        const int beat = (int) (sr * 0.42), step = n / beat, at = n % beat; const double t = at / sr; const bool ghost = step % 4 == 2;
        const float level = ghost ? 0.11f : step % 4 == 0 ? 0.85f : 0.66f; const float white = rng.nextFloat() * 2 - 1;
        phase += 2 * Gate::pi * (185 + 90 * std::exp (-t * 60)) / sr;
        const float body = (float) (std::sin (phase) * std::exp (-t * 13)), snap = white * (float) std::exp (-t * 38);
        const float bright = white - last; last = white;                            // cymbals sit up high
        wash = jmax (wash * (float) (1 - 2.2 / sr), at == 0 && step % 2 == 1 ? 1.0f : 0.0f);
        ++n; return level * (0.8f * body + 0.4f * snap) + bright * (0.004f + 0.022f * wash);
    }
};

static void play (Processor& p, Editor* e, double seconds, double sr = 48000, int block = 320, Drums* source = nullptr)
{
    Drums own; auto& d = source != nullptr ? *source : own; AudioBuffer<float> b (p.getTotalNumInputChannels(), block); MidiBuffer m; int rendered = 0;
    for (int i = 0; i < (int) (seconds * sr / block); ++i)
    {
        for (int s = 0; s < block; ++s) { const float x = d.next (sr); for (int c = 0; c < b.getNumChannels(); ++c) b.setSample (c, s, x); }
        p.processBlock (b, m); rendered += block;
        for (int s = 0; s < block; ++s) if (! std::isfinite (b.getSample (0, s)) || b.getSample (0, s) != b.getSample (1, s)) check (false, "finite, linked output");
        if (e != nullptr && rendered >= sr / 30) { e->view().refresh (1.0 / 30); rendered = 0; }
    }
}

static bool writePng (const Image& i, const File& f) { f.getParentDirectory().createDirectory(); f.deleteFile(); FileOutputStream s (f); return PNGImageFormat().writeImageToStream (i, s); }
static File absolute (const String& s) { return File::isAbsolutePath (s) ? File (s) : File::getCurrentWorkingDirectory().getChildFile (s); }

static Image shot (const String& preset, float scale, const std::function<void (Processor&, Editor&)>& prepare = {})
{
    Processor p; std::unique_ptr<AudioProcessorEditor> h (p.createEditor()); auto& e = dynamic_cast<Editor&> (*h);
    p.prepareToPlay (48000, 320); for (auto& f : factoryPresets()) if (preset == f.name) p.loadPreset (f);
    play (p, &e, 7.47);     // a third of a second after a hit, with the highs already closed
    if (prepare) prepare (p, e); e.view().refresh (0);
    return h->createComponentSnapshot (h->getLocalBounds(), true, scale);
}

//==============================================================================
static float ratio (Colour a, Colour b)
{
    auto lum = [] (Colour c) { auto f = [] (float v) { return v <= 0.03928f ? v / 12.92f : std::pow ((v + 0.055f) / 1.055f, 2.4f); }; return 0.2126f * f (c.getFloatRed()) + 0.7152f * f (c.getFloatGreen()) + 0.0722f * f (c.getFloatBlue()); };
    const float x = lum (a), y = lum (b); return (jmax (x, y) + 0.05f) / (jmin (x, y) + 0.05f);
}

static MemoryBlock oldSession (bool band, float mix, const char* setup)
{
    String x ("<DrumGateState editorWidth=\"1180\" presetIndex=\"2\" currentSetup=\"0\"");
    if (*setup) x << " setupA=\"" << setup << "\" setupB=\"" << setup << "\" presetSnapshot=\"" << setup << "\"";
    x << ">";
    const std::pair<const char*, float> v[] { { "threshold", -33 }, { "hysteresis", 5 }, { "retrigger", 12 }, { "lookahead", 2 }, { "attack", 0.4f }, { "hold", 22 }, { "release", 210 }, { "depth", 30 }, { "mix", mix }, { "output", 1.5f },
        { "detLow", 90 }, { "detHigh", 5000 }, { "bandLow", 1500 }, { "bandHigh", 9000 }, { "band", band ? 1.0f : 0.0f }, { "external", 0 }, { "listen", 0 }, { "bypass", 0 } };
    for (auto& [id, val] : v) x << "<PARAM id=\"" << id << "\" value=\"" << val << "\"/>";
    x << "</DrumGateState>"; MemoryBlock b; AudioProcessor::copyXmlToBinary (*parseXML (x), b); return b;
}

static int tests()
{
    Processor p; std::unique_ptr<AudioProcessorEditor> h (p.createEditor()); auto* e = dynamic_cast<Editor*> (h.get()); check (e != nullptr, "editor opens");
    p.prepareToPlay (48000, 512); play (p, e, 3);
    for (auto& f : factoryPresets()) { p.loadPreset (f); check (! p.edited() && p.presetName() == f.name, String ("preset is clean: ") + f.name); play (p, e, 0.5); }

    // Block sizes and rates, including one sample at a time.
    for (auto [sr, block] : std::initializer_list<std::pair<double, int>> { { 44100, 1 }, { 96000, 4096 }, { 192000, 64 } }) { p.prepareToPlay (sr, 32); check (p.getLatencySamples() == Gate::delayFor (sr), "latency reported"); play (p, e, 0.2, sr, block); }
    p.prepareToPlay (48000, 512);

    // Every line on the displays stays under the mouse, and Shift moves it slowly.
    {
        p.loadPreset (factoryPresets()[0]); e->view().refresh (0); int lines = 0;
        for (auto* child : e->view().getChildren())
        {
            auto* f = dynamic_cast<FreqLine*> (child); auto* t = dynamic_cast<ThresholdLine*> (child); if (f == nullptr && t == nullptr) continue;
            ++lines; auto& c = *dynamic_cast<Control*> (child); auto where = [&] { return f != nullptr ? f->lineX() : t->lineY(); };
            auto event = [&] (float moved, int mods) { const Point<float> at = f != nullptr ? Point<float> (300 + moved, 20) : Point<float> (300, 100 + moved);
                return MouseEvent (Desktop::getInstance().getMainMouseSource(), at, ModifierKeys (ModifierKeys::leftButtonModifier | mods), MouseInputSource::defaultPressure, MouseInputSource::defaultOrientation, MouseInputSource::defaultRotation, MouseInputSource::defaultTiltX, MouseInputSource::defaultTiltY, &c, &c, Time::getCurrentTime(), at, Time::getCurrentTime(), 1, true); };
            const float start = where(), way = start > 400 ? -1.0f : 1.0f; c.mouseDown (event (0, 0)); float last = start;
            for (int px = 1; px <= 60; ++px) { c.mouseDrag (event (way * (float) px, 0)); check (std::abs (where() - (start + way * (float) px)) < 0.75f && std::abs (where() - last) < 2.0f, "line follows the mouse, " + c.getTitle() + " at " + String (px) + " moved " + String (where() - start)); last = where(); }
            c.mouseUp (event (way * 60, 0)); const float from = where(); c.mouseDown (event (0, ModifierKeys::shiftModifier)); c.mouseDrag (event (way * 50, ModifierKeys::shiftModifier)); check (std::abs (std::abs (where() - from) - 6) < 0.8f, "Shift moves a line slowly"); c.mouseUp (event (way * 50, 0));
        }
        check (lines == 5, "all five lines were dragged");
    }

    // Undo, redo, edited mark.
    p.loadPreset (factoryPresets()[0]); p.set ("threshold", -20); check (p.edited(), "edit is noticed"); p.set ("release", 400);
    p.undo(); check (std::abs (p.get ("release") - 140) < 0.01f && std::abs (p.get ("threshold") + 20) < 0.001f, "undo steps back one change");
    p.undo(); check (! p.edited(), "undo back to the preset"); p.redo(); check (std::abs (p.get ("threshold") + 20) < 0.001f, "redo");
    p.loadPreset (factoryPresets()[4]); p.undo(); check (p.presetName() == "Default" && std::abs (p.get ("threshold") + 20) < 0.001f, "undo a whole preset");

    // A and B hold their own values and names.
    p.loadPreset (factoryPresets()[2]); p.selectSetup (1); p.loadPreset (factoryPresets()[7]); p.selectSetup (0); check (p.presetName() == factoryPresets()[2].name, "A keeps its preset"); p.selectSetup (1); check (p.presetName() == factoryPresets()[7].name, "B keeps its preset");
    p.copyToOther(); p.selectSetup (0); check (p.presetName() == factoryPresets()[7].name, "copy to the other setup");

    // Round trip.
    p.set ("highDecay", 0.33f); p.set ("detSlope", 2); MemoryBlock saved; p.getStateInformation (saved);
    { Processor q; q.setStateInformation (saved.getData(), (int) saved.getSize()); const auto a = p.capture(), b = q.capture(); for (size_t i = 0; i < a.size(); ++i) check (std::abs (a[i] - b[i]) < 1e-5f, "state round trip, value " + String ((int) i)); check (q.presetName() == p.presetName() && q.edited(), "preset name and edited mark survive"); }

    // Sessions saved by 1.0.0.
    {
        Processor q; auto s = oldSession (true, 100, ""); q.setStateInformation (s.getData(), (int) s.getSize());
        check (std::abs (q.get ("threshold") + 33) < 0.01f && std::abs (q.get ("release") - 210) < 0.02f && std::abs (q.get ("bandLow") - 1500) < 0.5f, "old values load");
        check (q.get ("lowAmt") == 0 && q.get ("midAmt") == 100 && q.get ("highAmt") == 0 && q.get ("curve") == 0 && q.get ("detSlope") == 0, "old band mode gates only its band");
        s = oldSession (false, 60, ""); q.setStateInformation (s.getData(), (int) s.getSize());
        check (q.get ("band") == 0 && q.get ("mix") == 100, "old full band stays full band");
        const float want = 0.4f + 0.6f * Decibels::decibelsToGain (-30.0f); check (std::abs (Decibels::decibelsToGain (-q.get ("depth")) - want) < 0.001f, "old Mix becomes the same closed level");
        Processor r; const auto now = r.capture(); StringArray t; for (int i = 0; i < legacyCount; ++i) t.add (String (now[(size_t) i], 6)); s = oldSession (true, 100, t.joinIntoString (" ").toRawUTF8()); q.setStateInformation (s.getData(), (int) s.getSize()); q.selectSetup (1);
        check (std::abs (q.get ("threshold") + 30) < 0.02f && q.get ("curve") == 0, "old setup B loads");
    }

    // Damaged and hostile files leave everything alone.
    {
        const auto before = p.capture(); auto f = File::createTempFile (".afdset"); auto rejects = [&] (const String& text) { f.replaceWithText (text); return ! p.openPreset (f) && p.capture() == before; };
        check (rejects (""), "empty file"); check (rejects ("not xml at all <"), "not XML"); check (rejects ("<Other/>"), "someone else's file"); check (rejects (String::repeatedString ("x", Processor::maxSettingsBytes + 10)), "oversized file");
        f.replaceWithText ("<DrumGateState schema=\"2\"><PARAM id=\"threshold\" value=\"nan\"/><PARAM id=\"release\" value=\"1e300\"/><PARAM id=\"depth\" value=\"-900\"/><PARAM id=\"nonsense\" value=\"1\"/><PARAM/></DrumGateState>");
        check (p.openPreset (f), "odd values are tolerated"); for (auto v : p.capture()) check (std::isfinite (v) && v >= 0 && v <= 1, "values stay in range"); play (p, nullptr, 0.2); f.deleteFile();
        const char junk[] { 1, 2, 3 }; p.setStateInformation (junk, 3); p.setStateInformation (nullptr, 0);
    }

    // The standalone's recording player: mono and stereo, both sample rates, and
    // files that are not audio.
    for (int channels : { 1, 2 }) for (double rate : { 44100.0, 48000.0 })
    {
        TemporaryFile t (".wav"); AudioBuffer<float> b (channels, 9600); for (int i = 0; i < 9600; ++i) for (int c = 0; c < channels; ++c) b.setSample (c, i, 0.5f * (float) std::sin (i * 2 * Gate::pi * 10 / 9600 * (c + 1)));
        { std::unique_ptr<OutputStream> out (t.getFile().createOutputStream()); WavAudioFormat wav; auto writer = wav.createWriterFor (out, AudioFormatWriterOptions().withSampleRate (rate).withNumChannels (channels).withBitsPerSample (24)); check (writer != nullptr && writer->writeFromAudioSampleBuffer (b, 0, 9600), "test file written"); }
        Recording r; const auto problem = r.open (t.getFile()); check (problem.isEmpty() && r.isPlaying(), "recording opens: " + problem);
        AudioBuffer<float> out (2, 512); double worst = 0; int at = 0;
        for (int block = 0; block < 40; ++block) { out.clear(); r.render (out, 512, rate); for (int i = 0; i < 512; ++i, ++at) worst = jmax (worst, (double) std::abs (out.getSample (1, i) - b.getSample (channels - 1, at % 9600))); }
        check (worst < 1e-4, "recording plays and loops exactly"); out.clear(); r.setPlaying (false); r.render (out, 512, rate); check (out.getMagnitude (0, 512) == 0, "stopped is silent");
    }
    { Recording r; TemporaryFile t (".wav"); check (r.open (t.getFile()).isNotEmpty(), "missing recording"); t.getFile().replaceWithText ("RIFFnonsense"); check (r.open (t.getFile()).isNotEmpty() && ! r.isPlaying(), "damaged recording"); }

    // Closing the editor stops the display feed.
    h.reset(); check (p.viewers == 0, "nothing watches a closed editor"); p.columnFifo.reset(); play (p, nullptr, 0.5); check (p.columnFifo.getNumReady() == 0, "no display work while closed");

    // Mono.
    { Processor q; auto l = q.getBusesLayout(); l.inputBuses.getReference (0) = AudioChannelSet::mono(); l.outputBuses.getReference (0) = AudioChannelSet::mono(); check (q.setBusesLayout (l), "mono layout"); q.prepareToPlay (48000, 64); AudioBuffer<float> b (1, 64); b.clear(); MidiBuffer m; q.processBlock (b, m); }

    // Text values typed by hand.
    check (Processor::parseValue ("Hz", "2.5k") == 2500 && Processor::parseValue ("ms", "1.2 s") == 1200 && Processor::parseValue ("ms", "80 ms") == 80 && Processor::parseValue ("dB", "-31.5 dB") == -31.5f, "typed values");

    // Contrast: 4.5 to 1 for every text colour on every surface it sits on.
    for (auto surface : { Ink::back, Ink::panel, Ink::well, Ink::raised }) for (auto text : { Ink::text, Ink::quiet }) check (ratio (text, surface) >= 4.5f, "text contrast " + String (ratio (text, surface), 2));
    check (ratio (Ink::back, Ink::amber) >= 4.5f && ratio (Ink::red, Ink::panel) >= 4.5f && ratio (Ink::back, Ink::text) >= 4.5f, "tag and warning contrast");
    if (failures > 0) { std::cerr << failures << " of " << checks << " integration checks failed\n"; return 1; }
    std::cout << checks << " integration checks passed\n"; return 0;
}

//==============================================================================
static Image board (int w, int h, const std::function<void (Graphics&)>& draw) { Image i (Image::ARGB, w, h, true); Graphics g (i); g.fillAll (Ink::back); g.setImageResamplingQuality (Graphics::highResamplingQuality); draw (g); return i; }
static void framed (Graphics& g, const Image& i, Rectangle<int> r) { g.drawImage (i, r.toFloat(), RectanglePlacement::stretchToFit); g.setColour (Ink::edge); g.drawRect (r, 2); }

static int pictures (const File& dir)
{
    const auto snare = shot ("Snare top, hat bleed", 2), tom = shot ("Rack tom, long note", 2), start = shot ("Default", 2);
    const auto about = shot ("Default", 2, [] (Processor&, Editor& e) { e.view().openAbout(); });
    bool ok = writePng (start, dir.getChildFile ("ui-default.png")) && writePng (snare, dir.getChildFile ("ui-snare.png")) && writePng (tom, dir.getChildFile ("ui-tom.png")) && writePng (about, dir.getChildFile ("ui-about.png"));

    ok = ok && writePng (board (2400, 1350, [&] (Graphics& g)
    {
        framed (g, snare, { 760, 210, 1500, 996 }); g.setColour (Ink::back); g.setColour (Ink::text); g.setFont (Type::ui (104, 700)); g.drawFittedText ("Close the cymbals. Keep the drum.", 110, 230, 600, 620, Justification::topLeft, 6, 1.0f);
        g.setFont (Type::ui (32, 450)); g.setColour (Ink::quiet); g.drawFittedText ("AFD Gate closes low, mid and high at different speeds, so the note rings while the bleed goes.", 110, 890, 580, 200, Justification::topLeft, 5, 1.0f);
        g.setFont (Type::ui (28, 600)); g.setColour (Ink::text); g.drawText ("AFD Gate by Amanorsac Studio", 110, 1140, 600, 40, Justification::centredLeft, false);
    }), dir.getChildFile ("hero.png"));
    ok = ok && writePng (board (1200, 630, [&] (Graphics& g)
    {
        framed (g, snare, { 470, 90, 840, 558 }); g.setColour (Ink::text); g.setFont (Type::ui (60, 700)); g.drawFittedText ("Close the cymbals. Keep the drum.", 56, 110, 380, 340, Justification::topLeft, 5, 1.0f);
        g.setFont (Type::ui (22, 600)); g.drawText ("AFD Gate", 56, 490, 300, 30, Justification::centredLeft, false); g.setColour (Ink::quiet); g.setFont (Type::ui (19, 450)); g.drawText ("Windows and macOS", 56, 522, 300, 28, Justification::centredLeft, false);
    }), dir.getChildFile ("social-card.png"));

    struct Feature { const char *file, *title, *body; const Image* from; Rectangle<int> crop; };
    const Feature features[] {
        { "feature-hits.png", "See every hit it catches", "Filled marks opened the gate. Hollow marks came close. Drag the line, or let Learn place it for you.", &snare, { 0, 56, 1120, 314 } },
        { "feature-bands.png", "Three bands, three decays", "Let the lows ring for as long as the drum does while the highs shut in a fraction of the time.", &tom, { 60, 372, 1000, 230 } },
        { "feature-envelope.png", "An envelope built for drums", "Curve sets how it closes. Velocity keeps ghost notes short.", &tom, { 0, 606, 1120, 138 } } };
    for (auto& f : features)
    {
        const int w = 2200, iw = w - 200, ih = iw * f.crop.getHeight() / f.crop.getWidth();
        ok = ok && writePng (board (w, ih + 420, [&] (Graphics& g)
        {
            g.setColour (Ink::text); g.setFont (Type::ui (68, 700)); g.drawText (f.title, 100, 90, iw, 80, Justification::centredLeft, false); g.setColour (Ink::quiet); g.setFont (Type::ui (32, 450)); g.drawFittedText (f.body, 100, 186, 1500, 90, Justification::topLeft, 2, 1.0f);
            framed (g, f.from->getClippedImage (f.crop * 2), { 100, 320, iw, ih });
        }), dir.getChildFile (f.file));
    }
    return ok ? 0 : 5;
}

//==============================================================================
// Product icon: hits above the threshold pass, what falls below it is shut out.
static Image icon (int size)
{
    Image i (Image::ARGB, size, size, true); Graphics g (i); const float s = (float) size; const bool tiny = size < 40;
    const auto tile = Rectangle<float> (s, s).reduced (tiny ? 0 : s * 0.05f); Path clip; clip.addRoundedRectangle (tile, s * 0.2f);
    g.setGradientFill (ColourGradient (Colour (0xff2a2d32), 0, 0, Ink::well, 0, s, false)); g.fillPath (clip);
    const float heights[] { 0.62f, 0.47f, 0.36f, 0.17f, 0.11f }; const int count = 5; const float w = s * (tiny ? 0.125f : 0.1f), gap = s * (tiny ? 0.045f : 0.05f), base = s * 0.8f;
    float x = (s - count * w - (count - 1) * gap) * 0.5f;
    for (int b = 0; b < count; ++b, x += w + gap) { g.setColour (b < 3 ? Ink::ice : Ink::grey); g.fillRoundedRectangle (x, base - heights[b] * s, w, heights[b] * s, tiny ? 0 : w * 0.3f); }
    g.setColour (Ink::amber); g.fillRect (tile.getX() + s * (tiny ? 0.04f : 0.07f), base - s * 0.27f, tile.getWidth() - s * (tiny ? 0.08f : 0.14f), jmax (1.0f, s * 0.035f));
    return i;
}

static int installerArt (const File& dir)
{
    bool ok = true; for (int size : { 16, 24, 32, 48, 64, 128, 256, 1024 }) ok = ok && writePng (icon (size), dir.getChildFile ("icon-" + String (size) + ".png"));
    // The lockup, uncropped in proportion and uncoloured, on the installer's ground.
    const auto logo = ImageFileFormat::loadFrom (BinaryData::amanorsaclockup_jpg, BinaryData::amanorsaclockup_jpgSize).getClippedImage ({ 100, 240, 820, 512 });
    ok = ok && writePng (board (1200, 460, [&] (Graphics& g) { g.fillAll (Colours::black); g.drawImage (logo, Rectangle<float> (300, 40, 600, 380), RectanglePlacement::centred); }), dir.getChildFile ("banner.png"));
    Image back (Image::ARGB, 1240, 836, true); { Graphics g (back); g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (icon (1024), { 40, 640, 150, 150 }); }
    return ok && writePng (back, dir.getChildFile ("mac-background.png")) ? 0 : 5;
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init; const String mode = argc > 1 ? argv[1] : "";
    if (mode == "--shot" && argc > 3) return writePng (shot (argv[2], argc > 4 ? String (argv[4]).getFloatValue() : 1.0f), absolute (argv[3])) ? 0 : 5;
    if (mode == "--about" && argc > 2) return writePng (shot ("Default", 1, [] (Processor&, Editor& e) { e.view().openAbout(); }), absolute (argv[2])) ? 0 : 5;
    if (mode == "--pictures" && argc > 2) return pictures (absolute (argv[2]));
    if (mode == "--installer-art" && argc > 2) return installerArt (absolute (argv[2]));
    return tests();
}
