/* Host-only state-injection wrapper. Actual envelope operations execute the
 * unchanged pinned Mesen header, with the existing counter/console plumbing. */
#include "pch.h"
struct ApuEnvelopeState { bool ConstantVolume;uint8_t Counter;int8_t Divider;bool Loop,StartFlag;uint8_t Volume; };
#define private public
#define protected public
#include "ApuEnvelope.h"
#undef protected
#undef private
int main(){
    NesConsole console;ApuEnvelope env(AudioChannel::Square1,&console);uint8_t in[7];
    while(std::cin.read(reinterpret_cast<char*>(in),7)){
        env._start=in[1]!=0;env._divider=static_cast<int8_t>(in[2]);env._counter=in[3];
        env._constantVolume=(in[4]&16)!=0;env._volume=in[4]&15;
        env.LengthCounter._halt=in[5]!=0;env.LengthCounter._counter=in[6];
        uint8_t value=0;
        switch(in[0]){
            case 0:env.Reset(false);break;
            case 1:env.ResetEnvelope();break;
            case 2:env.TickEnvelope();break;
            case 3:value=static_cast<uint8_t>(env.GetVolume());break;
            default:return 2;
        }
        uint8_t out[4]={static_cast<uint8_t>(env._start),static_cast<uint8_t>(env._divider),env._counter,value};
        std::cout.write(reinterpret_cast<char*>(out),4);
    }
    return std::cin.eof()?0:3;
}
