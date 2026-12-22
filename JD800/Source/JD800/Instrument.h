#pragma once
#include "Engine.h"
#include "Effects.h"
#include "Multi.h"
#include "third_party/Gearmulator/analog/analog_path.h"
using namespace juce;
class Instrument final : public AudioProcessor {
public:
    jd::Bank bank,comparisonBank;
    std::atomic<bool> comparing{false};
    void compare(bool);
    bool restoreFactoryPatch();
    std::atomic<int> masterTune{0};
    std::atomic<int> slot{0};
    std::atomic<float> lastMidiBend{0},lastMidiMod{0};
    std::array<AudioParameterInt*,384> controls{};
    std::array<std::atomic<int>,128> down{};
    AudioParameterFloat *panelBend=nullptr,*panelMod=nullptr;
    MidiKeyboardState mouseKeys; MidiBuffer replies;
    std::unique_ptr<jd::WaveRom> rom,userSample;
    std::array<bool,64> favorites{};
    jd::Patch cleanPatch() const;
    void changeTone(int source,int destination);
    const jd::Zone* findZone(int source,int wave,int key)const;
    String missingPCM(const jd::Patch&)const;
    bool exportConverted(const File&);
    bool exportWav(const File&);
    jd::Bank startupBank{};
    void toggleFavorite();
    void nextFavorite();
    AudioParameterInt *multi{},*extended{},*mixFilter{};
    // Gearmulator's JD-990 output stage on Mix and Direct, off by default.
    AudioParameterInt *analogOutput{};
    std::array<jd::Part,6> parts{};
    std::vector<AudioParameterInt*> extra;
    jd::SpecialMap special=jd::defaultKeys();
    Instrument();
    const String getName() const override{return "JD-800";}
    bool acceptsMidi() const override{return true;}
    bool producesMidi() const override{return true;}
    double getTailLengthSeconds() const override{return 20;}
    bool isBusesLayoutSupported(const BusesLayout& b) const override{return b.getMainOutputChannelSet()==AudioChannelSet::stereo() && b.getMainInputChannelSet().isDisabled() && (b.outputBuses.size()==1 || b.outputBuses[1].isDisabled() || b.outputBuses[1]==AudioChannelSet::stereo());}
    void prepareToPlay(double,int) override;
    void releaseResources() override {}
    void processBlock(AudioBuffer<float>&,MidiBuffer&) override;
    bool hasEditor() const override{return true;}
    AudioProcessorEditor* createEditor() override;
    int getNumPrograms() override{return 64;}
    int getCurrentProgram() override{return slot.load();}
    void setCurrentProgram(int) override;
    const String getProgramName(int) override;
    void changeProgramName(int,const String&) override;
    void getStateInformation(MemoryBlock&) override;
    void setStateInformation(const void*,int) override;
    // A verified jd800.zip imported with remember set is kept for later instances.
    String importFile(const File&,bool remember=true);
    // Set when the 64 factory patches were read from the program ROM.
    bool factoryLoaded=false;
    bool exportFile(const File&,bool);
    void capture();
    void recall();
    void panic();
private:
    std::array<jd::Channel,16> channels{};
    std::array<std::array<int,128>,16> held{};
    std::array<jd::Voice,48> voices{};
    bool multiActive=false; int currentPart=-1,voicesInUse=24;
    int partFor(int ch)const;
    void partEvent(const MidiMessage&);
    std::array<jd::Effects,3> sends;
    std::array<jd::Effects,6> partEQ;
    std::array<jd::Patch,3> sendPatch{};
    float mixL=0,mixR=0,outputGain=-1;
    struct DCBlock {
        double mean=0;
        float process(float x,double a){
            double ac=double(x)-mean;
            mean+=a*ac;
            return float(ac*(1.-a*.5));
        }
    };
    std::array<DCBlock,4> dc{};
    double dcRate=0;
    std::array<jadeLib::AnalogPath,4> analog;
    float analogMix=0,analogFade=0;
    int analogLatency=-1;
    float analogStage(int channel,float x);
    void updateAnalogLatency();
    void adoptFactory(const jd::Bank&);
    std::array<int,16> lastKey{};
    std::array<std::array<uint64_t,128>,16> pressOrder{};
    std::array<std::array<float,128>,16> keyVelocity{};
    jd::Effects effects;
    jd::Patch live{};
    uint64_t sequence=0,samplePosition=0;
    double sharedPhase[4][2]{};
    int clock=0;
    double sampleRate=48000;
    AudioBuffer<float> transition;
    int transitionRead=0;
    bool played=false;
    void loadDefaultPCM();
    void beginPatchTransition();
    void note(int ch,int key,float velocity);
    void event(const MidiMessage&); void sysEx(const uint8_t*,int,int);
    void render(AudioBuffer<float>&,int,int);
    void resetChannel(int,bool);
};


