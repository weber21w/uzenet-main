/* Host-only state injection around unchanged primary Square/Triangle headers.
 * Mixer/config stubs provide transport; they do not implement control logic.
 */
#include "pch.h"
#define private public
#define protected public
#include "SquareChannel.h"
#include "TriangleChannel.h"
#undef protected
#undef private
int main(){
    NesConsole console;SquareChannel square(AudioChannel::Square1,&console,false);
    TriangleChannel triangle(&console);uint8_t in[9];
    while(std::cin.read(reinterpret_cast<char*>(in),9)){
        uint8_t out[10]{};unsigned op=in[0];
        if(op<16){
            square._isChannel1=in[7]!=0;
            square._sweepEnabled=(in[6]&128)!=0;square._sweepNegate=(in[6]&8)!=0;
            square._sweepShift=in[6]&7;square._realPeriod=in[1]|in[2]<<8;
            square._sweepDivider=in[3];square._reloadSweep=in[4]!=0;square._sweepPeriod=in[5];
            square.UpdateTargetPeriod();
            switch(op){
                case 0:square.Reset(false);break;
                case 1:square.InitializeSweep(in[6]);break;
                case 2:square.WriteRam(0x4002,in[8]);break;
                case 3:square.WriteRam(0x4003,in[8]);break;
                case 4:square.TickSweep();break;
                case 5:out[9]=square.IsMuted();break;
                default:return 2;
            }
            out[0]=square._realPeriod;out[1]=square._realPeriod>>8;
            out[2]=square._sweepDivider;out[3]=square._reloadSweep;out[4]=square._sweepPeriod;
            out[5]=square._sweepTargetPeriod;out[6]=square._sweepTargetPeriod>>8;
            out[7]=square._sweepTargetPeriod<=0x7ff;out[8]=square.IsMuted();
        }else{
            triangle._linearCounter=in[1];triangle._linearReloadFlag=in[2]!=0;
            triangle._linearCounterReload=in[6]&127;triangle._linearControlFlag=(in[6]&128)!=0;
            triangle._lengthCounter._counter=in[7];
            switch(op){
                case 16:triangle.Reset(false);break;
                case 17:triangle.WriteRam(0x400b,in[8]);break;
                case 18:triangle.TickLinearCounter();break;
                case 19:break;
                default:return 2;
            }
            // Check the actual sequencer advance condition through Run(), with
            // one elapsed timer edge. This does not zero/mute the held DAC.
            triangle._timer.Reset(false);triangle._sequencePosition=0;
            triangle.Run(1);
            out[0]=triangle._linearCounter;out[1]=triangle._linearReloadFlag;
            out[2]=in[3];out[3]=in[4];out[4]=in[5];
            out[8]=triangle._sequencePosition!=0;
            if(op==19)out[9]=out[8];
        }
        std::cout.write(reinterpret_cast<char*>(out),10);
    }
    return std::cin.eof()?0:3;
}
