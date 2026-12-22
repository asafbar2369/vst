#include "Bank.h"
#include <juce_cryptography/juce_cryptography.h>
#include <iostream>
#include <set>
using namespace juce;
static void inspect(String collection,String file,MemoryBlock bytes){
    jd::Bank bank{};String error;int first;
    auto read=file.endsWithIgnoreCase(".mid")?jd::readMidiDump:jd::readDump;bool ok=read(bytes,bank,0,first,error);
    int count=0;for(auto& p:bank)if(std::any_of(p.begin(),p.end(),[](uint8_t b){return b!=0;}))++count;
        std::set<String> distinct;
    int cardPatches=0;
    if(ok)for(auto& p:bank){
        if(!std::any_of(p.begin(),p.end(),[](uint8_t b){return b!=0;}))continue;
        distinct.insert(SHA256(p.data(),p.size()).toHexString());
        for(int t=0;t<4;++t)if((p[33]&(1<<t)) && p[96+t*72+14]){++cardPatches;break;}
    }
    std::cout<<collection<<"\t"<<file<<"\t"<<bytes.getSize()<<"\t"<<SHA256(bytes).toHexString()<<"\t"<<count<<"\t"<<distinct.size()<<"\t"<<cardPatches<<"\t"<<(ok?String("OK"):error)<<std::endl;
}
int main(int argc,char** argv){
    std::cout<<"collection\tfile\tbytes\tsha256\tpatchSlots\tuniqueWithinFile\tactiveCardPatches\tresult\n";
    for(int i=1;i<argc;++i){File f=File::getCurrentWorkingDirectory().getChildFile(argv[i]);
        if(f.hasFileExtension("zip")){
            ZipFile zip(f);for(int j=0;j<zip.getNumEntries();++j){
                auto* e=zip.getEntry(j);if((!e->filename.endsWithIgnoreCase(".syx") && !e->filename.endsWithIgnoreCase(".mid"))||e->filename.contains("__MACOSX")||e->uncompressedSize>2*1024*1024)continue;
                std::unique_ptr<InputStream> s(zip.createStreamForEntry(j));MemoryBlock bytes;
                if(s)s->readIntoMemoryBlock(bytes);inspect(f.getFileName(),e->filename,bytes);
            }
        }else {MemoryBlock bytes;if(f.loadFileAsData(bytes))inspect(f.getFileName(),f.getFileName(),bytes);}
    }
}



