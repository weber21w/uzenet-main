/* Host-only interactive transport for the existing primary reference.
 * Includes the same tested counter wrapper; only stdout flushing differs.
 */
#define main batch_reference_main
#include "apu_reference/reference.cpp"
#undef main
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
