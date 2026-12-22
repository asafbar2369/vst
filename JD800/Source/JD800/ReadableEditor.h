#include "WaveNames.h"
#pragma once
class ReadableEditor final: public Component, private Timer {
    struct Row final: Component {
        Label label; Slider value; AudioParameterInt& param;
        Row(AudioParameterInt& p,int id):param(p){
                        label.setText(p.getName(80),dontSendNotification);
            if(id>=96 && (id-96)%72==16){
                value.textFromValueFunction=[](double x){int n=roundToInt(x);return String(n+1).paddedLeft('0',3)+(n<108?"  "+String(waveName[n]):"");};
                value.valueFromTextFunction=[](const String& s){return double(s.getIntValue()-1);};
            }
            label.setFont(FontOptions(16.f));label.setColour(Label::textColourId,Colours::white);
            addAndMakeVisible(label);addAndMakeVisible(value);
            value.setName(p.getName(80));value.setTitle(p.getName(80));
            value.setRange(p.convertFrom0to1(0),p.convertFrom0to1(1),1);
            value.setSliderStyle(Slider::LinearHorizontal);value.setTextBoxStyle(Slider::TextBoxRight,false,((id>=96 && (id-96)%72==16)?152:66),28);
            value.setColour(Slider::trackColourId,Colour(0xffdb9659));value.setColour(Slider::thumbColourId,Colour(0xffffddbd));
            value.onDragStart=[this]{param.beginChangeGesture();};value.onDragEnd=[this]{param.endChangeGesture();};
            value.onValueChange=[this]{param.setValueNotifyingHost(param.convertTo0to1(float(value.getValue())));};
            sync();
        }
        void sync(){if(!value.isMouseButtonDown())value.setValue(param.get(),dontSendNotification);}
        void resized() override{
            auto r=getLocalBounds().reduced(10,3);label.setBounds(r.removeFromLeft(std::min(270,r.getWidth()/2)));value.setBounds(r);
        }
    };
    Instrument& synth;ComboBox group,tones,patches;TextEditor name;TextButton rename{"Rename"};Viewport view;Component content;
    OwnedArray<Row> rows;int bankSlot=-1;
    void refreshPatch(){
        bankSlot=synth.getCurrentProgram();
        patches.setSelectedId(bankSlot+1,dontSendNotification);
        name.setText(synth.getProgramName(bankSlot),false);
    }
    void timerCallback()override{if(bankSlot!=synth.getCurrentProgram())refreshPatch();for(auto* r:rows)r->sync();}
    void rebuild(){
        rows.clear();int tone=tones.getSelectedId()-1;
        auto append=[&](int id){if(auto* p=synth.controls[id]){auto* row=rows.add(new Row(*p,id));content.addAndMakeVisible(row);}};
        auto range=[&](int lo,int hi){for(int i=lo;i<=hi;++i)append(i);};
        int g=group.getSelectedId();
        if(g==1)range(16,49);
        else if(g==9)range(50,94);
        else{
            static constexpr int start[]={0,0,0,2,14,27,36,44,55};
            static constexpr int last[]={0,0,1,13,26,35,43,54,71};
            int base=96+72*tone;range(base+start[g],base+last[g]);
        }
        view.setViewPosition(0,0);resized();
    }
public:
    ReadableEditor(Instrument& p,int t):synth(p){
        for(Component* c:std::initializer_list<Component*>{&group,&tones,&patches,&name,&rename,&view})addAndMakeVisible(c);
        group.addItemList({"Patch & performance","Tone common","LFO 1 & 2","Wave generator","Pitch envelope","Filter","Filter envelope","Amplifier & envelope","Effects"},1);
        group.setSelectedId(4,dontSendNotification);group.setTitle("Parameter section");
        tones.addItemList({"Tone A","Tone B","Tone C","Tone D"},1);tones.setSelectedId(t+1,dontSendNotification);tones.setTitle("Edit tone");
        for(int i=0;i<64;++i)patches.addItem("Patch "+String(i/8+1)+String(i%8+1)+"  "+synth.getProgramName(i),i+1);
        patches.setTitle("Patch memory");name.setTitle("Patch name");name.setInputRestrictions(16," !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~");
        rename.onClick=[this]{synth.changeProgramName(bankSlot,name.getText());refreshPatch();};
        name.onReturnKey=[this]{rename.triggerClick();};
        patches.onChange=[this]{synth.setCurrentProgram(patches.getSelectedId()-1);refreshPatch();};
        group.onChange=tones.onChange=[this]{rebuild();};view.setViewedComponent(&content,false);
        refreshPatch();rebuild();startTimerHz(12);
    }
    ~ReadableEditor()override{view.setViewedComponent(nullptr,false);}
    void paint(Graphics& g)override{g.fillAll(Colour(0xff232429));}
    void resized()override{
        auto r=getLocalBounds().reduced(12,8);auto strip=r.removeFromTop(36);
        group.setBounds(strip.removeFromLeft(195).reduced(2));tones.setBounds(strip.removeFromLeft(93).reduced(2));
        patches.setBounds(strip.removeFromLeft(200).reduced(2));rename.setBounds(strip.removeFromRight(90).reduced(2));name.setBounds(strip.reduced(2));
        r.removeFromTop(4);view.setBounds(r);content.setSize(std::max(1,r.getWidth()-18),rows.size()*38);
        for(int i=0;i<rows.size();++i)rows[i]->setBounds(0,38*i,content.getWidth(),38);
    }
};




