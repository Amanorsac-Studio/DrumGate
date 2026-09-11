#include "../Source/Plugin.cpp"
#include <iostream>

// Feeds a drum-like pattern through the gate so the meters and the detector
// history show real movement in a captured frame.
static void playPattern (Processor& p, Editor& editor, int blocks)
{
    AudioBuffer<float> audio (2, 512);
    MidiBuffer midi;
    Random rng (20260911);

    for (int block = 0; block < blocks; ++block)
    {
        for (int i = 0; i < 512; ++i)
        {
            const int n = block * 512 + i;
            const int phase = n % 24000;                           // one hit every half second
            const float body  = std::exp (-phase / 2600.0f);
            const float crack = std::exp (-phase / 420.0f);
            const float hit   = body * 0.75f * std::sin (n * 0.035f)
                              + crack * 0.55f * (rng.nextFloat() * 2.0f - 1.0f);
            const float bleed = 0.006f * (rng.nextFloat() * 2.0f - 1.0f);
            audio.setSample (0, i, hit + bleed);
            audio.setSample (1, i, hit + bleed);
        }
        p.processBlock (audio, midi);
        editor.refreshMeters();
    }
}

static bool writePng (const Image& image, const File& file)
{
    file.getParentDirectory().createDirectory();
    file.deleteFile();
    FileOutputStream stream (file);
    PNGImageFormat png;
    return png.writeImageToStream (image, stream);
}

// Marketing capture mode: renders the editor under several presets at 2x.
static int writeShots (const File& folder)
{
    struct Shot { int preset; const char* name; };
    const Shot shots[] { { 0, "default" }, { 1, "kick" }, { 2, "snare" }, { 5, "cymbal-spill" } };

    for (auto& shot : shots)
    {
        Processor p;
        std::unique_ptr<AudioProcessorEditor> holder (p.createEditor());
        auto* editor = dynamic_cast<Editor*> (holder.get());
        if (editor == nullptr) return 10;

        p.prepareToPlay (48000, 512);
        p.preset (shot.preset);
        playPattern (p, *editor, 300);
        editor->refreshMeters();

        const auto picture = holder->createComponentSnapshot (holder->getLocalBounds(), true, 2.0f);
        if (! writePng (picture, folder.getChildFile (String ("ui-") + shot.name + ".png"))) return 11;
        std::cout << "shot: " << shot.name << '\n';
    }

    AboutPanel about;
    about.setBounds (0, 0, 580, 440);
    if (! writePng (about.createComponentSnapshot (about.getLocalBounds(), true, 2.0f),
                    folder.getChildFile ("ui-about.png"))) return 12;
    std::cout << "shot: about\n";
    return 0;
}

//==============================================================================
// Marketing boards, composed with the product's own palette and typefaces so the
// images and the plugin cannot drift apart.
namespace Marketing
{
    static Typeface::Ptr sansFace() { return Typeface::createSystemTypefaceFor (BinaryData::Inter_ttf, BinaryData::Inter_ttfSize); }
    static Typeface::Ptr monoFace() { return Typeface::createSystemTypefaceFor (BinaryData::JetBrainsMono_ttf, BinaryData::JetBrainsMono_ttfSize); }

    static Font sans (float height, bool bold = false)
    {
        auto f = Font (FontOptions (sansFace()).withHeight (height));
        return bold ? f.boldened() : f;
    }
    static Font mono (float height) { return Font (FontOptions (monoFace()).withHeight (height)); }

    static void backdrop (Graphics& g, int width, int height)
    {
        g.fillAll (Palette::ink);

        ColourGradient glow (Palette::accent.withAlpha (0.20f), width * 0.16f, height * 0.10f,
                             Palette::ink.withAlpha (0.0f),     width * 0.16f, height * 1.05f, true);
        g.setGradientFill (glow);
        g.fillAll();

        g.setColour (Palette::line.withAlpha (0.16f));
        for (int x = 0; x < width; x += 64)  g.drawVerticalLine (x, 0.0f, (float) height);
        for (int y = 0; y < height; y += 64) g.drawHorizontalLine (y, 0.0f, (float) width);
    }

    static void logoMark (Graphics& g, float x, float centreY, float scale)
    {
        g.setColour (Palette::accent);
        for (int i = 0; i < 7; ++i)
        {
            const float h = (12.0f + (float) ((i * 17) % 29)) * scale;
            g.fillRoundedRectangle (x + i * 6.0f * scale, centreY - h * 0.5f, 3.0f * scale, h, 1.5f * scale);
        }
    }

    static void framedImage (Graphics& g, const Image& image, Rectangle<float> dest, float radius)
    {
        DropShadow (Colours::black.withAlpha (0.7f), (int) (radius * 4.0f), { 0, (int) (radius * 1.2f) })
            .drawForRectangle (g, dest.toNearestInt());
        {
            Graphics::ScopedSaveState save (g);
            Path clip;
            clip.addRoundedRectangle (dest, radius);
            g.reduceClipRegion (clip);
            g.drawImage (image, dest, RectanglePlacement::fillDestination);
        }
        g.setColour (Palette::line);
        g.drawRoundedRectangle (dest.reduced (1.0f), radius, 2.0f);
    }

    static Image hero (const Image& shot)
    {
        const int width = 2400, height = 1260;
        Image canvas (Image::ARGB, width, height, true);
        Graphics g (canvas);
        backdrop (g, width, height);

        framedImage (g, shot, { 1088.0f, 232.0f, 1420.0f, 927.0f }, 22.0f);

        logoMark (g, 150.0f, 196.0f, 2.0f);
        g.setColour (Palette::muted);
        g.setFont (sans (24.0f));
        g.drawText ("AMANORSAC FREQUENCY DEPENDENT GATE", 248, 180, 640, 32, Justification::centredLeft);

        g.setColour (Palette::text);
        g.setFont (sans (116.0f, true));
        g.drawText ("AFD GATE", 146, 258, 1000, 140, Justification::topLeft);

        g.setColour (Palette::accent);
        g.fillRect (150, 432, 132, 6);

        g.setColour (Palette::text);
        g.setFont (sans (40.0f));
        g.drawText ("Filter the trigger. Shape the tail.", 150, 472, 900, 56, Justification::topLeft);

        g.setColour (Palette::muted);
        g.setFont (sans (25.0f));
        g.drawFittedText ("A linear-phase drum gate that listens to one band of the signal and turns "
                          "down another. Built for spill, bleed and cymbal wash on close-miked kits.",
                          150, 552, 860, 110, Justification::topLeft, 4);

        const char* points[] {
            "Drag the trigger band on a 20 Hz to 20 kHz scale",
            "Decibel-domain envelope, lookahead and retrigger lockout",
            "A/B setups, undo, external sidechain, seven drum presets"
        };
        int y = 700;
        for (auto* point : points)
        {
            g.setColour (Palette::accent);
            g.fillEllipse (154.0f, (float) y + 11.0f, 10.0f, 10.0f);
            g.setColour (Palette::text);
            g.setFont (sans (25.0f));
            g.drawText (point, 188, y, 860, 34, Justification::centredLeft);
            y += 52;
        }

        g.setColour (Palette::line);
        g.fillRect (150, 900, 900, 1);
        g.setColour (Palette::faint);
        g.setFont (mono (21.0f));
        g.drawText ("VST3   AUv3   STANDALONE", 150, 932, 560, 30, Justification::centredLeft);
        g.drawText ("WINDOWS   iOS", 760, 932, 290, 30, Justification::centredRight);
        return canvas;
    }

    static Image feature (const Image& shot, const char* title, const char* body, Rectangle<int> source)
    {
        const int width = 2200, margin = 110;
        const int cropWidth = width - margin * 2;
        const int cropHeight = (int) std::lround ((double) cropWidth * source.getHeight() / source.getWidth());
        const int cropTop = 356;
        const int height = cropTop + cropHeight + margin;

        Image canvas (Image::ARGB, width, height, true);
        Graphics g (canvas);
        backdrop (g, width, height);

        g.setColour (Palette::accent);
        g.fillRect (margin, 118, 88, 5);
        g.setColour (Palette::text);
        g.setFont (sans (56.0f, true));
        g.drawText (title, margin, 150, 1800, 70, Justification::topLeft);
        g.setColour (Palette::muted);
        g.setFont (sans (27.0f));
        g.drawFittedText (body, margin, 234, 1750, 96, Justification::topLeft, 3);

        framedImage (g, shot.getClippedImage (source),
                     Rectangle<float> ((float) margin, (float) cropTop, (float) cropWidth, (float) cropHeight), 14.0f);
        return canvas;
    }

    static Image presetBoard()
    {
        struct Row { const char* name; const char* intent; };
        const Row rows[] {
            { "Default / full band",           "Neutral starting point" },
            { "Kick / tight low end",          "Narrow low trigger, deep cut, long lockout" },
            { "Snare / natural body",          "Mid trigger, moderate depth, keeps ghost notes" },
            { "Toms / long resonance",         "Low trigger, long hold and release" },
            { "Hi-hat / tighten",              "High trigger, very fast envelope" },
            { "Cymbal spill / frequency gate", "Triggers on the snare, cuts the high spill only" },
            { "Room / ambience control",       "Slow, shallow, with extra lookahead" }
        };

        const int width = 1800, height = 1120;
        Image canvas (Image::ARGB, width, height, true);
        Graphics g (canvas);
        backdrop (g, width, height);

        g.setColour (Palette::accent);
        g.fillRect (110, 108, 88, 5);
        g.setColour (Palette::text);
        g.setFont (sans (56.0f, true));
        g.drawText ("Seven starting points", 110, 140, 1400, 70, Justification::topLeft);
        g.setColour (Palette::muted);
        g.setFont (sans (27.0f));
        g.drawText ("One per part of the kit. Each one is a place to begin, not a finished setting.",
                    110, 224, 1500, 40, Justification::topLeft);

        int y = 306;
        for (auto& row : rows)
        {
            auto card = Rectangle<float> (110.0f, (float) y, 1580.0f, 96.0f);
            g.setColour (Palette::panel);
            g.fillRoundedRectangle (card, 12.0f);
            g.setColour (Palette::line);
            g.drawRoundedRectangle (card.reduced (0.5f), 12.0f, 1.0f);

            g.setColour (Palette::accent);
            g.fillRoundedRectangle (card.getX() + 22.0f, card.getY() + 28.0f, 5.0f, 40.0f, 2.5f);
            g.setColour (Palette::text);
            g.setFont (sans (28.0f));
            g.drawText (row.name, (int) card.getX() + 46, y + 18, 640, 34, Justification::centredLeft);
            g.setColour (Palette::muted);
            g.setFont (sans (23.0f));
            g.drawText (row.intent, (int) card.getX() + 700, y + 18, 850, 34, Justification::centredLeft);
            y += 110;
        }
        return canvas;
    }

    static Image socialCard (const Image& shot)
    {
        const int width = 1200, height = 630;
        Image canvas (Image::ARGB, width, height, true);
        Graphics g (canvas);
        backdrop (g, width, height);

        framedImage (g, shot, { 560.0f, 176.0f, 760.0f, 496.0f }, 14.0f);

        logoMark (g, 72.0f, 132.0f, 1.3f);
        g.setColour (Palette::muted);
        g.setFont (sans (16.0f));
        g.drawText ("AMANORSAC FREQUENCY DEPENDENT GATE", 136, 120, 420, 24, Justification::centredLeft);
        g.setColour (Palette::text);
        g.setFont (sans (72.0f, true));
        g.drawText ("AFD GATE", 70, 186, 520, 88, Justification::topLeft);
        g.setColour (Palette::accent);
        g.fillRect (72, 296, 84, 4);
        g.setColour (Palette::text);
        g.setFont (sans (24.0f));
        g.drawFittedText ("A linear-phase gate that listens to one band and turns down another.",
                          72, 326, 440, 90, Justification::topLeft, 3);
        g.setColour (Palette::faint);
        g.setFont (mono (15.0f));
        g.drawText ("VST3   AUv3   STANDALONE", 72, 470, 440, 24, Justification::centredLeft);
        return canvas;
    }
}

static int writeBoards (const File& folder)
{
    const auto shot = ImageFileFormat::loadFrom (folder.getChildFile ("ui-snare.png"));
    const auto spill = ImageFileFormat::loadFrom (folder.getChildFile ("ui-cymbal-spill.png"));
    if (! shot.isValid() || ! spill.isValid()) return 20;

    struct Board { const char* name; Image image; };
    // Panel bounds are doubled, because the shots are rendered at 2x.
    const Board boards[] {
        { "hero",             Marketing::hero (shot) },
        { "feature-trigger",  Marketing::feature (spill, "Choose what opens the gate",
                                                  "The trigger band is the only part of the signal the detector hears. Drag an edge to move "
                                                  "one end, drag the middle to slide the whole band. The gated band below it is what actually "
                                                  "gets turned down, so a snare can open a gate that only cuts cymbal spill.",
                                                  { 48, 640, 2264, 316 }) },
        { "feature-detector", Marketing::feature (shot, "See the decision, not just the result",
                                                  "The display draws the filtered detector against the opening threshold and the hysteresis "
                                                  "line beneath it, with gain reduction filled in behind. If the gate misses a ghost note you "
                                                  "can see why before you touch a control.",
                                                  { 48, 248, 2264, 372 }) },
        { "feature-toolbar",  Marketing::feature (shot, "Compare, undo, recall",
                                                  "Two independent setups for A/B comparison, undo and redo across every control, factory "
                                                  "presets with step arrows, and setup files you can save and reload. The name is marked "
                                                  "the moment you change anything.",
                                                  { 48, 160, 2264, 76 }) },
        { "presets",          Marketing::presetBoard() },
        { "social-card",      Marketing::socialCard (shot) }
    };

    for (auto& board : boards)
    {
        if (! writePng (board.image, folder.getChildFile (String (board.name) + ".png"))) return 21;
        std::cout << "board: " << board.name << " " << board.image.getWidth() << "x" << board.image.getHeight() << '\n';
    }
    return 0;
}

// In-process integration check: render, stereo linking, state recall, editor snapshot.
int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;

    if (argc > 2 && (String (argv[1]) == "--shots" || String (argv[1]) == "--boards"))
    {
        const File folder = File::isAbsolutePath (argv[2]) ? File (argv[2])
                                                           : File::getCurrentWorkingDirectory().getChildFile (argv[2]);
        if (String (argv[1]) == "--boards") return writeBoards (folder);
        return writeShots (folder);
    }

    Processor p;
    std::unique_ptr<AudioProcessorEditor> editorHolder (p.createEditor());
    auto* editor = dynamic_cast<Editor*> (editorHolder.get());
    if (editor == nullptr) return 1;

    p.prepareToPlay (48000, 512);
    AudioBuffer<float> audio (2, 512);
    MidiBuffer midi;

    for (int block = 0; block < 200; ++block)
    {
        for (int i = 0; i < 512; ++i)
        {
            const int n = block * 512 + i;
            const float x = 0.6f * std::sin (float (n * 0.13)) * std::exp (-float (n % 12000) / 2000.0f);
            audio.setSample (0, i, x);
            audio.setSample (1, i, -x);
        }
        p.processBlock (audio, midi);
        editor->refreshMeters();

        for (int i = 0; i < 512; ++i)
            if (! std::isfinite (audio.getSample (0, i)) || std::abs (audio.getSample (0, i) + audio.getSample (1, i)) > 1e-6f)
                return 2;
    }

    // Every factory preset must render finite audio.
    for (int preset = 0; preset < 7; ++preset)
    {
        p.preset (preset);
        for (int block = 0; block < 8; ++block)
        {
            for (int i = 0; i < 512; ++i)
            {
                const int n = block * 512 + i;
                const float x = 0.7f * std::sin (float (n * 0.31)) * std::exp (-float (n % 4000) / 900.0f);
                audio.setSample (0, i, x);
                audio.setSample (1, i, x);
            }
            p.processBlock (audio, midi);
            for (int i = 0; i < 512; ++i)
                if (! std::isfinite (audio.getSample (0, i))) return 3;
        }
    }

    p.preset (0);
    p.set ("band", 1);
    p.set ("threshold", -42);
    p.set ("retrigger", 90);
    MemoryBlock saved;
    p.getStateInformation (saved);

    Processor restored;
    restored.setStateInformation (saved.getData(), int (saved.getSize()));
    if (restored.get ("band") != 1
        || std::abs (restored.get ("threshold") + 42) > 0.01f
        || std::abs (restored.get ("retrigger") - 90) > 0.01f) return 4;

    editor->refreshMeters();
    auto picture = editorHolder->createComponentSnapshot (editorHolder->getLocalBounds());
    const String path = argc > 1 ? argv[1] : "docs/interface.png";
    File out = File::isAbsolutePath (path) ? File (path) : File::getCurrentWorkingDirectory().getChildFile (path);
    out.getParentDirectory().createDirectory();
    out.deleteFile();
    FileOutputStream stream (out);
    PNGImageFormat png;
    if (! png.writeImageToStream (picture, stream)) return 5;

    AboutPanel about;
    about.setBounds (0, 0, 580, 440);
    auto aboutPicture = about.createComponentSnapshot (about.getLocalBounds());
    File aboutFile = out.getSiblingFile ("about.png");
    aboutFile.deleteFile();
    FileOutputStream aboutStream (aboutFile);
    if (! png.writeImageToStream (aboutPicture, aboutStream)) return 6;

    std::cout << "PASS: render, stereo linking, presets, state recall, editor and about snapshots\n";
    return 0;
}
