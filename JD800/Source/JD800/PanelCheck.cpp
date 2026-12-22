#include "Instrument.h"
#include "PatchBridge.h"
#include "PresetBrowser.h"
#include <iostream>
#include <stdexcept>
using namespace juce;
static void check(bool ok,const char* s){if(!ok)throw std::runtime_error(s);std::cout<<"PASS "<<s<<std::endl;}
int main(int argc,char** argv){
    ScopedJuceInitialiser_GUI init;
    try{
        if(argc<8)throw std::runtime_error("Provide two PNG paths, ROM ZIP, bank, raw output, INIT and CSV paths.");
        check(std::abs(jd::Effects::chorusDelayMs(0)-.1)<1e-9 && jd::Effects::chorusDelayMs(75)==26 && jd::Effects::chorusDelayMs(99)==50,"chorus delay follows hardware time steps");
        check(jd::Effects::phaserHz(28)==380 && jd::Effects::phaserHz(99)==15000,"phaser manual reference frequencies");
        check(std::abs(jd::Effects::phaserCoefficient(50,44100)*2048-1976)<.5f && std::abs(jd::Effects::phaserCoefficient(15000,44100)*2048+1645)<.5f && std::abs((1-jd::Effects::dampingPole(0,44100))*2048-141)<.5f && std::abs((1-jd::Effects::dampingPole(15,44100))*2048-1647)<.5f && std::abs(jd::Effects::depthCurve(50)*1843-763)<.5f,"phaser, depth and HF damp coefficients match IC31");
        for(int band=0;band<6;++band){
            jd::Effects fx;fx.prepare(48000);
            jd::Patch p{};p[36]=p[39]=p[41]=15;p[54]=1;
            std::fill_n(p.begin()+68,6,15);p[68+band]=21;
            double input=0,output=0;
            for(int n=0;n<4800;++n){
                float x=.1f*std::sin(jd::tau*(250<<band)*n/48000.),left=x,right=x;
                fx.process(left,right,p);
                if(n>=2400){input+=x*x;output+=left*left;}
            }
            check(std::abs(10*std::log10(output/input)-6)<.05,"Spectrum center frequency gives requested +6 dB");
        }
        Instrument p;p.importFile(File(argv[3]),false); p.importFile(File(argv[4]),false);p.startupBank=p.bank; p.prepareToPlay(48000,256);
        std::unique_ptr<AudioProcessorEditor> ui(p.createEditor());
        auto snap=[&]{return ui->createComponentSnapshot(ui->getLocalBounds());};
        auto red=[](Image img){int n=0;Image::BitmapData bm(img,Image::BitmapData::readOnly);
            for(int y=0;y<img.getHeight();++y)for(int x=0;x<img.getWidth();++x){auto c=bm.getPixelColour(x,y);if(c.getRed()>220&&c.getGreen()<66&&c.getBlue()<66)++n;}return n;};
                check(p.getProgramName(0)=="Millennium"&&p.getProgramName(63)=="Doo Pipes","international factory bank imported at A-11 and A-88");
        auto originalBank=p.bank;
        if(argc>7){
            auto dir=File(argv[7]).getParentDirectory();
            check(jd::compare990(dir.getChildFile("JD990-roundtrip.csv"),p.bank),"JD-990 conversion comparison for all slots");
            for(auto ext:{"bin","svz"}){
                auto f=dir.getChildFile(String("Model-test.")+ext);
                check(p.exportConverted(f),"JDTools model export");
                MemoryBlock payload;f.loadFileAsData(payload);
                jd::Bank back{};String error;int first=0;
                check(jd::importModel(payload,back,0,first,error),"model import with CRC");
                int names=0,waves=0;
                for(int i=0;i<64;++i){
                    names+=!std::memcmp(back[i].data(),p.bank[i].data(),16);
                    for(int t=0;t<4;++t)waves+=back[i][112+72*t]==p.bank[i][112+72*t];
                }
                std::cout<<"Model "<<ext<<" names "<<names<<" waves "<<waves<<std::endl;
                check(names==64&&waves==256,"model recall preserves 64 names and 256 wave IDs");
                auto saved=back;static_cast<uint8_t*>(payload.getData())[payload.getSize()-1]^=1;
                check(!jd::importModel(payload,back,0,first,error)&&saved==back,"corrupt model import is atomic");
            }
            auto instrument=std::make_unique<Instrument>();auto& a=*instrument;
            a.changeTone(0,3);
            check(!std::memcmp(a.bank[0].data()+96,a.bank[0].data()+312,72),"Tone Copy all 72 bytes");
            a.changeTone(-1,3);auto init=a.cleanPatch();
            check(!std::memcmp(init.data()+96,a.bank[0].data()+312,72),"Tone initialize");
            a.toggleFavorite();a.setCurrentProgram(3);a.nextFavorite();check(a.slot==0,"favorite recall");
            {   // The retired independent library stays a fixed test bank: JD800_CHECK_BANK=Docs/Original.syx.
                MemoryBlock data;jd::Bank library{};int first=0;String e;
                const auto path=SystemStats::getEnvironmentVariable("JD800_CHECK_BANK",{});
                check(path.isNotEmpty() && File(path).loadFileAsData(data) && jd::readDump(data,library,0,first,e),"load the test bank from JD800_CHECK_BANK");
                const ScopedLock lock(a.getCallbackLock());a.bank=a.comparisonBank=library;a.slot=0;
            }
            a.rom.reset();int count=0;
            for(int slot=0;slot<64;++slot){
                a.prepareToPlay(48000,256);a.setCurrentProgram(slot);
                AudioBuffer<float> out(2,256);MidiBuffer midi;
                midi.addEvent(MidiMessage::noteOn(1,60,(uint8)104),0);float peak=0;
                for(int j=0;j<220;++j){a.processBlock(out,midi);peak=std::max(peak,out.getMagnitude(0,256));}
                count+=peak>1e-5&&peak<1;
            }
            std::cout<<"Original audible slots "<<count<<std::endl;
            check(count==64,"all independent presets play without a PCM dump");
            check(a.missingPCM(originalBank[0]).isNotEmpty(),"missing PCM detection");
            {
                *a.multi=1;*a.parts[0].out=4;*a.parts[0].program=0;*a.parts[0].pan=0;
                a.prepareToPlay(48000,128);MidiBuffer events;AudioBuffer<float> out(4,128);
                auto test=[&](int channel,int key,int pair){
                    events.addEvent(MidiMessage::noteOn(channel,key,(uint8)110),0);
                    float peaks[4]{};
                    for(int j=0;j<175;++j){
                        a.processBlock(out,events);
                        for(int c=0;c<4;++c)peaks[c]=std::max(peaks[c],out.getMagnitude(c,0,128));
                    }
                    a.panic();
                    return peaks[pair];
                };
                check(test(1,60,2)>1e-5&&test(1,60,0)==0&&test(1,60,3)==0,"Multi stereo Direct and hard left pan");
                check(test(9,60,0)==0,"Multi unassigned channel muted");
                for(int part=0;part<5;++part){
                    *a.parts[part].out=part%4;
                    check(test(part+1,60,0)>1e-5,"Multi melodic part with selected output route");
                }
                *a.parts[1].high=59;check(test(2,60,0)==0,"part key limit");
                events.addEvent(MidiMessage::programChange(2,36),0);a.processBlock(out,events);
                check(a.parts[1].program->get()==36 && a.parts[0].program->get()==0,"part channel Program Change");
                check(test(10,60,0)>1e-5&&test(10,24,0)==0,"Special receives only keys 36-96");
                jd::SpecialMap map;
                check(jd::parseKeys("<JD800Keys><key note='60' program='28' tone='1' group='3' pan='85' oneShot='1'/></JD800Keys>",map)&&map[24].group==3&&map[24].program==28,"Special map parser");
                a.special=map;*a.extended=1;
                for(auto n:{32,63,128,256,512,1024}){
                    out.setSize(4,n);a.prepareToPlay(48000,n);
                    for(int key=36;key<80;++key)events.addEvent(MidiMessage::noteOn(3,key,(uint8)75),0);
                    a.processBlock(out,events);
                    if(!std::isfinite(out.getMagnitude(0,n)))throw std::runtime_error("Multi stress error");
                }
                check(true,"48-voice Multi stress and irregular buffer lengths");
                MemoryBlock state;a.getStateInformation(state);*a.extended=0;*a.multi=0;a.special=jd::defaultKeys();
                a.setStateInformation(state.getData(),int(state.getSize()));
                check(a.multi->get()&&a.extended->get()&&a.special[24].pan==85&&a.parts[1].program->get()==36,"Multi, Special, expansion and program restore");
                *a.extended=0;*a.multi=0;
            }
            auto wav=dir.getChildFile("Roundtrip.wav"); check(a.exportWav(wav),"WAV export");
            if(wav.existsAsFile()){
                a.setCurrentProgram(0);auto result=a.importFile(wav);
                check(a.userSample && a.userSample->zones.front().root==60,"WAV loaded and assigned");
                MemoryBlock state;a.getStateInformation(state);a.userSample.reset();
                a.setStateInformation(state.getData(),int(state.getSize()));
                check(a.userSample && a.favorites[0] && a.bank[0][112]==127,"WAV, assignment and favorite state restored");
            }
        }
        for(int program=0;program<64;++program)p.setCurrentProgram(program);
        p.setCurrentProgram(0);p.capture();
        check(p.bank==originalBank,"all 64 original factory patches survive recall byte for byte");
                Instrument probe;
        if(argc>3){
            auto status=probe.importFile(File(argv[3]),false);
            if(!probe.rom)throw std::runtime_error(status.toStdString());
            check(probe.rom->zones.size()==669,"original chips decode to 669 playable zones");
            for(int wave=0;wave<108;++wave)for(int key=0;key<128;++key)
                if(!probe.rom->find(0,wave,key))throw std::runtime_error("Unmapped key");
            check(true,"every MIDI key resolves for all 108 waveform IDs");
            int sine=0;while(sine<108 && String(waveName[sine])!="Syn Sine")++sine;
            auto* z=probe.rom->find(0,sine,69);
            double hz=z->rate*z->loopRatio/(z->samples.size()-z->loop);
            check(std::abs(hz-440)<0.1,"ROM sine at A4 within 0.1 Hz of 440");
            std::cout<<"A4 loop frequency "<<hz<<" Hz"<<std::endl;
            auto savedPatch=probe.bank[0];
            probe.bank[0]=jd::initial();
            probe.bank[0][96+16]=uint8_t(sine);probe.recall();
            for(double rate:{44100.,48000.,88200.,96000.}){
                probe.prepareToPlay(rate,256);
                MidiBuffer midi;AudioBuffer<float> output(2,256);
                midi.addEvent(MidiMessage::noteOn(1,69,(uint8)100),0);
                double firstCross=0,lastCross=0;int crossings=0;float previous=0;
                for(int block=0;block*256<rate;++block){
                    probe.processBlock(output,midi);
                    for(int j=0;j<256;++j){
                        int n=256*block+j;float v=output.getSample(0,j);
                        if(n>rate*.3 && previous<0 && v>=0){
                            double at=n-v/(v-previous);if(!crossings)firstCross=at;
                            lastCross=at;++crossings;
                        }
                        previous=v;
                    }
                }
                double measured=(crossings-1)*rate/(lastCross-firstCross);
                std::cout<<"Rendered neutral A4 at "<<rate<<" Hz: "<<measured<<" Hz"<<std::endl;
                check(crossings>200 && std::abs(measured-440)<.1,"neutral A4 stereo output in tune");
            }
            probe.bank[0]=savedPatch;probe.recall();
            MemoryBlock session;probe.getStateInformation(session);Instrument recall;
            recall.setStateInformation(session.getData(),int(session.getSize()));
            check(recall.rom&&recall.rom->zones.size()==669,"ROM survives session restore without external files");
        }
        std::unique_ptr<FileOutputStream> comparison;
        if(argc>4){
            probe.bank.fill(jd::initial());
            probe.recall();
            auto status=probe.importFile(File(argv[4]));probe.startupBank=probe.bank;
            check(probe.bank==originalBank,"file import restores all 64 patches into a cleared bank");
            probe.setCurrentProgram(63);
            MemoryBlock state;
            probe.getStateInformation(state);
            Instrument restored;
            restored.setStateInformation(state.getData(),int(state.getSize()));
            check(restored.bank==originalBank && restored.getCurrentProgram()==63,"project restores imported bank and selected patch");
            if(argc>5){
                comparison=File(argv[5]).createOutputStream();
                if(!comparison || !comparison->setPosition(0) || comparison->truncate().failed())
                    throw std::runtime_error("Cannot open comparison output");
            }
        }
        for(int i=0;i<64;++i){
            probe.setCurrentProgram(i);probe.prepareToPlay(48000,256);
            AudioBuffer<float> buffer(2,256);MidiBuffer events;
            for(int key:{40,60,72,84})events.addEvent(MidiMessage::noteOn(1,key,(uint8)108),0);
            float peak=0;
            for(int n=0;n<188;++n){
                probe.processBlock(buffer,events);
                if(comparison)
                    for(int ch=0;ch<2;++ch)
                        if(!comparison->write(buffer.getReadPointer(ch),256*sizeof(float)))
                            throw std::runtime_error("Comparison write failed");
                for(int ch=0;ch<2;++ch) for(int j=0;j<256;++j){
                    auto sample=buffer.getSample(ch,j);
                    if(!std::isfinite(sample))throw std::runtime_error("Nonfinite factory audio");
                    peak=std::max(peak,std::abs(sample));
                }
            }
            if(peak<1e-6f)throw std::runtime_error("Silent preview: "+probe.getProgramName(i).toStdString());
        }
        check(true,argc>3?"all 64 factory patches render finite audible audio from original PCM":"all 64 factory patches render audible preview audio");
        {
            TemporaryFile location;
            PresetBrowser presets(probe,location.getFile());
            TextEditor* name=nullptr;TextButton* save=nullptr;ListBox* rows=nullptr;
            for(auto* c:presets.getChildren()){
                if(auto* field=dynamic_cast<TextEditor*>(c))name=field;
                if(auto* b=dynamic_cast<TextButton*>(c);b && b->getButtonText()=="Save as new preset")save=b;
                if(auto* list=dynamic_cast<ListBox*>(c))rows=list;
            }
            check(name && save && rows,"preset library exposes selection, naming and saving");
            auto action=[&](String label){for(auto* c:presets.getChildren())if(auto* b=dynamic_cast<TextButton*>(c);b&&b->getButtonText()==label){b->onClick();return;}throw std::runtime_error("Missing preset action");};
            rows->selectRow(32);check(probe.getCurrentProgram()!=32,"selecting destination preserves sounding patch");
            action("Read");rows->selectRow(9);action("Write");check(probe.getProgramName(9)==probe.getProgramName(32),"write copies sounding patch into selected slot");
            name->setText("Test rename",false);action("Rename");check(probe.getProgramName(9)=="Test rename","rename selected bank slot");
            rows->selectRow(32);action("Read");check(probe.getCurrentProgram()==32,"preset browser selects Hearts of Space");
            name->setText("My space",false);save->onClick();
            auto saved=location.getFile().getChildFile("My space.syx");
            check(saved.existsAsFile() && probe.getProgramName(32)=="My space","save and reload named user preset");
            auto expected=probe.bank[32];probe.setCurrentProgram(9);probe.importFile(saved);
            check(probe.bank[9]==expected && probe.getCurrentProgram()==9,"saved preset loads into any selected slot");
            saved.deleteFile();location.getFile().deleteFile();
            for(auto* c:presets.getChildren())if(auto* b=dynamic_cast<TextButton*>(c);b && b->getButtonText()=="Load INIT")b->onClick();
            check(probe.bank[probe.getCurrentProgram()]==jd::initial(),"Load INIT restores neutral single-tone template");
            if(argc>6){auto data=jd::dump(probe.bank,probe.getCurrentProgram(),1,true);check(File(argv[6]).replaceWithData(data.getData(),data.getSize()),"export INIT into current slot SYX");}
        }
        {
            jd::Zone z{};z.loop=-1;z.samples.resize(256);
            auto amplitude=[&](double freq){for(int i=0;i<256;++i)z.samples[i]=float(std::sin(jd::tau*freq*i));
                float peak=0;for(int i=32;i<192;i+=2)peak=std::max(peak,std::abs(jd::DownsampleKernel::get().read(z,i,8,false)));return peak;};
            check(amplitude(.08)>.9 && amplitude(.41)<.01,"2x PCM playback suppresses foldback while passing the fundamental");
        }
        {
            AudioBuffer<float> buf(2,128);MidiBuffer events;
            auto play=[&](int key,int velocity,int blocks){
                probe.prepareToPlay(48000,128);events.clear();events.addEvent(MidiMessage::noteOn(1,key,(uint8)velocity),0);
                float peak=0;
                for(int n=0;n<blocks;++n){
                    if(n==blocks/2)events.addEvent(MidiMessage::noteOff(1,key),0);
                    probe.processBlock(buf,events);
                    for(int c=0;c<2;++c)for(int j=0;j<128;++j){
                        float x=buf.getSample(c,j);if(!std::isfinite(x)||std::abs(x)>1)throw std::runtime_error("Invalid bank output");peak=std::max(peak,std::abs(x));
                    }
                }return peak;
            };
            probe.setCurrentProgram(2);probe.restoreFactoryPatch();*probe.controls[16]=0;
            check(play(69,100,160)<1e-6f,"edited Crystal Rhodes muted");
            probe.compare(true);check(play(69,100,160)>1e-6f,"Compare auditions stored Crystal Rhodes");
            probe.compare(false);check(play(69,100,160)<1e-6f,"Compare release returns to edit");
            check(probe.restoreFactoryPatch() && probe.bank[2]==originalBank[2],"restore factory slot byte-for-byte");
            probe.bank[2]=jd::initial();probe.recall();
            *probe.controls[28]=1;*probe.controls[29]=1;*probe.controls[96+65]=70;
            probe.prepareToPlay(48000,128);
            events.addEvent(MidiMessage::noteOn(1,60,(uint8)100),0);
            for(int n=0;n<150;++n)probe.processBlock(buf,events);
            float before=buf.getMagnitude(0,128);
            events.addEvent(MidiMessage::noteOn(1,67,(uint8)100),0);probe.processBlock(buf,events);
            check(before>0 && buf.getMagnitude(0,128)>before*.2f,"Solo legato overlap keeps amplitude envelope");
            events.addEvent(MidiMessage::noteOff(1,67),0);probe.processBlock(buf,events);
            check(probe.down[60]==1 && probe.down[67]==0 && buf.getMagnitude(0,128)>0,"Solo release returns to held key");
            probe.bank[2]=jd::initial();probe.recall();
            for(int mask=0;mask<16;++mask){*probe.controls[33]=mask;check((play(69,96,90)>1e-6f)==(mask!=0),"tone configuration");}
            *probe.controls[33]=1;
            for(int wave=0;wave<108;++wave){*probe.controls[112]=wave;if(play(60,100,120)<1e-8f)throw std::runtime_error("Silent internal waveform "+std::to_string(wave));}
            check(true,"all 108 waveform IDs rendered individually");
            probe.bank=originalBank;probe.recall();
            std::unique_ptr<FileOutputStream> trialReport;
            if(argc>7){trialReport=File(argv[7]).createOutputStream();if(!trialReport||!trialReport->setPosition(0)||trialReport->truncate().failed())throw std::runtime_error("Trial report open failed");*trialReport<<"slot,name,midi_key,velocity,hold_ms,peak_dBFS\n";}
            for(int slot=0;slot<64;++slot){probe.setCurrentProgram(slot);
                for(int velocity:{1,32,64,96,127})for(int key:{36,60,84}){
                    int blocks=key==60?960:240;
                    auto peak=play(key,velocity,blocks);
                    if(trialReport)*trialReport<<String(slot/8+1)<<String(slot%8+1)<<","<<probe.getProgramName(slot)<<","<<key<<","<<velocity<<","<<(blocks*64/48)<<","<<String(Decibels::gainToDecibels(peak,-150.f),2)<<"\n";
                }
            }
            check(true,"960 factory key/velocity/duration trials finite and within digital full scale");
        }
        {
            auto patch=jd::initial();auto* b=patch.data()+96;jd::Zone zone{};zone.rate=44100;zone.root=60;
            const double reference[]={.34,.79};jd::Channel channel;
            auto cutoffHz=[&](int key,int tracking){
                jd::Voice voice;voice.key=key;voice.zone=&zone;b[39]=uint8_t(tracking);
                voice.control(b,patch,channel,48000,16,0,reference);return std::atan(voice.g)*48000./3.14159265;
            };
            b[37]=40;
            for(const auto tracking:{0,10,30,40}){
                double octaves=std::log2(cutoffHz(72,tracking)/cutoffHz(60,tracking));
                double expected=tracking<10?(tracking-10)*.1:(tracking-10)*.05;
                check(std::abs(octaves-expected)<1e-5,"TVF tracking over one octave agrees with selected percentage");
            }
            jd::Voice voice;voice.key=60;voice.zone=&zone;voice.lfoPhase[0]=21;b[7]=0;
            voice.control(b,patch,channel,48000,16,0,reference);
            check(voice.lfoPhase[0]==reference[0],"free-running LFO follows the shared Tone phase");
            check(std::abs(jd::Voice::modulation(.999999,4)-jd::Voice::modulation(1.000001,4))<1e-4f &&
                std::abs(jd::Voice::modulation(1,4))>.001f,"continuous random LFO crosses cycle boundary without resetting");
            jd::Effects fx;fx.prepare(48000);auto* e=patch.data()+50;e[8]=1;e[9]=100;e[40]=40;e[41]=100;e[44]=100;
            int first=-1;for(int n=0;n<=1920;++n){float left=n==0?1.f:0.f,right=left;fx.process(left,right,patch);
                if(n==0)check(std::abs(left)<1e-6f,"100 percent wet reverb excludes direct impulse (I-94)");
                if(n && first<0 && std::abs(left)>.001f)first=n;
            }
            check(first==1920,"40 ms reverb pre-delay gives first wet output at sample 1920");
            #include "Response.inc"
        }
        {
            jd::Zone seam{};seam.rate=48000;seam.loop=128;seam.samples.assign(512,.125f);
            std::fill(seam.samples.begin()+256,seam.samples.end(),-.125f);auto raw=seam.samples;
            int width=seam.smoothLoop();
            check(width>0 && std::equal(raw.begin(),raw.end()-width,seam.samples.begin()) &&
                  seam.samples.back()==seam.samples[seam.loop] && seam.samples.size()==raw.size(),"adaptive loop fade preserves attack and period and removes boundary step");
            seam.samples=raw;seam.loop=-1;check(seam.smoothLoop()==0 && seam.samples==raw,"one-shot bypasses loop processing");
            probe.setCurrentProgram(0);probe.bank[0]=jd::initial();probe.recall();probe.prepareToPlay(48000,128);
            AudioBuffer<float> buffer(2,128);MidiBuffer ev;ev.addEvent(MidiMessage::noteOn(1,69,(uint8)100),0);
            for(int i=0;i<90;++i)probe.processBlock(buffer,ev);
            probe.setCurrentProgram(1);probe.processBlock(buffer,ev);
            check(buffer.getMagnitude(0,128)>1e-5f,"program change retains outgoing audio during crossfade");
            for(int i=0;i<6;++i)probe.processBlock(buffer,ev);
            check(buffer.getMagnitude(0,128)<1e-7f,"outgoing audio ends after the 12 ms crossfade");
            #include "Soak.inc"
        }
        auto initial=snap();int idle=red(initial);
        if(argc>1){File target=File::getCurrentWorkingDirectory().getChildFile(argv[1]);FileOutputStream stream(target);stream.setPosition(0);stream.truncate();PNGImageFormat().writeImageToStream(initial,stream);}
        p.bank.fill(jd::initial());p.recall();AudioBuffer<float> audio(2,256);MidiBuffer midi;
        auto send=[&](MidiMessage m){midi.addEvent(m,0);p.processBlock(audio,midi);};
        send(MidiMessage::noteOn(1,60,(uint8)100));send(MidiMessage::noteOn(1,61,(uint8)100));
        int chord=red(snap());check(chord>idle+1600,"white and black keys illuminate together in rendered panel");
        send(MidiMessage::noteOn(1,60,(uint8)100));send(MidiMessage::noteOff(1,60));
        check(chord==red(snap()),"overlapping key stays pressed until final note-off");
        send(MidiMessage::controllerEvent(1,64,127));send(MidiMessage::noteOff(1,60));send(MidiMessage::noteOff(1,61));
        check(red(snap())==idle&&audio.getMagnitude(0,256)>0,"physical key release independent of sustained audio");
        jd::Bank b;b.fill(jd::initial());b[63][96+37]=23;auto file=jd::dump(b,0,64);
        jd::Bank decoded{};String err;int first;check(jd::readDump(file,decoded,0,first,err)&&decoded==b,"64-patch DT1 bank round trip");
        auto damaged=file;static_cast<uint8_t*>(damaged.getData())[8]^=1;
        check(!jd::readDump(damaged,decoded,0,first,err)&&decoded==b,"bad checksum rejected atomically");
        auto half=jd::dump(b,0,1);half.setSize(138);check(!jd::readDump(half,decoded,0,first,err),"partial patch rejected");
        jd::WaveRom rom;rom.raw.setSize(524288,true);auto* raw=static_cast<uint8_t*>(rom.raw.getData());
        raw[4096/32]=0x33; raw[4096]=1;raw[4097]=2;raw[4098]=255;
        rom.map="<JD800ROM layout='logical' sha256='"+SHA256(rom.raw).toHexString()+"'><zone wave='1' root='60' start='4096' end='4112' loop='4098'/></JD800ROM>";
        check(rom.decode(err)&&rom.find(0,0,60)&&rom.zones[0].loop==2&&std::abs(rom.zones[0].samples[2]-16.f/131072)<1e-9f,"FCE-DPCM signed deltas, root, zone and loop");
        rom.raw.fillWith(1);check(!rom.decode(err),"wrong ROM fingerprint rejected");
                uint8_t setCut[]={0x41,0x10,0x3d,0x12,0,1,5,42,80};
        send(MidiMessage::createSysExMessage(setCut,sizeof setCut));
        check(p.controls[133]->get()==42,"live Roland DT1 sets Tone A cutoff");
        uint8_t request[]={0x41,0x10,0x3d,0x11,0,1,5,0,0,1,121};
        send(MidiMessage::createSysExMessage(request,sizeof request));
        check(midi.getNumEvents()==1 && (*midi.begin()).getMessage().isSysEx() && (*midi.begin()).getMessage().getSysExData()[7]==42,"live RQ1 returns original patch byte");
        midi.clear();
        for(auto* child:ui->getChildren())if(auto* button=dynamic_cast<TextButton*>(child);button && button->getButtonText()=="Readable view"){button->onClick();break;}
        auto readable=snap();
        check(red(readable)<idle+500,"readable editor opens");
        if(argc>2){File target=File::getCurrentWorkingDirectory().getChildFile(argv[2]);FileOutputStream stream(target);stream.setPosition(0);stream.truncate();PNGImageFormat().writeImageToStream(readable,stream);}
        for(double sr:{44100.,48000.,88200.,96000.}){
            p.prepareToPlay(sr,256);
            *p.controls[33]=15;
            for(int key=20;key<104;++key)send(MidiMessage::noteOn(1,key,(uint8)90));
            check(std::isfinite(audio.getMagnitude(0,256)) && audio.getMagnitude(0,256)>0,"four-tone polyphony under voice stealing");
            send(MidiMessage::allSoundOff(1));
            check(audio.getMagnitude(0,256)<.00001f,"All Sound Off clears voiced audio");
        }
        return 0;
    }catch(std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
}





