// SPDX-License-Identifier: AGPL-3.0-only
#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>
#include <array>
using namespace juce;
#define TEST(e) do {if(!(e)){std::cerr<<"FAIL "<<__LINE__<<" "<<#e<<std::endl;return 1;}}while(0)
int main(int argc,char** argv){
    ScopedJuceInitialiser_GUI init;
    TEST(argc>=3);
#ifdef J8_PREVIEW
    extern bool renderPanel(const File&);
    TEST(renderPanel(File(argv[2]).getChildFile("Panel.png")));
#endif
    VST3PluginFormat fmt;
    OwnedArray<PluginDescription> desc;
    fmt.findAllTypesForFile(desc,argv[1]);
    TEST(desc.size()==1 && desc[0]->isInstrument);
    String error;auto plugin=fmt.createInstanceFromDescription(*desc[0],48000,256,error);
    if(!plugin)std::cerr<<error<<std::endl;
    TEST(plugin);
    plugin->setPlayConfigDetails(0,2,48000,256);
    plugin->prepareToPlay(48000,256);
    AudioBuffer<float> audio(2,256);MidiBuffer midi;
    auto run=[&](){
        audio.clear();plugin->processBlock(audio,midi);midi.clear();
        return audio.getMagnitude(0,256);
    };
    auto* level=static_cast<AudioProcessorParameter*>(nullptr);auto* pg=level;
    for(auto* par:plugin->getParameters()){
        auto name=par->getName(128);
        if(name=="Patch level")level=par;
        if(name=="Patch slot")pg=par;
    }
    std::cout<<plugin->getParameters().size()<<" host parameters. "<<plugin->getParameters()[0]->getName(128)<<std::endl;
    TEST(level && pg);
    std::cout<<"Host reports "<<plugin->getNumPrograms()<<" programs"<<std::endl;
    TEST(plugin->getNumPrograms()==64);
    run();
    {
        std::unique_ptr<AudioProcessorEditor> editor(plugin->createEditorIfNeeded());
        TEST(editor);
        std::cout<<"Editor "<<editor->getWidth()<<" x "<<editor->getHeight()<<std::endl;
    }
    MemoryBlock original;plugin->getStateInformation(original);TEST(original.getSize()>24576);
    auto initValue=level->getValue();
    midi.addEvent(MidiMessage::noteOn(1,60,0.9f),37);
    run();TEST(audio.getMagnitude(0,37)==0);
    float peak=0;
    for(int n=0;n<96;++n)peak=std::max(peak,run());
    std::cout<<"MIDI peak "<<peak<<std::endl;TEST(peak>.00001f);
    midi.addEvent(MidiMessage::noteOff(1,60),10);run();
    level->setValueNotifyingHost(.19f);run();
    TEST(std::abs(level->getValue()-.19f)<.01f);
    pg->setValueNotifyingHost(5/63.f);run();
    TEST(std::abs(pg->getValue()-5/63.f)<.01f);
    plugin->setStateInformation(original.getData(),int(original.getSize()));run();
    std::cout<<"Recall "<<pg->getValue()<<" level "<<level->getValue()<<" expected "<<initValue<<std::endl;
    TEST(std::abs(level->getValue()-initValue)<.01f && pg->getValue()==0);
    int count=0;
    for(int i=0;i<64;++i){
        pg->setValueNotifyingHost(i/63.f);run();
        midi.addEvent(MidiMessage::noteOn(1,60,0.9f),0);
        float a=0;
        for(int j=0;j<108;++j)a=std::max(a,run());
        midi.addEvent(MidiMessage::noteOff(1,60),0);run();
        if(a>1.e-6f && std::isfinite(a))++count;
        else std::cerr<<"No response at "<<i<<std::endl;
    }
    std::cout<<count<<"/64 RMS-independent peak checks"<<std::endl;
    TEST(count==64);
    AudioProcessorParameter* wave=nullptr;
    for(auto* a:plugin->getParameters()){
        auto name=a->getName(128);
        if(name=="A Waveform")wave=a;
        if(a==pg || name=="Program")break;
        a->setValueNotifyingHost(a->getDefaultValue());
    }
    TEST(wave);
    run();
    int played=0;
    for(int w=0;w<108;++w){
        midi.addEvent(MidiMessage::controllerEvent(1,120,0),0);run();
        wave->setValueNotifyingHost(w/107.f);run();
        midi.addEvent(MidiMessage::noteOn(1,60,1.f),0);
        float peak=0;
        for(int i=0;i<94;++i)peak=std::max(peak,run());
        if(peak>1.e-7f && std::isfinite(peak))++played;
        std::cout<<"WG "<<w+1<<" peak "<<peak<<std::endl;
    }
    std::cout<<played<<"/108 actual VST3 WG checks"<<std::endl;
    TEST(played==108);
    // Factory names come from the program ROM, inside the build or in the user's ROM folder.
    std::cout<<"First program "<<plugin->getProgramName(0)<<std::endl;
    if(argc>3)TEST(plugin->getProgramName(0)==argv[3]);
    // DIRECT OUT as a second stereo bus, and the latency of the analog stage.
    auto find=[&](const String& name){for(auto* p:plugin->getParameters())if(p->getName(128)==name)return p;return static_cast<AudioProcessorParameter*>(nullptr);};
    plugin->setStateInformation(original.getData(),int(original.getSize()));
    plugin->releaseResources();
    TEST(plugin->getBusCount(false)==2);
    TEST(plugin->enableAllBuses() && plugin->getTotalNumOutputChannels()==4);
    plugin->prepareToPlay(48000,256);
    AudioBuffer<float> four(4,256);
    auto listen=[&](int blocks){
        std::array<float,2> top{};midi.addEvent(MidiMessage::noteOn(1,60,1.f),0);
        for(int i=0;i<blocks;++i){four.clear();plugin->processBlock(four,midi);midi.clear();
            for(int c=0;c<4;++c)top[size_t(c/2)]=std::max(top[size_t(c/2)],four.getMagnitude(c,0,256));}
        midi.addEvent(MidiMessage::controllerEvent(1,120,0),0);plugin->processBlock(four,midi);midi.clear();return top;};
    auto* multi=find("Multi mode");auto* route=find("Part 1 output");auto* analog=find("Analog output");auto* send=find("Part 1 FX level");
    TEST(multi && route && analog && send);
    listen(4);auto single=listen(60);TEST(single[0]>1.e-4f && single[1]==0);
    multi->setValueNotifyingHost(1);send->setValueNotifyingHost(0);listen(4);auto mixed=listen(60);TEST(mixed[0]>1.e-4f && mixed[1]==0);
    route->setValueNotifyingHost(1);listen(300);auto plugged=listen(60);
    std::cout<<"MIX "<<mixed[0]<<" DIRECT "<<plugged[1]<<" leftover "<<plugged[0]<<std::endl;
    TEST(plugged[1]>1.e-4f && plugged[0]<1.e-4f);
    const int idle=plugin->getLatencySamples();
    analog->setValueNotifyingHost(1);
    for(int i=0;i<20;++i){listen(2);MessageManager::getInstance()->runDispatchLoopUntil(10);}
    std::cout<<"Latency "<<idle<<" samples, analog stage "<<plugin->getLatencySamples()<<std::endl;
    TEST(plugin->getLatencySamples()==idle+12);
    plugin->releaseResources();
    std::cout<<"PASS"<<std::endl;
}

