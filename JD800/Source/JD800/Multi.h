#pragma once
#include "Bank.h"
namespace jd {
// Part controls are on the host parameter list so that the panel remains fixed.
struct Part {
    juce::AudioParameterInt *channel{},*program{},*level{},*pan{},*low{},*high{},*out{},*send{};
};
struct KeySetup {
    uint8_t program=0,tone=0,pan=50,group=0,oneShot=0;
};
using SpecialMap=std::array<KeySetup,61>;
inline SpecialMap defaultKeys(){
    SpecialMap m{};
    for(int i=0;i<61;++i)m[i].program=uint8_t(i);
    return m;
}
inline bool parseKeys(const juce::String& xml,SpecialMap& result){
    auto root=juce::XmlDocument::parse(xml);
    if(!root||!root->hasTagName("JD800Keys"))return false;
    auto m=defaultKeys();std::array<bool,61> seen{};
    for(auto* k:root->getChildIterator()){
        int key=k->getIntAttribute("note",-1)-36;
        int slot=k->getIntAttribute("program",-1),tone=k->getIntAttribute("tone",0);
        int pan=k->getIntAttribute("pan",50),group=k->getIntAttribute("group",0),one=k->getIntAttribute("oneShot",0);
        if(!k->hasTagName("key")||key<0||key>=61||seen[key]||slot<0||slot>=64||
           tone<0||tone>3||pan<0||pan>100||group<0||group>31||one<0||one>1)return false;
        seen[key]=true;m[key]={uint8_t(slot),uint8_t(tone),uint8_t(pan),uint8_t(group),uint8_t(one)};
    }
    result=m;return true;
}
}
