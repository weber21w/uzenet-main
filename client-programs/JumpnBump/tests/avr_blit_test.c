/* Execute the production assembly in an AVR emulator, comparing every byte
 * and returned walking mask with the scalar definition. Palette +248 crosses
 * a flash page. Output guard bytes catch an overrun. */
#include <avr/pgmspace.h>
#include <avr/io.h>
#include <stdint.h>
#include "../data/mode18_foreground_presence.inc"
extern uint16_t M18BlitMaterialForward(uint8_t *,const uint8_t *,const uint8_t *,uint16_t,uint8_t);
extern uint16_t M18BlitMaterialReverse(uint8_t *,const uint8_t *,const uint8_t *,uint16_t,uint8_t);
extern void JnbFetchBackgroundRows(uint16_t,uint8_t,uint8_t,uint8_t *);
extern void JnbRestoreEdgeRows(uint16_t,uint8_t,uint8_t,uint8_t *);
extern uint16_t JnbForegroundVisible(uint16_t,uint16_t,uint8_t);
extern uint16_t JnbForegroundVisiblePrevious(uint16_t,uint16_t,uint8_t);
extern void JnbMixSfxSamples(volatile uint8_t *,uint8_t);
extern uint8_t SpiRamInit(void);
extern void SpiRamSeqWriteStart(uint8_t,uint16_t);
extern void SpiRamSeqWriteU8(uint8_t);
extern void SpiRamSeqWriteEnd(void);
extern void SpiRamSeqReadStart(uint8_t,uint16_t);
extern uint8_t SpiRamSeqReadU8(void);
extern void SpiRamSeqReadEnd(void);
const uint8_t pixels[32] PROGMEM __attribute__((aligned(8)))={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,15,3,12,5,8,2,9,6,4,11,1,14,7,13,0,10};
const uint8_t palette[512] PROGMEM __attribute__((aligned(256)))={
 [248]=21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36};
volatile uint8_t blit_result;
volatile uint32_t blit_cases;
uint8_t jnb_ram_banks;
volatile uint32_t fg_asm_cycles,fg_c_cycles;
volatile uint32_t fg_previous_cycles;
volatile uint32_t mix_asm_cycles,mix_c_cycles;
static __attribute__((noinline)) void mix_c(volatile uint8_t *out,uint8_t n){
 for(uint8_t i=0;i<n;i++){
  int16_t mix=(int16_t)out[i]+((int16_t)SpiRamSeqReadU8()-128)*3/4;
  if(mix<0)mix=0;if(mix>255)mix=255;out[i]=mix;
 }
}
static __attribute__((noinline)) uint16_t foreground_c(uint16_t x,uint16_t y,uint8_t flip){
 if(x>=352 || y>=256)return 0xffff;
 uint8_t col=x>>3,shift=x&7;
 SpiRamSeqReadStart(jnb_ram_banks-1,0xd000u+y*44u+col);
 uint16_t b=(uint16_t)SpiRamSeqReadU8()<<8;
 if(col<43)b|=SpiRamSeqReadU8();
 uint8_t next=col<42?SpiRamSeqReadU8():0;SpiRamSeqReadEnd();
 if(shift)b=(b<<shift)|(next>>(8-shift));
 if(flip){uint16_t reverse=0;for(uint8_t i=0;i<16;i++){reverse=(reverse<<1)|(b&1);b>>=1;}b=reverse;}
 return ~b;
}
int main(void){
 uint8_t actual[12],expected[12];uint16_t random=0x1234;
 for(uint8_t flip=0;flip<2;flip++)for(uint8_t n=1;n<=8;n++)for(uint16_t test=0;test<512;test++){
  random=random*25173u+13849u;
  uint16_t mask=test==0?0:test==1?0xffff:test==2?0xaaaa:test==3?0x5555:random;
  uint16_t reference=mask;
  for(uint8_t i=0;i<12;i++)actual[i]=expected[i]=0xa7;
  for(uint8_t i=0;i<n;i++){
   if(reference&(flip?1:0x8000))expected[2+i]=pgm_read_byte(palette+248+pgm_read_byte(pixels+16+(flip?-i:i)));
   reference=flip?reference>>1:reference<<1;
  }
  uint16_t result=flip?M18BlitMaterialReverse(actual+2,pixels+16,palette+248,mask,n)
                      :M18BlitMaterialForward(actual+2,pixels+16,palette+248,mask,n);
  if(result!=reference){blit_result=1;for(;;);}
  for(uint8_t i=0;i<12;i++)if(actual[i]!=expected[i]){blit_result=2;for(;;);}
  uint8_t zero;__asm__ volatile("mov %0,__zero_reg__":"=r"(zero));
  if(zero){blit_result=3;for(;;);}
  blit_cases++;
 }
 /* Production background assembly: real emulated SPI, both map banks,
  * arbitrary columns, all 1..8-row lengths, output guard bytes. */
 DDRD|=_BV(PD6);PORTD|=_BV(PD6);
 if(!SpiRamInit()){blit_result=4;for(;;);}
 for(uint8_t bank=0;bank<2;bank++){
  for(uint8_t y=0;y<16;y++)for(uint8_t x=0;x<44;x++){
   uint16_t row=(uint16_t)(uintptr_t)(pixels+((x+y)&3)*8);
   SpiRamSeqWriteStart(bank,0x1000+y*88u+x*2u);
   SpiRamSeqWriteU8(row);SpiRamSeqWriteU8(row>>8);SpiRamSeqWriteEnd();
  }
  for(uint8_t y=0;y<8;y++)for(uint8_t x=0;x<44;x++)for(uint8_t n=1;n<=8;n++){
   uint8_t out[66];for(uint8_t i=0;i<66;i++)out[i]=0xa7;
   JnbFetchBackgroundRows(0x1000+y*88u+x*2u,bank,n,out+1);
   for(uint8_t q=0;q<n;q++)for(uint8_t k=0;k<8;k++){
    if(out[1+q*8+k]!=pgm_read_byte(pixels+((x+y+q)&3)*8+k)){
     blit_result=5;for(;;);
    }
   }
   if(out[0]!=0xa7 || out[1+n*8]!=0xa7){blit_result=6;for(;;);}
   blit_cases++;
   if(x<43){
    for(uint8_t i=0;i<66;i++)out[i]=0xa7;
    JnbRestoreEdgeRows(0x1000+y*88u+x*2u,bank,n,out+1);
    for(uint8_t q=0;q<n;q++){
     uint16_t a=(uint16_t)(uintptr_t)(pixels+((x+y+q)&3)*8);
     uint16_t b=(uint16_t)(uintptr_t)(pixels+((x+y+q+1)&3)*8);
     uint32_t packed=(a>>3)|((uint32_t)(b>>3)<<12);
     for(uint8_t k=0;k<3;k++)if(out[1+q*3+k]!=(uint8_t)(packed>>(8*k))){blit_result=7;for(;;);}
    }
    if(out[0]!=0xa7 || out[1+n*3]!=0xa7){blit_result=8;for(;;);}
    blit_cases++;
   }
  }
 }
 /* Every world pixel and both mask directions, using real emulated SPI. */
 jnb_ram_banks=2;
 SpiRamSeqWriteStart(1,0xd000);
 for(uint16_t y=0;y<256;y++)for(uint8_t col=0;col<44;col++)
  SpiRamSeqWriteU8((pgm_read_byte(jnb_foreground_presence+(y>>3)*11u+(col>>2))&1)
                  ? (uint8_t)(col*37u+y*17u) : 0);
 SpiRamSeqWriteEnd();
 TCCR1A=0;TCCR1B=_BV(CS10);TCNT1=0;
 for(uint16_t y=0;y<256;y++)for(uint16_t x=0;x<352;x++)for(uint8_t flip=0;flip<2;flip++){
  uint16_t expected=0;
  for(uint8_t k=0;k<16;k++){
   uint16_t xx=x+k;
   uint8_t hidden=xx<352 &&
       (pgm_read_byte(jnb_foreground_presence+(y>>3)*11u+(xx>>5))&1) &&
       ((uint8_t)((xx>>3)*37u+y*17u)&(128u>>(xx&7)));
   if(!hidden)expected|=flip?1u<<k:0x8000u>>k;
  }
  uint16_t start=TCNT1;
  uint16_t result=JnbForegroundVisible(x,y,flip);
  fg_asm_cycles+=(uint16_t)(TCNT1-start);
  if(result!=expected){blit_result=9;for(;;);}
  start=TCNT1;result=JnbForegroundVisiblePrevious(x,y,flip);
  fg_previous_cycles+=(uint16_t)(TCNT1-start);
  if(result!=expected){blit_result=17;for(;;);}
  start=TCNT1;result=foreground_c(x,y,flip);
  fg_c_cycles+=(uint16_t)(TCNT1-start);
  if(result!=expected){blit_result=12;for(;;);}
  uint8_t zero;__asm__ volatile("mov %0,__zero_reg__":"=r"(zero));
  if(zero){blit_result=10;for(;;);}
  blit_cases++;
 }
 if(JnbForegroundVisible(352,0,0)!=0xffff || JnbForegroundVisible(0,256,1)!=0xffff || JnbForegroundVisible(65535,65535,1)!=0xffff){blit_result=11;for(;;);}
 /* Exhaustive PCM pairs, including signed rounding and both saturation
  * limits. Sequential reads cross a 64 KiB SPI boundary. */
 SpiRamSeqWriteStart(0,0xff80);
 for(uint16_t v=0;v<256;v++)SpiRamSeqWriteU8(v);
 SpiRamSeqWriteEnd();
 for(uint16_t base=0;base<256;base++)for(uint16_t offset=0;offset<256;offset+=64){
  uint8_t out[66],ref[66];
  for(uint8_t i=0;i<66;i++)out[i]=ref[i]=base;
  SpiRamSeqReadStart(offset>=128,0xff80+offset);
  uint16_t start=TCNT1;JnbMixSfxSamples(out+1,64);
  mix_asm_cycles+=(uint16_t)(TCNT1-start);
  uint8_t zero;__asm__ volatile("mov %0,__zero_reg__":"=r"(zero));
  if(zero){blit_result=13;for(;;);}
  SpiRamSeqReadEnd();
  SpiRamSeqReadStart(offset>=128,0xff80+offset);
  start=TCNT1;mix_c(ref+1,64);mix_c_cycles+=(uint16_t)(TCNT1-start);
  SpiRamSeqReadEnd();
  for(uint8_t i=0;i<64;i++){
   int16_t expected=(int16_t)base+((int16_t)(offset+i)-128)*3/4;
   if(expected<0)expected=0;if(expected>255)expected=255;
   if(out[1+i]!=expected || ref[1+i]!=expected){blit_result=14;for(;;);}
   blit_cases++;
  }
  if(out[0]!=base || out[65]!=base){blit_result=15;for(;;);}
 }
 /* Every chunk length and unaligned output, also straddling a bank boundary. */
 for(uint16_t offset=0;offset<256;offset+=96)
 for(uint8_t pad=0;pad<4;pad++)for(uint8_t n=0;n<=64;n++){
  uint8_t out[69];for(uint8_t i=0;i<69;i++)out[i]=128;
  SpiRamSeqReadStart(offset>=128,0xff80+offset);
  JnbMixSfxSamples(out+pad,n);SpiRamSeqReadEnd();
  for(uint8_t i=0;i<69;i++){
   uint8_t expected=128;
   if(i>=pad && i<pad+n)expected=128+((int16_t)(offset+i-pad)-128)*3/4;
   if(out[i]!=expected){blit_result=16;for(;;);}
  }
  blit_cases++;
 }
 blit_result=0xa5;for(;;);
}
