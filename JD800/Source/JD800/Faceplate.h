#pragma once
#include <BinaryData.h>
#include "ReadableEditor.h"
#include "PresetBrowser.h"
class Faceplate final : public AudioProcessorEditor, private Timer {
    struct Fader {int x,y,offset,tone;};
    Instrument& synth;
    Image photo=ImageCache::getFromMemory(BinaryData::FinalPanel_png,BinaryData::FinalPanel_pngSize);
    std::vector<Fader> faders;
    std::array<Rectangle<float>,61> keys{};
    std::array<bool,61> black{};
    int tone=0, selected=37, drag=-1, mouseNote=-1;
    bool compareHeld=false;
    bool playing=false, bending=false, activeMode=false;
    float modAtGrab=0;
    std::vector<AudioParameterInt*> gesture;
    String status;
    std::unique_ptr<FileChooser> picker;
    std::unique_ptr<ReadableEditor> details;
    TextButton load{"Import"}, save{"Export"}, edit{"Readable view"};
    TextButton presets{"Presets"};
    std::unique_ptr<PresetBrowser> browser;
    Slider modWheel;
    Label modLabel,info;
    void togglePresets(){
        if(browser)browser.reset();
        else{browser=std::make_unique<PresetBrowser>(synth);addAndMakeVisible(*browser);
             browser->onClose=[safe=Component::SafePointer<Faceplate>(this)]{MessageManager::callAsync([safe]{if(safe) safe->browser.reset();});};}
        resized();repaint();
    }
    MidiBuffer pending;
    float scale() const {return getWidth()/816.f;}
    Point<float> panelPoint(const MouseEvent& e) const {return {e.position.x/scale()+135,e.position.y/scale()+214};}
    int paramIndex(const Fader& f)const {
        if(f.tone==-3)return f.offset;
        if(f.tone>=0)return 96+72*f.tone+selected;
        return 96+72*tone+f.offset;
    }
    void add(int y,std::initializer_list<int> xs,std::initializer_list<int> ids){
        auto id=ids.begin();for(int x:xs)faders.push_back({x,y,*id++,-1});
    }
    void notify(String text){status=text;info.setText(status,dontSendNotification);}
    void editToneValue(int offset,int value){
        const int mask=activeMode?synth.controls[34]->get():1<<tone;
        for(int t=0;t<4;++t)if(mask&(1<<t)){
            auto* parameter=synth.controls[96+t*72+offset];
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost(parameter->convertTo0to1(float(value)));
            parameter->endChangeGesture();
        }
    }
    void syncActiveTone(){
        const int mask=synth.controls[34]->get();
        if(activeMode && mask && !(mask&(1<<tone)))
            for(int i=0;i<4;++i)if(mask&(1<<i)){tone=i;break;}
    }
    void timerCallback() override {
        syncActiveTone();
        if(!modWheel.isMouseButtonDown())modWheel.setValue(jlimit(0.f,127.f,synth.panelMod->get()*127),dontSendNotification);
        if(!isMouseOver()){
            const ScopedLock lock(synth.getCallbackLock());
            auto patch=synth.bank[synth.slot];
            for(int i=0;i<384;++i)if(synth.controls[i])patch[i]=uint8_t(synth.controls[i]->get());
            auto warning=synth.missingPCM(patch);
            if(warning.isNotEmpty()){info.setText(warning,dontSendNotification);return;}
        }
        if(status.isEmpty() && !isMouseOver()){
            const ScopedLock lock(synth.getCallbackLock());
            info.setText(synth.rom?"Mapped PCM":"Original library",dontSendNotification);
        }
        repaint();
    }
    void choose(bool writing,bool all=false,String ext="syx"){
        picker=std::make_unique<FileChooser>(writing?"Export JD-800 "+ext:"Import JD-800 patch dump or mapped wave ROM",File{},writing?"*."+ext:"*.zip;*.wav;*.jdkeys;*.svz;*.syx;*.mid;*.midi;*.bin;*.rom;*.ic25;*.ic26;*.ic1");
        auto safe=Component::SafePointer<Faceplate>(this);
        picker->launchAsync(writing?FileBrowserComponent::saveMode|FileBrowserComponent::warnAboutOverwriting:FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,[safe,writing,all,ext](const FileChooser& fc){
            auto f=fc.getResult();if(!safe || f==File{})return;
            if(writing && ext=="wav")safe->notify(safe->synth.exportWav(f.withFileExtension("wav"))?"WAV saved":"Check PCM and C4 range");
            else if(writing && ext!="syx")safe->notify(safe->synth.exportConverted(f.withFileExtension(ext))?"Converted bank saved":"Requires internal wave IDs");
            else if(writing)safe->notify(safe->synth.exportFile(f.withFileExtension("syx"),all)?"SysEx saved":"Could not write SysEx");
            else safe->notify(safe->synth.importFile(f));
        });
    }
    void toggleDetails(){
        if(details)details.reset();
        else{details=std::make_unique<ReadableEditor>(synth,tone);addAndMakeVisible(*details);}
        edit.setButtonText(details?"Front panel":"Readable view");resized();repaint();
    }
    // Modifier shortcuts on existing controls. No added panel artwork or layout.
    void makeKeys(){
        int white=0; int blackIndex=0; const int blackCentres[]={289,326,379,413,447,499,536,589,622,657,709,746,799,832,867,920,957,1010,1045,1079,1131,1169,1220,1257,1291};
        for(int i=0;i<61;++i){
            auto pitch=i%12;black[i]=pitch==1||pitch==3||pitch==6||pitch==8||pitch==10;
            float x=256.5f+white*18.02f;
            if(black[i])keys[i]={137.f+(blackCentres[blackIndex++]-59)*812.f/1366.f-5.4f,426.f,10.8f,72.f};
            else{keys[i]={x+.5f,426,17.5f,109};++white;}
        }
    }
    int hitKey(Point<float> p) const {
        for(bool b:{true,false})for(int i=0;i<61;++i)if(black[i]==b && keys[i].expanded(.4f,0).contains(p))return i+36;
        return -1;
    }
    void play(int key){
        if(key==mouseNote)return;
        if(mouseNote>=0)synth.mouseKeys.noteOff(1,mouseNote,0);
        mouseNote=key;if(key>=0)synth.mouseKeys.noteOn(1,key,.8f);
    }
    void slide(Point<float> p) {
        if(drag<0)return;
        auto& f=faders[size_t(drag)];auto* param=synth.controls[paramIndex(f)];
        auto norm=jlimit(0.f,1.f,(float(f.y)+35-p.y)/35.f);
        for(auto* target:gesture)target->setValueNotifyingHost(norm);
        notify(param->getName(40)+"   "+String(param->get()));repaint();
    }
    void performance(Point<float> p){
        float bend=jlimit(-1.f,1.f,(p.x-200.f)/20.f);
        float mod=jlimit(0.f,1.f,modAtGrab+(509.f-p.y)/16.f);
        synth.panelBend->setValueNotifyingHost(synth.panelBend->convertTo0to1(bend));
        synth.panelMod->setValueNotifyingHost(mod);
        notify("Pitch bend "+String(roundToInt(bend*100))+"%    Mod wheel "+String(roundToInt(mod*127)));
    }
public:
    explicit Faceplate(Instrument& p):AudioProcessorEditor(p),synth(p){
        makeKeys();
        for(int i=0;i<4;++i)faders.push_back({321+13*i,247,0,i});
        add(247,{385,398,411},{2,3,4});add(310,{385,398,411},{8,9,10});
        add(247,{481,494,507,525,538,551,564,577,590},{27,28,29,30,31,32,33,34,35});
        add(247,{614,627,640,660,672,685,698,711,724,737,750},{44,45,46,47,48,49,50,51,52,53,54});
        add(247,{774,787,800,818,831,844,857,870,883,896},{62,63,64,65,66,67,68,69,70,71});
        add(311,{499,512,576,589,602,615},{19,20,23,24,25,26});
        add(311,{658,671,684,697,735,748},{37,38,39,40,42,43});
        add(311,{773,811,824,837,875},{58,56,57,59,61});
        faders.push_back({174,443,16,-3});
        for(auto* b:{&load,&save,&edit,&presets}){
            addAndMakeVisible(*b);b->setColour(TextButton::buttonColourId,Colour(0xff37383c));
            b->setColour(TextButton::textColourOffId,Colour(0xfff4eee5));
        }
        addAndMakeVisible(modWheel);addAndMakeVisible(modLabel);modLabel.setText("Mod wheel",dontSendNotification);
        modWheel.setTitle("Mod wheel");modWheel.setRange(0,127,1);modWheel.setTextBoxStyle(Slider::TextBoxRight,false,36,22);
        modWheel.onValueChange=[this]{synth.panelMod->setValueNotifyingHost(float(modWheel.getValue()/127.));};
        modWheel.onDragStart=[this]{synth.panelMod->beginChangeGesture();};modWheel.onDragEnd=[this]{synth.panelMod->endChangeGesture();};
        addAndMakeVisible(info); info.setText(synth.rom?"Mapped PCM":"Original library",dontSendNotification); info.setColour(Label::textColourId,Colour(0xffd2b99b));
        load.onClick=[this]{choose(false);};
        save.onClick=[this]{
            auto mods=ModifierKeys::getCurrentModifiers();
            if(mods.isCtrlDown()||mods.isAltDown()){choose(true,true,mods.isAltDown()?"svz":"bin");return;}
            PopupMenu m;m.addItem(1,"Current patch (.syx)");m.addItem(2,"64-patch bank (.syx)");
            m.addItem(3,"Render C4, 8 seconds (.wav)");
            auto safe=Component::SafePointer<Faceplate>(this);m.showMenuAsync(PopupMenu::Options().withTargetComponent(&save),[safe](int i){if(safe&&i)safe->choose(true,i==2,i==3?"wav":"syx");});};
        presets.onClick=[this]{
            auto mods=ModifierKeys::getCurrentModifiers();
            if(mods.isCtrlDown()){synth.toggleFavorite();notify(synth.favorites[synth.slot]?"Favorite added":"Favorite removed");return;}
            if(mods.isShiftDown()){synth.nextFavorite();return;}
            togglePresets();
        };
        edit.onClick=[this]{browser.reset();toggleDetails();};
        setResizable(true,true);setResizeLimits(816,364,1632,728);
        getConstrainer()->setFixedAspectRatio(816./364);setSize(1142,510);startTimerHz(30);
    }
    ~Faceplate() override {if(compareHeld)synth.compare(false);if(bending){performance({200,509});synth.panelBend->endChangeGesture();synth.panelMod->endChangeGesture();}play(-1);for(auto* target:gesture)target->endChangeGesture();gesture.clear();}
    void resized() override{
        int y=roundToInt(328*scale());auto bottom=getLocalBounds().withTrimmedTop(y).reduced(8,4);
        edit.setBounds(bottom.removeFromRight(roundToInt(108*scale())).reduced(2,0));
        save.setBounds(bottom.removeFromRight(roundToInt(60*scale())).reduced(2,0));
        load.setBounds(bottom.removeFromRight(roundToInt(60*scale())).reduced(2,0));
        presets.setBounds(bottom.removeFromRight(roundToInt(80*scale())).reduced(2,0));
        if(browser)browser->setBounds(0,0,getWidth(),y);
        modLabel.setBounds(bottom.removeFromLeft(72));modWheel.setBounds(bottom.removeFromLeft(roundToInt(112*scale())));
        info.setBounds(bottom);if(details)details->setBounds(0,0,getWidth(),y);
    }
    void paint(Graphics& g) override {
        g.fillAll(Colour(0xff212225));g.addTransform(AffineTransform::translation(-135.f,-214.f).scaled(scale()));
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(photo,137,215,812,325,59,265,1366,538);
        for(auto& f:faders){
            auto* param=synth.controls[paramIndex(f)];
            g.setColour(Colour(0xff232225));g.fillRect(float(f.x)-2.9f,float(f.y),5.8f,36.f);
            float y=f.y+30.f*(1-param->convertTo0to1(param->get()));
            g.setGradientFill(ColourGradient(Colour(0xff625c5b),0,y,Colour(0xff211e20),0,y+6,false));g.fillRoundedRectangle(float(f.x)-3.7f,y,7.4f,6.f,.7f);
            g.setColour(Colour(0xff98918c));g.drawHorizontalLine(roundToInt(y+.5f),f.x-3.5f,f.x+3.5f);
        }
        g.setColour(Colour(0xff1d1513));g.fillRect(407,388,27,16);g.setColour(Colour(0xfff33526));g.setFont(13.f);
        int slot=synth.slot.load();g.drawText(String(slot/8+1)+String(slot%8+1),407,388,27,16,Justification::centred);
        g.setColour(Colour(0xffb97630));g.fillRect(448,391,113,13);g.setColour(Colour(0xff392418));g.setFont(8.f);
        g.drawText(synth.getProgramName(slot),450,391,82,13,Justification::centredLeft);
        g.drawText("TONE "+String::charToString(char('A'+tone)),526,391,34,13,Justification::centredRight);
        const Point<float> leds[]={{165,59},{188,50},{178,90},{202,82}};
        for(int i=0;i<4;++i){
            bool lit=(synth.controls[33]->get()&(1<<i))!=0;
            if(activeMode)lit=(synth.controls[34]->get()&(1<<i)) && (i==tone || (Time::getMillisecondCounter()/320)%2==0);
            g.setColour(lit?Colour(0xffff7041):Colour(0xff2d2524));
            g.fillEllipse(135+leds[i].x/1.4f-1.5f,214+leds[i].y/1.4f-1.5f,3.f,3.f);
        }
        float bend=jlimit(-1.f,1.f,synth.panelBend->get()+synth.lastMidiBend.load());
        float modulation=jlimit(0.f,1.f,synth.panelMod->get()+synth.lastMidiMod.load());
        if(std::abs(bend)>.005f || modulation>.005f){g.setColour(Colour(0xffe89449));g.fillEllipse(197+16*bend,506-8*modulation,5,5);}
        for(bool b:{false,true})for(int i=0;i<61;++i)if(black[i]==b && synth.down[i+36].load()>0){
            Graphics::ScopedSaveState saved(g);
            if(!b)for(int j=0;j<61;++j)if(black[j])g.excludeClipRegion(keys[j].toNearestInt());
            g.setColour(Colour(0xffff242a));g.fillRoundedRectangle(keys[i],1.f);
        }
        g.setColour(Colour(0xff222226));g.fillRect(135,542,816,37);
    }
        void mouseMove(const MouseEvent& e) override {
        auto p=panelPoint(e);
        for(auto& f:faders) if(std::abs(p.x-f.x)<6 && p.y>=f.y-2 && p.y<=f.y+37){
            auto* v=synth.controls[paramIndex(f)];
            info.setText(v->getName(64)+"    "+String(v->get()),dontSendNotification);return;
        }
        if(status.isNotEmpty())info.setText(status,dontSendNotification);
    }
    void mouseDown(const MouseEvent& e) override {
        auto p=panelPoint(e);
        if(p.y>=384&&p.y<=411&&p.x>=393&&p.x<=572){togglePresets();return;}
        if(p.x>=355&&p.x<=379&&p.y>=375&&p.y<=418){
            synth.setCurrentProgram(jlimit(0,63,synth.getCurrentProgram()+(p.y<397?1:-1)));return;
        }
        if(p.y>=426 && p.x>=256 && p.x<=906){playing=true;play(hitKey(p));return;}
        if(p.x>172&&p.x<227&&p.y>486&&p.y<530){bending=true;modAtGrab=synth.panelMod->get();synth.panelBend->beginChangeGesture();synth.panelMod->beginChangeGesture();performance(p);return;}
        if(p.y>=375&&p.y<=418&&p.x>=668&&p.x<807){
            int n=jlimit(0,7,int((p.x-668)/17.4f));int old=synth.slot.load();
            synth.setCurrentProgram(p.y<397?n*8+(old%8):(old/8)*8+n);return;
        }
        auto cycle=[&](int offset){
            auto* param=synth.controls[96+72*tone+offset];
            int next=(param->get()+1)%(int(param->convertFrom0to1(1))+1);
            editToneValue(offset,next);
            selected=offset;notify(param->getName(40)+"   "+String(next));
        };
        if(p.x>=417&&p.x<458&&((p.y>=247&&p.y<=286)||(p.y>=310&&p.y<=349))){
            int part=p.x<432?5:p.x<444?6:7;cycle(part+(p.y>=310?6:0));return;
        }
        if(p.y>=310&&p.y<=349){
            if(p.x>=623&&p.x<=645){cycle(36);return;}
            if(p.x>=701&&p.x<=719){cycle(41);return;}
            if(p.x>=780&&p.x<=800){cycle(55);return;}
            if(p.x>=845&&p.x<=864){cycle(60);return;}
            if(p.x>=518&&p.x<=534){cycle(p.y<331?22:21);return;}
        }
        if(p.x>=465&&p.x<487&&p.y>=306&&p.y<=355){
            int id=p.y<331?17:18; selected=id;
            PopupMenu menu;auto* param=synth.controls[96+72*tone+id];
            int center=id==17?48:50;
            for(int i=0;i<=2*center;++i)menu.addItem(i+1,String(i-center),true,i==param->get());
            auto safe=Component::SafePointer<Faceplate>(this);
            menu.showMenuAsync(PopupMenu::Options(),[safe,id](int n){if(safe&&n)safe->editToneValue(id,n-1);});return;
        }
        auto px=(p.x-135.f)*1.4f, py=(p.y-214.f)*1.4f;
        auto hit=[&](float x,float y){return std::abs(px-x)<10 && std::abs(py-y)<12;};
        if(hit(191,124)){activeMode=!activeMode;syncActiveTone();notify(activeMode?"Active: choose tones to edit":"Layer: choose tones to play");return;}
        const Point<float> layerKeys[]={{167,65},{191,55},{178,97},{203,87}};
        for(int i=0;i<4;++i)if(hit(layerKeys[i].x,layerKeys[i].y)){
            if(e.mods.isAltDown()){synth.changeTone(-1,i);notify("Tone initialized");return;}
            if(e.mods.isCtrlDown()){synth.changeTone(tone,i);notify("Tone copied");return;}
            auto* v=synth.controls[activeMode?34:33];v->beginChangeGesture();
            int mask=activeMode && !e.mods.isShiftDown() ? (1<<i) : (v->get()^(1<<i));
            v->setValueNotifyingHost(v->convertTo0to1(mask));v->endChangeGesture();
            tone=i;syncActiveTone();notify("Tone "+String::charToString(char(65+i))+(v->get()&(1<<i)?" on":" off"));return;
        }
        if(hit(969,235)){compareHeld=true;synth.compare(true);notify("Compare: play the stored sound");return;}
        if(hit(969,268)||hit(993,268)){togglePresets();return;}
        if(hit(993,235)){
            PopupMenu menu;for(int i=0;i<64;++i)menu.addItem(i+1,"Copy into "+String(i/8+1)+String(i%8+1)+"  "+synth.getProgramName(i),i!=synth.getCurrentProgram());
            auto safe=Component::SafePointer<Faceplate>(this);
            menu.showMenuAsync(PopupMenu::Options(),[safe](int id){if(safe && id){
                auto& inst=safe->synth;const ScopedLock lock(inst.getCallbackLock());inst.capture();
                inst.bank[id-1]=inst.bank[inst.getCurrentProgram()];inst.setCurrentProgram(id-1);safe->notify("Copied patch");
            }});return;
        }
        if(hit(312,175)){cycle(0);return;}
        if(hit(297,151)){cycle(1);return;}
        if(hit(824,160)){cycle(41);return;}
        if(hit(586,185)){cycle(14);return;}
        if(hit(586,148)){
            auto* param=synth.controls[96+72*tone+16];PopupMenu waves;
            for(int i=0;i<108;++i)waves.addItem(i+1,waveName[i],true,param->get()==i);
            auto safe=Component::SafePointer<Faceplate>(this);
            waves.showMenuAsync(PopupMenu::Options(),[safe](int n){if(safe&&n)safe->editToneValue(16,n-1);});return;
        }
        if(p.y>240&&p.y<294&&p.x>162&&p.x<237){
            tone=jlimit(0,3,int((p.x-162)/18.5f));auto* v=synth.controls[33];
            if(e.mods.isShiftDown()){v->beginChangeGesture();v->setValueNotifyingHost(v->convertTo0to1(v->get()^(1<<tone)));v->endChangeGesture();}
            notify("Edit tone "+String::charToString(char('A'+tone))+"   /   Shift-click toggles layer");return;
        }
        for(size_t i=0;i<faders.size();++i){
            auto& f=faders[i];if(std::abs(p.x-f.x)>5.8f||p.y<f.y-2||p.y>f.y+37)continue;
            drag=int(i);if(f.tone==-1)selected=f.offset;
            gesture.clear();
            if(f.tone==-1 && activeMode){
                for(int t=0;t<4;++t)if(synth.controls[34]->get()&(1<<t))gesture.push_back(synth.controls[96+72*t+f.offset]);
            }else gesture.push_back(synth.controls[paramIndex(f)]);
            for(auto* target:gesture)target->beginChangeGesture();
            slide(p);return;
        }
    }
    void mouseDrag(const MouseEvent& e) override {auto p=panelPoint(e);if(playing)play(hitKey(p));else if(bending)performance(p);else slide(p);}
    void mouseUp(const MouseEvent&) override {
        if(compareHeld){compareHeld=false;synth.compare(false);notify("Edited sound");}
        for(auto* target:gesture)target->endChangeGesture();gesture.clear();
        if(bending){performance({200,509});synth.panelBend->endChangeGesture();synth.panelMod->endChangeGesture();}bending=false;drag=-1;playing=false;play(-1);
    }
};
AudioProcessorEditor* Instrument::createEditor(){return new Faceplate(*this);}








