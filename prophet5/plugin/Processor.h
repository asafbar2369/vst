// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "../engine/Engine.h"
#include "Library.h"
#include "PanelMap.h"
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>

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
    int getNumPrograms() override { return library::kItems; }
    int getCurrentProgram() override { return hostProgram.load(); }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int p) override { return library::number (p) + (p == library::kInit ? juce::String() : "  " + nameOf (p)); }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // For the window.
    bool running() const { return ready.load(); }
    juce::String romReport() const { return report; }
    bool searchForRoms();                       // returns whether the instrument now runs
    void click (int button) { ++clicks[size_t (button)]; }
    void requestProgram (int p) { programRequest = p; }        // any item of library::
    int  shownProgram() const { return program.load(); }
    juce::String nameOf (int item) const;                       // without its number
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

    static constexpr int kAuditionNote = 60;    // C5 in FL Studio's numbering, 261.6 Hz

    juce::AudioProcessorValueTreeState params;
    juce::MidiKeyboardState keyboard;

    // Knobs 0..23 are kKnobs; 24 MASTER TUNE, 25 VOLUME, 26 pitch wheel, 27 mod wheel.
    static constexpr int kTune = kNumKnobs, kVolume = kTune + 1, kPitch = kVolume + 1, kMod = kPitch + 1, kControls = kMod + 1;
    juce::RangedAudioParameter* control (int i) const { return controls[size_t (i)]; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void timerCallback() override;
    void start();                               // loads ROMs into the engine and powers it on
    void handle (const juce::MidiMessage&);
    void updateControls();
    void move (int control, float value);       // from MIDI, on the audio thread
    void render (float* out, int n);
    void rememberPrograms();
    void noteChanges (const std::array<uint8_t, 0x400>&);
    void choose (int item);                     // on the audio thread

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
    std::atomic<float> moved[kControls];        // a position set by MIDI for the host to hear of, < -1 none
    std::atomic<float> written[kControls];      // and what the message thread then wrote
    bool   fresh = true;
    std::atomic<int> ccMap[128];
    int    ledWait = 0;
    std::array<uint8_t, 0x400> storedPrograms {}, factory {};
    std::atomic<uint64_t> changedSlots { 0 };
    std::atomic<bool> haveFactory { false };
    int    midiBank = 0;
    std::atomic<bool> programsLoaded { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Processor)
};
