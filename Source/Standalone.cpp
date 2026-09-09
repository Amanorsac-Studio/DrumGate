#include <JuceHeader.h>

// A plain host window for the standalone build: the plugin editor and nothing
// else. JUCE's own standalone wrapper adds an Options button and a muted-input
// banner, which do not belong on a finished product, so this replaces it.

using namespace juce;

extern AudioProcessor* JUCE_CALLTYPE createPluginFilter();
extern AudioDeviceManager* standaloneDeviceManager;

#if JUCE_WINDOWS
 // Declared directly so this file does not have to pull in the Windows headers.
 extern "C" __declspec (dllimport) long __stdcall DwmSetWindowAttribute (void*, unsigned long, const void*, unsigned long);
 #pragma comment (lib, "dwmapi.lib")
#endif

namespace
{
class StandaloneWindow final : public DocumentWindow
{
public:
    explicit StandaloneWindow (AudioProcessor& processor)
        : DocumentWindow (JucePlugin_Name, Colour (0xff0c1017), DocumentWindow::closeButton)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (processor.createEditorIfNeeded(), true);
        setResizable (false, false);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
        useDarkTitleBar();
    }

    void useDarkTitleBar()
    {
       #if JUCE_WINDOWS
        if (auto* peer = getPeer())
        {
            const int on = 1;
            // DWMWA_USE_IMMERSIVE_DARK_MODE, so the frame matches the plugin.
            DwmSetWindowAttribute (peer->getNativeHandle(), 20, &on, sizeof (on));
        }
       #endif
    }

    void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }
};

class DrumGateStandalone final : public JUCEApplication
{
public:
    const String getApplicationName() override    { return JucePlugin_Name; }
    const String getApplicationVersion() override { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override    { return true; }
    void systemRequestedQuit() override           { quit(); }

    void initialise (const String&) override
    {
        PropertiesFile::Options options;
        options.applicationName     = JucePlugin_Name;
        options.filenameSuffix      = ".settings";
        options.folderName          = "Amanorsac Studio";
        options.osxLibrarySubFolder = "Application Support";
        properties.setStorageParameters (options);
        auto* settings = properties.getUserSettings();

        processor.reset (createPluginFilter());
        processor->setPlayConfigDetails (2, 2, 44100.0, 512);

        MemoryBlock stored;
        if (stored.fromBase64Encoding (settings->getValue ("pluginState")) && stored.getSize() > 0)
            processor->setStateInformation (stored.getData(), (int) stored.getSize());

        auto audioSetup = settings->getXmlValue ("audioSetup");
        deviceManager.initialise (2, 2, audioSetup.get(), true);
        standaloneDeviceManager = &deviceManager;

        player.setProcessor (processor.get());
        deviceManager.addAudioCallback (&player);

        window = std::make_unique<StandaloneWindow> (*processor);
    }

    void shutdown() override
    {
        window = nullptr;
        deviceManager.removeAudioCallback (&player);
        player.setProcessor (nullptr);
        standaloneDeviceManager = nullptr;

        if (auto* settings = properties.getUserSettings())
        {
            MemoryBlock block;
            processor->getStateInformation (block);
            settings->setValue ("pluginState", block.toBase64Encoding());
            if (auto audioSetup = deviceManager.createStateXml())
                settings->setValue ("audioSetup", audioSetup.get());
            settings->saveIfNeeded();
        }

        deviceManager.closeAudioDevice();
        processor = nullptr;
    }

private:
    ApplicationProperties properties;
    AudioDeviceManager deviceManager;
    AudioProcessorPlayer player;
    std::unique_ptr<AudioProcessor> processor;
    std::unique_ptr<StandaloneWindow> window;
};
} // namespace

START_JUCE_APPLICATION (DrumGateStandalone)
