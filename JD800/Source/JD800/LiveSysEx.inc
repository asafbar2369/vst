void Instrument::sysEx(const uint8_t* d,int bytes,int frame){
    if(bytes<9||bytes>8+384||d[0]!=0x41||d[1]!=0x10||d[2]!=0x3d)return;
    int sum=0;
    for(int i=4;i<bytes;++i){if(d[i]>=128)return;sum+=d[i];}
    if(sum&127)return;
    int address=d[4]*16384+d[5]*128+d[6];
    bool temporary=address<384;
    int offset=temporary?address:address-jd::memoryBase;
    int limit=temporary?384:64*384;
    if(offset<0||offset>=limit)return;
    if(d[3]==0x12){
        const int count=bytes-8;
        if(offset+count>limit)return;
        for(int i=0;i<count;++i){
            int pos=offset+i, target=temporary?slot.load():pos/384, index=pos%384;
            bank[target][index]=d[7+i];
            if(target==slot){
                live[index]=d[7+i];
                if(auto* p=controls[index])p->setValueNotifyingHost(p->convertTo0to1(d[7+i]));
            }
        }
    }else if(d[3]==0x11 && bytes==11){
        int n=d[7]*16384+d[8]*128+d[9];
        if(n<1||n>384||offset+n>limit)return;
        for(int sent=0;sent<n;sent+=128){
            int count=std::min(n-sent,128);
            std::array<uint8_t,138> reply{0xf0,0x41,0x10,0x3d,0x12};
            int a=address+sent;
            reply[5]=uint8_t(a>>14);reply[6]=uint8_t((a>>7)&127);reply[7]=uint8_t(a&127);
            int chk=reply[5]+reply[6]+reply[7];
            for(int i=0;i<count;++i){
                int pos=offset+sent+i, target=temporary?slot.load():pos/384;
                auto b=target==slot?live[pos%384]:bank[target][pos%384];
                reply[8+i]=b;chk+=b;
            }
            reply[8+count]=uint8_t((-chk)&127);reply[9+count]=0xf7;
            if(replies.getNumEvents()<24)replies.addEvent(reply.data(),10+count,frame);
        }
    }
}

