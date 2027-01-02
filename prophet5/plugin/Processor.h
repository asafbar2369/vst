// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "../engine/Engine.h"
#include "PresetStore.h"
#include "ProgramFile.h"
#include "PanelMap.h"
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include <map>

class Processor : public juce::AudioProcessor, private juce::Timer
{
public:
    Processor();
    ~Processor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return P5_PRODUCT; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10; }
    // The host's preset list. In a VST3 this is also the way MIDI program changes arrive.
    // The last entry stands for whatever imported or own preset is loaded; choosing it changes nothing.
    // The 40 slots, as since the first version: hosts store automation of the program as a fraction of the
    // list's length, so a longer list would send old projects to other programs.
    int getNumPrograms() override { return library::kSlots; }
    int getCurrentProgram() override { return hostProgram.load(); }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // For the window.
    bool running() const { return ready.load(); }
    juce::String romReport() const { return report; }
    bool searchForRoms();                       // returns whether the instrument now runs
    void click (int button) { ++clicks[size_t (button)]; }
    void requestProgram (int p);                // any item of library::, or a preset of the store (message thread)
    int  shownProgram() const;                  // the same numbers; kForeign: a project's preset that isn't in the store
    juce::String nameOf (int item) const;       // without its number
    static constexpr int kForeign = 999, kVintageBank = 80;
    PresetStore& store() { return *presets; }   // message thread
    // What the instrument plays now, as 24 bytes: the edit buffer with every knob moved since, or the panel.
    // Works on a copy of the machine, through the firmware's own RECORD; nothing is heard or stored.
    bool snapshot (p5::Board::Program&, double* filterCv = nullptr, double* tuneCents = nullptr);
    void showSaved (int id, const p5::Board::Program&); // that state now carries this preset's name
    bool writeSlot (int slot, const p5::Board::Program&);
    p5::Board::Program slotData (int slot);
    p5::Board::Program dataOf (int item);        // any built-in one, as stored

    // Corrected pitch (the default): C plays a C in every pitched preset, plugin/Tuning.h. Original tuning
    // recalls the data as they are stored.
    bool originalTuning() const { return rawTuning.load(); }
    void setOriginalTuning (bool);
    int  midiChannel() const { return channel.load(); } // 0: all
    void setMidiChannel (int c) { channel = juce::jlimit (0, 16, c); }
    double cpuLoad() const { return load.getLoadAsProportion(); }
    int  activeVoices() const { return voicesOn.load(); }
    void panic();
    bool slotHeard (int p) const { return heardSlots >> p & 1; } // recorded with corrected pitch on
    static double builtInTune (int item);                      // cents, for the presets that need it
    double tuneOffset() const { return tuneNow; }
    bool slotChanged (int p) const { return (changedSlots.load() >> p) & 1; } // no longer the factory program
    bool anySlotChanged() const { return changedSlots.load() != 0; }
    void restoreFactory (int slot);                             // one slot, or all with -1
    bool isTuning() const { return tuningNow.load(); }
    float light (int index) const { return index < 0 ? 0.0f : lights[size_t ((index / 8) * 7 + index % 8)].load(); } // row * 8 + column, columns 0-6
    void learn (int knob) { learning = knob; }
    int  learningKnob() const { return learning.load(); }
    void forget (int knob);
    int  ccFor (int knob) const;
    int  unitNumber() const { return unit.load(); }
    void setUnitNumber (int);
    void restart();                             // power off and on
    bool loadPrograms (const juce::File&);
    bool savePrograms (const juce::File&);
    juce::String saveProblem() const { const juce::ScopedLock sl (programsLock); return saveError; } // the last RECORD isn't on disk yet; it is tried again

    static constexpr int kAuditionNote = 60;    // C5 in FL Studio's numbering, 261.6 Hz

    juce::AudioProcessorValueTreeState params;
    juce::MidiKeyboardState keyboard;

    // Knobs 0..23 are kKnobs; 24 MASTER TUNE, 25 VOLUME, 26 pitch wheel, 27 mod wheel.
    static constexpr int kTune = kNumKnobs, kVolume = kTune + 1, kPitch = kVolume + 1, kMod = kPitch + 1, kControls = kMod + 1;
    juce::RangedAudioParameter* control (int i) const { return controls[size_t (i)]; }

    // Where the window shows a knob. A program brings its own settings, and the knobs of the panel stay where they
    // are until they are turned, as on the instrument; the parameters are those knobs. The window shows what counts:
    // the value the firmware works with. Showing it changes nothing, neither the sound nor a parameter.
    double shownKnob (int i) const;
    void turn (int i, float value);             // by hand, in the window: the value counts even if the knob was there already

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void timerCallback() override;
    void start();                               // loads ROMs into the engine and powers it on
    void handle (const juce::MidiMessage&);
    void updateControls();
    void move (int control, float value);       // from MIDI, on the audio thread
    void render (float* out, int n);
    bool rememberPrograms (uint64_t slots = 0, int waitMs = 50); // also these, changed or not
    void correctSlots();
    bool bytesOf (const p5::Engine::Saved&, p5::Board::Program&) const;
    void noteChanges (const std::array<uint8_t, 0x400>&);
    void choose (int item);                     // on the audio thread
    void remember (int id, const juce::String& name, const juce::String& uid);

    p5::Engine engine;
    juce::SpinLock lock;                        // engine owner: audio, or a loading thread
    double rate = 48000;
    juce::String report;
    std::atomic<bool> ready { false }, tuningNow { false };
    std::atomic<int> hostProgram { 0 };         // what the host was told, or asked for
    int    hostSettle = 0, hostTold = 0;
    std::atomic<int> program { 0 }, programRequest { -1 }, learning { -1 }, unit { 1 };
    std::atomic<float> lights[56] {};
    std::atomic<uint32_t> clicks[kNumButtons] {};
    uint32_t clicksDone[kNumButtons] {};
    int  pressLeft[kNumButtons] {};
    bool pressed[kNumButtons] {};
    juce::RangedAudioParameter* controls[kControls] {};
    std::atomic<float>* values[kControls] {};
    std::atomic<float>* buttons[kNumButtons] {};
    double smooth[kControls] {}, target[kControls] {};
    float  lastParam[kControls] {};
    std::atomic<uint8_t> effective[kNumKnobs] {}; // the firmware's working values: 0-120, top bit: not touched since the program was called
    std::atomic<bool> effectiveKnown { false };
    std::atomic<float> taken[kControls] {};     // the parameter as the audio thread last saw it
    std::atomic<float> nudge[kNumKnobs];        // where a knob comes from that must be seen to move; < 0: no such thing
    int    nudgeLeft[kNumKnobs] {}, nudgeMore[kNumKnobs] {}; // samples it is held, and at most longer
    double nudgeFrom[kNumKnobs] {};
    void publishKnobs();
    std::atomic<float> moved[kControls];        // a position set by MIDI for the host to hear of, < -1 none
    std::atomic<float> written[kControls];      // and what the message thread then wrote
    bool   fresh = true;
    std::atomic<int> ccMap[128];
    int    ledWait = 0;
    std::array<uint8_t, 0x400> storedPrograms {}, factory {};
    std::atomic<uint64_t> changedSlots { 0 };
    std::atomic<bool> haveFactory { false };
    juce::SharedResourcePointer<PresetStore> presets;
    struct Handed { int id = -1; p5::Board::Program data {}; double cv = 0, tune = 0; } handed; // a preset on its way to the audio thread
    juce::SpinLock handedLock;
    juce::CriticalSection namesLock;            // names of the presets that were loaded, for any thread
    std::map<int, std::pair<juce::String, juce::String>> names; // id -> name, uid
    std::atomic<bool> rawTuning { false };
    std::array<double, 40> slotCv {}, slotTune {}; // volts and cents that belong to the slots' corrected versions
    uint64_t heardSlots = 0;                    // slots recorded with corrected pitch on: they hold what was heard
    juce::CriticalSection programsLock;         // storedPrograms, heardSlots and what follows
    ProgramFile::Bank unsaved;                  // the slots of `pending`, as they will be written
    uint64_t pending = 0;
    juce::uint32 retryAt = 0;
    juce::String saveError;
    uint32_t recallsSeen = 0;
    int      settleIn = 0;
    double libraryCv = 0, filterCvNow = 0, libraryTune = 0;
    std::atomic<double> tuneNow { 0 };           // this instance's offset for the loaded preset; MASTER TUNE is not touched
    std::atomic<int> channel { 0 }, voicesOn { 0 };
    std::atomic<bool> panicNow { false };
    juce::MidiBuffer heard;
    juce::AudioProcessLoadMeasurer load;
    int    midiBank = 0;
    std::atomic<bool> programsLoaded { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Processor)
};
