#include "../client/un_pa7.h"
/* These must fold at compile time, including with AVR's 16-bit int. */
typedef char tail_9600[UN_PA7_RX_TAIL_RESERVE(9600UL)==2?1:-1];
typedef char tail_57600[UN_PA7_RX_TAIL_RESERVE(57600UL)==7?1:-1];
typedef char tail_115200[UN_PA7_RX_TAIL_RESERVE(115200UL)==13?1:-1];
typedef char tail_max[UN_PA7_RX_TAIL_RESERVE(0xffffffffUL)==55?1:-1];
/* Compile the client helpers on the actual AVR ISA; no game integration. */
int main(void) {
    UnPa7Release();
    for(;;) {
        if(UnPa7IsHigh())UnPa7Ready();
        else UnPa7Pause();
    }
}
