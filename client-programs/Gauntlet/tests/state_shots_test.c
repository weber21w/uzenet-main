/* Ordered storage effects versus the retained C, including full byte inputs. */
#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;
typedef struct {u16 x,y;u8 direction,life;} Shot;
#define STORAGE __attribute__((used,section(".progmem.data.state_fields")))
/* Force the cursor across a flash-page boundary in this isolated fixture. */
const u8 state_padding[240] STORAGE __attribute__((aligned(256)))={0};
#define F(n) (((n*73U)&4095U)|((n&15U)<<12))
const u16 state_fields[] STORAGE={
 F(0),F(1),F(2),F(3),F(4),F(5),F(6),F(7),F(8),F(9),F(10),F(11),F(12),F(13),F(14),F(15),
 F(16),F(17),F(18),F(19),F(20),F(21),F(22),F(23),F(24),F(25),F(26),F(27),F(28),F(29),F(30),F(31),
 F(32),F(33),F(34),F(35),F(36),F(37),F(38),F(39),F(40),F(41),F(42),F(43),F(44),F(45),F(46),F(47),F(48),F(49),F(50),F(51)};
const u8 state_fields_end[0] STORAGE={};
static u8 trace[512],expected[512],payload_mode;
static u16 length;
volatile u8 passed;volatile u16 failure,cases;
extern void StateCopy(u8),FireballPut(u8,Shot *),LobWrite(u8,u8);
extern void SpiRamReadInto(u8,u16,void *,u16),SpiRamWriteFrom(u8,u16,const void *,u16),SpiRamWriteU8(u8,u16,u8);
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void byte(u8 v){CHECK(length<sizeof trace);trace[length++]=v;}
static void word(u16 v){byte(v);byte(v>>8);}
void ReadModel(u8 bank,u16 a,void *p,u16 n){byte(1);byte(bank);word(a);word((u16)p);word(n);}
void WriteModel(u8 bank,u16 a,const void *p,u16 n){
    byte(2);byte(bank);word(a);word((u16)p);word(n);
    if(payload_mode){CHECK(n==6);const u8 *b=p;for(u8 i=0;i<6;++i)byte(b[i]);}
}
void ByteModel(u8 bank,u16 a,u8 v){byte(3);byte(bank);word(a);byte(v);}
static void StateCopyReference(u8 load){
    u16 a=(u16)120000UL;
    for(u8 i=0;i<sizeof(state_fields)/sizeof(state_fields[0]);++i){
        u16 entry=pgm_read_word(state_fields+i);void *p=(void *)((entry&4095)+0x100);
        u8 n=(entry>>12)+1;if(n==16)n=33;
        if(load)SpiRamReadInto(1,a,p,n);else SpiRamWriteFrom(1,a,p,n);a+=n;
    }
}
static void LobWriteReference(u8 a,u8 v){SpiRamWriteU8(1,(u16)97088UL+a,v);}
static void FireballPutReference(u8 slot,Shot *shot){
    if(slot<6)SpiRamWriteFrom(1,(u16)120160UL+slot*6,shot,6);
    else if(!shot->life){slot=9-slot;LobWriteReference(0x39+slot,128);LobWriteReference(0x2f+slot,128);}
}
static void compare(u16 n){
    CHECK(n==length&&!memcmp(trace,expected,n));u8 zero;asm volatile("mov %0,r1":"=r"(zero));CHECK(!zero);++cases;
}
int main(void){
    CHECK((u16)state_fields_end-(u16)state_fields==sizeof state_fields);
    CHECK(((u16)state_fields&255)==240);
    for(u16 mode=0;mode<256;++mode){
        length=0;StateCopyReference(mode);u16 n=length;memcpy(expected,trace,n);
        length=0;StateCopy(mode);compare(n);
    }
    payload_mode=1;const u8 lives[]={0,1,128,255};
    for(u16 slot=0;slot<256;++slot)for(u8 i=0;i<4;++i)for(u8 seed=0;seed<4;++seed){
        Shot shot={slot*257U+seed,slot*173U+seed*109U,seed*85U,lives[i]};
        length=0;FireballPutReference(slot,&shot);u16 n=length;memcpy(expected,trace,n);
        length=0;FireballPut(slot,&shot);compare(n);
    }
    const u8 values[]={0,1,127,128,254,255};
    for(u16 a=0;a<256;++a)for(u8 i=0;i<6;++i){
        length=0;LobWriteReference(a,values[i]);u16 n=length;memcpy(expected,trace,n);
        length=0;LobWrite(a,values[i]);compare(n);
    }
    passed=1;test_done();for(;;){}
}
