#pragma once
// The plugin: finds the ROMs, keeps the K2000's memory, and plays the engine.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_data_structures/juce_data_structures.h>

#include <array>
#include <atomic>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

#include "app/engine.h"
#include "Drives.h"
#include "app/host_clock.h"

// OS v3.87C (Calvin) with each of its setup ROMs, the original base bank first, and without any.
inline constexpr const char* kNoSetup = "3.87C-engine";
inline constexpr const char* kOsVersions[] = {"3.87C-1.2TS", "3.87C-VX", "3.87C-1.0", "3.87C-6.0", kNoSetup};

class K2Processor : public juce::AudioProcessor, private juce::Timer {
public:
    static constexpr int kMacros = 8, kFirstMacro = 22;  // MIDI 22 to 29 among the K2000's control sources
    // standalone: the memory lives in a file, saved every minute and on close. Else it lives in the DAW's project.
    explicit K2Processor(bool standalone = juce::PluginHostType::getPluginLoadedAs() == wrapperType_Standalone);
    ~K2Processor() override;

    // Any thread. f(Engine&) runs while the engine can't be exchanged; false: there is none yet.
    template <class F> bool withEngine(F&& f) {
        const juce::ScopedLock lock(engineLock_);
        if (engine_) f(*engine_);
        return engine_ != nullptr;
    }
    juce::String message();  // why there is no engine, or what is wrong with the memory; empty when all is well
    // Copies the K2000 ROMs among these files, folders and .zip files into romStore(), where every instance finds them from then on.
    bool importRoms(const juce::Array<juce::File>&, juce::String& report);
    juce::File romStore() const;
    std::map<int, juce::String> factoryNames() const {  // the programs that a new memory has
        const std::lock_guard<std::mutex> lock(namesLock_);
        return names_;
    }
    int machine() const { return machine_.load(); }  // another number: another machine runs now
    int basicChannel() const { return 0; }
    juce::StringArray missing();             // the original ROMs that are not there, by the names in rom_id.h
    juce::String os();                       // of the machine now running; empty: none
    bool hasOs(const juce::String& os);      // its ROM files were there at the last look
    void setOs(const juce::String& os);      // power off, and on with another setup ROM; each has its own memory
    void restartMachine();  // power off and on; the memory and the samples stay
    void eraseMemory();     // back to factory memory, without samples
    Drives& drives() { return drives_; }
    float level(int side) const { return level_[size_t(side)].load(std::memory_order_relaxed); }  // of the mix, falling slowly
    juce::AudioProcessorValueTreeState& params() { return params_; }
    juce::PropertiesFile& settings() { return settings_; }
    void reloadSettings() {  // another instance may have changed them. JUCE itself doesn't lock them for this
        const juce::ScopedLock lock(settings_.getLock());
        settings_.reload();
    }
    bool isStandalone() const { return standalone_; }
    void timerCallback() override;  // every 2 s

    const juce::String getName() const override { return "KURZWEIL K2000"; }
    void prepareToPlay(double rate, int maxBlock) override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;
    double getTailLengthSeconds() const override { return std::numeric_limits<double>::infinity(); }  // the machine never stops
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

private:
    using Bytes = std::vector<uint8_t>;
    static BusesProperties buses();
    struct Memory {
        juce::String os;
        Bytes ram;
        std::vector<int16_t> samples;
        uint32_t writes = 0;  // Machine::sampleWrites() at that time
    };
    struct Packed {
        juce::String memory, samples;  // as in the project
    };
    using Found = std::map<juce::String, Bytes>;  // ROM files by their names in rom_id.h
    // No ram: the project's memory, the one in the file, or the factory's. stateLock_ is held for all of these
    void start(Memory memory);
    Memory fromProject(const juce::String& os);
    Memory fromFile(const juce::String& os);
    Bytes factoryRam(const juce::String& os);
    void makeFactoryRam(k2::Roms roms, juce::String os);
    juce::Array<juce::File> romFolders();
    juce::String romStamp();
    void romsChanged();
    void look(const Found& found);            // which versions can run, and what is missing
    static juce::String setupName(const juce::String& os);
    juce::String preferredOs() const;         // when there is no choice, or its ROMs are gone
    bool haveRoms(const juce::String& os);    // looks into the folder again; if not, note_ says what is missing
    juce::String projectNote() const;
    Packed packed();                          // of the machine now running
    Memory current(bool withSamples);  // of the machine now running; empty when there is none
    bool saveMemory();
    juce::File file(const char* kind, const juce::String& os) const { return folder_.getChildFile(juce::String(kind) + "-" + os + ".nv"); }

    const bool standalone_;
    const juce::File folder_;
    juce::PropertiesFile settings_;
    juce::AudioProcessorValueTreeState params_;
    std::array<std::atomic<float>*, k2::kControls> controls_;
    std::atomic<float>*volume_, *boost_, *converters_;
    std::array<std::atomic<float>*, kMacros> macros_;  // each is a MIDI controller, kFirstMacro and up, on the basic channel
    std::array<int, kMacros> macroSent_;
    std::array<std::atomic<float>, 2> level_{};

    juce::InterProcessLock window_;  // of the standalone that saves the memory file
    const bool first_;               // this one
    int ticks_ = 0;                  // of the timer

    std::recursive_mutex stateLock_;  // all below
    juce::String stamp_;              // of the ROM folders, at the last look
    bool unread_ = false;             // the memory file is there but could not be read: hands off
    juce::String message_, note_;     // what stops the engine; what the user should know about the memory
    std::map<juce::String, Packed> held_;  // plugin, by OS: the project's memories that no engine holds, also those that can't be used
    juce::String wantedOs_, os_;                // the choice, or empty; what the engine runs
    juce::StringArray there_, missing_;         // the versions that can run; the ROMs that are not there
    std::map<juce::String, Bytes> factory_;     // made in this session
    juce::String packed_;                       // the samples as the project gets them, packed when
    uint32_t packedAt_ = 0;                     // sampleWrites() was this; in the standalone, of its file
    std::thread worker_;                        // makes factory memory
    std::optional<std::pair<k2::Roms, juce::String>> next_;  // for the worker, when it asked itself
    bool working_ = false;
    double rate_ = 48000;
    std::atomic<bool> prepared_{false};  // the app without a sound card never is
    const uint32_t made_ = juce::Time::getMillisecondCounter();

    mutable std::mutex namesLock_;
    std::map<int, juce::String> names_;
    std::atomic<int> machine_{0};
    juce::CriticalSection engineLock_;  // with the callback lock: for the exchange of the engine
    std::unique_ptr<k2::app::Engine> engine_;
    k2::app::HostClock clock_;
    juce::MidiBuffer in_, out_;
    Drives drives_;  // after the engine that it serves
};
