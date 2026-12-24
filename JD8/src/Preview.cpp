// SPDX-License-Identifier: AGPL-3.0-only
#include <iostream>
#include "Driver.cpp"
bool renderPanel(const juce::File& out){
    auto inst=std::make_unique<j8::Instrument>(lemus::RomSet{});
    if(!inst->ready)return false;
    inst->prepareToPlay(48000,256);
    juce::AudioBuffer<float> b(2,256);juce::MidiBuffer m;
    m.addEvent(juce::MidiMessage::programChange(1,14),17);
    inst->processBlock(b,m);
    if(inst->getCurrentProgram()!=14)return false;
    inst->setCurrentProgram(0);
    auto factory=inst->store.snapshot();
    inst->initPatch();
    if(inst->store.name(0)!="INIT" || inst->store.read(33)!=1 || inst->store.read(112)!=0)return false;
    for(int i=16;i<384;++i)if(inst->par[i] && inst->store.read(i)>j8::maximum(i))return false;
    inst->undoReset();
    if(inst->store.snapshot()!=factory)return false;
    inst->initPatch();inst->restoreFactory();
    if(inst->store.snapshot()!=factory)return false;
    std::cout<<"INIT, undo, factory and MIDI program change OK"<<std::endl;
    inst->store.tune=137;inst->store.volume=72;
    juce::MemoryBlock state;inst->getStateInformation(state);
    inst->store.tune=0;inst->store.volume=0;
    inst->setStateInformation(state.getData(),int(state.getSize()));
    if(inst->store.tune!=137 || inst->store.volume!=72)return false;
    juce::MemoryBlock v1;
    unsigned char h[]={'J','D','8',1,0};v1.append(h,5);v1.append(factory.data(),sizeof factory);
    inst->setStateInformation(v1.getData(),int(v1.getSize()));
    if(inst->store.tune!=100 || inst->store.volume!=100 || inst->store.snapshot()!=factory)return false;
    std::cout<<"Old state and master parameter recall OK"<<std::endl;
    {
        j8::DesignWindow window(*inst,[](int){},false);
        auto* c=window.getContentComponent();if(!c)return false;
        auto img=c->createComponentSnapshot(c->getLocalBounds());
        juce::MemoryOutputStream stream;
        if(!juce::PNGImageFormat().writeImageToStream(img,stream) ||
           !out.getSiblingFile("Editor.png").replaceWithData(stream.getData(),stream.getDataSize()))return false;
        auto click=[&](juce::String name){
            for(auto* child:c->getChildren())if(auto* button=dynamic_cast<juce::TextButton*>(child))
                if(button->getButtonText()==name && button->onClick){button->onClick();return true;}
            return false;
        };
        for(auto page:{"PITCH","TVF","TVA","COMMON","EFFECTS A","EFFECTS B","WG / LFO"}){
            if(!click(page)||!c->createComponentSnapshot(c->getLocalBounds()).isValid())return false;
        }
        if(!click("Copy patch")||!click(">")||!click("Paste patch")||inst->store.snapshot()[1]!=factory[0])return false;
        if(!click("Undo")||inst->store.snapshot()!=factory||!click("<"))return false;
        if(!click("INIT")||!click("Copy tone")||!click("B")||!click("Paste tone")||!click("Factory"))return false;
        if(inst->store.snapshot()!=factory)return false;
        std::cout<<"Editor tabs, patch transfer, tone controls and factory restore OK"<<std::endl;
    }
    std::unique_ptr<juce::AudioProcessorEditor> panel(inst->createEditor());
    auto shot=panel->createComponentSnapshot(panel->getLocalBounds());
    auto wheelAt=[&](int x){
        juce::Point<float> pos(x*panel->getWidth()/1400.f,440*panel->getHeight()/594.f);
        juce::MouseEvent e(juce::Desktop::getInstance().getMainMouseSource(),pos,{},0,0,0,0,0,panel.get(),panel.get(),{},pos,{},1,false);
        juce::MouseWheelDetails delta{};delta.deltaY=-1;
        panel->mouseWheelMove(e,delta);
    };
    wheelAt(42);wheelAt(88);
    if(inst->store.volume!=99 || inst->store.tune!=99 || inst->store.snapshot()!=factory)return false;
    std::cout<<"Master controls isolated from layers OK"<<std::endl;
    juce::MemoryOutputStream mem;
    return juce::PNGImageFormat().writeImageToStream(shot,mem) && out.replaceWithData(mem.getData(),mem.getDataSize());
}
