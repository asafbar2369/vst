#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Control.h"
#include "WaveScan.h"
#include <thread>

// Connects the control layer and the engine to the host. All file access is here.
class WsProcessor final : public juce::AudioProcessor, private juce::Timer {
public:
    WsProcessor(); ~WsProcessor() override;
    void prepareToPlay(double, int) override; void releaseResources() override {} void reset() override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override; void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock; using AudioProcessor::processBlockBypassed;
    juce::AudioProcessorEditor* createEditor() override; bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "KORG WAVESTATION"; }
    bool acceptsMidi() const override { return true; } bool producesMidi() const override { return true; } bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10; }
    int getNumPrograms() override { return 1; } int getCurrentProgram() override { return 0; } void setCurrentProgram(int) override {} const juce::String getProgramName(int) override { return "Default"; } void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override; void setStateInformation(const void*, int) override;

    // ---- user-supplied assets (message thread). Each returns a report for the user.
    juce::String importSysexFile(const juce::File& sysexOrZip, int targetBank = -1);
    juce::String exportSysexBank(const juce::File&, int bank);
    // Also applies a "wavemap.csv" found next to the ROMs. Without one, and with the complete SR sets, the map is worked out from the ROMs in the
    // background; it is saved and used only if every check passes.
    juce::String loadRomFolder(const juce::File& folderOrZip);
    void finishScan(const ws::WaveScan&, const juce::File& folder, const juce::String& key);
    juce::String loadWaveMapFile(const juce::File&);
    juce::String loadWaveFolder(const juce::File&);              // numbered WAV files
    void choosePerformance(int bank, int number); void pushGlobals();   // panel edits -> host parameters
    int editorWidth = 1500;
    juce::String status() const;
    static juce::File assetFolder();                             // Documents/KORG WAVESTATION, scanned at start

    ws::Control control; juce::AudioProcessorValueTreeState params;
private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void timerCallback() override; void scanAssets(); void applyWaveSet(std::shared_ptr<const ws::WaveSet>); ws::Globals merged(ws::Globals) const; void syncGlobals(); void pushSettings();
    float raw(int i) const { return values[size_t(i)]->load(std::memory_order_relaxed); }
    enum P { Volume, JoyX, JoyY, Performance, ModelP, MidiModeP, Channel, Multiset, Tune, Transpose, Bend, SeqSync, FxBypass, In1Level, In1Bus, In2Level, In2Bus, Missing, NumParams };
    static const char* const ids[NumParams]; std::array<std::atomic<float>*, NumParams> values{};
    ws::Synth synth; std::array<std::vector<float>, 6> work; std::vector<ws::MidiEvent> events; float lastX = 0, lastY = 0; std::atomic<int> seenPerformance{ 0 };
    juce::AbstractFifo sxInFifo{ 1 << 18 }, sxOutFifo{ 1 << 18 }; std::vector<uint8_t> sxIn = std::vector<uint8_t>(1 << 18), sxOut = std::vector<uint8_t>(1 << 18); std::vector<uint8_t> sxPending;
    std::recursive_mutex scanLock; std::thread scanner; std::atomic<bool> scanStop{ false }, scanDone{ false }; ws::WaveScan scanResult; juce::File scanFolder; juce::String scanKey, scanNote; void stopScan();
    juce::String romPath, mapPath, wavePath; bool sampleRateSet = false; std::vector<uint8_t> sxOutMsg;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WsProcessor)
};
