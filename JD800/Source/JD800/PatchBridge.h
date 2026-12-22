#pragma once
#include "Bank.h"
namespace jd {
bool importModel(const juce::MemoryBlock&,Bank&,int,int&,juce::String&);
bool exportModel(const juce::File&,const Bank&,bool);
bool compare990(const juce::File&,const Bank&);
}
