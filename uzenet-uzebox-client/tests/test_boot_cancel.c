#include "../uzenet_boot_client.h"
#include <assert.h>
#include <stdio.h>
static unsigned frames,cancel_at=3;
static uint8_t last_low;
int16_t UzenetPlatformUartGet(void){return -1;}
void UzenetPlatformUartPut(uint8_t b){(void)b;}
void UzenetPlatformUartReopen(uint32_t b){(void)b;}
void UzenetPlatformUartFlushRx(void){}
void UzenetPlatformLinkPin(uint8_t low){last_low=low;}
uint8_t UzenetPlatformLinkPinRead(void){return last_low?0u:1u;}
void UzenetPlatformWaitFrame(void){frames++;}
uint8_t UzenetPlatformCancelled(void){return frames>=cancel_at;}
int main(void){
    assert(UzenetBootWaitForLink(1800)==UZENET_BOOT_CANCELLED && frames==3);
    frames=0;assert(UzenetBootSetCurrentBaud(115200,12,90)==UZENET_BOOT_CANCELLED && frames==3 && !last_low);
    frames=0;cancel_at=15;assert(UzenetBootSetCurrentBaud(115200,12,90)==UZENET_BOOT_CANCELLED && frames==15 && !last_low);
    puts("PASS: cancellable binary PA7 saved-link and baud bootstrap without stalling");
    return 0;
}
