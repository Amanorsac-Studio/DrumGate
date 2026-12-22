#include "Recording.h"

// The standalone application: the plug-in in a plain window, fed by a looping
// recording or by a live input. Live input is off until it is chosen, so opening
// the app can never cause feedback.

#if JUCE_WINDOWS
 // Declared directly so this file does not have to pull in the Windows headers.
 extern "C" __declspec (dllimport) long __stdcall DwmSetWindowAttribute (void*, unsigned long, const void*, unsigned long);
 #pragma comment (lib, "dwmapi.lib")
#endif

extern AudioProcessor* JUCE_CALLTYPE createPluginFilter();

namespace
{
class Host final : public StandaloneHost, private AudioIODeviceCallback
{
public:
    explicit Host (AudioProcessor& p) { player.setProcessor (&p); }
    void start (const XmlElement* setup) { manager.initialise (2, 2, setup, true); manager.addAudioCallback (this); }
    void stop() { manager.removeAudioCallback (this); player.setProcessor (nullptr); manager.closeAudioDevice(); }

    AudioDeviceManager& devices() override { return manager; }
    String fileName() const override { return recording.file().getFileName(); }
    File currentFile() const { return recording.file(); }
    void setPlaying (bool b) override { recording.setPlaying (b); }
    bool isPlaying() const override { return recording.isPlaying(); }
    void setLive (bool b) override { live = b; }
    bool isLive() const override { return live; }
    String openFile (const File& f) override { const auto problem = recording.open (f); if (problem.isEmpty()) live = false; return problem; }

private:
    AudioDeviceManager manager; AudioProcessorPlayer player; Recording recording;
    std::atomic<bool> live { false }; AudioBuffer<float> feed; double deviceRate = 44100;

    void audioDeviceAboutToStart (AudioIODevice* d) override { deviceRate = d->getCurrentSampleRate(); feed.setSize (2, jmax (64, d->getCurrentBufferSizeSamples())); player.audioDeviceAboutToStart (d); }
    void audioDeviceStopped() override { player.audioDeviceStopped(); }

    void audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut, int total, const AudioIODeviceCallbackContext& context) override
    {
        for (int done = 0; done < total;)
        {
            const int n = jmin (feed.getNumSamples(), total - done); feed.clear();
            if (live) { for (int c = 0; c < 2 && numIn > 0; ++c) if (auto* s = in[jmin (c, numIn - 1)]) feed.copyFrom (c, 0, s + done, n); }
            else recording.render (feed, n, deviceRate);
            float* slice[16] {}; const int outs = jmin (16, numOut); for (int c = 0; c < outs; ++c) slice[c] = out[c] != nullptr ? out[c] + done : nullptr;
            player.audioDeviceIOCallbackWithContext (feed.getArrayOfReadPointers(), 2, slice, outs, n, context);
            done += n;
        }
    }

};

class Window final : public DocumentWindow
{
public:
    explicit Window (AudioProcessor& p) : DocumentWindow (JucePlugin_Name, Colour (0xff131416), DocumentWindow::minimiseButton | DocumentWindow::closeButton)
    {
        setUsingNativeTitleBar (true); setContentOwned (p.createEditorIfNeeded(), true); setResizable (false, false);
        centreWithSize (getWidth(), getHeight()); setVisible (true);
       #if JUCE_WINDOWS
        if (auto* peer = getPeer()) { const int on = 1; DwmSetWindowAttribute (peer->getNativeHandle(), 20, &on, sizeof (on)); }   // dark title bar
       #endif
    }
    void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }
};

class App final : public JUCEApplication, private Timer
{
public:
    const String getApplicationName() override    { return JucePlugin_Name; }
    const String getApplicationVersion() override { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override    { return true; }
    void systemRequestedQuit() override           { quit(); }

    void initialise (const String&) override
    {
        PropertiesFile::Options o; o.applicationName = JucePlugin_Name; o.filenameSuffix = ".settings"; o.folderName = "Amanorsac Studio"; o.osxLibrarySubFolder = "Application Support";
        
       #if JUCE_WINDOWS
        const auto base = File::getSpecialLocation (File::windowsLocalAppData);
       #else
        const auto base = File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Application Support");
       #endif
        const auto file = base.getChildFile ("Amanorsac Studio").getChildFile (JucePlugin_Name).getChildFile ("AFD Gate.settings");
        if (const auto old = o.getDefaultFile(); old.existsAsFile() && ! file.existsAsFile()) { file.getParentDirectory().createDirectory(); old.copyFileTo (file); }   // kept elsewhere before 2.0.0
        properties = std::make_unique<PropertiesFile> (file, o); auto* settings = properties.get();

        processor.reset (createPluginFilter()); processor->setPlayConfigDetails (2, 2, 44100, 512);
        MemoryBlock stored; if (stored.fromBase64Encoding (settings->getValue ("pluginState")) && stored.getSize() > 0) processor->setStateInformation (stored.getData(), (int) stored.getSize());

        host = std::make_unique<Host> (*processor); standaloneHost = host.get();
        // A file passed on the command line plays at once. The last one used is
        // only loaded, so the app never opens making noise.
        const auto passed = getCommandLineParameterArray()[0]; const auto recent = settings->getValue ("recording");
        if (File::isAbsolutePath (passed) && File (passed).existsAsFile()) host->openFile (File (passed));
        else if (File::isAbsolutePath (recent) && File (recent).existsAsFile()) { host->openFile (File (recent)); host->setPlaying (false); }
        window = std::make_unique<Window> (*processor);

        // The audio system can take seconds to answer on a busy computer, so the
        // window is drawn first and the device opens after it.
        startTimer (60);
    }

    void shutdown() override
    {
        stopTimer(); window = nullptr; standaloneHost = nullptr;
        if (auto* settings = properties.get(); settings != nullptr && host != nullptr)
        {
            MemoryBlock block; processor->getStateInformation (block); settings->setValue ("pluginState", block.toBase64Encoding()); settings->setValue ("recording", host->currentFile().getFullPathName());
            if (auto setup = started ? host->devices().createStateXml() : nullptr) settings->setValue ("audioSetup", setup.get());
            settings->saveIfNeeded();
        }
        if (host != nullptr) host->stop();
        host = nullptr; processor = nullptr;
    }

private:
    void timerCallback() override { stopTimer(); auto setup = properties->getXmlValue ("audioSetup"); host->start (setup.get()); started = true; }

    bool started = false;
    std::unique_ptr<PropertiesFile> properties; std::unique_ptr<AudioProcessor> processor; std::unique_ptr<Host> host; std::unique_ptr<Window> window;
};
}

START_JUCE_APPLICATION (App)
