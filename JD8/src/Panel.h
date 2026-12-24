// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
class Panel final:public AudioProcessorEditor,private Timer,public FileDragAndDropTarget {
    using Rect=Rectangle<float>;
    struct Zone {Rect box;int id;int arg;};
    Instrument& dev;
    Ivory keyboard;
    std::unique_ptr<DesignWindow> studio;
    std::vector<Zone> zones;
    std::unique_ptr<FileChooser> chooser;
    std::vector<int> drag;
    int tone=0,page=0,focus=37,bank=0,slotSeen=-1,dragStart=0;
    int editSeen=-1;
    bool bending=false;
    float fromY=0;
    String message;
    uint32 expiry=0;
    const Colour ink{0xff202125},silver{0xffe2dfd8},amber{0xffffb055},red{0xffff542e};
    void editWindow(){
        if(!studio)studio=std::make_unique<DesignWindow>(dev,[this](int a){file(a);});
        studio->setVisible(true);studio->toFront(true);
    }
    int index(int offset)const{return 96+72*tone+offset;}
    int val(int i)const{return dev.store.read(i);}
    static void box(Graphics& g,Rect r,Colour c,float round=2){
        g.setColour(c);g.fillRoundedRectangle(r,round);
    }
    static void txt(Graphics& g,Rect r,const String& s,float size,Colour c,bool bold=false){
        g.setColour(c);g.setFont(Font(FontOptions(size,bold?Font::bold:Font::plain)));
        g.drawText(s,r,Justification::centred,true);
    }
    void lamp(Graphics& g,float x,float y,bool on){
        g.setColour(Colour(0xff191819));g.fillEllipse(x-3.7f,y-3.7f,7.4f,7.4f);
        if(on){g.setGradientFill(ColourGradient(red.withAlpha(.85f),x,y,red.withAlpha(0.f),x+10,y,true));g.fillEllipse(x-10,y-10,20,20);}
        g.setColour(on?red:Colour(0xff401f1d));g.fillEllipse(x-2.8f,y-2.8f,5.6f,5.6f);
        if(on){g.setColour(amber);g.fillEllipse(x-1.5f,y-2,3,3);}
    }
    void button(Graphics& g,Rect r,String s,int id,int arg=0,bool active=false){
        zones.push_back({r,id,arg});
        box(g,r.expanded(1,1).translated(1,2),Colours::black.withAlpha(.56f),3);
        box(g,r,Colour(0xff100f11));
        ColourGradient cap(Colour(0xff535155),0,r.getY(),Colour(0xff171719),0,r.getBottom(),false);
        cap.addColour(.2,Colour(active?0xff463d37:0xff353337));cap.addColour(.89,Colour(0xff242427));
        g.setGradientFill(cap);g.fillRoundedRectangle(r.reduced(1.2f),2.2f);
        box(g,{r.getX()+2,r.getY()+1,r.getWidth()-4,1},Colour(0xff979299),0);
        txt(g,r,s,11.6f,active?amber:silver,true);
    }
    void section(Graphics& g,float x,float y,float width,String name){
        box(g,{x,y,width,16},Colour(0xff201f21),1);
        box(g,{x,y+16,width,.8f},Colour(0x608d8785),0);
        txt(g,{x,y,width,16},name,11.1f,name.contains("ENV")?amber:silver,true);
    }
    String shown(int i)const{
        int n=val(i);
        if(i==385)return String(n-100)+" ct";if(i>=96 && i<384){
            int a=(i-96)%72;
            if(a==16 && n<108)return String(n+1)+" "+String(dev.e.waves.names[n]);
            if(a==36)return StringArray{"HPF","BPF","LPF"}[n%3];
            if(a==5 || a==11)return StringArray{"TRI","SAW","SQR","S/H","RND"}[n%5];
            if(a==17)return String(n-48);
            if(a==18 || (a>=23 && a<=28) || a==30 || a==32 || a==35 || a==40 || (a>=42 && a<=45) || a==59 || (a>=61 && a<=63))return String(n-50);
        }
        return String(n);
    }
    void slider(Graphics& g,float x,float y,float width,float height,int id,String name,bool palette=false){
        Rect r{x,y,width,height};zones.push_back({r,id,int(palette)});
        float cx=r.getCentreX(),top=y+19,h=height-26;
        txt(g,{x,y+1,width,15},name,10.7f,Colour(0xff272324),true);
        txt(g,{x,y,width,15},name,10.7f,Colour(0xfff6f0e9),true);
        float yy=top+h*(1-limit(float(val(id))/maximum(id),0,1));
        if(!palette && id>=96 && id<384){
            int k=(id-96)%72;
            if(k==16 || k==17 || k==18){
                float radius=std::min(12.f,width*.41f);
                float cy=top+.45f*h;
                g.setColour(ink);g.fillEllipse(cx-radius,cy-radius+2,2*radius,2*radius);
                g.setGradientFill(ColourGradient(Colour(0xff777376),cx,cy-radius,Colour(0xff17171a),cx,cy+radius,false));
                g.fillEllipse(cx-radius,cy-radius,2*radius,2*radius);
                float theta=(float(val(id))/maximum(id)-.5f)*4.9f;
                g.setColour(silver);g.drawLine(cx,cy,cx+.9f*radius*std::sin(theta),cy-.9f*radius*std::cos(theta),1.7f);
                txt(g,{x,cy+radius+4,width,14},String(val(id)-(k==16?-1:k==17?48:50)),11,amber);
                return;
            }
            if(k==36 || k==55 || k==5 || k==11 || k==0 || k==6 || k==12){
                int count=maximum(id)+1;
                for(int j=0;j<count;++j)lamp(g,cx,top+6+10.f*j,j==val(id));
                box(g,{cx-8,top+h-13,16,10},Colours::black);
                box(g,{cx-7,top+h-13,14,7},Colour(0xff39373a));
                return;
            }
        }
        if(maximum(id)==1){
            lamp(g,cx,top+10,val(id)!=0);
            box(g,{cx-9,top+21,18,11},Colours::black);
            box(g,{cx-8,top+21,16,8},Colour(0xff3d3a3c));return;
        }
        box(g,{cx-6,top-2,12,h+6},Colour(0xffaaa3a0));
        box(g,{cx-6,top-3,12,h+6},Colour(0xff302d2e));
        box(g,{cx-2,top-3,4,h+6},Colour(0xff121215));
        for(int i=0;i<=10;++i){
            float w=(i%5==0?5.f:2.f);
            box(g,{cx+7,top+i*h/10,w,1},Colour(0xffb9b6b6),0);
        }
        for(int j=5;j>0;--j)box(g,{cx-8+j*.6f,yy-5+j,16.f,14.f},Colours::black.withAlpha(.17f),2);
        ColourGradient knob(Colour(0xff101013),cx,yy-9,Colour(0xff060608),cx,yy+9,false);
        knob.addColour(.1,Colour(0xff858182));knob.addColour(.24,Colour(0xff484648));knob.addColour(.6,Colour(0xff232224));
        g.setGradientFill(knob);g.fillRoundedRectangle(cx-8,yy-8,16,16,2);
        box(g,{cx-7,yy-1,14,1.7f},(id==index(focus)||palette)?amber:silver,0);
    }
    void group(Graphics& g,float x,float y,float w,String title,int start,String list,bool absolute=false){
        section(g,x,y,w,title);
        auto tokens=StringArray::fromTokens(list," ","");
        float col=w/tokens.size();
        for(int i=0;i<tokens.size();++i)slider(g,x+col*i,y+17,col,99,absolute?start+i:index(start+i),tokens[i]);
    }
    void controls(Graphics& g){
        section(g,265,14,116,"PALETTE");
        for(int k=0;k<4;++k)slider(g,265+k*29.f,31,29,99,96+72*k+focus,String::charToString(juce_wchar('A'+k)),true);
        if(page==0){
            group(g,392,14,164,"LFO  1",2,"Rate Dly Fade Wav Ofs Key");
            group(g,566,14,234,"PITCH ENV",27,"Vel T-V K-F L0 T1 L1 T2 T3 L2");
            group(g,811,14,279,"TVF ENV",44,"Vel T-V K-F T1 L1 T2 L2 T3 Sus T4 L4");
            group(g,1101,14,270,"TVA ENV",62,"Vel T-V K-F T1 L1 T2 L2 T3 Sus T4");
            group(g,265,144,116,"COMMON",0,"Curve Hold");
            group(g,392,144,164,"LFO  2",8,"Rate Dly Fade Wav Ofs Key");
            group(g,566,144,302,"WG",16,"Wave Crs Fine Rnd K-F Bnd Aft L1 L2 Lev Mod");
            group(g,879,144,256,"TVF",36,"Mode Cut Res K-F Aft LFO Dpt Env");
            group(g,1146,144,225,"TVA",55,"Dir Pt Bias Lvl Aft LFO Dpt");
        }else if(page==1){
            group(g,395,14,432,"PATCH   /   KEY RANGE",16,"Level A-lo A-hi B-lo B-hi C-lo C-hi D-lo D-hi",true);
            group(g,840,14,531,"BEND   /   PLAY MODE",25,"Down Up A.T. Solo Legato Porta Mode Time",true);
            group(g,265,144,520,"EQUALIZER",35,"Low Gain Mid Q Gain High Gain",true);
            group(g,800,144,571,"TONE   /   WG",16,"Wave Coarse Fine Random Track Bend A.T. LFO1 LFO2 Lever Mod",false);
        }else{
            group(g,391,14,397,"SEQUENCE   /   SWITCH",50,"SeqA SeqB A1 A2 A3 A4 B1 B2 B3 Mix",true);
            group(g,799,14,150,"DISTORTION",60,"Type Drive Lvl",true);
            group(g,959,14,260,"PHASER",63,"Manual Rate Depth Res Mix",true);
            group(g,1229,14,142,"ENHANCER",75,"Sens Mix",true);
            group(g,265,144,271,"SPECTRUM",68,"1 2 3 4 5 6 Width",true);
            group(g,547,144,310,"DELAY",77,"C Lvl L Lvl R Lvl Feed",true);
            group(g,868,144,223,"CHORUS",84,"Rate Dpt Dly Feed Lvl",true);
            group(g,1102,144,269,"REVERB",89,"Type Pre Early Damp Time Lvl",true);
        }
    }
    void flash(String s){message=s;expiry=Time::getMillisecondCounter()+1900;}
    void browse(bool wave){
        PopupMenu menu;
        const int n=wave?108:64,selected=wave?val(index(16)):val(384);
        for(int i=0;i<n;++i){
            if(i && i%(wave?18:16)==0)menu.addColumnBreak();
            String number=String(wave?i+1:11+i/8*10+i%8).paddedLeft('0',wave?3:2);
            String name=wave?String(dev.e.waves.names[i]):dev.store.name(i);
            menu.addItem(i+1,number+"   "+name,true,i==selected);
        }
        Component::SafePointer<Panel> safe(this);
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(
            localAreaToGlobal(Rectangle<int>(getWidth()/2-20,getHeight()/4,40,10)))
            .withMaximumNumColumns(wave?6:4).withStandardItemHeight(23).withItemThatMustBeVisible(selected+1),
            [safe,wave](int choice){
                if(!safe || !choice)return;
                if(!wave)safe->choose(choice-1);
                else{
                    safe->focus=16;
                    for(int k=0;k<4;++k)if((safe->val(34)|(1<<safe->tone))&(1<<k))
                        safe->set(112+72*k,choice-1);
                }
            });
    }
    void choose(int n){
        set(384,(n+64)%64);
        message.clear();timerCallback();
        dev.updateHostDisplay(AudioProcessorListener::ChangeDetails().withProgramChanged(true));
    }
    void timerCallback()override{
        if(slotSeen!=val(384) || editSeen!=val(34)){
            if(slotSeen!=val(384))bank=val(384)/8;
            slotSeen=val(384);editSeen=val(34);
            int mask=val(34);tone=0;while(tone<3 && mask && !(mask&(1<<tone)))++tone;
        }
        if(int32_t(Time::getMillisecondCounter()-expiry)>0)message.clear();
        repaint(0,0,getWidth(),int(getHeight()*.655));
    }
    void set(int id,int n){
        if(auto* p=dev.par[id]){
            p->beginChangeGesture();p->setValueNotifyingHost(p->normed(n));p->endChangeGesture();
            flash(label(id)+"   "+shown(id));
        }
    }
    void openFile(File f){
        MemoryBlock b;
        if(f.getSize()>2097152 || !f.loadFileAsData(b)){flash("File error");return;}
        auto copy=dev.store.snapshot();
        if(!importDT1((const Byte*)b.getData(),b.getSize(),copy,val(384))){flash("Invalid JD-800 DT1");return;}
        dev.undoSlot=-1;dev.store.load(copy);dev.updateHostDisplay();flash("DT1 loaded");
    }
    void file(int action){
        chooser=std::make_unique<FileChooser>(action==0?"Open patch or bank":"Save SysEx",File(),"*.syx");
        Component::SafePointer<Panel> safe(this);
        chooser->launchAsync(action==0?FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles:
            FileBrowserComponent::saveMode|FileBrowserComponent::warnAboutOverwriting,[safe,action](const FileChooser& c){
                File f=c.getResult();if(!safe || f==File())return;
                if(!action)safe->openFile(f);
                else {
                    auto v=exportDT1(safe->dev.store.snapshot(),action==1?safe->val(384):-1);
                    safe->flash(f.withFileExtension("syx").replaceWithData(v.data(),v.size())?"Saved":"Write failed");
                }
            });
    }
    void end(){
        for(auto i:drag)dev.par[i]->endChangeGesture();drag.clear();
    }
public:
    explicit Panel(Instrument& p):AudioProcessorEditor(&p),dev(p),keyboard(p.keys){
        keyboard.setAvailableRange(36,96);keyboard.setScrollButtonsVisible(false);
        keyboard.setColour(MidiKeyboardComponent::whiteNoteColourId,Colour(0xfff1eee5));
        keyboard.setColour(MidiKeyboardComponent::keyDownOverlayColourId,red.withAlpha(.65f));
        keyboard.setMidiChannel(1);
        addAndMakeVisible(keyboard);setResizable(true,true);setResizeLimits(900,382,2100,890);
        setSize(1330,565);setWantsKeyboardFocus(true);timerCallback();startTimerHz(24);
    }
    ~Panel()override{stopTimer();end();dev.leverX=dev.leverY=0;dev.keys.allNotesOff(1);}
    void resized()override{
        keyboard.setBounds(int(getWidth()*205/1400.f),int(getHeight()*389/594.f),int(getWidth()*1158/1400.f),int(getHeight()*193/594.f));
        keyboard.setKeyWidth(keyboard.getWidth()/36.f);
    }
    void paint(Graphics& g)override{
        zones.clear();
        g.addTransform(AffineTransform::scale(getWidth()/1400.f,getHeight()/594.f));
        g.fillAll(Colour(0xff0b0a0c));
        ColourGradient shell(Colour(0xff938b87),710,4,Colour(0xff353336),710,590,false);
        shell.addColour(.012,Colour(0xffb6afac));shell.addColour(.025,Colour(0xff756e6d));
        shell.addColour(.43,Colour(0xff5d5759));shell.addColour(.463,Colour(0xff332f34));
        shell.addColour(.48,Colour(0xff595559));shell.addColour(.65,Colour(0xff343034));
        shell.addColour(.95,Colour(0xff535053));shell.addColour(.989,Colour(0xff272529));
        g.setGradientFill(shell);g.fillRoundedRectangle(6,4,1388,585,8);
        Path shoulder;shoulder.startNewSubPath(8,6);shoulder.lineTo(214,6);shoulder.lineTo(255,268);shoulder.lineTo(230,378);shoulder.lineTo(8,378);shoulder.closeSubPath();
        g.setGradientFill(ColourGradient(Colour(0xff26242a),20,10,Colour(0xff605c5f),215,305,false));g.fillPath(shoulder);
        g.setColour(Colour(0xff19171a));g.drawLine(214,6,255,268,3);g.setColour(Colour(0xffb4abaa));g.drawLine(216,6,257,268,1.3f);
        for(int y=12;y<580;y+=3)box(g,{9.f,float(y),1381.f,.65f},Colours::white.withAlpha(.023f),0);
        g.setGradientFill(ColourGradient(Colour(0x30fff0de),845,44,Colour(0x001a1416),1150,366,true));
        g.fillRect(260,9,1105,255);
        box(g,{9,269,1383,5},Colour(0xff252529));
        box(g,{10,275,1380,2},Colour(0xffa49ea0));
        for(float x:{15.f,1383.f})for(float y:{17.f,280.f,574.f}){
            g.setColour(Colour(0xff777171));g.fillEllipse(x-4,y-3,8,8);
            g.setColour(Colour(0xff232225));g.fillEllipse(x-4,y-4,8,8);
            g.setColour(Colour(0xff0b0909));g.drawLine(x-2,y-2,x+2,y+2,1.6f);g.drawLine(x+2,y-2,x-2,y+2,1.6f);
        }
        controls(g);
        section(g,25,22,209,"CONTROL");
        for(int i=0;i<3;++i)button(g,{25+71.f*i,47,66,27},StringArray{"TONE","PATCH","EFFECTS"}[i],-1,i,page==i);
        for(int i=0;i<2;++i){
            section(g,25,87+i*78.f,209,i?"ACTIVE   /   EDIT":"LAYER   /   PLAY");
            for(int k=0;k<4;++k){
                float xx=26+53.f*k,yy=116+i*78.f;
                bool on=(val(33+i)&(1<<k))!=0;
                lamp(g,xx+23,yy-7,on);
                button(g,{xx,yy,46,28},String::charToString(juce_wchar('A'+k)),-2-i,k,on);
            }
        }
        button(g,{25,232,211,27},"PATCH EDITOR    /    LIBRARY",-14,0,true);
        g.setColour(silver);g.setFont(Font(FontOptions(21,Font::bold)).withHorizontalScale(1.24f));g.drawText("Roland",35,283,180,21,Justification::centredLeft);
        g.setFont(Font(FontOptions(40,Font::bold)).withHorizontalScale(1.5f));g.drawText("JD-800",34,302,203,39,Justification::centredLeft);
        txt(g,{22,340,199,18},"PROGRAMMABLE   SYNTHESIZER",11.7f,silver,true);
        button(g,{265,291,66,32},"INIT",-4);
        button(g,{338,291,39,32},"<",-5,-1);button(g,{384,291,39,32},">",-5,1);
        button(g,{265,332,66,26},"UNDO",-12,0,dev.undoSlot==val(384));
        button(g,{338,332,85,26},"FACTORY",-13);
        box(g,{441,293,406,65},Colour(0xff888080),4);
        box(g,{441,290,406,66},Colour(0xff100e0e),4);
        box(g,{445,294,398,58},Colour(0xff211f21),3);
        box(g,{454,303,64,41},Colour(0xff130e0f),2);
        int slot=val(384);
        txt(g,{454,303,64,41},String(11+10*(slot/8)+slot%8),29,red,true);
        g.setGradientFill(ColourGradient(Colour(0xffffb752),682,321,Colour(0xffb7601c),855,342,true));g.fillRoundedRectangle(533,303,299,41,2);
        g.setColour(Colour(0x33ffa12b));g.drawRoundedRectangle(531,301,303,45,3,3);
        String status=message.isNotEmpty()?message:dev.store.name(slot)+"   /   "+String::charToString(juce_wchar('A'+tone));
        g.setColour(Colour(0xff301805));g.setFont(Font(FontOptions(Font::getDefaultMonospacedFontName(),15.4f,Font::bold)));
        g.drawText(dev.ready?status:String("PCM unavailable"),542,305,278,19,Justification::centredLeft);
        int selected=val(index(16));
        g.setFont(Font(FontOptions(Font::getDefaultMonospacedFontName(),12.8f,Font::plain)));
        g.drawText("INT "+String(selected+1).paddedLeft('0',3)+" "+(selected<108?String(dev.e.waves.names[selected]):"----")+"    TUNE "+String(val(385)-100),542,323,280,18,Justification::centredLeft);
        zones.push_back({{443,292,402,64},-11,0});
        button(g,{443,359,140,21},"PRESETS   v",-11);
        int wave=val(index(16));
        String waveLabel=wave<108 && !val(index(14)) && !val(index(15))?
            String(wave+1).paddedLeft('0',3)+"   "+String(dev.e.waves.names[wave]):String("Unavailable");
        button(g,{589,359,256,21},"WAVE   "+waveLabel+"   v",-11,1);
        for(int k=0;k<8;++k){
            button(g,{896+k*43.f,296,37,27},String(k+1),-6,k,k==bank);
            button(g,{896+k*43.f,335,37,27},String(k+1),-7,k,k==slot%8);
        }
        txt(g,{893,278,343,16},"BANK",11,silver,true);
        txt(g,{893,364,343,16},"NUMBER",11,silver,true);
        button(g,{1255,293,102,23},"IMPORT",-8);
        button(g,{1255,321,102,23},"WRITE PATCH",-8,1);
        button(g,{1255,349,102,23},"WRITE BANK",-8,2);
        box(g,{199,382,1171,205},Colours::black,3);
        slider(g,17,396,51,103,386,"VOLUME");
        slider(g,67,396,42,103,385,"TUNE");
        for(int k=0;k<2;++k){
            float v=k?dev.peakR.load():dev.peakL.load();
            for(int i=0;i<16;++i)box(g,{107.f+9*k,492.f-i*5.1f,7.f,3.5f},
                20*std::log10(v+1.e-6f)>-48+3*i?(i>13?red:amber):Colour(0xff211c1d),0);
        }
        button(g,{133,408,52,24},"SOLO",28,0,val(28)!=0);
        button(g,{133,440,52,24},"PORT",30,0,val(30)!=0);
        button(g,{133,472,52,24},"PANIC",-9);
        zones.push_back({{22,503,162,75},-10,0});
        txt(g,{23,504,161,14},"MODULATION",11,silver,true);
        box(g,{30,523,147,31},ink);
        box(g,{35,535,137,7},Colours::black);
        float lx=103+dev.leverX.load()*.006f,ly=539-dev.leverY.load()*.095f;
        box(g,{lx-17,ly-9,34,18},Colour(0xff0e0d10),4);
        box(g,{lx-15,ly-8,30,7},Colour(0xff585457),3);
        txt(g,{25,557,155,16},"-       BENDER       +",12,silver,true);
    }
    void mouseDown(const MouseEvent& m)override{
        end();auto pos=m.position*Point<float>(1400.f/getWidth(),594.f/getHeight());
        for(auto z:zones)if(z.box.contains(pos)){
            int a=z.arg;
            switch(z.id){
                case -1:page=a;break;
                case -2:set(33,val(33)^(1<<a));break;
                case -3:{
                    int mask=m.mods.isShiftDown()?val(34)^(1<<a):1<<a;
                    if(mask){set(34,mask);tone=a;while(!(mask&(1<<tone)))tone=(tone+1)%4;}
                    break;
                }
                case -4:dev.initPatch();tone=0;page=0;focus=37;flash("INIT   /   A   /   Syn Saw 1");break;
                case -5:choose(val(384)+a);break;
                case -6:bank=a;break;
                case -7:choose(bank*8+a);break;
                case -8:file(a);break;
                case -9:dev.keys.allNotesOff(1);++dev.store.resetID;break;
                case -10:bending=true;mouseDrag(m);break;
                case -11:browse(a!=0);break;
                case -12:if(dev.undoSlot==val(384)){dev.undoReset();flash("Restored");}else flash("No reset to undo");break;
                case -13:dev.restoreFactory();flash("Factory   /   "+dev.store.name(val(384)));break;
                case -14:editWindow();break;
                default:{
                    if(!dev.par[z.id])return;
                    if(z.id>=96 && z.id<384 && !a){
                        focus=(z.id-96)%72;
                        for(int k=0;k<4;++k)if((val(34)|(1<<tone))&(1<<k))drag.push_back(96+72*k+focus);
                    }else drag.push_back(z.id);
                    if(maximum(z.id)==1 || (!a && z.id>=96 && z.id<384 && maximum(z.id)<=4)){
                        int v=(val(z.id)+1)%(maximum(z.id)+1);for(int i:drag)set(i,v);drag.clear();break;
                    }
                    dragStart=val(z.id);fromY=m.position.y;
                    for(int i:drag)dev.par[i]->beginChangeGesture();
                    flash(label(z.id)+"   "+shown(z.id));break;
                }
            }
            repaint();return;
        }
    }
    void mouseDrag(const MouseEvent& m)override{
        if(bending){
            dev.leverX=jlimit(-8192,8191,roundToInt((1400*m.position.x/getWidth()-103)*135));
            dev.leverY=jlimit(0,127,roundToInt((539-594*m.position.y/getHeight())*4));
            repaint();return;
        }
        for(int i:drag){
            auto* p=dev.par[i];int v=dragStart+roundToInt((fromY-m.position.y)*std::max(.08f,p->top/105.f)*(m.mods.isShiftDown()?.15f:1.f));
            p->setValueNotifyingHost(p->normed(v));flash(label(i)+"   "+shown(i));
        }
    }
    void mouseUp(const MouseEvent&)override{end();bending=false;dev.leverX=dev.leverY=0;repaint();}
    void mouseWheelMove(const MouseEvent& m,const MouseWheelDetails& wheel)override{
        auto pos=m.position*Point<float>(1400.f/getWidth(),594.f/getHeight());
        for(const auto& z:zones)if(z.id==-11 && z.box.contains(pos)){
            int d=wheel.deltaY>0?-1:1;
            if(!z.arg)choose(val(384)+d);
            else{
                int v=(val(index(16))+108+d)%108;focus=16;
                for(int k=0;k<4;++k)if((val(34)|(1<<tone))&(1<<k))set(112+72*k,v);
            }
            return;
        }
        for(const auto& z:zones)if(z.id>=16 && z.box.contains(pos)){
            int v=jlimit(0,maximum(z.id),val(z.id)+(wheel.deltaY>0?1:-1));
            if(z.id>=96 && z.id<384 && !z.arg){
                focus=(z.id-96)%72;
                for(int k=0;k<4;++k)if((val(34)|(1<<tone))&(1<<k))set(96+72*k+focus,v);
            }else set(z.id,v);
            return;
        }
    }
    bool keyPressed(const KeyPress& k)override{
        if(k==KeyPress::leftKey || k==KeyPress::rightKey){choose(val(384)+(k==KeyPress::rightKey?1:-1));return true;}
        return false;
    }
    bool isInterestedInFileDrag(const StringArray& f)override{return f.size()==1 && f[0].endsWithIgnoreCase(".syx");}
    void filesDropped(const StringArray& f,int,int)override{if(isInterestedInFileDrag(f))openFile(File(f[0]));}
};
