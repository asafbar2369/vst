// Run inside PanelCheck, with the same decoded PCM as the factory sweep.
{
    auto& q=probe;
    q.setCurrentProgram(0);q.bank[0]=jd::initial();q.recall();
    auto bad=File(argv[7]).getSiblingFile("invalid.zip");
    auto* previous=q.rom.get();auto saved=q.bank;
    check(bad.replaceWithText("broken zip"),"write malformed ROM fixture");
    auto result=q.importFile(bad);
    check(q.rom.get()==previous&&q.bank==saved&&!result.containsIgnoreCase("loaded"),"bad ROM leaves bank and PCM unchanged");
    bad=bad.withFileExtension("syx");
    check(bad.replaceWithText("broken syx"),"write malformed SYX fixture");
    q.importFile(bad);check(q.bank==saved,"bad SysEx leaves bank unchanged");
    *q.controls[96+59]=0;
    q.prepareToPlay(48000,128);
    AudioBuffer<float> buf(2,128);MidiBuffer events;
    auto magnitude=[&](MidiMessage message){
        events.addEvent(message,0);
        for(int i=0;i<240;++i)q.processBlock(buf,events);
        return buf.getMagnitude(0,0,128); // left channel, not the maximum of both channels
    };
    float on=magnitude(MidiMessage::noteOn(16,69,(uint8)100));
    float low=magnitude(MidiMessage::channelPressureChange(16,127));
    float high=magnitude(MidiMessage::channelPressureChange(16,0));
    check(on>1e-5f&&low<high*.05f&&high>1e-5f,"channel pressure on amp and recovery");
    for(int cc:{7,11}){
        low=magnitude(MidiMessage::controllerEvent(16,cc,0));
        high=magnitude(MidiMessage::controllerEvent(16,cc,127));
        check(high>1e-5f&&low<high*.05f,"volume or expression mute and restore");
    }
    check(magnitude(MidiMessage::controllerEvent(16,10,127))<1e-6f && buf.getMagnitude(1,0,128)>1e-5f,"CC10 hard right");
    q.bank[0]=jd::initial();q.bank[1]=jd::initial();q.bank[1][97]=0;q.recall();
    *q.multi=1;*q.parts[5].program=0;*q.parts[5].out=0;
    q.special[24]={0,0,100,2,1};q.special[25]={1,0,0,2,0};
    q.prepareToPlay(48000,128);
    magnitude(MidiMessage::noteOn(10,60,uint8(100)));
    low=magnitude(MidiMessage::noteOff(10,60));
    check(low<1e-6f&&buf.getMagnitude(1,0,128)>1e-5f,"Special one-shot ignores note-off and pans right");
    magnitude(MidiMessage::controllerEvent(10,64,127));
    high=magnitude(MidiMessage::noteOn(10,61,uint8(100)));
    check(high>1e-5f && buf.getMagnitude(1,0,128)<1e-6f,"Special mute group chokes previous key");
    magnitude(MidiMessage::noteOff(10,61));
    for(int i=0;i<1400;++i)q.processBlock(buf,events);
    check(buf.getMagnitude(0,128)<1e-6f,"Special note-off follows mapped Tone Hold under pedal");
    *q.multi=0;
    q.bank=originalBank;q.recall();
    for(int sr:{44100,48000,88200,96000})for(int n:{64,128,256,512,1024}){
        q.prepareToPlay(sr,n);buf.setSize(2,n);
        double started=Time::getMillisecondCounterHiRes();int count=0;float peak=0;int seq=0;
        for(;count<sr*6;count+=n){
            if(count>=seq*(sr/8)){
                int ch=1+seq%16;
                if(seq>=16)events.addEvent(MidiMessage::noteOff(ch,40+(seq-16)%32),0);
                events.addEvent(MidiMessage::noteOn(ch,40+seq%32,uint8(72+seq%48)),1);
                events.addEvent(MidiMessage::controllerEvent(ch,1,(seq*9)%128),2);++seq;
            }
            q.processBlock(buf,events);
            for(int c=0;c<2;++c)for(int i=0;i<n;++i){
                float x=std::abs(buf.getSample(c,i));
                if(!std::isfinite(x)||x>1.f)throw std::runtime_error("bad soak sample");
                peak=std::max(peak,x);
            }
        }
        if(peak<1e-5f)throw std::runtime_error("Silent soak");
        std::cout<<"Stress Hz "<<sr<<" frames "<<n<<" peak "<<peak<<" wall/audio "<<(Time::getMillisecondCounterHiRes()-started)*sr/(1000.*count)<<std::endl;
        q.releaseResources();
    }
    check(true,"120 seconds offline 16-channel pressure on voice pool across four rates and five block sizes");
}
