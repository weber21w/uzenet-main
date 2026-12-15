#include <stdint.h>
#include <string.h>
#include <avr/io.h>
typedef struct {
 int16_t x,y,x_add,y_add;
 uint8_t pad;
#if !JNB_AUDIO
 uint8_t last_pad;
#endif
 uint8_t state,respawn_timer,bumps;
#if !JNB_AUDIO
 uint8_t bumped[4];
#endif
 uint8_t anim,anim_tick;
} Player;
typedef char PlayerSize[sizeof(Player)==(JNB_AUDIO?14:19)?1:-1];
volatile uint8_t core_result,apply_return;
volatile uint32_t core_cases,core_clocks[54];
uint8_t jnb_frame_counter,jnb_spring_frame;
uint16_t apply_parameters[4];
extern uint8_t JnbApplyWorld(Player *,const uint8_t *,uint16_t,uint8_t);
extern uint8_t CheckApplyAbi(void);
extern uint16_t JnbMeasureCoreCall4(void (*)(void),uint16_t,uint16_t,uint16_t,uint16_t);
void JnbAudioSfx(uint8_t);
static uint8_t actual[sizeof(Player)*4+260] __attribute__((aligned(256)));
static uint8_t expected[sizeof(actual)],data[296],saved[296];
typedef struct {uint8_t count,call[5][3+sizeof(Player)*4];} Trace;
static Trace actual_trace,expected_trace,*trace;
static Player *p,*q;
static uint8_t *world,*trace_players,mask,initial_frame,initial_spring;
static uint16_t epoch,offset;
static uint32_t rng=0x48ace731;
static uint8_t next(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static void put16(uint8_t *v,uint16_t n){v[0]=n;v[1]=n>>8;}
void RecordSfx(uint8_t id){
 if(trace->count>=5){core_result=9;for(;;);}
 uint8_t *v=trace->call[trace->count++];v[0]=id;v[1]=jnb_frame_counter;v[2]=jnb_spring_frame;
 memcpy(v+3,trace_players,sizeof(Player)*4);
}
/* Original two-pass semantics, with explicit result codes for rejection. */
static __attribute__((noinline)) uint8_t ReferenceApply(Player *players,const uint8_t *v,uint16_t e,uint8_t m){
 if((v[0]|((uint16_t)v[1]<<8))!=e)return 0;
 if(v[3]>=6)return 2;
 for(uint8_t i=0;i<4;i++){
  if(!(m&(1u<<i)))continue;
  const uint8_t *s=v+4+8*i;int16_t x,y;memcpy(&x,s,2);memcpy(&y,s+2,2);
  if(x<0 || x>21567 || y>17408 || (s[6]&7)>6 || (s[6]>>4)>3)return 3;
 }
 for(uint8_t i=0;i<4;i++){
  if(!(m&(1u<<i)))continue;
  const uint8_t *s=v+4+8*i;Player *a=players+i;
#if JNB_AUDIO
  if(!(a->state&4) && (s[5]&4))JnbAudioSfx(2);
  else if(!(a->state&2) && (s[5]&2))JnbAudioSfx(4);
  else if((a->anim&7)!=2 && (s[6]&7)==2)JnbAudioSfx(0);
#endif
  memcpy(&a->x,s,4);a->bumps=s[4];a->state=s[5];a->anim=s[6];a->anim_tick=s[7];
 }
#if JNB_AUDIO
 if(jnb_spring_frame!=v[3] && !v[3])JnbAudioSfx(3);
#endif
 jnb_frame_counter=v[2];jnb_spring_frame=v[3];return 1;
}
static void randomize(void){
 uint8_t salt=next();for(uint16_t i=0;i<sizeof(actual);i++)actual[i]=(i*33u+salt)^(i>>2);
 salt=next();for(uint16_t i=0;i<sizeof(data);i++)data[i]=(i*13u+salt)^(i>>3);
 offset=2u+next();p=(Player *)(actual+offset);q=(Player *)(expected+offset);world=data+2u+next();
 epoch=(uint16_t)next()|((uint16_t)next()<<8);put16(world,epoch);world[2]=next();world[3]=next()%6;
 mask=next();initial_frame=next();initial_spring=next();
 for(uint8_t i=0;i<4;i++){
  uint8_t *v=world+4+8*i;
  put16(v,((uint16_t)next()|((uint16_t)next()<<8))%21568);
  put16(v+2,(int16_t)((uint16_t)next()|((uint16_t)next()<<8))%17409);
  v[4]=next();v[5]=next();v[6]=((next()%4)<<4)|(next()%7)|(next()&8);v[7]=next();
 }
}
static void check(void){
 memcpy(expected,actual,sizeof(actual));memcpy(saved,data,sizeof(data));
 memset(&actual_trace,0,sizeof(actual_trace));memset(&expected_trace,0,sizeof(expected_trace));
 trace=&expected_trace;trace_players=(uint8_t *)q;jnb_frame_counter=initial_frame;jnb_spring_frame=initial_spring;
 uint8_t result=ReferenceApply(q,world,epoch,mask),frame=jnb_frame_counter,spring=jnb_spring_frame;
 trace=&actual_trace;trace_players=(uint8_t *)p;jnb_frame_counter=initial_frame;jnb_spring_frame=initial_spring;
 apply_parameters[0]=(uint16_t)p;apply_parameters[1]=(uint16_t)world;apply_parameters[2]=epoch;apply_parameters[3]=mask;
 if(!CheckApplyAbi() || apply_return!=result || jnb_frame_counter!=frame || jnb_spring_frame!=spring ||
    memcmp(actual,expected,sizeof(actual)) || memcmp(data,saved,sizeof(data)) || memcmp(&actual_trace,&expected_trace,sizeof(actual_trace))){
  core_result=1;for(;;);
 }
 core_clocks[2+result]++;core_cases++;
}
int main(void){
 TCCR1B=_BV(CS10);uint16_t value=0;
 do{randomize();uint8_t car=value&3;mask=1u<<car;put16(world+4+8*car,value);check();}while(++value);
 do{randomize();uint8_t car=value&3;mask=1u<<car;put16(world+6+8*car,value);check();}while(++value);
 /* Invalid later slots must never partially commit earlier valid slots. */
 for(uint16_t a=0;a<256;a++)for(uint16_t m=0;m<256;m++){
  randomize();mask=m;world[10+8*(a&3)]=a;check();
 }
 for(uint16_t s=0;s<256;s++)for(uint8_t m=0;m<16;m++)for(uint8_t mismatch=0;mismatch<2;mismatch++){
  randomize();world[3]=s;mask=m;if(mismatch)epoch^=1;check();
 }
 for(uint16_t a=0;a<256;a++)for(uint16_t b=0;b<256;b++){
  randomize();mask=15;p[0].state=a;world[9]=b;check();
 }
 for(uint16_t a=0;a<256;a++)for(uint16_t b=0;b<256;b++){
  randomize();mask=15;p[0].anim=a;world[10]=b;check();
 }
 for(uint32_t n=0;n<30000UL;n++){
  randomize();if(n&1)world[next()%36]=next();if(n%7==0)epoch^=1;check();
 }
 /* Timed successful worlds have no SFX transitions, so the callback trace
  * copy is excluded from both columns. Same timer/ICALL wrapper. */
 for(uint16_t n=0;n<4096;n++){
  randomize();mask=n&15;initial_spring=world[3];
  for(uint8_t i=0;i<4;i++){p[i].state=world[9+8*i];p[i].anim=world[10+8*i];}
  memcpy(expected,actual,sizeof(actual));
  trace=&actual_trace;trace_players=(uint8_t *)p;actual_trace.count=0;jnb_spring_frame=initial_spring;jnb_frame_counter=initial_frame;
  core_clocks[0]+=JnbMeasureCoreCall4((void (*)(void))JnbApplyWorld,(uint16_t)p,(uint16_t)world,epoch,mask);
  uint8_t frame=jnb_frame_counter,spring=jnb_spring_frame;
  trace=&expected_trace;trace_players=(uint8_t *)q;expected_trace.count=0;jnb_spring_frame=initial_spring;jnb_frame_counter=initial_frame;
  core_clocks[1]+=JnbMeasureCoreCall4((void (*)(void))ReferenceApply,(uint16_t)q,(uint16_t)world,epoch,mask);
  if(memcmp(actual,expected,sizeof(actual)) || frame!=jnb_frame_counter || spring!=jnb_spring_frame || actual_trace.count || expected_trace.count){core_result=2;for(;;);}
  core_cases++;
 }
 core_result=165;for(;;);
}
