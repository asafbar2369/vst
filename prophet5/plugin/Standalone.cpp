// The application around the plugin: JUCE's own window, with the settings kept in this instrument's
// data folder (RomLibrary::userFolder), so that tests can run it without touching anybody's settings.
// SPDX-License-Identifier: AGPL-3.0-only
#include <juce_audio_plugin_client/juce_audio_plugin_client.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#include "RomLibrary.h"

class Application final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return P5_PRODUCT; }
    const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override          { return true; }

    void initialise (const juce::String&) override
    {
        const auto file = RomLibrary::userFolder().getChildFile ("Standalone.settings");
        file.getParentDirectory().createDirectory();
        if (! file.existsAsFile() && juce::SystemStats::getEnvironmentVariable ("P5_DATA_DIR", {}).isEmpty())
        {
            // Up to version 1.1.0 they stood beside the folder.
            const auto before = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("P5 Rev 3.settings");
            if (before.existsAsFile()) before.copyFileTo (file);
        }
        juce::PropertiesFile::Options o;
        o.applicationName = P5_PRODUCT;
        o.filenameSuffix = ".settings";
        settings = std::make_unique<juce::PropertiesFile> (file, o);
        auto holder = std::make_unique<juce::StandalonePluginHolder> (settings.get(), false);
        window = std::make_unique<juce::StandaloneFilterWindow> (getApplicationName(), juce::Colour (0xff1f2023), std::move (holder));
        window->setVisible (true);
    }
    void shutdown() override
    {
        window = nullptr;
        if (settings != nullptr) settings->saveIfNeeded();
        settings = nullptr;
    }
    void systemRequestedQuit() override
    {
        if (window != nullptr) window->pluginHolder->savePluginState();
        if (juce::ModalComponentManager::getInstance()->cancelAllModalComponents())
            juce::Timer::callAfterDelay (100, [] { if (auto* app = juce::JUCEApplicationBase::getInstance()) app->systemRequestedQuit(); });
        else
            quit();
    }

private:
    std::unique_ptr<juce::PropertiesFile> settings;
    std::unique_ptr<juce::StandaloneFilterWindow> window;
};

START_JUCE_APPLICATION (Application)
