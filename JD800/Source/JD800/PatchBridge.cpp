#include "Bank.h"
#include "third_party/JDTools/JD-800.hpp"
#include "third_party/JDTools/JD-08.hpp"
#include "third_party/JDTools/JD-990.hpp"
#include "third_party/JDTools/JDTools.hpp"
#include "third_party/JDTools/SVZ.hpp"
#include <sstream>
#include <type_traits>

namespace jd {
static_assert(sizeof(Patch800)==384 && sizeof(Tone800)==72 && offsetof(Patch800,toneA)==96);
static_assert(std::is_trivially_copyable_v<Patch800>);
bool importModel(const juce::MemoryBlock& data,Bank& bank,int current,int& first,juce::String& error){
    std::istringstream input(std::string(static_cast<const char*>(data.getData()),data.getSize()),std::ios::binary);
    auto patches=ReadSVZ(input);
    if(patches.empty() || patches.size()>64){error="Invalid or unsupported bank (1-64 patches).";return false;}
    auto copy=bank;
    first=patches.size()==1?current:0;
    int index=first;
    for(const auto& src:patches){
        if(src.zenHeader.modelID1!=3 || src.zenHeader.modelID2!=5){error="Wrong model ID.";return false;}
        Patch800 patch{};
        ConvertPatchVSTTo800(src,patch);
        auto& bytes=copy[index++];
        std::memcpy(bytes.data(),&patch,sizeof patch);
        if(std::any_of(bytes.begin(),bytes.end(),[](Byte b){return b>127;})){
            error="Incompatible parameter values.";return false;
        }
    }
    bank=copy;
    error="Converted "+juce::String(int(patches.size()))+" patches. Extended settings may change.";
    return true;
}
bool exportModel(const juce::File& file,const Bank& bank,bool plugin){
    std::vector<PatchVST> models(64);
    for(size_t i=0;i<bank.size();++i){
        for(int t=0;t<4;++t)
            if(bank[i][110+72*t]||bank[i][111+72*t]||bank[i][112+72*t]>107)return false;
        Patch800 src{};
        std::memcpy(&src,bank[i].data(),sizeof src);
        ConvertPatch800ToVST(src,models[i]);
    }
    std::ostringstream stream(std::ios::binary);
    if(plugin)WriteSVZforPlugin(stream,models);else WriteSVZforHardware(stream,models);
    const auto payload=stream.str();
    return !payload.empty() && file.replaceWithData(payload.data(),payload.size());
}
// Control-domain comparison only. The 990 has its own firmware and effects.
bool compare990(const juce::File& target,const Bank& bank){
    juce::String csv="slot,name,matching_wave_ids,matching_coarse_and_fine,matching_pitch_tracking,matching_tone_bytes,matching_patch_bytes\n";
    for(size_t i=0;i<bank.size();++i){
        Patch800 a{},b{};Patch990 tmp{};
        std::memcpy(&a,bank[i].data(),sizeof a);
        ConvertPatch800To990(a,tmp);
        ConvertPatch990To800(tmp,b);
        const Tone800* from[]={&a.toneA,&a.toneB,&a.toneC,&a.toneD};
        const Tone990* to[]={&tmp.toneA,&tmp.toneB,&tmp.toneC,&tmp.toneD};
        int waves=0,tuning=0,tracking=0,toneBytes=0,patchBytes=0;
        for(int j=0;j<4;++j){
            auto& w=from[j]->wg;auto& z=to[j]->wg;
            waves+=w.waveSource==z.waveSource&&w.waveformLSB==z.waveformLSB&&w.waveformMSB==z.waveformMSB;
            tuning+=w.pitchFine==z.pitchFine && w.pitchCoarse==z.pitchCoarse;
            tracking+=w.keyFollow==z.keyFollow;
        }
        for(int k=0;k<384;++k)if(bank[i][k]==reinterpret_cast<const Byte*>(&b)[k]){
            ++patchBytes;if(k>=96)++toneBytes;
        }
        csv<<int(i/8+1)<<int(i%8+1)<<","<<juce::String::fromUTF8((const char*)bank[i].data(),16).trimEnd().quoted()
           <<","<<waves<<","<<tuning<<","<<tracking<<","<<toneBytes<<","<<patchBytes<<"\n";
    }
    return target.replaceWithText(csv);
}
}
