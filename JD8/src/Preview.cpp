// SPDX-License-Identifier: AGPL-3.0-only
#include <iostream>
#include <set>
#include "Driver.cpp"
#define NEED(e) do {if(!(e)){std::cerr<<"FAIL Preview "<<__LINE__<<" "<<#e<<std::endl;return false;}}while(0)
static bool save(juce::Component& c,const juce::File& f){
    auto shot=c.createComponentSnapshot(c.getLocalBounds());
    juce::MemoryOutputStream m;
    return juce::PNGImageFormat().writeImageToStream(shot,m) && f.replaceWithData(m.getData(),m.getDataSize());
}
static bool same(const juce::Image& a,const juce::Image& b){
    if(a.getBounds()!=b.getBounds())return false;
    for(int y=0;y<a.getHeight();++y)for(int x=0;x<a.getWidth();++x)if(a.getPixelAt(x,y)!=b.getPixelAt(x,y))return false;
    return true;
}
// Presses, drags and reads back everything the panel draws, on each page and in each mode.
static bool auditPanel(j8::Instrument& d,j8::Panel& p,const juce::File& out){
    using namespace j8;
    const float sx=p.getWidth()/1400.f,sy=p.getHeight()/594.f;
    auto event=[&](juce::Point<float> at,juce::Point<float> from){
        return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(),at,{},0,0,0,0,0,&p,&p,{},from,{},1,at!=from);
    };
    auto draw=[&](Panel::Area a){return p.createComponentSnapshot(a.box.transformedBy(juce::AffineTransform::scale(sx,sy)).getSmallestIntegerContainer());};
    auto middle=[&](const Panel::Area& a){return juce::Point<float>(a.box.getCentreX()*sx,a.box.getCentreY()*sy);};
    auto refresh=[&]{p.createComponentSnapshot(p.getLocalBounds());return p.areas();};
    auto press=[&](const Panel::Area& a){p.mouseDown(event(middle(a),middle(a)));p.mouseUp(event(middle(a),middle(a)));};
    auto find=[&](int id,int arg){for(auto& a:refresh())if(a.id==id && a.arg==arg)return a;return Panel::Area{{},0,0};};
    int controls=0,buttons=0;
    std::set<int> covered;
    // The four Tones share the same controls.
    auto plain=[](int i){return i>=96 && i<384?96+(i-96)%72:i;};
    // Single mode, a synth Part, the Special Part.
    for(int mode=0;mode<3;++mode){
        d.write(modeID,mode>0);d.write(partID,mode==2?specialPart:mode);
        if(mode==2)d.store.key=7;
        for(int page=0;page<4;++page){
            press(find(-1,page));
            const auto all=refresh();
            for(size_t n=0;n<all.size();++n){
                const auto a=all[n];
                NEED(juce::Rectangle<float>(0,0,1400,594).contains(a.box));
                // The first area under the pointer gets the click, so nothing may cover another one.
                size_t hit=0;while(!all[hit].box.contains(a.box.getCentre()))++hit;
                if(hit!=n){std::cerr<<"Covered control "<<a.id<<" by "<<all[hit].id<<" page "<<page<<" mode "<<mode<<std::endl;return false;}
                if(a.id<16)continue;
                const int top=maximum(a.id),old=d.read(a.id),start=top/2;
                if(top==0 || !d.applies(a.id))continue;
                std::vector<int> group{a.id};
                if(a.id>=96 && a.id<384)for(int k=0;k<4;++k)group.push_back(96+72*k+(a.id-96)%72);
                std::vector<int> before;for(int g:group)before.push_back(d.read(g));
                if(top>1)d.write(a.id,start);
                const int was=d.read(a.id);
                const auto dark=draw(a);
                const auto from=middle(a);
                p.mouseDown(event(from,from));
                p.mouseDrag(event(from.translated(0,-90),from));p.mouseUp(event(from.translated(0,-90),from));
                if(d.read(a.id)==was){std::cerr<<"Dead control "<<label(d.target(a.id))<<" page "<<page<<" mode "<<mode<<std::endl;return false;}
                if(same(dark,draw(a))){std::cerr<<"Control does not show its value "<<label(d.target(a.id))<<std::endl;return false;}
                covered.insert(plain(d.target(a.id)));
                for(size_t g=0;g<group.size();++g)d.write(group[g],before[g]);
                NEED(d.read(a.id)==old);
                ++controls;
            }
            if(page==3 && mode)NEED(save(p,out.getSiblingFile(mode==1?"Multi.png":"Special.png")));
        }
        press(find(-1,0));
    }
    d.write(modeID,0);d.write(partID,0);
    // Buttons and lamps.
    auto changes=[&](int id,int arg,auto read){const auto old=read();press(find(id,arg));++buttons;return read()!=old;};
    auto store=[&](int id){return [&d,id]{return d.read(id);};};
    for(int k=0;k<4;++k){NEED(changes(-2,k,store(33)));NEED(changes(-2,k,store(33)));}
    for(int k=1;k<5;++k)NEED(changes(-3,k%4,store(34)));
    NEED(changes(-5,1,store(384)) && changes(-5,-1,store(384)));
    press(find(-6,3));++buttons;
    NEED(changes(-7,2,store(384)) && d.read(384)==26);
    NEED(changes(-9,0,[&]{return d.store.resetID.load();}));
    NEED(changes(-4,0,[&]{return d.store.name(26);}) && d.store.name(26)=="INIT");
    NEED(changes(-12,0,[&]{return d.store.name(26);}) && d.store.name(26)==juce::String::fromUTF8((const char*)d.factory[26].data(),16).trim());
    d.write(40+72,5);press(find(-13,0));NEED(d.store.snapshot()[26]==d.factory[26]);
    NEED(changes(-15,0,store(modeID)) && d.read(modeID)==1);
    NEED(changes(-16,-1,store(partID)) && d.read(partID)==5 && d.store.special());
    NEED(changes(-5,1,[&]{return d.store.key.load();}));
    NEED(changes(-4,0,[&]{return d.store.keyName(8);}) && d.store.keyName(8)=="INIT");
    press(find(-12,0));NEED(d.store.memory().special==d.beginning.special);
    NEED(changes(-16,1,store(partID)) && d.read(partID)==0);
    NEED(changes(-15,0,store(modeID)) && d.read(modeID)==0);
    for(auto& a:refresh())if(a.id==-10){
        const auto at=middle(a);
        p.mouseDown(event(at,at));p.mouseDrag(event(at.translated(40,-20),at));
        NEED(d.leverX!=0 && d.leverY!=0);p.mouseUp(event(at,at));NEED(d.leverX==0 && d.leverY==0);
    }
    for(int id:{-8,-11,-14})NEED(find(id,0).id==id);
    // Everything that makes sound has a control on the panel.
    for(int i=16;i<endID;++i){
        if(label(i).isEmpty() || i==384 || i==33 || i==34 || i==modeID || i==partID)continue;
        if(i>=96 && i<384 && ((i-96)%72==14 || (i-96)%72==15))continue;
        if(!covered.count(plain(i)))std::cerr<<"Not on the panel "<<i<<" "<<label(i)<<std::endl;
        NEED(covered.count(plain(i)));
    }
    std::cout<<"Panel audit: "<<controls<<" sliders and switches, "<<buttons<<" buttons, "<<covered.size()<<" settings OK"<<std::endl;
    return true;
}
static bool testMidi(j8::Instrument& d){
    using namespace j8;using M=juce::MidiMessage;
    juce::AudioBuffer<float> b(2,256);juce::MidiBuffer m;
    auto run=[&](const M& e){m.clear();m.addEvent(e,5);d.processBlock(b,m);};
    auto sysex=[&](std::vector<Byte> v){run(M(v.data(),int(v.size())));std::vector<Byte> all;for(auto x:m)all.insert(all.end(),x.data,x.data+x.numBytes);return all;};
    auto dt1=[&](int a,std::vector<Byte> data){std::vector<Byte> v;appendDT1(v,a,data.data(),int(data.size()));return sysex(v);};
    auto rq1=[&](int a,int n){
        std::vector<Byte> v{0xf0,0x41,0x10,0x3d,0x11,Byte(a>>14),Byte((a>>7)&127),Byte(a&127),Byte(n>>14),Byte((n>>7)&127),Byte(n&127)};
        unsigned sum=0;for(size_t i=5;i<v.size();++i)sum+=v[i];
        v.push_back(Byte((0u-sum)&127));v.push_back(0xf7);return sysex(v);};
    const auto factory=d.store.memory();
    d.write(384,0);
    // Requests answer with the same DT1 the file export writes.
    std::vector<Byte> expect;appendDT1(expect,bankBase,factory.bank[0].data(),384);
    NEED(rq1(bankBase,384)==expect);
    Memory back;auto dump=rq1(bankBase,24576);NEED(importMemory(dump.data(),dump.size(),back,0)==loadedPatches && back.bank==factory.bank);
    dump=rq1(specialBase,specialBytes);NEED(importMemory(dump.data(),dump.size(),back,0)==loadedSetup && back.special==factory.special);
    dump=rq1(systemBase,systemBytes);NEED(importMemory(dump.data(),dump.size(),back,0)==loadedSystem && back.system==factory.system);
    dump=rq1(partBase,partBytes);NEED(importMemory(dump.data(),dump.size(),back,0)==loadedParts && back.parts==factory.parts);
    NEED(rq1(0x7000,20).empty());
    dt1(16,{42});NEED(d.store.read(16)==42);
    dt1(16,{101});NEED(d.store.read(16)==42);                       // out of range
    {std::vector<Byte> bad;const Byte x=1;appendDT1(bad,16,&x,1);bad[9]^=1;sysex(bad);NEED(d.store.read(16)==42);}
    dt1(systemBase,{50,7,3,9});NEED(d.store.ex(systemID)==7 && d.store.ex(systemID+1)==3 && d.store.ex(systemID+2)==9);
    dt1(multiBase+3*multiPatch+50+16,{61});NEED(d.store.cells[3][112]==61);
    dt1(specialTemp+keyAt(5)+12,{11});NEED(d.store.setup[keyAt(5)+12]==11);
    {std::vector<Byte> t;for(char c:std::string("HELLO"))t.push_back(Byte(c));const auto n=d.displayed.load();dt1(displayBase,t);NEED(d.displayed==n+1 && d.display[0]=='H' && d.display[4]=='O');}
    d.store.load(factory,15);
    // Controllers, manual V-53 to V-56.
    run(M::controllerEvent(1,5,127));NEED(d.store.read(32)==100);
    run(M::controllerEvent(1,65,127));NEED(d.store.read(30)==1);
    run(M::controllerEvent(1,101,0));run(M::controllerEvent(1,100,0));run(M::controllerEvent(1,6,7));
    NEED(d.store.read(25)==7 && d.store.read(26)==7);
    d.write(modeID,1);
    run(M::controllerEvent(3,7,64));NEED(d.store.ex(partsID+12)==50 && d.store.ex(partsID)==100);
    run(M::controllerEvent(3,10,0));NEED(d.store.ex(partsID+13)==0);
    run(M::controllerEvent(10,7,0));NEED(d.store.ex(partsID+30)==0);
    run(M::programChange(4,20));NEED(d.store.ex(programID+3)==20 && d.store.ex(programID)==0);
    run(M::programChange(1,33));NEED(d.store.ex(programID)==33 && d.store.slot==33);  // the current Part
    d.write(modeID,0);d.store.load(factory,15);d.write(programID,0);d.write(384,0);
    // DIRECT OUT and the analog stage inside the machine.
    juce::MemoryBlock state;d.write(modeID,1);d.write(partsID+27,1);d.write(analogID,1);
    d.store.setup[keyAt(2)+13]=3;d.getStateInformation(state);
    d.write(modeID,0);d.write(partsID+27,0);d.write(analogID,0);d.store.setup[keyAt(2)+13]=0;
    d.setStateInformation(state.getData(),int(state.getSize()));
    NEED(d.read(modeID)==1 && d.read(partsID+27)==1 && d.read(analogID)==1 && d.store.setup[keyAt(2)+13]==3);
    static_cast<Byte*>(state.getData())[state.getSize()-1]=127;d.write(analogID,0);
    d.setStateInformation(state.getData(),int(state.getSize()));NEED(d.read(analogID)==0);
    for(int i=modeID;i<endID;++i)d.write(i,extraDefault(i));
    d.store.load(d.beginning,15);d.write(384,0);
    std::cout<<"Live DT1, RQ1, display text, controllers, Multi program change and state 3 OK"<<std::endl;
    return true;
}
static bool failed(int line){std::cerr<<"FAIL Preview "<<line<<std::endl;return false;}
bool renderPanel(const juce::File& out){
    auto inst=std::make_unique<j8::Instrument>(lemus::RomSet{});
    if(!inst->ready)return failed(__LINE__);
    inst->prepareToPlay(48000,256);
    juce::AudioBuffer<float> b(2,256);juce::MidiBuffer m;
    m.addEvent(juce::MidiMessage::programChange(1,14),17);
    inst->processBlock(b,m);
    if(inst->getCurrentProgram()!=14)return failed(__LINE__);
    inst->setCurrentProgram(0);
    auto factory=inst->store.snapshot();
    inst->initPatch();
    if(inst->store.name(0)!="INIT" || inst->store.read(33)!=1 || inst->store.read(112)!=0)return failed(__LINE__);
    for(int i=16;i<384;++i)if(inst->par[i] && inst->store.read(i)>j8::maximum(i))return failed(__LINE__);
    inst->undoReset();
    if(inst->store.snapshot()!=factory)return failed(__LINE__);
    inst->initPatch();inst->restoreFactory();
    if(inst->store.snapshot()!=factory)return failed(__LINE__);
    std::cout<<"INIT, undo, factory and MIDI program change OK"<<std::endl;
    inst->store.tune=137;inst->store.volume=72;
    juce::MemoryBlock state;inst->getStateInformation(state);
    inst->store.tune=0;inst->store.volume=0;
    inst->setStateInformation(state.getData(),int(state.getSize()));
    if(inst->store.tune!=137 || inst->store.volume!=72)return failed(__LINE__);
    juce::MemoryBlock v1;
    unsigned char h[]={'J','D','8',1,0};v1.append(h,5);v1.append(factory.data(),sizeof factory);
    inst->setStateInformation(v1.getData(),int(v1.getSize()));
    if(inst->store.tune!=100 || inst->store.volume!=100 || inst->store.snapshot()!=factory)return failed(__LINE__);
    std::cout<<"Old state and master parameter recall OK"<<std::endl;
    {
        j8::DesignWindow window(*inst,[](int){},false);
        auto* c=window.getContentComponent();if(!c)return failed(__LINE__);
        auto img=c->createComponentSnapshot(c->getLocalBounds());
        juce::MemoryOutputStream stream;
        if(!juce::PNGImageFormat().writeImageToStream(img,stream) ||
           !out.getSiblingFile("Editor.png").replaceWithData(stream.getData(),stream.getDataSize()))return failed(__LINE__);
        auto click=[&](juce::String name){
            for(auto* child:c->getChildren())if(auto* button=dynamic_cast<juce::TextButton*>(child))
                if(button->getButtonText()==name && button->onClick){button->onClick();return true;}
            return failed(__LINE__);
        };
        for(auto page:{"PITCH","TVF","TVA","COMMON","EFFECTS A","EFFECTS B","MULTI","WG / LFO"}){
            if(!click(page)||!c->createComponentSnapshot(c->getLocalBounds()).isValid())return failed(__LINE__);
        }
        if(!click("Copy patch")||!click(">")||!click("Paste patch")||inst->store.snapshot()[1]!=factory[0])return failed(__LINE__);
        if(!click("Undo")||inst->store.snapshot()!=factory||!click("<"))return failed(__LINE__);
        if(!click("INIT")||!click("Copy tone")||!click("B")||!click("Paste tone")||!click("Factory"))return failed(__LINE__);
        if(inst->store.snapshot()!=factory)return failed(__LINE__);
        if(!click("MULTI") || !save(*c,out.getSiblingFile("Editor-Multi.png")))return failed(__LINE__);
        if(!click("SPECIAL") || !inst->store.special() || !save(*c,out.getSiblingFile("Editor-Special.png")))return failed(__LINE__);
        const auto setup=inst->store.memory().special;
        if(!click("Copy patch")||!click(">")||!click("Paste patch")||inst->store.memory().special==setup)return failed(__LINE__);
        if(!click("Undo")||inst->store.memory().special!=setup||!click("INIT")||inst->store.memory().special==setup||!click("Factory"))return failed(__LINE__);
        if(inst->store.memory().special!=setup)return failed(__LINE__);
        inst->write(j8::modeID,0);inst->write(j8::partID,0);inst->write(384,0);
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
    if(inst->store.volume!=99 || inst->store.tune!=99 || inst->store.snapshot()!=factory)return failed(__LINE__);
    std::cout<<"Master controls isolated from layers OK"<<std::endl;
    inst->store.volume=100;inst->store.tune=100;
    juce::MemoryOutputStream mem;
    if(!juce::PNGImageFormat().writeImageToStream(shot,mem) || !out.replaceWithData(mem.getData(),mem.getDataSize()))return failed(__LINE__);
    auto* real=dynamic_cast<j8::Panel*>(panel.get());
    return real && auditPanel(*inst,*real,out) && testMidi(*inst);
}
