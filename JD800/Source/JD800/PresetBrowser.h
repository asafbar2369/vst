#pragma once
class PresetBrowser final : public Component, private ListBoxModel {
    Instrument& synth;
    ComboBox library;
    ListBox list;
    TextEditor name;
    TextButton save{"Save as new preset"}, close{"Close"}, init{"Load INIT"},factory{"Restore factory slot"};
    TextButton read{"Read"},write{"Write"},rename{"Rename"};
    Label message, tuneLabel;
    Slider tuning;
    File folder;
    Array<File> files;
    int getNumRows() override { return library.getSelectedId()==1 ? 64 : files.size(); }
    String title(int row) const {
        if(library.getSelectedId()==2)return files[row].getFileNameWithoutExtension();
        return String(row/8+1)+String(row%8+1)+"    "+synth.getProgramName(row);
    }
    void paintListBoxItem(int row,Graphics& g,int w,int h,bool selected) override {
        if(!isPositiveAndBelow(row,getNumRows()))return;
        g.fillAll(selected?Colour(0xff784b30):Colour(0xff28292d));
        g.setColour(Colours::white);g.setFont(16.f);g.drawText(title(row),10,0,w-18,h,Justification::centredLeft);
    }
    void selectedRowsChanged(int row) override {
        if(!isPositiveAndBelow(row,getNumRows()))return;
        name.setText(library.getSelectedId()==1?synth.getProgramName(row):title(row),false);
    }
    void loadSelected(){
        const int row=list.getSelectedRow();
        if(!isPositiveAndBelow(row,getNumRows()))return;
        if(library.getSelectedId()==1)synth.setCurrentProgram(row);
        else message.setText(synth.importFile(files[row]),dontSendNotification);
        name.setText(synth.getProgramName(synth.getCurrentProgram()),false);
    }
    void listBoxItemDoubleClicked(int,const MouseEvent&) override {loadSelected();}
    void returnKeyPressed(int) override {loadSelected();}
    void refresh() {
        list.deselectAllRows();
        files=folder.findChildFiles(File::findFiles,false,"*.syx");files.sort();
        list.updateContent();list.repaint();write.setEnabled(library.getSelectedId()==1);rename.setEnabled(library.getSelectedId()==1);
        if(library.getSelectedId()==1)list.selectRow(synth.getCurrentProgram());
    }
public:
    std::function<void()> onClose;
    explicit PresetBrowser(Instrument& p,File directory=File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("JD-800/Presets")):synth(p),folder(std::move(directory)){
        library.addItem("Current bank",1);library.addItem("My presets",2);library.setSelectedId(1,dontSendNotification);
        for(auto* c:std::initializer_list<Component*>{&library,&list,&name,&save,&close,&init,&factory,&message,&tuneLabel,&tuning,&read,&write,&rename})addAndMakeVisible(c);
        list.setModel(this);list.setRowHeight(29);list.setMultipleSelectionEnabled(false);
        library.onChange=[this]{refresh();};close.onClick=[this]{if(onClose)onClose();};
        name.setInputRestrictions(16," ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-.!");name.setTitle("Preset name");
        tuneLabel.setText("Master tune (cents)",dontSendNotification);
        tuning.setRange(-100,100,1);tuning.setValue(synth.masterTune.load());tuning.setDoubleClickReturnValue(true,0);
        tuning.onValueChange=[this]{synth.masterTune.store(roundToInt(tuning.getValue()));};
        read.onClick=[this]{loadSelected();};
        write.onClick=[this]{
            const int target=list.getSelectedRow();
            if(library.getSelectedId()!=1 || !isPositiveAndBelow(target,64))return;
            const ScopedLock lock(synth.getCallbackLock());synth.capture();
            const auto edited=synth.bank[synth.getCurrentProgram()];
            synth.bank[target]=synth.comparisonBank[target]=edited;
            synth.setCurrentProgram(target);refresh();
            message.setText("Wrote "+synth.getProgramName(target)+" to the selected slot.",dontSendNotification);
        };
        rename.onClick=[this]{
            const int target=list.getSelectedRow();const auto label=name.getText().trim();
            if(library.getSelectedId()!=1 || !isPositiveAndBelow(target,64) || label.isEmpty())return;
            synth.changeProgramName(target,label);list.repaint();
        };
        save.onClick=[this]{
            auto label=name.getText().trim();auto stem=File::createLegalFileName(label);
            if(stem.isEmpty() || folder.createDirectory().failed()){message.setText("Enter a valid preset name and check folder access.",dontSendNotification);return;}
            auto f=folder.getNonexistentChildFile(stem,".syx",true);
            jd::Bank copy{};
            {const ScopedLock lock(synth.getCallbackLock());synth.capture();copy[0]=synth.bank[synth.getCurrentProgram()];}
            for(int i=0;i<16;++i)copy[0][i]=i<label.length()?uint8_t(label[i]):32;
            auto data=jd::dump(copy,0,1,true);
            if(!f.replaceWithData(data.getData(),data.getSize())){message.setText("Could not save preset.",dontSendNotification);return;}
            library.setSelectedId(2,dontSendNotification);refresh();list.selectRow(files.indexOf(f));loadSelected();
            message.setText("Saved "+f.getFileName(),dontSendNotification);
        };
        factory.onClick=[this]{
            if(synth.restoreFactoryPatch()){library.setSelectedId(1,dontSendNotification);refresh();message.setText("Restored this slot from the factory bank.",dontSendNotification);}
        };
        init.setTooltip("Load the clean INIT template into the current working slot");
        init.onClick=[this]{
            {const ScopedLock lock(synth.getCallbackLock());synth.comparing=false;synth.bank[synth.getCurrentProgram()]=synth.comparisonBank[synth.getCurrentProgram()]=synth.cleanPatch();synth.recall();synth.panic();}
            library.setSelectedId(1,dontSendNotification);refresh();name.setText("INIT",false);
            message.setText("INIT loaded into current slot. Use Save as new preset to keep your sound.",dontSendNotification);
        };
        refresh();
    }
    ~PresetBrowser() override {list.setModel(nullptr);}
    void paint(Graphics& g) override {g.fillAll(Colour(0xff202125));}
    void resized() override {
        auto r=getLocalBounds().reduced(16);
        auto top=r.removeFromTop(32);library.setBounds(top.removeFromLeft(190));close.setBounds(top.removeFromRight(80));init.setBounds(top.removeFromRight(100));
        tuneLabel.setBounds(top.removeFromLeft(150));tuning.setBounds(top);
        r.removeFromTop(8);auto actions=r.removeFromTop(28);read.setBounds(actions.removeFromLeft(78));write.setBounds(actions.removeFromLeft(78));rename.setBounds(actions.removeFromLeft(88));r.removeFromTop(4);message.setBounds(r.removeFromBottom(24));auto bottom=r.removeFromBottom(32);
        factory.setBounds(bottom.removeFromLeft(150));save.setBounds(bottom.removeFromRight(170));name.setBounds(bottom);r.removeFromBottom(8);list.setBounds(r);
    }
};
