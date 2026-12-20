/* Uses the exact same pinned control objects as the verified tone reference.
 * No emulation behavior is duplicated by the additional output serializer. */
#define main old_tone_reference_main
#include "apu_control_reference/tone_bus.cpp"
#undef main
static std::array<uint8_t,14> controls(){
    std::array<uint8_t,14> out{};
    auto pulse=[&](unsigned p,SquareChannel& square){
        out[p]=square._realPeriod;out[p+1]=square._realPeriod>>8;out[p+2]=square._duty;
        out[p+3]=square.IsMuted()?0:static_cast<uint8_t>(square._envelope.GetVolume());
    };
    pulse(0,square1);pulse(4,square2);
    out[8]=triangle._timer.GetPeriod();out[9]=triangle._timer.GetPeriod()>>8;
    out[10]=triangle._lengthCounter.GetStatus()&&triangle._linearCounter>0;
    out[11]=registers[14]&15;out[12]=(registers[14]>>7)&1;out[13]=noise.GetVolume();
    return out;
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
        std::cout.write(reinterpret_cast<char*>(out),4);auto s=state();auto d=controls();
        std::cout.write(reinterpret_cast<char*>(s.data()),s.size());
        std::cout.write(reinterpret_cast<char*>(d.data()),d.size());
        std::cout.flush();
    }
    return std::cin.eof()?0:3;
}
