#include "../uzenet_boot_client.h"
#include <assert.h>
#include <stdio.h>
static unsigned frames,cancel_at=3,rxpos,ack;
int16_t UzenetPlatformUartGet(void){static const char ok[]="OK\r\n";return ack&&frames>=64&&rxpos<4?ok[rxpos++]:-1;}
void UzenetPlatformUartPut(uint8_t b){(void)b;}
void UzenetPlatformUartReopen(uint32_t b){(void)b;}
void UzenetPlatformUartFlushRx(void){}
void UzenetPlatformWaitFrame(void){frames++;}
uint8_t UzenetPlatformCancelled(void){return frames>=cancel_at;}
int main(void){
    assert(UzenetBootWaitForLink(1800)==UZENET_BOOT_CANCELLED && frames==3);
    frames=0;assert(UzenetBootSetCurrentBaud(115200,12,90)==UZENET_BOOT_CANCELLED && frames<=5);
    frames=0;cancel_at=80;ack=1;assert(UzenetBootSetCurrentBaud(115200,12,90)==UZENET_BOOT_CANCELLED&&frames==80);
    puts("PASS: cancellable saved-link and baud bootstrap, without waiting for network deadlines");
}
