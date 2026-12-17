#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "D50Engine.h"
#include "ParamArea.h"
#include "Parameters.h"
#include "UserWaves.h"
#include "MidiNoteOwnership.h"

class La50Processor : public juce::AudioProcessor, private juce::Timer,
                              private juce::AudioProcessorValueTreeState::Listener
{
public:
    explicit La50Processor (std::unique_ptr<dc::PcmSpace> pcm = {});
    bool hasPcmRom() const noexcept { return pcmRom != nullptr; }
    ~La50Processor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "IA LA D50"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    static constexpr int firstLibraryProgram = 5;
    void selectLibraryPatch (int slot) noexcept;
    bool usingLibrary() const noexcept { return libraryActive.load(); }
    int bankSlot() const noexcept { return selectedSlot.load(); }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram.load(); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- Roland SysEx (D-50 model 14H, DT1 input) ----
    struct SysExStats
    {
        std::atomic<int> accepted { 0 }, rejected { 0 }, ignored { 0 };
        std::atomic<int> lastModel { -1 }, lastCommand { -1 };
        std::atomic<uint32_t> lastAddress { 0 };
    };
    SysExStats sysexStats;
    // On file import: device ID and receive switch are not checked.
    void handleSysEx (const uint8_t* data, int size, bool fromFile) noexcept;

    int importSysExData (const void* data, size_t size); // message thread; returns accepted messages
    juce::MemoryBlock exportD50TempAsSysEx() const;
    juce::MemoryBlock exportCompleteBanksAsSysEx() const; // skips partial SysEx bank slots

    // Copies SysEx/UI-driven byte changes into the host-visible parameters (timer; tests call it).
    void syncParametersFromD50Temp() { d50Area.syncParameters(); }

    ParamArea& getD50Area() noexcept { return d50Area; }
    uint8_t getD50Byte (int offset) const noexcept { return d50Area.get (offset); }
    bool isUserBankSlotValid (int slot) const noexcept { return d50Area.isSlotValid (slot); }
    uint8_t getUserBankByte (int slot, int offset) const noexcept { return d50Area.getBank (slot, offset); }
    // Received SysEx memory banks: partial slots remain editable but are labelled as partial in the GUI.
    bool isImportedBankSlotValid (int slot) const noexcept;
    bool isImportedBankSlotComplete (int slot) const noexcept;
    juce::String getImportedBankSlotName (int slot) const;
    bool loadImportedBankSlot (int slot);

    // UI editing of the areas (message thread)
    void setD50ByteFromUi (int offset, int value) { d50Area.write ((uint32_t) offset, value); d50Area.syncParameters(); }
    void setD50Name (int offset, int length, const juce::String& text);
    juce::String getD50Name (int offset, int length) const;
    juce::String getD50PatchName() const { return getD50Name ((int) d50::kPatchFactors, 18); }


    int getD50ActiveVoices() const noexcept { return d50Voices.load(); }
    int getD50ActiveTones (bool upper) const noexcept { return upper ? d50UpperTones.load() : d50LowerTones.load(); }

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;

    static juce::File defaultPatchFolder();             // Documents/IA LA D50/Patches
    juce::File getPatchFolder() const { return patchFolder; }
    void setPatchFolder (const juce::File& f) { patchFolder = f; }
    juce::Array<juce::File> findUserPatches() const;    // *.la50patch in the patch folder, sorted
    bool savePatchFile (const juce::File& file, const juce::String& name);
    bool loadPatchFile (const juce::File& file);        // false if the file is not a valid patch
    juce::String getCurrentPatchName() { return usingLibrary() ? getProgramName(getCurrentProgram()) : currentPatchName; }

    // ---- The user's own wave files (replace substitute waves; see UserWaveLoader.h) ----
    // Returns a short report. An empty File clears that folder.
    juce::String setUserWaveFolder (const juce::File& folder);
    juce::File getUserWaveFolder () const { const juce::ScopedLock sl (wavesLock); return userWaveFolderD50; }
    int getUserWaveCount () const;
    juce::StringArray getUserWaveMessages() const { const juce::ScopedLock sl (wavesLock); return userWaveMessages; }

    // Editor-only preference, saved with the state: 0 = software renderer (default), 1 = Direct2D.
    // JUCE's Direct2D path can show a blank/black editor with some hosts or graphics drivers.
    std::atomic<int> guiRenderer { 0 };
    std::atomic<int> guiScalePercent { 100 }, guiWidth { 1120 }, guiHeight { 760 };
    std::atomic<int> currentMod { 0 }, currentBend { 8192 };
    void setPerformanceFromUi (bool pitch, int value);

private:
    void parameterChanged (const juce::String&, float) override;
    std::atomic<int> pendingMod { -1 }, pendingBend { -1 };
    void timerCallback() override { syncParametersFromD50Temp(); freeRetiredWaveSets(); }
    void reloadUserWaves();
    void freeRetiredWaveSets();
    void routeNoteOn (int note, float velocity, int midiChannel) noexcept;
    void routeNoteOff (int note, int midiChannel) noexcept;
    void renderSegment (juce::AudioBuffer<float>& buffer, int start, int end) noexcept;
    void handleMidi (const juce::MidiMessage& m) noexcept;
    void decodeD50() noexcept;
    bool handleModelSysEx (const d50::Message& msg, bool fromFile) noexcept;

    std::unique_ptr<dc::PcmSpace> pcmRom;   // decoded PCM ROM; null: PCM partials are silent
    mutable juce::CriticalSection effectLock;
    juce::MemoryBlock effectPackets;
    dc::D50Engine d50;
    juce::MidiBuffer keyEvents;
    float channelVolume = 1, expression = 1;
    ParamArea d50Area;

    std::atomic<float>* pVolume = nullptr;
    std::atomic<float>* pSysexRx = nullptr; std::atomic<float>* pSysexCh = nullptr, *pSepRxCh = nullptr;
    struct EngineMix { std::atomic<float>* level = nullptr; std::atomic<float>* pan = nullptr; std::atomic<float>* transpose = nullptr;
                       std::atomic<float>* keyLow = nullptr; std::atomic<float>* keyHigh = nullptr; };
    EngineMix mixD50;
    // Which (transposed) note each incoming key started on each engine, so note-offs match even if
    // the transpose changes while a key is held. -1 = not sounding on that engine.
    dc::midi::NoteMap sentD50 {};
    void clearNoteMaps() noexcept { sentD50.fill (-1); }

    juce::AudioBuffer<float> d50Buf;
    std::atomic<int> currentProgram { 0 };
    std::atomic<bool> libraryActive { false };
    std::atomic<int> selectedSlot { -1 };
    std::atomic<int> d50Voices { 0 }, d50UpperTones { 0 }, d50LowerTones { 0 };

    juce::File patchFolder { defaultPatchFolder() };
    juce::String currentPatchName;

    // User wave sets: the message thread publishes `liveWaves`; the audio thread announces the set
    // it is using in `wavesInUse` (hazard pointer) so a replaced set is only freed once unused.
    juce::File userWaveFolderD50;
    juce::StringArray userWaveMessages;
    std::atomic<const dc::UserWaveSet*> liveWaves { nullptr }, wavesInUse { nullptr };
    std::unique_ptr<dc::UserWaveSet> ownedWaves;
    juce::CriticalSection wavesLock; // message/state threads only; the audio thread never takes it
    std::vector<std::unique_ptr<dc::UserWaveSet>> retiredWaves;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (La50Processor)
};





