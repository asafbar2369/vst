// note_render <roms> <program 11..58> <events> <seconds> <out.f32> [unit] [filter trim, semitones]
// P5_ENV_GAIN: factor on the two envelope amplifiers' gain (CA3280), to find what the recordings prefer.
// Plays "time note 1|0" lines on a program, for tests/hardware_compare.py. g++ only, not part of the build:
//   g++ -std=c++20 -O3 -I. tests/note_render.cpp engine/*.cpp <z80.o of third_party> -o note_render
// SPDX-License-Identifier: AGPL-3.0-only
#include <bits/stdc++.h>
#define private public
#include "tests/testing.h"
#undef private
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <algorithm>
using namespace p5;
int main(int c,char**v){ RomCollection roms; for(const auto&f:std::filesystem::directory_iterator(v[1])){std::ifstream in(f.path(),std::ios::binary);const std::vector<uint8_t> d((std::istreambuf_iterator<char>(in)),{});roms.offer(d.data(),d.size());}
 Engine e;e.setUnit(c>6?atoi(v[6]):1,1);e.prepare(48000);e.loadRoms(roms.firmware());e.board.nvram()=roms.part[3];e.powerOn(true); int p=atoi(v[2]); e.selectProgram((p/10-1)*8+p%10-1);
 double semis=c>7?atof(v[7]):0; if (const char* g = std::getenv ("P5_ENV_GAIN")) for (auto& o : e.analog.voices) { const double f = 1 / atof (g); o.filtEnvVca.set (121e3, 47.5e3 * f, 47.5e3 * f, 0); o.pmodEnvVca.set (120e3, 22e3 * f, 22e3 * f, 0); } for(auto&o:e.analog.voices) o.cutoffOffset-=semis*25.69e-3*0.693147/12;
 std::vector<float> s(48000); e.process(s.data(),48000);
 struct E{double t;int n,on;}; std::vector<E> ev; std::ifstream f(v[3]); double t;int n,on; while(f>>t>>n>>on) ev.push_back({t,n,on}); std::stable_sort(ev.begin(),ev.end(),[](auto&a,auto&b){return a.t<b.t;});
 size_t N=size_t(atof(v[4])*48000); std::vector<float> y(N); size_t at=0; auto run=[&](size_t to){ to=std::min(to,N); if(to>at){ e.process(y.data()+at,int(to-at)); at=to; } };
 for(auto&x:ev){ run(size_t(x.t*48000)); if(x.on==1)e.keyOn(x.n,100); else if(x.on==0)e.keyOff(x.n); else e.analog.setModWheel(x.n/100.0);} run(N);
 std::ofstream w(v[5],std::ios::binary); w.write((char*)y.data(),std::streamsize(N*4)); }
