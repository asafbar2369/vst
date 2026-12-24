// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
// Shared editor surfaces. Everything operates on the live Lemus machine.
struct Ivory final: MidiKeyboardComponent {
    explicit Ivory(MidiKeyboardState& state):MidiKeyboardComponent(state,horizontalKeyboard){
        setAvailableRange(36,96);setScrollButtonsVisible(false);setBlackNoteLengthProportion(.63f);
        setBlackNoteWidthProportion(.6f);setColour(whiteNoteColourId,Colour(0xff1b191a));
    }
    void drawWhiteNote(int,Graphics& g,Rectangle<float> r,bool down,bool over,Colour,Colour)override{
        r=r.reduced(.66f,.2f);float h=r.getHeight();
        ColourGradient ivory(Colour(0xff867c71),0,0,Colour(0xffb2ab9e),0,h,false);
        ivory.addColour(.13,Colour(0xffe0d9ca));ivory.addColour(.72,Colour(0xfff3efe4));
        ivory.addColour(.946,Colour(0xfffbf8ef));ivory.addColour(.955,Colour(0xffc0b5a9));
        g.setGradientFill(ivory);g.fillRoundedRectangle(r,2);
        g.setColour(Colours::black.withAlpha(.13f));g.fillRect(r.getX(),0.f,1.7f,h);
        if(down||over){g.setColour(Colour(0xfff48b36).withAlpha(down?.52f:.14f));g.fillRoundedRectangle(r,2);}
        if(down){g.setColour(Colour(0xffff5226));g.fillRect(r.removeFromBottom(6));}
    }
    void drawBlackNote(int,Graphics& g,Rectangle<float> r,bool down,bool over,Colour)override{
        for(int i=7;i>0;--i){g.setColour(Colours::black.withAlpha(.055f));g.fillRoundedRectangle(r.expanded(i*.52f,0).translated(1.f,i*.7f),3);}
        ColourGradient grad(Colour(0xff070608),r.getX(),0,Colour(0xff0d0b0d),r.getRight(),0,false);
        grad.addColour(.22,Colour(0xff353335));grad.addColour(.77,Colour(0xff211e20));
        g.setGradientFill(grad);g.fillRoundedRectangle(r,2);
        auto face=r.reduced(2,0).withTrimmedBottom(r.getHeight()*.09f);
        ColourGradient f(Colour(0xff101012),0,0,Colour(down?0xffa14820:over?0xff565154:0xff38373a),0,r.getHeight(),false);
        f.addColour(.8,Colour(0xff1c1b1e));g.setGradientFill(f);g.fillRoundedRectangle(face,2);
        g.setColour(down?Colour(0xffffa34d):Colour(0xff898585));g.fillRect(face.removeFromBottom(1.5f));
    }
};
class Designer final:public Component,private Timer,private ListBoxModel {
    Instrument& dev;
    const Colour bg{0xff121416},sheet{0xff202428},light{0xffedece4},quiet{0xffa7b1b6},orange{0xfff6aa55};
    ListBox list;
    TextEditor search,name;
    ComboBox waves;
    Ivory keys;
    std::vector<int> rows,ids;
    std::vector<std::unique_ptr<TextButton>> buttons;
    std::array<Slider,32> controls;
    int tab=0,tone=0,slot=-1,seenMask=-1,part=-1;
    Patch clip{};
    std::array<Byte,keyStride> keyClip{};
    bool hasKey=false;
    static constexpr int tabs=9;
    std::array<Byte,72> toneClip{};
    bool hasClip=false,hasTone=false,busy=false;
    String notice;
    uint32 until=0;
    std::function<void(int)> io;
    int value(int i)const{return dev.read(i);}
    bool special()const{return dev.store.special();}
    // The patch slot, or the key of the Special Part, and a number that tells the two apart.
    int current()const{return special()?dev.store.key.load():value(384);}
    int seen()const{return special()?1000+dev.store.key.load():value(384);}
    String title(int i)const{return special()?dev.store.keyName(i):dev.store.name(i);}
    int startValue(int id)const{
        id=dev.target(id);
        if(id>=setupID){static const Special s=initialSpecial();return s[id-setupID];}
        return dev.par[id]?roundToInt(dev.par[id]->getDefaultValue()*maximum(id)):0;
    }
    int base()const{return 96+tone*72;}
    void write(int i,int n){
        dev.gesture(i,true);dev.write(i,n);dev.gesture(i,false);
    }
    void go(int n){
        if(special()){dev.store.key=(n+specialKeys)%specialKeys;timerCallback();return;}
        write(384,(n+64)%64);dev.updateHostDisplay(AudioProcessorListener::ChangeDetails().withProgramChanged(true));
        timerCallback();
    }
    void status(String s){notice=s;until=Time::getMillisecondCounter()+2400;repaint();}
    void refreshList(){
        rows.clear();auto q=search.getText().trim();
        for(int i=0;i<(special()?specialKeys:64);++i)if((number(i)+" "+title(i)).containsIgnoreCase(q))rows.push_back(i);
        list.updateContent();list.repaint();
        for(int i=0;i<int(rows.size());++i)if(rows[i]==current())list.scrollToEnsureRowIsOnscreen(i);
    }
    String number(int n)const{return special()?noteName(36+n):String(11+10*(n/8)+n%8);}
    int getNumRows()override{return int(rows.size());}
    void paintListBoxItem(int row,Graphics& g,int w,int h,bool)override{
        if(!isPositiveAndBelow(row,int(rows.size())))return;
        int i=rows[row];bool active=i==current();
        g.fillAll(active?Colour(0xff503621):(row%2?sheet:Colour(0xff1d2023)));
        if(active){g.setColour(orange);g.fillRect(0,0,3,h);}
        g.setFont(Font(FontOptions(14,Font::bold)));g.setColour(orange);g.drawText(number(i),12,0,30,h,Justification::centredLeft);
        g.setColour(active?Colours::white:light);g.drawText(title(i),47,0,w-53,h,Justification::centredLeft);
    }
    void listBoxItemClicked(int row,const MouseEvent&)override{if(isPositiveAndBelow(row,int(rows.size())))go(rows[row]);}
    void returnKeyPressed(int row)override{if(isPositiveAndBelow(row,int(rows.size())))go(rows[row]);}
    void pickTone(int k){if(special())return;tone=k;write(34,1<<k);seenMask=1<<k;rebuild();}
    void rebuild(){
        ids.clear();
        auto range=[&](int a,int b){for(;a<=b;++a)if(label(a).isNotEmpty())ids.push_back(a);};
        int b=base();
        switch(tab){
          case 0:range(b,b+13);range(b+17,b+26);break;
          case 1:range(b+27,b+35);range(25,special()?27:32);range(385,386);break;
          case 2:range(b+36,b+54);break;
          case 3:range(b+55,b+71);break;
          case 4:if(special())range(25,27);else range(16,32);range(35,41);range(385,386);break;
          case 5:range(50,50);range(52,55);range(60,76);break;
          case 6:if(!dev.store.multi()){range(51,51);range(56,59);}range(77,94);break;
          case 7:{
            range(modeID,systemID+5);
            const int part=value(partID);
            if(part<5){range(programID+part,programID+part);range(partsID+6*part,partsID+6*part+5);}
            range(partsID+30,partsID+32);break;
          }
          default:
            range(setupID+keyAt(dev.store.key)+10,setupID+keyAt(dev.store.key)+14);
            range(setupID,setupID+9);range(partsID+30,partsID+32);break;
        }
        busy=true;
        for(int j=0;j<int(controls.size());++j){
            auto& c=controls[j];c.setVisible(j<int(ids.size()));
            if(j<int(ids.size())){
                int id=ids[j];c.setRange(0,maximum(id),1);c.setValue(value(id),dontSendNotification);
                c.setDoubleClickReturnValue(true,startValue(id));
                c.setName(label(dev.target(id)));c.setTooltip(label(dev.target(id)));
            }
        }
        busy=false;repaint();
    }
    String format(int id)const{
        int v=value(id),k=id>=96 && id<384?(id-96)%72:-1;
        if(id>=modeID)return valueText(id,v);
        if(id==385)return String(v-100)+" ct";
        if(id==386)return String(v)+" %";
        if(maximum(id)==1)return v?"ON":"OFF";
        if(id==77 || id==79 || id==81 || id==86)return String(FX::tapTime(v)*1000.f,1)+" ms";
        if(id==84 || id==64)return String(.1*(1+v),1)+" Hz";
        if(id==83 || id==87)return String(2*v-98)+" %";
        if(id==93)return String(FX::decay(v,value(89)),3)+" s";
        if(id==89)return StringArray{"Room 1","Room 2","Hall 1","Hall 2","Hall 3","Hall 4","Gate","Reverse","Flying 1","Flying 2"}[v%10];
        if(id==36||id==39||id==41)return String(v-15)+" dB";
        if(k==5 || k==11)return StringArray{"Triangle","Saw","Square","S & H","Random"}[v%5];
        if(k==36)return StringArray{"HPF","BPF","LPF"}[v%3];
        if(k==17)return String(v-48)+" st";
        if(k==18)return String(v-50)+" ct";
        if(k==29 || k==46 || k==57 || k==64)return String(v-10);
        if((k>=23&&k<=28)||k==30||k==32||k==35||k==40||(k>=42&&k<=45)||k==59||(k>=61&&k<=63))return String(v-50);
        return String(v);
    }
    void timerCallback()override{
        if(int32_t(Time::getMillisecondCounter()-until)>0)notice.clear();
        int s=seen(),mask=special()?1:value(34);
        // The MULTI page follows the current Part.
        const int shown=value(modeID)*8+value(partID);
        if(shown!=part){part=shown;slot=-1;}
        if(slot!=s || mask!=seenMask){
            if(slot!=s){slot=s;refreshList();}
            seenMask=mask;
            if(!(mask&(1<<tone))){tone=0;while(tone<3 && mask && !(mask&(1<<tone)))++tone;}
            rebuild();
        }
        if(!name.hasKeyboardFocus(true) && name.getText()!=title(current())){
            name.setInputRestrictions(special()?10:16);
            name.setText(title(current()),false);refreshList();
        }
        for(int i=0;i<4;++i){
            buttons[i]->setEnabled(!special() || i==0);buttons[i+4]->setEnabled(!special());
            buttons[i]->setToggleState(i==tone,dontSendNotification);
            buttons[i+4]->setToggleState((value(33)&(1<<i))!=0,dontSendNotification);
        }
        for(int i=0;i<tabs;++i)buttons[i+8]->setToggleState(i==tab,dontSendNotification);
        busy=true;
        for(int i=0;i<int(ids.size());++i)if(!controls[i].isMouseButtonDown())controls[i].setValue(value(ids[i]),dontSendNotification);
        waves.setSelectedId(value(base()+14)||value(base()+15)?0:value(base()+16)+1,dontSendNotification);
        busy=false;repaint();
    }
    void add(String s,int x,int y,int w,int h,std::function<void()> action){
        auto b=std::make_unique<TextButton>(s);
        b->onClick=std::move(action);b->setBounds(x,y,w,h);
        b->setColour(TextButton::buttonColourId,Colour(0xff34393e));b->setColour(TextButton::textColourOffId,light);
        b->setColour(TextButton::buttonOnColourId,orange);b->setColour(TextButton::textColourOnId,bg);
        addAndMakeVisible(*b);buttons.push_back(std::move(b));
    }
public:
    std::vector<int> shownIds()const{return ids;}
    explicit Designer(Instrument& d,std::function<void(int)> files):dev(d),keys(d.keys),io(std::move(files)){
        setSize(1130,700);
        for(int i=0;i<4;++i)add(String::charToString(juce_wchar('A'+i)),318+i*40,87,36,28,[this,i]{pickTone(i);});
        for(int i=0;i<4;++i)add(String::charToString(juce_wchar('A'+i)),564+i*40,87,36,28,[this,i]{write(33,value(33)^(1<<i));});
        StringArray titles{"WG / LFO","PITCH","TVF","TVA","COMMON","EFFECTS A","EFFECTS B","MULTI","SPECIAL"};
        for(int i=0;i<tabs;++i)add(titles[i],256+i*95,174,91,30,[this,i]{
            tab=i;
            // The settings of a key exist only while the Special Part is the current Part.
            if(i==8 && !special()){write(modeID,1);write(partID,specialPart);}
            rebuild();timerCallback();
        });
        add("<",255,22,35,35,[this]{go(current()-1);});
        add(">",297,22,35,35,[this]{go(current()+1);});
        add("INIT",641,22,62,35,[this]{dev.initPatch();tab=0;pickTone(0);status("Initialized");});
        add("Undo",711,22,64,35,[this]{dev.undoReset();refreshList();});
        add("Factory",783,22,76,35,[this]{dev.restoreFactory();refreshList();});
        add("Copy patch",868,22,111,35,[this]{
            if(special()){for(int i=0;i<keyStride;++i)keyClip[i]=dev.store.setup[keyAt(current())+i];hasKey=true;status("Key copied");return;}
            dev.store.get(value(384),clip);hasClip=true;status("Patch copied. Select a destination and paste.");});
        add("Paste patch",987,22,125,35,[this]{
            if(special()){
                if(!hasKey){status("Copy a key first");return;}
                Special s;dev.store.getSetup(s);std::copy(keyClip.begin(),keyClip.end(),s.begin()+keyAt(current()));
                dev.replaceKey(s);refreshList();status("Key pasted");return;
            }
            if(hasClip){dev.replacePatch(clip);refreshList();status("Patch pasted");}else status("Copy a patch first");});
        add("Copy tone",752,87,106,28,[this]{for(int i=0;i<72;++i)toneClip[i]=Byte(value(base()+i));hasTone=true;status("Tone copied");});
        add("Paste tone",864,87,107,28,[this]{
            if(hasTone && special()){
                Special s;dev.store.getSetup(s);std::copy(toneClip.begin(),toneClip.end(),s.begin()+keyAt(current())+keyHead);
                dev.replaceKey(s);status("Tone pasted");return;
            }
            if(hasTone){Patch p;dev.store.get(value(384),p);std::copy(toneClip.begin(),toneClip.end(),p.data()+base());dev.replacePatch(p);status("Tone pasted");}else status("Copy a tone first");});
        add("Name",556,22,70,35,[this]{name.grabKeyboardFocus();name.selectAll();});
        add("Open SYX",14,603,104,33,[this]{io(0);});
        add("Save SYX",124,603,104,33,[this]{io(1);});
        add("Export bank",14,644,104,36,[this]{io(2);});
        add("Backup all",124,644,104,36,[this]{io(3);});
        add("Panic",987,87,125,28,[this]{dev.keys.allNotesOff(1);++dev.store.resetID;});
        for(auto* t:{&search,&name}){
            addAndMakeVisible(*t);t->setFont(Font(FontOptions(16)));
            t->setColour(TextEditor::backgroundColourId,Colour(0xff0e0f11));t->setColour(TextEditor::textColourId,orange);
            t->setColour(TextEditor::focusedOutlineColourId,orange);t->setColour(TextEditor::outlineColourId,Colour(0xff34393e));
        }
        name.setBounds(343,22,207,35);name.setInputRestrictions(16);
        name.onReturnKey=[this]{name.giveAwayKeyboardFocus();};
        name.onTextChange=[this]{if(slot==seen() && name.hasKeyboardFocus(true)){
            if(special())dev.nameKey(current(),name.getText());else dev.changeProgramName(slot,name.getText());dev.updateHostDisplay();list.repaint();}};
        search.setBounds(14,63,214,32);search.setTextToShowWhenEmpty("Find by name or number",quiet);search.onTextChange=[this]{refreshList();};
        list.setModel(this);list.setRowHeight(30);list.setBounds(14,108,214,482);list.setColour(ListBox::backgroundColourId,bg);addAndMakeVisible(list);
        waves.setBounds(320,129,290,30);
        for(int i=0;i<108;++i)waves.addItem(String(i+1).paddedLeft('0',3)+"    "+String(dev.e.waves.names[i]),i+1);
        waves.onChange=[this]{if(!busy && waves.getSelectedId()>0){
            write(base()+16,waves.getSelectedId()-1);}};
        waves.setColour(ComboBox::textColourId,orange);waves.setColour(ComboBox::backgroundColourId,sheet);addAndMakeVisible(waves);
        for(int j=0;j<int(controls.size());++j){
            auto& c=controls[j];addChildComponent(c);
            c.setSliderStyle(Slider::LinearHorizontal);c.setTextBoxStyle(Slider::NoTextBox,false,0,0);
            c.setColour(Slider::thumbColourId,orange);c.setColour(Slider::trackColourId,Colour(0xffb67942));
            c.setBounds(264+285*(j/9),235+(j%9)*39,254,20);
            c.onValueChange=[this,j]{if(!busy && j<int(ids.size()))write(ids[j],roundToInt(controls[j].getValue()));};
        }
        keys.setBounds(257,584,853,98);keys.setKeyWidth(853.f/36.f);addAndMakeVisible(keys);
        timerCallback();startTimerHz(12);
    }
    ~Designer()override{stopTimer();list.setModel(nullptr);}
    String context()const{
        if(tab==5 && dev.store.multi())return "Group A effects sound in Single mode only";
        if(tab==6 && dev.store.multi())return "Multi effects, shared by all Parts";
        if(special())return "Special Part    /    "+number(current())+"    /    "+title(current());
        const String where=dev.store.multi()?"Part "+String(value(partID)+1)+"    /    ":String();
        return where+"Patch "+number(value(384))+"    /    Tone "+String::charToString(juce_wchar('A'+tone))+"    /    "+String(rows.size())+" patches";
    }
    void paint(Graphics& g)override{
        g.fillAll(bg);g.setColour(sheet);g.fillRect(0,0,241,700);g.fillRect(242,0,888,72);
        auto line=[&](String s,int x,int y,int w,int h,float px,Colour c){
            g.setColour(c);g.setFont(Font(FontOptions(px,Font::bold)));g.drawText(s,x,y,w,h,Justification::centredLeft,true);
        };
        line("JD-800",16,12,127,37,27,light);line(special()?"KEYS":"PATCHES",136,16,87,30,14,orange);
        line("EDIT",258,87,57,28,13,quiet);line("LAYER",501,87,60,28,13,quiet);
        line("WAVE",258,129,60,30,13,quiet);
        line(notice.isEmpty()?context():notice,633,129,475,30,15,orange);
        for(int i=0;i<int(ids.size());++i){
            int x=260+(i/9)*285,y=215+(i%9)*39;
            line(label(dev.target(ids[i])),x+10,y,174,20,14,light);line(format(ids[i]),x+188,y,82,20,14,orange);
        }
        if(tab==1||tab==2||tab==3){
            int i=base()+(tab==1?27:tab==2?44:62);
            int start=tab==1?4:3;
            auto yy=[&](int a){return 528.f-122.f*float(a)*.01f;};
            line("ENVELOPE",842,359,192,26,14,quiet);
            Path path;float x=842;path.startNewSubPath(x,yy(tab==1?value(i+3):0));
            for(int j=0;j<(tab==1?3:4);++j){
                int t=i+start+2*j-(tab==1 && j==2?1:0);
                x+=14+.36f*value(t);float y=yy(tab==1 && j==1?50:tab==3 && j==3?0:value(t+1));
                path.lineTo(x,y);if(j==(tab==1?1:2)){x+=42;path.lineTo(x,y);}
            }
            g.setColour(orange);g.strokePath(path,PathStrokeType(2.f));
        }
    }
};
struct DesignWindow final:DocumentWindow{
    DesignWindow(Instrument& d,std::function<void(int)> io,bool native=true):DocumentWindow("Roland JD-800   /   Patch editor",Colour(0xff191c20),DocumentWindow::closeButton,native){
        setUsingNativeTitleBar(true);setContentOwned(new Designer(d,std::move(io)),true);centreWithSize(getWidth(),getHeight());
    }
    void closeButtonPressed()override{setVisible(false);}
};
