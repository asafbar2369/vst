#include <juce_audio_utils/juce_audio_utils.h>
#include "Bank.h"
#include "JackBoard.h"
#include <iostream>
#include <stdexcept>
using namespace juce;
static void require(bool ok, const char* msg) {
    if (!ok) throw std::runtime_error(msg);
    std::cout << "PASS " << msg << std::endl;
}
int main(int argc, char** argv) {
    ScopedJuceInitialiser_GUI init;
    try {
        if (argc < 2) return 2;
        VST3PluginFormat format;
        OwnedArray<PluginDescription> found;
        format.findAllTypesForFile(found, argv[1]);
        require(found.size() == 1 && found[0]->isInstrument, "VST3 instrument discovery");
        String error;
        auto synth = format.createInstanceFromDescription(*found[0],48000,256,error);
        require(synth != nullptr, "instantiate the built binary");
        synth->prepareToPlay(48000,256);
        AudioBuffer<float> audio(2,256);
        MidiBuffer events;
        // JD800_CHECK_BANK: a SysEx bank written into every instance's project state
        // before it renders, for regression renders of a fixed bank (Docs/Original.syx
        // in CI). No audio is processed, so free-running phases stay where they were.
        jd::Bank checkBank{};bool haveCheckBank=false;
        if(auto path=SystemStats::getEnvironmentVariable("JD800_CHECK_BANK",{});path.isNotEmpty()){
            MemoryBlock data;int first=0;
            require(File(path).loadFileAsData(data) && jd::readDump(data,checkBank,0,first,error),"read JD800_CHECK_BANK");
            haveCheckBank=true;
        }
        auto useBank=[&](AudioProcessor& p){
            if(!haveCheckBank)return;
            MemoryBlock state;p.getStateInformation(state);
            auto xml=AudioProcessor::getXmlFromBinary(state.getData(),(int)state.getSize());
            auto* child=xml?xml->getChildByName("IComponent"):nullptr;
            MemoryBlock component;
            if(!child || !component.fromBase64Encoding(child->getAllSubText()) || component.getSize()<8+sizeof checkBank
               || ByteOrder::littleEndianInt(component.getData())!=0x4a443831)
                throw std::runtime_error("JD800_CHECK_BANK: unexpected component state");
            // Header, slot, bank, PCM size, PCM and map, tuning, comparison bank.
            const auto* bytes=static_cast<const uint8*>(component.getData());
            size_t at=8+sizeof checkBank;
            const auto romSize=size_t(ByteOrder::littleEndianInt(bytes+at));at+=4;
            if(romSize){at+=romSize;while(at<component.getSize() && bytes[at])++at;++at;}
            at+=4;
            if(at+sizeof checkBank>component.getSize())throw std::runtime_error("JD800_CHECK_BANK: short component state");
            component.copyFrom(checkBank.data(),8,sizeof checkBank);
            component.copyFrom(checkBank.data(),at,sizeof checkBank);
            child->deleteAllTextElements();child->addTextElement(component.toBase64Encoding());
            MemoryBlock next;AudioProcessor::copyXmlToBinary(*xml,next);
            p.setStateInformation(next.getData(),(int)next.getSize());
        };
        useBank(*synth);
        auto render = [&] {
            audio.clear(); synth->processBlock(audio,events); events.clear();
            auto peak=audio.getMagnitude(0,256);
            if (!std::isfinite(peak) || peak>2) throw std::runtime_error("invalid output");
            return peak;
        };
        if(argc==4 && String(argv[2])=="check-splits"){
            File bankFile=File(argv[1]).getChildFile("Contents/Resources/Internal.syx");
            MemoryBlock data; jd::Bank reference{}; int first=-1;
            require(bankFile.loadFileAsData(data)&&jd::readDump(data,reference,0,first,error),"read private bank");
            for(int i=0;i<64;++i){
                auto files=File(argv[3]).findChildFiles(File::findFiles,false,"A-"+String(i/8+1)+String(i%8+1)+"*.syx");
                data.reset();jd::Bank target{}; int slot=(i+11)%64;
                if(files.size()!=1)throw std::runtime_error("Expected one matching SYX for index "+std::to_string(i));
                if(!files[0].loadFileAsData(data)||!jd::readDump(data,target,slot,first,error))
                    throw std::runtime_error("Read failed: "+error.toStdString());
                require(first==slot&&target[slot]==reference[i],"temporary patch identical at relocated slot");
            }
            return 0;
        }
        if(argc>=3 && String(argv[2])=="analog"){
            // 0.5.8: JD-800 jack board model (JackBoard.h). Off by default; latency and state follow the switch.
            {
                using jd::JackBoard;
                auto rel=[](JackBoard::Path p,double hz){return 20*std::log10(std::abs(JackBoard::analog(p,hz))/std::abs(JackBoard::analog(p,1000.)));};
                // ngspice, Tools/spice/mix.cir and direct.cir (finite-gain 10 MHz op-amps): 20 Hz +5.284 dB,
                // 20 kHz +0.665 dB (Mix); 20 kHz +3.277 dB (Direct), all re 1 kHz into 10 kohm.
                require(std::abs(rel(JackBoard::mixOut,20)-5.284)<.03 && std::abs(rel(JackBoard::mixOut,20000)-.665)<.03
                        && std::abs(rel(JackBoard::directOut,20000)-3.277)<.03,"jack board equations agree with SPICE");
                // Tools/spice/phones.cir, IC3a output to JK1: 32 ohm 20 Hz -15.629 dB, 20 kHz -6.730 dB;
                // 600 ohm 20 Hz -3.594 dB, 20 kHz -6.791 dB, re 1 kHz.
                auto stage=[](double hz,double load){JackBoard::Parts q;const std::complex<double> s(0,2*JackBoard::pi*hz);
                    return JackBoard::phonesAmps(s,q)*JackBoard::phonesNet(s,q,load)*(1.+s*q.R29*q.C13)*q.R31/q.R29;};
                auto prel=[&](double hz,double load){return 20*std::log10(std::abs(stage(hz,load))/std::abs(stage(1000,load)));};
                require(std::abs(prel(20,32)+15.629)<.03 && std::abs(prel(20000,32)+6.730)<.03
                        && std::abs(prel(20,600)+3.594)<.03 && std::abs(prel(20000,600)+6.791)<.03,"jack board phones path agrees with SPICE");
                for(double rate:{44100.,48000.,96000.})for(int k=0;k<4;++k){
                    const auto path=k<2?JackBoard::Path(k):JackBoard::phones;const double load=k==2?32.:k==3?600.:10e3;
                    jd::JackBoardFilter f;f.prepare(rate,path,jd::JackBoardFilter::defaultWindow,load);double worst=0,phase=0;
                    for(double hz=5;hz<=20000;hz*=1.01){
                        auto t=JackBoard::response(path,hz,jd::JackBoardFilter::defaultWindow,{},load),h=f.response(hz);
                        worst=std::max(worst,std::abs(20*std::log10(std::abs(h)/std::abs(t))));phase=std::max(phase,std::abs(std::arg(h/t)));}
                    require(worst<.05 && phase<.3*JackBoard::pi/180,"jack board filter within 0.05 dB and 0.3 degrees, 5 Hz-20 kHz");
                }
            }
            auto findAnalog=[](AudioPluginInstance& p)->AudioProcessorParameter*{
                for(auto* q:p.getParameters())if(q->getName(64)=="Analog output")return q;
                return nullptr;};
            auto* analog=findAnalog(*synth);
            require(analog!=nullptr && analog->getValue()==0.f,"Analog output parameter present and off by default");
            render();
            require(synth->getLatencySamples()==0,"no latency while the analog stage is off");
            analog->setValueNotifyingHost(1.f);render();
            const int expected=12;
            require(synth->getLatencySamples()==expected,"analog stage latency reported to the host");
            MemoryBlock on;synth->getStateInformation(on);
            auto second=format.createInstanceFromDescription(*found[0],48000,256,error);
            require(second!=nullptr,"second instance for state recall");second->prepareToPlay(48000,256);
            second->setStateInformation(on.getData(),(int)on.getSize());
            require(findAnalog(*second)->getValue()>.5f,"analog switch restored from project state");
            // A 0.5.3 project ends before the analog block. Remove it from the component data.
            auto xml=AudioProcessor::getXmlFromBinary(on.getData(),(int)on.getSize());
            auto* child=xml?xml->getChildByName("IComponent"):nullptr;
            MemoryBlock component;
            require(child && component.fromBase64Encoding(child->getAllSubText()),"read VST3 component state");
            const uint8 block[]={0x31,0x41,0x4e,0x41,1,0,0,0};
            auto* first=static_cast<const uint8*>(component.getData());
            auto* last=first+component.getSize();
            auto* hit=std::find_end(first,last,block,block+8);
            require(hit!=last,"analog block present in saved state");
            component.removeSection(size_t(hit-first),8);
            child->deleteAllTextElements();child->addTextElement(component.toBase64Encoding());
            MemoryBlock legacy;AudioProcessor::copyXmlToBinary(*xml,legacy);
            second->setStateInformation(legacy.getData(),(int)legacy.getSize());
            require(findAnalog(*second)->getValue()==0.f,"legacy project state recalls with the stage off");
            second->releaseResources();
            // Switch while a chord sustains. The 5 ms fade must not add a step.
            auto toggle=format.createInstanceFromDescription(*found[0],48000,256,error);
            require(toggle!=nullptr,"instance for switching test");toggle->prepareToPlay(48000,256);useBank(*toggle);
            auto* sw=findAnalog(*toggle);float prev[2]{},before=0,during=0;
            for(int block=0;block<400;++block){
                events.clear();audio.clear();
                if(block==0)for(int key:{48,55,60,64})events.addEvent(MidiMessage::noteOn(1,key,(uint8)100),0);
                if(block==300)sw->setValueNotifyingHost(1.f);
                if(block==340)sw->setValueNotifyingHost(0.f);
                toggle->processBlock(audio,events);
                for(int ch=0;ch<2;++ch)for(int j=0;j<256;++j){
                    float x=audio.getSample(ch,j),step=std::abs(x-prev[ch]);prev[ch]=x;
                    if(!std::isfinite(x)||std::abs(x)>=1.f)throw std::runtime_error("invalid output while switching");
                    if(block>=200&&block<300)before=std::max(before,step);
                    if((block>=300&&block<303)||(block>=340&&block<343))during=std::max(during,step);
                }
            }
            std::cout<<"Largest step: sustained "<<before<<", switching "<<during<<std::endl;
            require(during<=before*1.5f+1e-6f,"switching the analog stage adds no step");
            toggle->releaseResources();
            if(argc>=4){
                // The audition phrase of every slot with the stage on.
                File directory(argv[3]);require(directory.createDirectory().wasOk(),"open analog audition directory");
                WavAudioFormat wavFormat;float loudest=0;
                for(int slot=0;slot<64;++slot){
                    auto instrument=format.createInstanceFromDescription(*found[0],48000,256,error);
                    if(!instrument)throw std::runtime_error(error.toStdString());
                    instrument->prepareToPlay(48000,256);useBank(*instrument);instrument->setCurrentProgram(slot);
                    findAnalog(*instrument)->setValueNotifyingHost(1.f);
                    auto fs=directory.getChildFile(String(slot/8+1)+String(slot%8+1)+".wav").createOutputStream();
                    if(!fs || !fs->setPosition(0) || fs->truncate().failed())throw std::runtime_error("Cannot open WAV");
                    std::unique_ptr<OutputStream> stream=std::move(fs);
                    auto writer=wavFormat.createWriterFor(stream,AudioFormatWriterOptions{}.withSampleRate(48000).withNumChannels(2).withBitsPerSample(24));
                    if(!writer)throw std::runtime_error("Cannot initialise WAV");
                    for(int block=0;block<1600;++block){
                        events.clear();audio.clear();
                        if(block==0 || block==180 || block==390)events.addEvent(MidiMessage::noteOn(1,block==0?48:block==180?60:69,(uint8)(block==0?64:block==180?96:112)),0);
                        if(block==124 || block==325 || block==570)events.addEvent(MidiMessage::noteOff(1,block==124?48:block==325?60:69),0);
                        if(block==660 || block==1230)for(int key:{48,55,60,64})events.addEvent(block==660?MidiMessage::noteOn(1,key,(uint8)88):MidiMessage::noteOff(1,key),0);
                        instrument->processBlock(audio,events);
                        loudest=std::max(loudest,audio.getMagnitude(0,256));
                        for(int ch=0;ch<2;++ch)for(int j=0;j<256;++j){
                            float x=audio.getSample(ch,j);
                            if(!std::isfinite(x)||std::abs(x)>=1.f)throw std::runtime_error("Full-scale or non-finite analog audition in "+std::to_string(slot));
                        }
                        if(!writer->writeFromAudioSampleBuffer(audio,0,256))throw std::runtime_error("WAV write failed");
                    }
                    instrument->releaseResources();
                }
                std::cout<<"Analog auditions peak "<<loudest<<std::endl;
                require(true,"64 analog-stage auditions with no full-scale samples");
            }
            synth->releaseResources();
            return 0;
        }
        bool original=argc>2 && String(argv[2])=="original";
        require(render()==0, "silence before note");
        events.addEvent(MidiMessage::noteOn(1,60,(uint8)100),100);
        auto peak=render();
        require(audio.getMagnitude(0,100)==0,"sample-offset MIDI preserves preceding silence");
        if(original)for(int i=0;i<85;++i)peak=std::max(peak,render());
        require(peak>0.0001f,"audible stereo output");
        events.addEvent(MidiMessage::controllerEvent(1,64,127),0);
        events.addEvent(MidiMessage::noteOff(1,60),1);
        for(int i=0;i<150;i++) peak=render();
        require(peak>0.0001f, "pedal sustains released note");
        events.addEvent(MidiMessage::controllerEvent(1,64,0),0);
        int blocks=0;while(blocks<11250 && peak>=0.00001f){peak=render();++blocks;}
        std::cout<<"Factory release plus effects tail: "<<blocks*256./48000<<" seconds to -100 dB, peak "<<peak<<std::endl;
        require(peak<0.00001f, "pedal release returns to silence");
        auto& params=synth->getParameters();
        require(params.size()>40, "automation parameters exposed");
        params[0]->setValueNotifyingHost(0.31f);
        MemoryBlock state; synth->getStateInformation(state);
                if(argc>2 && !original){
            static const String tag="INTERNAL-JD800-v1";
            auto xml=AudioProcessor::getXmlFromBinary(state.getData(),(int)state.getSize());
            auto* child=xml?xml->getChildByName("IComponent"):nullptr;
            MemoryBlock component;
            require(child && component.fromBase64Encoding(child->getAllSubText()),"read VST3 host component state");
            auto first=static_cast<const char*>(component.getData());
            auto last=first+component.getSize();
            require(component.getSize()>3*1024*1024 && std::search(first,last,tag.toRawUTF8(),tag.toRawUTF8()+tag.getNumBytesAsUTF8())!=last,
                    "packaged VST3 automatically loads the three physical ROM images");
        }
        float saved=params[0]->getValue();
        params[0]->setValueNotifyingHost(0.8f);
        synth->setStateInformation(state.getData(),(int)state.getSize());
        require(std::abs(params[0]->getValue()-saved)<0.02f,"host automation state restored");
        if((argc==4 || argc==5) && String(argv[3])=="holds"){
            std::cout<<"slot,key,velocity,block,peak,rms,dc,delta"<<std::endl;
            for(int slot=0;slot<64;slot++){
                auto test=format.createInstanceFromDescription(*found[0],48000,256,error);
                if(!test)throw std::runtime_error("hold test instance failed");
                test->prepareToPlay(48000,256);useBank(*test);test->setCurrentProgram(slot);
                if(test->getCurrentProgram()!=slot)throw std::runtime_error("hold program failed");
                const int id=10*(slot/8+1)+slot%8+1;
                WavAudioFormat fmt;
                std::unique_ptr<AudioFormatWriter> writer;
                if(argc==5 && (id==11||id==13||id==15||id==37||id==38||id==51||id==61)){
                    File dir(argv[4]);
                    if(!dir.createDirectory().wasOk())throw std::runtime_error("Hold directory");
                    auto fs=dir.getChildFile(String(id)+".wav").createOutputStream();
                    if(!fs || !fs->setPosition(0)||fs->truncate().failed())throw std::runtime_error("Hold output");
                    std::unique_ptr<OutputStream> stream=std::move(fs);
                    writer=fmt.createWriterFor(stream,AudioFormatWriterOptions{}.withSampleRate(48000).withNumChannels(2).withBitsPerSample(24));
                    if(!writer)throw std::runtime_error("Hold writer");
                }
                float prev[2]={};
                for(int block=0;block<4500;++block){
                    events.clear();audio.clear();
                    if(!block)events.addEvent(MidiMessage::noteOn(1,60,(uint8)100),0);
                    if(block==3000)events.addEvent(MidiMessage::noteOff(1,60),0);
                    test->processBlock(audio,events);
                    if(writer&&!writer->writeFromAudioSampleBuffer(audio,0,256))throw std::runtime_error("Hold write");
                    double power=0,dc=0;float jump=0,top=0;
                    for(int ch=0;ch<2;ch++)for(int frame=0;frame<256;frame++){
                        float x=audio.getSample(ch,frame);
                        if(!std::isfinite(x)||std::abs(x)>=1)throw std::runtime_error("Invalid held note");
                        jump=std::max(jump,std::abs(x-prev[ch]));prev[ch]=x;
                        top=std::max(top,std::abs(x));power+=x*x;dc+=x;
                    }
                    std::cout<<(10*(slot/8+1)+slot%8+1)<<",60,100,"<<block<<","<<top<<","<<std::sqrt(power/512)<<","<<dc/512<<","<<jump<<"\n";
                }
                test->releaseResources();
            }
            return 0;
        }
        if(argc==4 && String(argv[3])=="soak"){
            // Real host callback API, offline clock, changing programs and controllers.
            int full=0;double ss=0,dc=0;float maxPeak=0;
            for(int i=0;i<225000;++i){
                if(i%3000==0)synth->setCurrentProgram((i/3000)%64);
                if(i%40==0){
                    int j=i/40,ch=j%16+1;
                    if(j>=16)events.addEvent(MidiMessage::noteOff(ch,36+(j-16)%48),0);
                    events.addEvent(MidiMessage::noteOn(ch,36+j%48,uint8(32+j%80)),35);
                    events.addEvent(MidiMessage::controllerEvent(ch,1,j%65),90);
                    events.addEvent(MidiMessage::channelPressureChange(ch,j%90),156);
                }
                render();
                for(int c=0;c<2;++c)for(int k=0;k<256;++k){
                    double x=audio.getSample(c,k);
                    if(!std::isfinite(x))throw std::runtime_error("invalid stress output");
                    maxPeak=std::max(maxPeak,float(std::abs(x)));ss+=x*x;dc+=x;full+=std::abs(x)>=1.;
                }
            }
            std::cout<<"1200s, 48000 Hz, 256 frames: peak "<<maxPeak<<" RMS "<<std::sqrt(ss/115200000.)<<" DC "<<dc/115200000.<<" full-scale "<<full<<std::endl;
            require(ss>1 && full==0,"extended offline VST3 run");
            synth->releaseResources();return 0;
        }
                if(argc>3){
            // Fresh instance at factory settings. Render the host's stereo output, including tails.
            auto demo=format.createInstanceFromDescription(*found[0],48000,256,error);
            require(demo!=nullptr,"second independent VST3 instance");
            demo->prepareToPlay(48000,256);useBank(*demo);
            if(argc>4){int requested=String(argv[4]).getIntValue();demo->setCurrentProgram(requested);
                require(demo->getCurrentProgram()==requested,"requested demonstration patch selected");}
            File dest=File::getCurrentWorkingDirectory().getChildFile(argv[3]);
            std::unique_ptr<OutputStream> stream=dest.createOutputStream();
            if(!stream)throw std::runtime_error("Cannot create WAV");
            auto* fileStream=dynamic_cast<FileOutputStream*>(stream.get());fileStream->setPosition(0);fileStream->truncate();
            WavAudioFormat fmt;
            auto options=AudioFormatWriterOptions{}.withSampleRate(48000).withNumChannels(2).withBitsPerSample(24);
            auto wav=fmt.createWriterFor(stream,options);
            if(!wav)throw std::runtime_error("Cannot create WAV writer");
            int notes[]={50,57,60,64,69,67,64,62};
            for(int block=0;block<1500;++block){
                events.clear();audio.clear();
                if(block<480 && block%60==0)events.addEvent(MidiMessage::noteOn(1,notes[block/60],(uint8)100),0);
                if(block>=180 && block<660 && block%60==0)events.addEvent(MidiMessage::noteOff(1,notes[(block-180)/60]),0);
                demo->processBlock(audio,events);
                if(!wav->writeFromAudioSampleBuffer(audio,0,256))throw std::runtime_error("WAV write failed");
            }
            demo->releaseResources();wav.reset();
        }
        if(argc>5){
            File directory(argv[5]);require(directory.createDirectory().wasOk(),"open audition directory");
            WavAudioFormat wavFormat;
            // Identical phrase for every slot. Isolated notes precede the held chord.
            for(int slot=0;slot<64;++slot){
                auto instrument=format.createInstanceFromDescription(*found[0],48000,256,error);
                if(!instrument)throw std::runtime_error(error.toStdString());
                instrument->prepareToPlay(48000,256);useBank(*instrument);instrument->setCurrentProgram(slot);
                if(instrument->getCurrentProgram()!=slot)throw std::runtime_error("Program selection failed");
                File file=directory.getChildFile(String(slot/8+1)+String(slot%8+1)+".wav");
                auto fs=file.createOutputStream();
                if(!fs || !fs->setPosition(0) || fs->truncate().failed())throw std::runtime_error("Cannot open WAV");
                std::unique_ptr<OutputStream> stream=std::move(fs);
                auto writer=wavFormat.createWriterFor(stream,AudioFormatWriterOptions{}.withSampleRate(48000).withNumChannels(2).withBitsPerSample(24));
                if(!writer)throw std::runtime_error("Cannot initialise WAV");
                float largest=0;
                for(int block=0;block<1600;++block){
                    events.clear();audio.clear();
                    if(block==0 || block==180 || block==390)events.addEvent(MidiMessage::noteOn(1,block==0?48:block==180?60:69,(uint8)(block==0?64:block==180?96:112)),0);
                    if(block==124 || block==325 || block==570)events.addEvent(MidiMessage::noteOff(1,block==124?48:block==325?60:69),0);
                    if(block==660 || block==1230)for(int key:{48,55,60,64})events.addEvent(block==660?MidiMessage::noteOn(1,key,(uint8)88):MidiMessage::noteOff(1,key),0);
                    instrument->processBlock(audio,events);
                    largest=std::max(largest,audio.getMagnitude(0,256));
                    for(int ch=0;ch<2;++ch)for(int j=0;j<256;++j){
                        float x=audio.getSample(ch,j);
                        if(!std::isfinite(x)||std::abs(x)>=1.f)throw std::runtime_error("Full-scale or non-finite audition in "+std::to_string(slot));
                    }
                    if(!writer->writeFromAudioSampleBuffer(audio,0,256))throw std::runtime_error("WAV write failed");
                }
                if(largest<1e-6f)throw std::runtime_error("Silent factory audition");
                instrument->releaseResources();
            }
            require(true,"64 stereo WAVs from the packaged VST3 with no full-scale samples");
        }
        // Drive the released VST3 through the same MIDI mapping as a DAW.
        jd::Bank initBank{};initBank[0]=jd::initial();
        if(original)for(int i=0;i<4;++i){auto b=initBank[0].data()+96+72*i;b[14]=1;b[15]=1;b[16]=0;}
        auto initDump=jd::dump(initBank,0,1,true);
        auto bytes=static_cast<const uint8*>(initDump.getData());
        for(int offset=0;offset<int(initDump.getSize());offset+=138)
            events.addEvent(MidiMessage(bytes+offset,138),0);
        render();
        events.addEvent(MidiMessage::noteOn(3,69,(uint8)100),0);
        auto measure=[&](double* variation=nullptr){
            double first=0,last=0,minHz=1e5,maxHz=0;float prev=0;int crossings=0;
            for(int block=0;block<130;++block){
                render();
                for(int j=0;j<256;++j){
                    float x=audio.getSample(0,j);
                    if(block>20 && prev<0 && x>=0){
                        double when=block*256+j-x/(x-prev);
                        if(!crossings)first=when;
                        else {auto hz=48000./(when-last);minHz=std::min(minHz,hz);maxHz=std::max(maxHz,hz);}
                        last=when;++crossings;
                    }
                    prev=x;
                }
            }
            if(variation)*variation=maxHz-minHz;
            return crossings>2?(crossings-1)*48000./(last-first):0.;
        };
        auto centre=measure();events.addEvent(MidiMessage::pitchWheel(3,16383),0);auto up=measure();
        events.addEvent(MidiMessage::pitchWheel(3,0),0);auto downHz=measure();
        events.addEvent(MidiMessage::pitchWheel(3,8192),0);auto centred=measure();
        events.addEvent(MidiMessage::controllerEvent(3,1,127),0);double vibrato=0;measure(&vibrato);
        events.addEvent(MidiMessage::controllerEvent(3,1,0),0);double resetSpread=0;measure(&resetSpread);
        std::cout<<"INIT MIDI Hz: "<<centre<<" -> "<<up<<" -> "<<downHz<<" -> "<<centred<<"; CC1 span "<<vibrato<<" -> "<<resetSpread<<std::endl;
        require(std::abs(centre-440)<.15 && std::abs(centred-440)<.15 && std::abs(up-493.883)<.25 && std::abs(downHz-391.995)<.25,"VST3 channel 3 pitch bend up/down/centre");
        require(vibrato>5 && resetSpread<1,"VST3 channel 3 mod wheel and reset");
        synth->releaseResources();
        std::cout << "Verified on Windows x64 at 48000 Hz" << std::endl;
        return 0;
    } catch(const std::exception& e) { std::cerr << e.what() << std::endl; return 1; }
}





