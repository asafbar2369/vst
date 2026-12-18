#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "PcmRom.h"
#include "PrivateLibrary.h"
#include <cmath>

static void testD50(int argc, char** argv)
{
    using namespace juce;
    using lemus::test::check;
    std::puts("IA LA D50 - machine checks");
    auto p=std::make_unique<La50Processor>();
    check(p->getParameters().size()==124,"124 mapped parameters fit the 128 Lemus slots");
    check(p->apvts.getParameter("d50_lp1_cutoff") && p->apvts.getParameter("d50_lc_balance"),"lower tone automation");
    {
        auto e=std::make_unique<La50Editor>(*p);
        auto& panel=e->getPhotoPanel();
        // The photo is a personal input (machine.cmake): a public or CI build embeds a one-byte
        // placeholder, and the panel then draws its controls without it.
        if(BinaryData::D50Reference_pngSize>1)
            check(panel.artworkLoaded() && panel.controlCount()>=29 && e->getNumTabs()==6,"private photo loaded, active controls and six pages");
        else {
            std::puts("SKIP  panel photo: this build embeds none (supply private/D50Reference.png)");
            check(!panel.artworkLoaded() && panel.controlCount()>=29 && e->getNumTabs()==6,"active controls and six pages without the photo");
        }
        e->setUiScale(75); check(e->getWidth()==840 && e->getHeight()==570,"75 percent layout");
        e->setUiScale(100);
        panel.playKey(60);
        check(p->keyboardState.isNoteOn(1,60),"panel key press");
        panel.stopKey();
        check(!p->keyboardState.isNoteOn(1,60),"panel key release");
        for(int page=0;page<e->getNumTabs();++page) e->showTab(page);
    }
    for(int mode:{0,1}) {
        auto engine=std::make_unique<dc::D50Engine>();
        uint8_t raw[d50::kTempSize] {};
        params::writeInitD50Tone(raw);
        raw[384+18]=uint8_t(mode);
        engine->prepare(48000,128);
        engine->setPatch(raw);
        for(int i=0;i<32;++i) engine->noteOn(40+i,.8f);
        check(engine->activeVoiceCount()==(mode?8:16),mode?"dual limited to 8 voices":"whole limited to 16 voices");
    }
    MemoryBlock bad(524288,true);
    check(!la50pcm::load(&bad) && !la50pcm::load(nullptr),"reject empty and wrong hash PCM");
    check(la50pcm::decodeWord(0x7fff)==1.f && la50pcm::decodeWord(0xffff)==-1.f &&
          la50pcm::decodeWord(0)>0 && la50pcm::decodeWord(0)<.00002f,"log PCM decoder vectors");
    {
        auto pcm=std::make_unique<dc::PcmSpace>();
        pcm->words.assign(dc::PcmSpace::kWords,.8f);
        auto custom=std::make_unique<La50Processor>(std::move(pcm));
        custom->prepareToPlay(48000,64);
        custom->setD50ByteFromUi(138,5);
        custom->setD50ByteFromUi(7,0); custom->setD50ByteFromUi(71,0);
        AudioBuffer<float> b(2,1024); MidiBuffer m;
        m.addEvent(MidiMessage::noteOn(1,60,uint8_t(100)),7);
        custom->processBlock(b,m);
        check(custom->hasPcmRom() && b.getMagnitude(0,1024)>0.00001f,"synthetic PCM fixture routed through both PCM partials");
    }
    for(int rate:{32000,44100,48000,96000}) {
        p->prepareToPlay(rate,64);
        AudioBuffer<float> out(2,2048); MidiBuffer m;
        m.addEvent(MidiMessage::noteOn(1,60,uint8_t(100)),37);
        m.addEvent(MidiMessage::controllerEvent(1,11,0),937);
        m.addEvent(MidiMessage::controllerEvent(1,11,127),1234);
        m.addEvent(MidiMessage::controllerEvent(1,120,0),1800);
        p->processBlock(out,m);
        check(out.getMagnitude(0,37)==0 && out.getMagnitude(37,900)>.0001f &&
              out.getMagnitude(937,297)==0 && out.getMagnitude(1234,566)>.0001f &&
              out.getMagnitude(1800,248)==0,String(rate)+" Hz, MIDI offsets and immediate panic in oversized block");
    }
    for(int program=0;program<La50Processor::firstLibraryProgram;++program) {
        p->setCurrentProgram(program);
        auto play=[&] {
            p->prepareToPlay(48000,128);
            AudioBuffer<float> b(2,24000); MidiBuffer m;
            m.addEvent(MidiMessage::noteOn(1,60,uint8_t(100)),0);
            p->processBlock(b,m);
            return b;
        };
        auto a=play(),b=play();
        check(a.getMagnitude(0,24000)>.0001f && std::memcmp(a.getReadPointer(0),b.getReadPointer(0),24000*sizeof(float))==0 &&
              std::memcmp(a.getReadPointer(1),b.getReadPointer(1),24000*sizeof(float))==0,"reproducible note after prepare: "+p->getProgramName(program));
    }
    auto temp=p->exportD50TempAsSysEx();
    check(p->importSysExData(temp.getData(),temp.getSize())==2 && temp==p->exportD50TempAsSysEx(),"temporary area DT1 round trip");
    {
        // The same data as a handshake capture: WSD, the messages as DAT, EOD.
        juce::MemoryBlock hs;
        const uint8_t wsd[]={0xf0,0x41,0x00,0x14,0x40,0x00,0x00,0x00,0x00,0x03,0x40,0x3d,0xf7};
        hs.append(wsd,sizeof wsd);
        auto dat=temp;
        for(size_t i=0;i+4<dat.getSize();++i) if(uint8_t(dat[i])==0xf0 && uint8_t(dat[i+4])==0x12) dat[i+4]=char(0x42);
        hs.append(dat.getData(),dat.getSize());
        const uint8_t eod[]={0xf0,0x41,0x00,0x14,0x45,0xf7};
        hs.append(eod,sizeof eod);
        check(p->importSysExData(hs.getData(),hs.getSize())==2 && temp==p->exportD50TempAsSysEx(),"handshake capture (WSD, DAT, EOD) imports like DT1");
    }
    auto corrupt=temp;
    corrupt[8]^=1;
    check(p->importSysExData(corrupt.getData(),corrupt.getSize())==0 && temp==p->exportD50TempAsSysEx(),"checksum rejection, state intact");
    // The two factory banks are personal inputs as well: without them the library is empty and
    // only the five development patches remain.
    const bool privateBanks=PrivateLibrary::get().valid;
    if(privateBanks) {
        check(p->getNumPrograms()==133 && p->getProgramName(5).contains("Fantasia") && p->getProgramName(69).containsIgnoreCase("Anapad"), "two private banks plus five development patches");
        p->setCurrentProgram(5);
        check(p->getD50PatchName().contains("Fantasia"),"embedded bank A recall");
    } else {
        std::puts("SKIP  embedded bank checks: this build embeds no banks (supply private/BankA.syx and BankB.syx)");
        check(p->getNumPrograms()==5,"five development patches without the private banks");
    }
    p->prepareToPlay(48000,128);
    AudioBuffer<float> tmp(2,128); MidiBuffer pc; pc.addEvent(MidiMessage::programChange(1,64),18);
    p->processBlock(tmp,pc); p->syncParametersFromD50Temp();
    if(privateBanks)
        check(p->getD50PatchName().containsIgnoreCase("Anapad"), "MIDI program change into embedded bank B");
    else {
        bool finite=true;
        for(int ch=0;ch<tmp.getNumChannels();++ch)
            for(int i=0;i<tmp.getNumSamples();++i) finite=finite && std::isfinite(tmp.getSample(ch,i));
        check(finite && p->getD50PatchName().isNotEmpty(),"MIDI program change past the library keeps a valid patch");
    }
    {
        // Every host parameter, as the GUI's knobs, sliders and buttons drive them: the patch knobs
        // must land in their byte of the temporary area (the engine side of every byte is covered
        // by d50_dsp_tests --audit), and the mixer, performance and MIDI settings must change what
        // a held note sounds like.
        auto r=std::make_unique<La50Processor>();
        r->setCurrentProgram(0);
        auto setPlain=[&](const String& id,float v) {
            auto* prm=r->apvts.getParameter(id);
            prm->setValueNotifyingHost(prm->convertTo0to1(v));
        };
        int wrong=0;
        for(auto& b:params::d50Bindings()) {
            const int max=d50::maxValueForTempOffset(b.tempOffset);
            const int was=r->getD50Byte(b.tempOffset);
            const int v=(was+max/2+1)%(max+1);
            setPlain(b.id,float(v));
            r->prepareToPlay(48000,64);
            AudioBuffer<float> blk(2,64); MidiBuffer none;
            r->processBlock(blk,none);
            if(r->getD50Byte(b.tempOffset)!=v) { ++wrong; std::printf("      %s did not reach byte %d\n",b.id.toRawUTF8(),b.tempOffset); }
            setPlain(b.id,float(was));
            r->processBlock(blk,none);
        }
        check(wrong==0,String(int(params::d50Bindings().size()))+" patch knobs write their own byte of the temporary area");
        setPlain("d50_uc_lever",80.f);   // P-Mod lever depth, so the wheel has something to move
        auto hear=[&] {
            r->prepareToPlay(48000,256);
            AudioBuffer<float> b(2,9600); MidiBuffer m;
            m.addEvent(MidiMessage::noteOn(1,60,uint8_t(100)),0);
            r->processBlock(b,m);
            AudioBuffer<float> off(2,256); MidiBuffer m2; m2.addEvent(MidiMessage::allNotesOff(1),0);
            r->processBlock(off,m2);
            return b;
        };
        auto same=[](const AudioBuffer<float>& a,const AudioBuffer<float>& b) {
            return std::memcmp(a.getReadPointer(0),b.getReadPointer(0),size_t(a.getNumSamples())*sizeof(float))==0 &&
                   std::memcmp(a.getReadPointer(1),b.getReadPointer(1),size_t(a.getNumSamples())*sizeof(float))==0;
        };
        const auto base=hear();
        check(base.getMagnitude(0,9600)>.0001f && same(base,hear()),"reference note for the mixer and performance controls");
        struct Move { const char* id; float to; };
        const Move moves[]={ {"masterVolume",-12.f},{"d50Level",-12.f},{"d50Pan",40.f},{"d50Transpose",7.f},
                             {"d50KeyLow",61.f},{"d50KeyHigh",59.f},{"performanceMod",127.f},{"performanceBend",16383.f} };
        int dead=0;
        for(auto& mv:moves) {
            auto* prm=r->apvts.getParameter(mv.id);
            const float was=prm->convertFrom0to1(prm->getValue());
            setPlain(mv.id,mv.to);
            if(same(base,hear())) { ++dead; std::printf("      %s does not change the sound\n",mv.id); }
            setPlain(mv.id,was);
        }
        // The two controllers are latched in the engine until the host sends them again.
        setPlain("performanceMod",0.f); setPlain("performanceBend",8192.f);
        check(dead==0 && same(base,hear()),"level, pan, transpose, key zone, master volume, wheel and bend each change the sound");
        // SysEx receive switch and device number: a DT1 for Total Volume only lands when both allow it.
        auto sendVolume=[&](int deviceChannel,uint8_t value) {
            uint8_t msg[32];
            const auto len=d50::buildDT1(uint8_t(deviceChannel-1),d50::kPatchFactors+uint32_t(d50::patch::TotalVolume),&value,1,msg);
            AudioBuffer<float> b(2,64); MidiBuffer m; m.addEvent(msg,int(len),0);
            r->processBlock(b,m);
            return r->getD50Byte(384+d50::patch::TotalVolume)==value;
        };
        setPlain("sysexChannel",1.f); setPlain("sysexRx",1.f);
        const bool rxOn=sendVolume(1,55);
        const bool wrongDevice=sendVolume(2,44);
        setPlain("sysexRx",0.f);
        const bool rxOff=sendVolume(1,33);
        setPlain("sysexRx",1.f);
        check(rxOn && !wrongDevice && !rxOff,"SysEx receive switch and device number gate incoming DT1");
    }
    if(argc<4) return;
    auto q=std::make_unique<La50Processor>();
    MemoryBlock syx,mid;
    check(File(argv[2]).loadFileAsData(syx) && File(argv[3]).loadFileAsData(mid),"read both private test fixtures");
    const auto n=p->importSysExData(syx.getData(),syx.getSize());
    const auto m=q->importSysExData(mid.getData(),mid.getSize());
    std::printf("DT1 counts %d / %d\n",n,m);
    check(n==136 && m==136,"raw and MIDI-wrapped bank including user effect data");
    const auto bank=p->exportCompleteBanksAsSysEx();
    check(bank.getSize()>30000 && bank==q->exportCompleteBanksAsSysEx(),"identical exported banks from SYX and MID");
    int mismatches=0;
    for(size_t i=0;i+266<=syx.getSize() && i/266<112;i+=266)
        for(int k=0;k<256;++k) {
            const int at=int(i/266)*256+k;
            if(p->getUserBankByte(at/448,at%448)!=syx[i+8+size_t(k)]) ++mismatches;
        }
    std::printf("Changed patch bytes %d / 28672\n",mismatches);
    check(mismatches==0,"preserve raw factory patch data");
    check(p->getD50PatchName().containsIgnoreCase("Fantasia"),"first complete bank slot recalled");
    int complete=0,sounding=0,finite=0,synthSlots=0;
    float maximum=0;
    for(int s=0;s<64;++s) {
        if(!p->isImportedBankSlotComplete(s)||!p->loadImportedBankSlot(s)) continue;
        ++complete;
        // Without the PCM ROM only synth partials sound: a slot is expected to be audible when a
        // tone it plays has one (structures 1..5; 6 and 7 are PCM + PCM).
        const bool hasSynth=p->getD50Byte(128+10)<5 || (p->getD50Byte(384+18)%4!=0 && p->getD50Byte(320+10)<5);
        p->prepareToPlay(48000,256);
        AudioBuffer<float> b(2,48000); MidiBuffer midi;
        midi.addEvent(MidiMessage::noteOn(1,60,uint8_t(100)),0);
        midi.addEvent(MidiMessage::noteOff(1,60),36000);
        p->processBlock(b,midi);
        const float peak=b.getMagnitude(0,48000);
        bool sane=true;
        for(int i=0;i<48000;++i) sane=sane&&std::isfinite(b.getSample(0,i))&&std::isfinite(b.getSample(1,i));
        finite+=sane;
        synthSlots+=hasSynth;
        sounding+=hasSynth && peak>1.e-6f;
        maximum=std::max(peak,maximum);
        if(hasSynth && peak<=1.e-6f) std::printf("Silent slot %d\n",s+1);
    }
    std::printf("Complete %d, finite %d, with synth partials %d, audible %d, max peak %.5f\n",complete,finite,synthSlots,sounding,maximum);
    check(complete==64 && finite==64 && sounding==synthSlots,"64 slot renders without the PCM ROM, every synth partial audible");
    MemoryBlock state;
    p->getStateInformation(state);
    auto restored=std::make_unique<La50Processor>();
    restored->setStateInformation(state.getData(),int(state.getSize()));
    check(restored->exportCompleteBanksAsSysEx()==bank && restored->exportD50TempAsSysEx()==p->exportD50TempAsSysEx(),"bank, effects and current sound restored");
    if (argc >= 5) {
        MemoryBlock other;
        check(File(argv[4]).loadFileAsData(other) && q->importSysExData(other.getData(),other.getSize())==136,"second bank accepted");
        check(q->getD50PatchName().containsIgnoreCase("Anapad") && bank!=q->exportCompleteBanksAsSysEx(),"bank B has distinct presets");
        int match=0,audible=0;
        lemus::test::RomFolder emptyFolder;
        LemusProcessor personal;
        auto* actual=dynamic_cast<La50Processor*>(personal.machineProcessor());
        if (!actual) { check(false,"private machine instance"); return; }
        // The PCM checks need the personal build, which embeds the user's own ROM (machine.cmake,
        // D50PCM.bin). A build without it has nothing to check them against.
        const bool romBuild=actual->hasPcmRom();
        if(!romBuild) std::puts("SKIP  PCM ROM checks: this build embeds no PCM ROM (supply private/D50PCM.bin)");
        if(romBuild) {
            auto roms=lemus::romfolder::load(emptyFolder.dir,personal.machine()->roms,nullptr);
            auto decoded=la50pcm::load(roms.find(la50pcm::image));
            check(decoded && decoded->valid(),"the whole PCM address space decoded");
        }
        bool changed=false;
        float high=0;
        for(int slot=0;slot<128;++slot) {
            auto& ref=slot<64?*p:*q;
            if(!ref.loadImportedBankSlot(slot%64)) continue;
            actual->setCurrentProgram(5+slot);
            if(actual->exportD50TempAsSysEx()==ref.exportD50TempAsSysEx()) ++match;
            actual->prepareToPlay(48000,256);
            AudioBuffer<float> audio(2,48000); MidiBuffer notes;
            notes.addEvent(MidiMessage::noteOn(1,60,uint8_t(100)),0);
            notes.addEvent(MidiMessage::noteOff(1,60),36000);
            actual->processBlock(audio,notes);
            if(slot==0) {
                La50Processor fallback;
                fallback.setCurrentProgram(5); fallback.prepareToPlay(48000,256);
                AudioBuffer<float> comparison(2,48000); MidiBuffer otherNotes;
                otherNotes.addEvent(MidiMessage::noteOn(1,60,uint8_t(100)),0);
                otherNotes.addEvent(MidiMessage::noteOff(1,60),36000);
                fallback.processBlock(comparison,otherNotes);
                comparison.addFrom(0,0,audio,0,0,48000,-1.f);
                const float rms=comparison.getRMSLevel(0,0,48000);
                std::printf("Fantasia ROM vs no ROM left difference RMS %.6f\n",rms);
                changed=rms>.00001f;
            }
            bool ok=true;
            for(int i=0;i<48000;++i) ok=ok && std::isfinite(audio.getSample(0,i)) && std::isfinite(audio.getSample(1,i));
            const auto level=audio.getMagnitude(0,48000);
            high=std::max(high,level);
            audible+=ok && level>1.e-6f;
        }
        std::printf("Embedded matches %d /128, finite audible %d /128, maximum peak %.6f\n",match,audible,high);
        check(match==128,"128 integrated bank recalls");
        if(romBuild) {
            check(changed,"Fantasia uses the real PCM signal path");
            check(audible==128 && high<1,"128 one-second renders, all audible, none past full scale");
        }
    }
    if(argc>=6) {
        lemus::test::RomFolder noRoms;
        LemusProcessor a;
        auto* live=dynamic_cast<La50Processor*>(a.machineProcessor());
        check(live && live->getD50PatchName().contains("Fantasia"),"new machine opens Fantasia");
        check(live && live->importSysExData(syx.getData(),syx.getSize())==136 && a.saveStateTo(File(argv[5])).isEmpty(),"write optional personal state");
        LemusProcessor readBack;
        auto result=readBack.loadStateFrom(File(argv[5]));
        auto* loaded=dynamic_cast<La50Processor*>(readBack.machineProcessor());
        check(result.isEmpty() && loaded && loaded->bankSlot()==0 && loaded->getD50PatchName().contains("Fantasia") && loaded->exportCompleteBanksAsSysEx()==bank,"personal file reopens with all 64 patches and Fantasia");
    }
    syx[syx.getSize()-2]^=1;
    check(p->importSysExData(syx.getData(),syx.getSize())==0 && p->exportCompleteBanksAsSysEx()==bank,"late corruption rejects whole bank");
}


