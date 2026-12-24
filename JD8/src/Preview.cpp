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
    inst->undoReset();
    if(inst->store.snapshot()!=factory)return false;
    inst->initPatch();inst->restoreFactory();
    if(inst->store.snapshot()!=factory)return false;
    std::cout<<"INIT, undo, factory and MIDI program change OK"<<std::endl;
    std::unique_ptr<juce::AudioProcessorEditor> panel(inst->createEditor());
    auto shot=panel->createComponentSnapshot(panel->getLocalBounds());
    juce::MemoryOutputStream mem;
    return juce::PNGImageFormat().writeImageToStream(shot,mem) && out.replaceWithData(mem.getData(),mem.getDataSize());
}

