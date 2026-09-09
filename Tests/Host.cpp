#include "../Source/Plugin.cpp"
#include <iostream>

// In-process integration check: render, stereo linking, state recall, editor snapshot.
int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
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
