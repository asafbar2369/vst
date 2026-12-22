// Operator manual I-17, I-23 to I-26, I-30, I-46, I-68..72, I-80 and I-94
{
    bool valid=true;
    for(int key=0;key<128;++key){
        float a=jd::biasedLevel(key,0,57,0,100), b=jd::biasedLevel(key,1,64,0,100);
        valid &= std::abs(a+b-1.f)<1.e-6f && (key<64 || a<1.e-6f) && (key>57 || b<1.e-6f);
        valid &= std::abs(jd::biasedLevel(key,2,60,0,100)-std::max(0.f,1.f-std::abs(key-60)/7.f))<1.e-6f;
        for(int dir=0;dir<3;++dir)for(int v=0;v<=20;++v){
            float level=jd::biasedLevel(key,dir,60,v,90);
            valid &= level>=0 && level<=1 && (v!=10 || std::abs(level-.9f)<1.e-6f);
        }
    }
    check(valid,"TVA UP LOW U&L 128 keys, 21 slopes, A3-E4 complementary crossfade");
    check(jd::pressureLevel(.9f,1,100)==1 && jd::pressureLevel(.9f,1,0)==0,"TVA aftertouch level limits");
    check(jd::pitchSpreadCents(0)==0 && jd::pitchSpreadCents(7)>0 && jd::pitchSpreadCents(19)<jd::pitchSpreadCents(20),"pitch random low range");
}
for(int curve=0;curve<4;++curve){
    float last=0;
    for(int vel=1;vel<=127;++vel){
        auto v=jd::velocityCurve(vel/127.f,curve);
        if(v<last || v>1 || v<=0)throw std::runtime_error("invalid velocity curve");
        last=v;
    }
    check(last==1,"velocity curve monotonic over all 127 strikes with full upper endpoint");
}
check(jd::velocityCurve(64/127.f,0)==1/127.f && jd::velocityCurve(105/127.f,0)==1.f && jd::velocityCurve(112/127.f,1)==1.f,"velocity plateaus I-17");
check(jd::timeScale(1,100,60,10,0)>1 && jd::timeScale(1,0,60,10,0)<1 && jd::timeScale(1,100,60,10,1)==1,"positive time velocity shortens T1 only");
check(jd::Voice::modulation(0,0)==0 && jd::Voice::modulation(.25,0)==1 && jd::Voice::modulation(.75,0)==-1,"triangle begins at centre and rises");
for(auto type:{jd::EnvKind::Amp,jd::EnvKind::Pitch,jd::EnvKind::Filter})
    check(std::abs(jd::envelopeDuration(100,0,type)-30)<1,"maximum neutral envelope time about 30 seconds");
for(int order=0;order<6;++order){
    patch=jd::initial();patch[51]=uint8_t(order);patch[59]=100;fx.clearTail();
    float x=.5f,y=.5f;fx.process(x,y,patch);
    if(std::abs(x)>1e-6f || std::abs(y)>1e-6f)throw std::runtime_error("dry leaked into disabled Group B");
    patch[59]=25;x=y=.5f;fx.process(x,y,patch);
    if(std::abs(x-.375f)>1e-5 || std::abs(y-.375f)>1e-5)throw std::runtime_error("wrong balance slope");
}
check(true,"six B orders, 100 percent wet mute and 75 percent dry gain");
for(int position=0;position<3;++position){
    patch=jd::initial();patch[56+position]=1;patch[59]=100;patch[78]=patch[80]=patch[82]=100;
    patch[77]=59;patch[79]=69;patch[81]=79;patch[83]=49;
    patch[51]=uint8_t(position==0?2:position==1?0:1);fx.clearTail();
    for(int i=0;i<1500;++i){
        float x=i?0.f:.3f,y=x;fx.process(x,y,patch);
        if(std::abs(x-(i==480||i==960?.3f:0.f))>.0001f||std::abs(y-(i==480||i==1440?.3f:0.f))>.0001f)throw std::runtime_error("incorrect L/C/R delay");
    }
}
check(true,"three-tap delay centre / left / right at 10 / 20 / 30 ms in every chain position");
{
    // Passing a sine through pre-EQ and drive has to equal explicitly
    // filtering the source first. A post-drive EQ changes the harmonics.
    jd::Effects eqTest,driveTest,combined;
    for(auto* unit:{&eqTest,&driveTest,&combined})unit->prepare(48000);
    auto p=jd::initial();p[36]=30;p[37]=7;p[38]=0;p[39]=30;
    p[52]=1;p[60]=5;p[61]=100;p[62]=56;
    auto neutral=p;neutral[36]=neutral[39]=15;
    double error=0,power=0;
    for(int i=0;i<4096;++i){
        float l=.04f*std::sin(jd::tau*750*i/48000.),r=l,a=l,b=l;
        eqTest.eqOnly(l,r,p);driveTest.process(l,r,neutral);
        combined.process(a,b,p);error+=std::abs(a-l);power+=a*a;
    }
    check(power>1 && error<.01,"EQ feeds FAT DIST before saturation");
    // 10 ms chorus into a 20 ms centre tap. Dry is excluded at full wet.
    auto chain=jd::initial();chain[56]=chain[57]=1;chain[59]=100;
    chain[86]=59;chain[87]=49;chain[88]=100;
    chain[77]=69;chain[78]=100;chain[83]=49;fx.clearTail();
    for(int i=0;i<1700;++i){
        float l=i?0.f:.25f,r=l;fx.process(l,r,chain);
        float expected=(i==480||i==1440)?.25f:0.f;
        if(std::abs(l-expected)>.0001f||std::abs(r-expected)>.0001f)throw std::runtime_error("incorrect serial send");
    }
    check(true,"chorus to delay at 10 and 30 ms, no spurious 20 ms dry send");
}
