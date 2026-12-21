/* Actual AVR ABI/addressing regression for combat.S, with a deterministic
 * AudioRead stand-in. Real SPI/raster behavior is exercised by CUzeBox. */
#include <stdint.h>
#include <string.h>
typedef struct {uint16_t first,count;} Profile;
typedef struct {uint8_t pose,lift;int8_t dx;uint8_t flags,combat;} Frame;
extern Profile SequenceProfileAt(uint8_t,uint8_t);
extern Frame SequenceFrameAt(uint8_t,uint8_t,uint16_t);
extern void SequenceRead(uint8_t,uint16_t,void*,uint8_t);
typedef struct {int32_t height;int16_t vy,vx;uint16_t fraction;uint8_t profile,phase,forced,script;} Reaction;
extern void ReactionInit(Reaction*,int32_t,uint8_t,uint8_t,uint8_t,uint8_t);
typedef struct __attribute__((packed)) {
    uint16_t frames,dizzy,victims;int16_t vx,vy;
    uint16_t count;uint8_t period,threshold,window;
} ThrowProfile;
typedef struct {uint8_t pose;int8_t dx;uint8_t lift;int8_t victim_x,victim_lift;uint8_t victim_pose,flags,damage;} ThrowFrame;
extern ThrowFrame ThrowAt(uint8_t,uint16_t);
static ThrowProfile throw_profile;
static uint8_t throw_slot,scratch_size=5;
uint8_t walk_cache[256];
static uint8_t dst[256];
static uint32_t banks[2],profile_address,expected_address;
static Profile profile;
static uint16_t expected_size;
static uint8_t framed,reads;
volatile uint8_t passed;
volatile uint16_t failure;
volatile uint32_t comparisons;
__attribute__((noinline,used)) void test_done(void){asm volatile("nop");for(;;);}
#define CHECK(v) do{if(!(v)){failure=__LINE__;test_done();}}while(0)
static uint8_t value(uint32_t a){return a^(a>>8)^(a>>16)^(a>>24)^0x6d;}
void AudioRead(uint32_t address,void *out,uint16_t n){
    reads++;
    if(framed&&address==profile_address&&n==4){memcpy(out,&profile,4);return;}
    CHECK(address==expected_address&&n==expected_size);
    uint8_t *p=out;while(n--)*p++=value(address++);
}
void InteractionLoad(uint8_t slot,ThrowProfile *out){
    CHECK(slot==throw_slot);reads++;memcpy(out,&throw_profile,sizeof *out);
}
void ThrowRead(uint16_t address,void *out,uint8_t n){
    CHECK(address==expected_address&&n==8);reads++;
    uint32_t cursor=address;uint8_t *p=out;while(n--)*p++=value(cursor++);
}
static void guard(void){
    for(uint16_t i=0;i<256;i++)
        if(!(i>=176&&i<176U+scratch_size)&&!(i>=202&&i<206)&&!(i>=220&&i<224))CHECK(walk_cache[i]==(uint8_t)(i^0xb5));
    uint8_t zero;asm volatile("mov %0,r1":"=r"(zero));CHECK(!zero);
}
int main(void){
    for(uint16_t i=0;i<256;i++)walk_cache[i]=i^0xb5;
    for(uint8_t slot=0;slot<2;slot++){
        banks[slot]=slot?0x003ffff0UL:0x0001fffbUL;
        memcpy(walk_cache+202+slot*18,&banks[slot],4);
    }
    for(uint8_t slot=0;slot<2;slot++)for(uint16_t n=0;n<256;n++){
        framed=0;reads=0;uint16_t offset=(uint16_t)(n*257U);
        expected_address=banks[slot]+offset;expected_size=n;
        memset(dst,0xa5,sizeof dst);SequenceRead(slot,offset,dst,n);
        CHECK(reads==1);
        for(uint16_t i=0;i<256;i++)CHECK(dst[i]==(i<n?value(expected_address+i):0xa5));
        guard();comparisons++;
    }
    const uint16_t ages[]={0,1,2,107,108,255,256,511,512,65534,65535};
    for(uint8_t slot=0;slot<2;slot++)for(uint8_t move=0;move<98;move++){
        framed=1;profile_address=banks[slot]+(uint16_t)move*4;
        profile.first=move*701U;profile.count=move%7==0?0:move%7==1?1:move%7==2?108:move%7==3?256:move%7==4?513:65535;
        reads=0;Profile got=SequenceProfileAt(slot,move);CHECK(!memcmp(&got,&profile,4)&&reads==1);guard();comparisons++;
        for(uint8_t j=0;j<sizeof ages/sizeof ages[0];j++){
            uint16_t age=ages[j],index=age?age-1:0;if(index>=profile.count)index=profile.count-1;
            uint16_t offset=392+(uint16_t)(profile.first+index)*5;
            expected_address=banks[slot]+offset;expected_size=5;reads=0;
            Frame got=SequenceFrameAt(slot,move,age);
            for(uint8_t i=0;i<5;i++)CHECK(((uint8_t*)&got)[i]==value(expected_address+i));
            CHECK(reads==2);guard();comparisons++;
        }
    }
    for(uint16_t launch=0;launch<256;launch++)for(uint16_t reaction=0;reaction<256;reaction++)for(uint8_t face=0;face<2;face++){
        int32_t height=(int32_t)(0x87654321UL+launch*1234567UL+reaction*12345UL);
        uint8_t forced=launch^reaction;
        uint8_t p=launch==7?1:launch==10?2:launch==40?3:launch==1?5:reaction==11?6:0;
        int16_t vx=p==1?170:p==2?341:p==5?170:682;
        Reaction expected={height,p==1?1024:p==5?1248:(p==2||p==3)?1536:1104,face?-vx:vx,4096,p,0,forced,reaction==4?6:reaction==19?9:2};
        struct {uint8_t before;Reaction value;uint8_t after;} actual;
        memset(&actual,0xa5,sizeof actual);
        ReactionInit(&actual.value,height,launch,face,forced,reaction);
        CHECK(!memcmp(&actual.value,&expected,sizeof expected));
        CHECK(actual.before==0xa5&&actual.after==0xa5);
        comparisons++;
    }
    guard();
    scratch_size=15;
    const uint16_t counts[]={0,1,108,256,513,65535};
    for(throw_slot=0;throw_slot<2;throw_slot++)for(uint8_t k=0;k<6;k++){
        memset(&throw_profile,0x9b,sizeof throw_profile);
        throw_profile.frames=throw_slot?65520:5;
        throw_profile.count=counts[k];
        for(uint8_t j=0;j<sizeof ages/sizeof ages[0];j++){
            uint16_t age=ages[j],index=age<counts[k]?age:counts[k]-1;
            expected_address=(uint16_t)(throw_profile.frames+index*8U);reads=0;
            ThrowFrame got=ThrowAt(throw_slot,age);
            for(uint8_t i=0;i<8;i++)CHECK(((uint8_t*)&got)[i]==value(expected_address+i));
            CHECK(reads==2);guard();comparisons++;
        }
    }
    passed=1;test_done();
}
