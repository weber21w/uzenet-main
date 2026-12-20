/* Headless, observational Nestopia movie exporter. GPL-3.0-or-later.
 * Built against Nestopia 1.51.1. Core patches report/check movie port reads
 * and preserve the normal controller read's APU/DMC clock side effect.
 */
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <vector>
#include "core/api/NstApiEmulator.hpp"
#include "core/api/NstApiMachine.hpp"
#include "core/api/NstApiMovie.hpp"
#include "core/api/NstApiInput.hpp"
#include "core/NstMachine.hpp"

static std::vector<unsigned> reads[2];
static unsigned blocks, faults;
static int movie_error;
void contra_movie_peek(unsigned port,unsigned value) { reads[port].push_back(value & 1); }
void contra_movie_block(unsigned p0,unsigned n0,unsigned p1,unsigned n1) {
    if (p0!=n0 || p1!=n1) { ++faults; std::cerr<<"Port buffer mismatch "<<p0<<"/"<<n0<<" "<<p1<<"/"<<n1<<"\n"; }
    ++blocks;
}
static void movie_event(void*,Nes::Api::Movie::Event,Nes::Result r) { if (r<0) movie_error=r; }
static unsigned decode(unsigned port,unsigned previous) {
    if (reads[port].empty()) return previous;
    if (reads[port].size()<8) { ++faults; return previous; }
    unsigned pad=0;
    // The final complete poll is the one Contra accepts after its double read.
    for (unsigned k=reads[port].size()-8;k<reads[port].size();++k) pad=(pad<<1)|reads[port][k];
    return pad;
}
int main(int argc,char** argv) {
    if (argc!=5 && argc!=7 && argc!=8) { std::cerr<<"rom movie trace.csv max_frames [ram.bin ram_frames [ram_start]]\n";return 2; }
    std::ifstream rom(argv[1],std::ios::binary),file(argv[2],std::ios::binary);
    std::ofstream out(argv[3]);
    std::ofstream ramout;if (argc>=7) ramout.open(argv[5],std::ios::binary);
    unsigned ramframes=argc>=7?std::strtoul(argv[6],0,10):0;
    unsigned ramstart=argc==8?std::strtoul(argv[7],0,10):0;
    if (!rom || !file || !out) return 2;
    Nes::Api::Emulator emu; Nes::Api::Machine machine(emu); Nes::Api::Input input(emu); Nes::Api::Movie movie(emu);
    Nes::Api::Movie::eventCallback.Set(movie_event,0);
    Nes::Result r=machine.Load(rom,Nes::Api::Machine::FAVORED_NES_NTSC);
    if (r<0) { std::cerr<<"ROM load "<<r<<"\n";return 3; }
    input.ConnectController(0,Nes::Api::Input::PAD1);input.ConnectController(1,Nes::Api::Input::PAD2);
    if (machine.Power(true)<0 || movie.Play(file)<0) return 4;
    Nes::Core::Machine& core=emu;
    unsigned previous[2]={0,0},frames=0,max_frames=std::strtoul(argv[4],0,10);
    out<<"frame,pad0,pad1,reads0,reads1,game,routine,level,players,demo,pause,x0,y0,x1,y1,state0,state1,weapon0,weapon1,lives0,lives1,screen,scroll,accepted0,accepted1\n";
    while (frames<=max_frames && movie.IsPlaying()) {
        reads[0].clear();reads[1].clear();
        r=emu.Execute(0,0,0);
        if (r<0 || movie_error) { std::cerr<<"Playback error "<<r<<" "<<movie_error<<"\n";return 5; }
        if (!movie.IsPlaying()) break;
        auto ram=core.cpu.GetRam();
        if (frames>=ramstart && frames-ramstart<ramframes) ramout.write(reinterpret_cast<const char*>(&ram[0]),2048);
        previous[0]=decode(0,previous[0]);previous[1]=decode(1,previous[1]);
        out<<frames<<','<<previous[0]<<','<<previous[1]<<','<<reads[0].size()<<','<<reads[1].size();
        const unsigned addresses[]={0x18,0x2c,0x30,0x22,0x1c,0x25,0x334,0x31a,0x335,0x31b,0x90,0x91,0xaa,0xab,0x32,0x33,0x64,0xfd,0xf1,0xf2};
        for (auto address:addresses) out<<','<<unsigned(ram[address]);
        out<<'\n';++frames;
    }
    std::cerr<<"frames="<<frames<<" blocks="<<blocks<<" faults="<<faults<<"\n";
    if (faults || movie.IsPlaying() || frames!=max_frames) return 6;
    return 0;
}
