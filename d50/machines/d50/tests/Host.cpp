#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <cstdio>
#include <cmath>
using namespace juce;
int main(int argc, char** argv) {
    // Unbuffered: on Windows a redirected stdout is fully buffered, and a host that dies inside the
    // plug-in would otherwise take every line it printed with it.
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    ScopedJuceInitialiser_GUI init;
    if(argc != 3) { std::puts("usage: d50host <plugin.vst3> <out.wav>"); return 2; }
    std::printf("host: scanning %s\n", argv[1]);
    VST3PluginFormat format;
    OwnedArray<PluginDescription> types;
    format.findAllTypesForFile(types, argv[1]);
    std::printf("host: %d plug-in type(s) found\n", types.size());
    if(types.isEmpty()) return 3;
    String error;
    int failures=0;
    auto check=[&](bool ok,const char* msg){std::printf("%s %s\n",ok?"ok":"FAIL",msg); failures+=!ok;};
    auto inst = format.createInstanceFromDescription(*types[0],48000,256,error);
    if(!inst) { std::printf("host: no instance: %s\n", error.toRawUTF8()); return 4; }
    std::puts("host: instance created");
    check(inst->acceptsMidi() && inst->getTotalNumOutputChannels()==2,"loaded stereo VST3 with MIDI");
    AudioProcessorParameter* gain=nullptr;
    for(auto* p:inst->getParameters()) if(p->getName(64)=="Master Volume") gain=p;
    if(!gain) { std::puts("host: no Master Volume parameter"); return 5; }
    for (int rate : {44100,48000,96000}) {
        const int n = rate==44100 ? 64 : rate==48000 ? 256 : 1024;
        inst->setPlayConfigDetails(0,2,rate,n);
        inst->prepareToPlay(rate,n);
        inst->setNonRealtime(true);
        AudioBuffer<float> out(2,rate*5);
        out.clear();
        MidiBuffer midi;
        double worst=0.0, total=0.0;
        for (int pos=0; pos<out.getNumSamples(); pos+=n) {
            const int count=std::min(n,out.getNumSamples()-pos);
            AudioBuffer<float> view(out.getArrayOfWritePointers(),2,pos,count);
            midi.clear();
            for(int i=0;i<count;++i) {
                const int t=pos+i-31;
                if(t<0) continue;
                const int phase=t%rate;
                const int bars=t/rate;
                if(bars>=4) continue;
                const int root=std::array<int,4>{48,45,41,43}[size_t(bars)];
                for(int key: {root,root+7,root+14,root+16}) {
                    if(phase==0) midi.addEvent(MidiMessage::noteOn(1,key,uint8_t(100)),i);
                    if(phase==rate*4/5) midi.addEvent(MidiMessage::noteOff(1,key),i);
                }
            }
            const double before=Time::getMillisecondCounterHiRes();
            inst->processBlock(view,midi);
            const double ms=Time::getMillisecondCounterHiRes()-before;
            worst=std::max(worst,ms);
            total+=ms;
        }
        double diff=0; bool finite=true;
        for(int i=0;i<out.getNumSamples();++i) {
            const float l=out.getSample(0,i), r=out.getSample(1,i);
            diff+=std::abs(l-r); finite=finite && std::isfinite(l) && std::isfinite(r);
        }
        const auto peak=out.getMagnitude(0,out.getNumSamples());
        std::printf("%d Hz / %d samples. 5 s render %.2f ms, worst %.3f ms, peak %.5f, RMS %.5f\n",rate,n,total,worst,peak,out.getRMSLevel(0,0,rate));
        check(finite && peak>0.005 && peak<1.f && diff>0.01,"finite stereo, audible and unclipped");
        check(out.getMagnitude(0,31)==0.f,"silent before note offset");
        if(rate==48000) {
            File f(argv[2]);
            auto stream=f.createOutputStream();
            if(!stream) return 6;
            stream->setPosition(0); stream->truncate();
            WavAudioFormat fmt;
            std::unique_ptr<AudioFormatWriter> writer(fmt.createWriterFor(stream.get(),rate,2,24,{},0));
            if(!writer) return 7;
            stream.release();
            check(writer->writeFromAudioSampleBuffer(out,0,out.getNumSamples()),"24-bit WAV of actual VST3");
        }
        inst->releaseResources();
    }
    gain->setValueNotifyingHost(.62f);
    const float saved=gain->getValue();
    MemoryBlock state;
    inst->getStateInformation(state);
    gain->setValueNotifyingHost(.15f);
    inst->setStateInformation(state.getData(),int(state.getSize()));
    check(std::abs(saved-gain->getValue())<.002f && std::abs(saved-.62f)<.002f,"host parameter round trip");
    inst.reset();
    std::printf("Failures %d\n", failures);
    return failures;
}
