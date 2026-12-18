#include <stdint.h>
#define _BV(n) (1u<<(n))
enum {RXC0=7,UDRE0=5,TXC0=6,DOR0=3,FE0=4,UPE0=2};
uint8_t CaptureStatus(void),CaptureRead(void);
void CaptureWrite(uint8_t),CaptureClear(void);
#define AT_STATUS() CaptureStatus()
#define AT_RX() CaptureRead()
#define AT_TX(b) CaptureWrite(b)
#define AT_CLEAR_TX() CaptureClear()
uint8_t SpiRamInit(void);
void SpiRamWriteFrom(uint8_t,uint16_t,void*,uint16_t);
void SpiRamReadInto(uint8_t,uint16_t,void*,uint16_t);
void SpiRamWriteU8(uint8_t,uint16_t,uint8_t);
