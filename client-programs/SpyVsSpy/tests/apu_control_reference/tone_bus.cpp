/* Host-only combined control bus. Channel and frame/length operations execute
 * unchanged pinned headers. Wave timers, mixer transport and CPU IRQ delivery
 * are outside this control-state comparison. The production NesApu.cpp callback
 * order is preserved: envelope/linear first, then lengths and sweeps on halves.
 */
#include "pch.h"
#define private public
#define protected public
#include "ApuFrameCounter.h"
#include "SquareChannel.h"
#include "TriangleChannel.h"
#undef protected
#undef private
static NesConsole console;
static SquareChannel square1(AudioChannel::Square1,&console,true);
static SquareChannel square2(AudioChannel::Square2,&console,false);
static TriangleChannel triangle(&console);
static ApuEnvelope noise(AudioChannel::Noise,&console);
static ApuFrameCounter frame(&console);
static uint8_t registers[20];
static ApuLengthCounter* lengths[]={&square1._envelope.LengthCounter,&square2._envelope.LengthCounter,&triangle._lengthCounter,&noise.LengthCounter};
void NesApu::FrameCounterTick(FrameType type){
    quarters++;
    square1.TickEnvelope();square2.TickEnvelope();triangle.TickLinearCounter();noise.TickEnvelope();
    if(type==FrameType::HalfFrame){
        halves++;for(auto c:lengths)c->TickLengthCounter();
        square1.TickSweep();square2.TickSweep();
    }
}
static void reset(){
    console.cpu.cycles=0;console.apu.quarters=console.apu.halves=0;
    std::memset(registers,0,sizeof(registers));frame.Reset(false);frame.SetRegion(ConsoleRegion::Ntsc);
    square1.Reset(false);square2.Reset(false);triangle.Reset(false);noise.Reset(false);
}
static uint8_t write(uint16_t address,uint8_t value){
    if(address==0x4015){
        if(value&16)return 2;
        for(int i=0;i<4;i++)lengths[i]->SetEnabled(value&(1<<i));
    }else if(address==0x4017){frame.WriteRam(address,value);}
    else if(address>=0x4000&&address<0x4014){
        registers[address-0x4000]=value;
        if(address<0x4004)square1.WriteRam(address,value);
        else if(address<0x4008)square2.WriteRam(address,value);
        else if(address<0x400c)triangle.WriteRam(address,value);
        else if(address==0x400c)noise.InitializeEnvelope(value);
        else if(address==0x400f){noise.LengthCounter.LoadLengthCounter(value>>3);noise.ResetEnvelope();}
    }else return 2;
    return 0;
}
static uint8_t read(uint8_t bus){
    uint8_t value=bus&32;
    for(int i=0;i<4;i++)if(lengths[i]->GetStatus())value|=1<<i;
    if(frame.GetIrqFlag())value|=64;
    console.cpu.ClearIrqSource(IRQSource::FrameCounter);
    return value;
}
static void advance(uint16_t cycles){
    for(unsigned i=0;i<cycles;i++){
        console.cpu.cycles++;int32_t left=1;frame.Run(left);
        for(auto c:lengths)c->ReloadCounter();
    }
}
static std::array<uint8_t,69> state(){
    std::array<uint8_t,69> s{};std::copy(registers,registers+20,s.begin());
    for(int i=0;i<4;i++){
        auto c=lengths[i];if(c->IsEnabled())s[20]|=1<<i;
        s[22+i]=c->_counter;s[26+i]=c->_reloadValue;s[30+i]=c->_previousValue;
        if(c->_halt)s[34]|=1<<i;if(c->_newHaltValue!=c->_halt)s[35]|=1<<i;
    }
    if(frame._irqFlag&&(!frame._irqFlagClearClock||frame._irqFlagClearClock>console.cpu.cycles)){
        s[21]=64;if(frame._irqFlagClearClock)s[39]=frame._irqFlagClearClock-console.cpu.cycles;
    }
    s[36]=frame._previousCycle;s[37]=frame._previousCycle>>8;s[38]=frame._currentStep;
    s[40]=frame._stepMode;s[41]=frame._inhibitIRQ;
    if(frame._newValue>=0){s[42]=frame._newValue;s[43]=frame._writeDelayCounter;}
    s[44]=frame._blockFrameCounterTick;s[45]=console.cpu.cycles&1;
    auto envelope=[&](unsigned p,ApuEnvelope& e){s[p]=e._start;s[p+1]=e._divider;s[p+2]=e._counter;};
    envelope(48,square1._envelope);envelope(51,square2._envelope);envelope(54,noise);
    auto sweep=[&](unsigned p,SquareChannel& q){
        s[p]=q._realPeriod;s[p+1]=q._realPeriod>>8;s[p+2]=q._sweepDivider;s[p+3]=q._reloadSweep;s[p+4]=q._sweepPeriod;
    };
    sweep(57,square1);sweep(62,square2);s[67]=triangle._linearCounter;s[68]=triangle._linearReloadFlag;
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
        std::cout.write(reinterpret_cast<char*>(out),4);auto s=state();
        std::cout.write(reinterpret_cast<char*>(s.data()),s.size());std::cout.flush();
    }
    return std::cin.eof()?0:3;
}
