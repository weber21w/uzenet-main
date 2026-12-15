#include <avr/io.h>
#include <stdint.h>
#include <string.h>
#include "../gameplay/jnb_camera.h"
#include "../gameplay/jnb_camera_ref.inc"
extern uint16_t JnbMeasureCoreCall(void (*)(void),uint16_t,uint16_t,uint16_t);
extern uint8_t JnbCheckCoreAbi3(void (*)(void),uint16_t,uint16_t,uint16_t);
volatile uint8_t core_result;
volatile uint32_t core_cases,core_clocks[54];
static int16_t xy[4];
static uint16_t a[6],b[6];
static void check_pair(int16_t x,int16_t y){
    xy[0]=x;xy[1]=y;xy[2]=0x1234;xy[3]=0x5678;
    for(uint8_t k=0;k<6;k++)a[k]=b[k]=0xa55a;
    /* Separated destinations detect overruns and incorrect pointer handling. */
    JnbCameraForPlayer(xy,a+1,a+4);
    jnb_camera_reference(xy,b+1,b+4);
    if(memcmp(a,b,sizeof a) || xy[0]!=x || xy[1]!=y || xy[2]!=0x1234 || xy[3]!=0x5678){
        core_result=1;for(;;);
    }
    core_cases++;
}
int main(void){
    TCCR1B=_BV(CS10);
    uint16_t v=0;
    do{check_pair(v,(uint16_t)(v*109u+173u));}while(++v);
    const int16_t edge[]={-32768,-1,0,5119,5120,5121,7679,7680,7681,
        11263,11264,11265,14847,14848,14849,32767};
    for(uint8_t x=0;x<16;x++)for(uint8_t y=0;y<16;y++)check_pair(edge[x],edge[y]);
    for(uint16_t n=0;n<4096;n++){
        xy[0]=(uint16_t)(n*13u);xy[1]=(uint16_t)(n*29u);
        core_clocks[0]+=JnbMeasureCoreCall((void (*)(void))JnbCameraForPlayer,(uint16_t)xy,(uint16_t)(a+1),(uint16_t)(a+4));
        core_clocks[1]+=JnbMeasureCoreCall((void (*)(void))jnb_camera_reference,(uint16_t)xy,(uint16_t)(b+1),(uint16_t)(b+4));
        xy[0]=(uint16_t)(n*13u)%22528u;xy[1]=(uint16_t)(n*29u)%17408u;
        core_clocks[2]+=JnbMeasureCoreCall((void (*)(void))JnbCameraForPlayer,(uint16_t)xy,(uint16_t)(a+1),(uint16_t)(a+4));
        core_clocks[3]+=JnbMeasureCoreCall((void (*)(void))jnb_camera_reference,(uint16_t)xy,(uint16_t)(b+1),(uint16_t)(b+4));
    }
    if(!JnbCheckCoreAbi3((void (*)(void))JnbCameraForPlayer,(uint16_t)xy,(uint16_t)(a+1),(uint16_t)(a+4))){core_result=2;for(;;);}
    core_cases++;core_result=165;for(;;);
}
