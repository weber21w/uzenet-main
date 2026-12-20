/* Host-only harness around unchanged, hash-pinned Mesen2 headers.
 * Stubs provide plumbing/serialization/waveform exclusions, never length or
 * frame-counter behavior. Private fields are exported in the native layout.
 */
#include "pch.h"
#define private public
#define protected public
#include "ApuFrameCounter.h"
#include "ApuLengthCounter.h"
#undef protected
#undef private
static NesConsole console;
static ApuFrameCounter frame(&console);
static ApuLengthCounter lengths[4]={{AudioChannel::Square1,&console},{AudioChannel::Square2,&console},{AudioChannel::Triangle,&console},{AudioChannel::Noise,&console}};
static uint8_t registers[20];
void NesApu::FrameCounterTick(FrameType type){
    quarters++;
    if(type==FrameType::HalfFrame){halves++;for(auto& c:lengths)c.TickLengthCounter();}
}
static void reset(){
    console.cpu.cycles=0;console.apu.quarters=console.apu.halves=0;
    std::memset(registers,0,sizeof(registers));frame.Reset(false);frame.SetRegion(ConsoleRegion::Ntsc);
    for(auto& c:lengths)c.Reset(false);
}
static uint8_t write(uint16_t addr,uint8_t value){
    if(addr==0x4015){
        if(value&16)return 2;
        for(int i=0;i<4;i++)lengths[i].SetEnabled(value&(1<<i));
    }else if(addr==0x4017){frame.WriteRam(addr,value);}
    else if(addr>=0x4000 && addr<0x4014){
        unsigned r=addr-0x4000;registers[r]=value;
        if(r<16){
            unsigned channel=r/4;
            if(r%4==0)lengths[channel].InitializeLengthCounter(value&(channel==2?128:32));
            else if(r%4==3)lengths[channel].LoadLengthCounter(value>>3);
        }
    }else return 2;
    return 0;
}
static uint8_t read(uint8_t bus){
    uint8_t value=bus&32;
    for(int i=0;i<4;i++)if(lengths[i].GetStatus())value|=1<<i;
    if(frame.GetIrqFlag())value|=64;
    console.cpu.ClearIrqSource(IRQSource::FrameCounter);
    return value;
}
static void advance(uint16_t cycles){
    for(unsigned i=0;i<cycles;i++){
        console.cpu.cycles++;
        int32_t left=1;
        frame.Run(left);
        for(auto& c:lengths)c.ReloadCounter();
    }
}
static std::array<uint8_t,48> state(){
    std::array<uint8_t,48> s{};std::copy(registers,registers+20,s.begin());
    for(int i=0;i<4;i++){
        if(lengths[i].IsEnabled())s[20]|=1<<i;
        s[22+i]=lengths[i]._counter;s[26+i]=lengths[i]._reloadValue;s[30+i]=lengths[i]._previousValue;
        if(lengths[i]._halt)s[34]|=1<<i;
        if(lengths[i]._newHaltValue!=lengths[i]._halt)s[35]|=1<<i;
    }
    // GetIrqFlag defers clearing until a later query. Export the equivalent
    // physical flag/deadline, without changing the reference object's state.
    if(frame._irqFlag && (!frame._irqFlagClearClock || frame._irqFlagClearClock>console.cpu.cycles)){
        s[21]=64;
        if(frame._irqFlagClearClock)s[39]=frame._irqFlagClearClock-console.cpu.cycles;
    }
    s[36]=frame._previousCycle;s[37]=frame._previousCycle>>8;s[38]=frame._currentStep;
    s[40]=frame._stepMode;s[41]=frame._inhibitIRQ;
    if(frame._newValue>=0){s[42]=frame._newValue;s[43]=frame._writeDelayCounter;}
    s[44]=frame._blockFrameCounterTick;s[45]=console.cpu.cycles&1;
    return s;
}
int main(){
    reset();uint8_t in[6];
    while(std::cin.read(reinterpret_cast<char*>(in),6)){
        uint8_t status=0,value=0;console.apu.quarters=console.apu.halves=0;
        switch(in[0]){
            case 0:reset();break;
            case 1:status=write(in[1]|in[2]<<8,in[3]);break;
            case 2:value=read(in[3]);break;
            case 3:advance(in[4]|in[5]<<8);break;
            default:return 2;
        }
        uint8_t out[4]={status,value,static_cast<uint8_t>(console.apu.quarters),static_cast<uint8_t>(console.apu.halves)};
        std::cout.write(reinterpret_cast<char*>(out),4);auto s=state();std::cout.write(reinterpret_cast<char*>(s.data()),s.size());
    }
    return std::cin.eof()?0:3;
}
