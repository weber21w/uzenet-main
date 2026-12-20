/* Channel operations and timer progression execute unchanged pinned headers.
 * Each independent input seeds timer, sequencer and retained DAC state.
 * Effective volume/gate is held constant across this source-clock interval.
 * Endpoints do not claim to verify a filtered transition buffer or raster. */
#include "pch.h"
#define private public
#define protected public
#include "SquareChannel.h"
#include "TriangleChannel.h"
#include "NoiseChannel.h"
#undef protected
#undef private
static uint16_t word(const uint8_t* p){return p[0]|p[1]<<8;}
static void put(uint8_t* p,uint16_t value){p[0]=value;p[1]=value>>8;}
int main(){
    NesConsole console;
    SquareChannel square(AudioChannel::Square1,&console,true);
    TriangleChannel triangle(&console);NoiseChannel noise(&console);
    uint8_t in[12];
    while(std::cin.read(reinterpret_cast<char*>(in),sizeof(in))){
        uint8_t out[9];std::copy(in+1,in+8,out);
        auto seed=[&](ApuTimer& timer){
            timer._previousCycle=0;timer._timer=word(in+1);timer._period=word(in+3);
            timer._lastOutput=in[6];
        };
        auto save=[&](ApuTimer& timer){put(out,timer.GetTimer());put(out+2,timer.GetPeriod());};
        uint16_t result=0,delta=word(in+8);
        switch(in[0]){
        case 0:case 3:
            square.Reset(false);seed(square._timer);square._dutyPos=in[5];square._duty=in[11];
            square._realPeriod=8;square._sweepNegate=true;
            square._envelope._constantVolume=true;square._envelope._volume=in[10];square._envelope.LengthCounter._counter=1;
            if(in[0]==0)square.Run(delta);else square.UpdateOutput();
            save(square._timer);out[4]=square._dutyPos;out[5]=square.GetOutput();result=out[5];break;
        case 1:
            triangle.Reset(false);seed(triangle._timer);triangle._sequencePosition=in[5];
            triangle._lengthCounter._counter=in[10]?1:0;triangle._linearCounter=1;
            triangle.Run(delta);save(triangle._timer);out[4]=triangle._sequencePosition;
            out[5]=triangle.GetOutput();result=out[5];break;
        case 2:
            noise.Reset(false);seed(noise._timer);noise._timer._lastOutput=in[7];
            noise._shiftRegister=word(in+5);noise._modeFlag=in[11]!=0;
            noise._envelope._constantVolume=true;noise._envelope._volume=in[10];noise._envelope.LengthCounter._counter=1;
            noise.Run(delta);save(noise._timer);put(out+4,noise._shiftRegister);out[6]=noise.GetOutput();result=out[6];break;
        case 4:{
            ApuTimer timer(AudioChannel::Square1,&console.mixer);seed(timer);
            while(timer.Run(delta))result++;
            save(timer);break;
        }
        default:return 2;
        }
        put(out+7,result);std::cout.write(reinterpret_cast<char*>(out),sizeof(out));
    }
    return std::cin.eof()?0:3;
}
