/* Independent scalar model of the compact SDL butterfly adaptation. */
#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
uint8_t jnb_frame_counter;
volatile uint8_t core_result;
volatile uint32_t core_cases,core_clocks[54];
extern const uint8_t ban_map[17][11] PROGMEM;
extern void JnbButterflyAdvance(uint8_t *);
extern uint8_t JnbCheckCoreAbi(void (*)(void),uint16_t,uint16_t);
static uint32_t seed=73;
static uint8_t actual[22],expected[20];
static uint32_t random32(void){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
static uint16_t word(uint8_t *p){return p[0]|(uint16_t)p[1]<<8;}
static void put16(uint8_t *p,uint16_t n){p[0]=n;p[1]=n>>8;}
static int32_t position(uint8_t *p){int32_t n=p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16;return n&0x800000L?n-0x1000000L:n;}
static void put24(uint8_t *p,int32_t n){p[0]=n;p[1]=n>>8;p[2]=n>>16;}
static uint8_t cell(uint8_t *p){
 int16_t x=position(p)>>8,y=position(p+7)>>8;
 if(x<0 || y<0 || x/16>=22 || y/16>=17)return 0;
 uint8_t n=pgm_read_byte(&ban_map[y/16][x/32]);return (x/16)&1?n>>4:n&15;
}
static void axis(uint8_t *s,uint8_t offset,uint8_t mask){
 uint16_t rng=word(s+14);uint16_t bit=((rng>>0)^(rng>>2)^(rng>>3)^(rng>>5))&1;
 rng=(rng>>1)|(bit<<15);put16(s+14,rng);
 uint8_t *p=s+offset;
 int16_t acc=(int16_t)word(p+5)+(int16_t)(rng&mask)-(mask+1)/2;
 if(acc < -1024)acc=-1024;if(acc>1024)acc=1024;put16(p+5,acc);
 int32_t v=(int16_t)word(p+3);v+=acc;if(v < -32768L)v=-32768L;if(v>32767L)v=32767L;
 int32_t pos=position(p)+(v>>8);int16_t pixel=pos>>8,lo=offset?0:16,hi=offset?255:350;
 if(pixel<lo || pixel>hi){pos=(int32_t)(pixel<lo?lo:hi)<<8;v=(-v)>>2;acc=0;}
 put24(p,pos);put16(p+3,v);put16(p+5,acc);
 if(cell(s)){
  pixel=pos>>8;pixel=v<0?(pixel+16)&~15:((pixel-16)&~15)+15;
  put24(p,(int32_t)pixel*256);put16(p+3,(-v)>>2);put16(p+5,0);
 }
}
static void model(uint8_t *s){
 if(s[19]!=167){
  memset(s,0,20);s[1]=72;s[8]=104;s[14]=225;s[15]=172;s[4]=s[11]=64;s[17]=2;s[19]=167;
 }else if(s[18]==jnb_frame_counter)return;
 axis(s,0,127);axis(s,7,63);
 uint8_t dir=s[4]&128;if((s[16]&128)!=dir){s[16]=dir;s[17]=2;}
 if(!--s[17]){s[17]=2;s[16]++;if((s[16]&127)>=10)s[16]-=10;}
 s[18]=jnb_frame_counter;
}
int main(void){
 core_clocks[0]=350;core_clocks[2]=255;
 for(uint32_t n=0;n<100000;n++){
  actual[0]=0x5a;actual[21]=0xa5;
  uint8_t *s=actual+1;
  if(n<50000){
   memset(s,0,20);put24(s,(random32()%(351UL*256)));put24(s+7,random32()%65536);
   for(uint8_t a=0;a<14;a+=7){put16(s+a+3,random32());put16(s+a+5,(int16_t)(random32()%2049)-1024);}
   put16(s+14,random32()|1);s[16]=(random32()%10)|(random32()&128);s[17]=1+random32()%2;
   s[18]=random32();s[19]=n%101?167:0;jnb_frame_counter=s[18]+(n%97?1:0);
  }else {if(n==50000)memset(s,0,20);jnb_frame_counter++;}
  memcpy(expected,s,20);model(expected);
  if(!JnbCheckCoreAbi((void (*)(void))JnbButterflyAdvance,(uint16_t)s,0)){core_result=1;for(;;);}
  if(memcmp(s,expected,20) || actual[0]!=0x5a || actual[21]!=0xa5){core_result=2;for(;;);}
  if(n>=50000){
   uint16_t x=word(s+1),y=word(s+8);
   if(x<core_clocks[0])core_clocks[0]=x;if(x>core_clocks[1])core_clocks[1]=x;
   if(y<core_clocks[2])core_clocks[2]=y;if(y>core_clocks[3])core_clocks[3]=y;
  }
  core_cases++;
 }
 core_result=165;for(;;);
}
