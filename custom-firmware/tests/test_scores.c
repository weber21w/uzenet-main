#include "un_scores.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
static void put(uint8_t *p,uint32_t v){for(unsigned i=0;i<4;i++){p[i]=(uint8_t)v;v>>=8;}}
static uint32_t get(const uint8_t *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
int main(void){
    UnScores s={0};uint8_t out[22],request[19],open[9]={USCORE_OPEN,'J','O','U','S','T','7','8','0'};
    assert(uscores_command(&s,0,0,0,out)==4 && out[0]==1 && out[1]==8);
    assert(uscores_command(&s,open,9,0,out)==1 && out[0]==USCORE_OK);
    uint8_t submit[]={USCORE_SUBMIT,3,0x78,0x56,0x34,0x12};
    assert(uscores_command(&s,submit,6,0,out)==5 && out[0]==USCORE_PENDING);uint32_t first=get(out+1);
    assert(uscores_command(&s,submit,6,0,out)==5 && get(out+1)==first);
    assert(uscores_next(&s,0,request) && request[0]==0x78 && request[1]==1 && !memcmp(request+6,"JOUST780",8) && get(request+15)==0x12345678);
    uint8_t reply[64]={0};put(reply,first);reply[4]=0x90;reply[6]=3;
    reply[7]=0x12;reply[8]=0x34;reply[9]=0x56;reply[10]=0x78;reply[12]=2;
    for(unsigned n=0;n<13;n++){UnScores saved=s;assert(!uscores_receive(&s,reply,n) && !memcmp(&saved,&s,sizeof s));}
    assert(uscores_receive(&s,reply,13));assert(!uscores_receive(&s,reply,13));
    uint8_t status[5]={USCORE_STATUS};put(status+1,first);assert(uscores_command(&s,status,5,1,out)==8 && out[0]==USCORE_OK && out[6]==2);
    uint8_t top[]={USCORE_TOP,3,8};assert(uscores_command(&s,top,3,1,out)==5);uint32_t list=get(out+1);
    assert(uscores_next(&s,1,request));memset(reply,0,sizeof reply);put(reply,list);reply[4]=0x91;reply[6]=3;reply[7]=2;
    uint8_t records[]={0,1,0,0,0,99,3,'A','B','C',0,1,0,0,0,99,1,'Z'};
    memcpy(reply+8,records,sizeof records);unsigned total=8+sizeof records;
    for(unsigned n=0;n<total;n++){UnScores saved=s;assert(!uscores_receive(&s,reply,n) && !memcmp(&saved,&s,sizeof s));}
    assert(uscores_receive(&s,reply,total));uint8_t read[6]={USCORE_READ};put(read+1,list);
    assert(uscores_command(&s,read,6,2,out)==12 && out[0]==0 && out[1]==2 && out[3]==1 && get(out+4)==99 && out[8]==3 && !memcmp(out+9,"ABC",3));
    read[5]=1;assert(uscores_command(&s,read,6,2,out)==10 && out[3]==1 && out[9]=='Z');
    read[5]=2;assert(uscores_command(&s,read,6,2,out)==3 && out[0]==USCORE_EMPTY);
    /* Queue is bounded and OPEN cannot relabel an already accepted job. */
    for(unsigned i=0;i<4;i++){submit[2]=(uint8_t)i;assert(uscores_command(&s,submit,6,10,out)==5);}
    submit[2]=9;assert(uscores_command(&s,submit,6,10,out)==1 && out[0]==USCORE_BUSY);
    open[1]='X';assert(uscores_command(&s,open,9,11,out)==1 && !out[0]);assert(uscores_next(&s,11,request) && request[6]=='J');
    uscores_tick(&s,6011);put(status+1,get(request+2));assert(uscores_command(&s,status,5,6011,out)==8 && out[0]==USCORE_TIMEOUT);
    uscores_disconnect(&s);for(unsigned i=0;i<4;i++)assert(s.job[i].state!=USCORE_PENDING);
    /* IDs are fenced across wrap; clock timeout arithmetic also wraps. */
    s.serial=UINT32_MAX;assert(uscores_command(&s,submit,6,0,out)==1 && out[0]==USCORE_ERROR);
    memset(&s,0,sizeof s);assert(uscores_command(&s,open,9,UINT32_MAX-20,out));assert(uscores_command(&s,submit,6,UINT32_MAX-20,out)==5);
    assert(uscores_next(&s,UINT32_MAX-20,request));uscores_tick(&s,5990);assert(!s.active);
    /* Small-AVR packets must bind atomically and preserve all 24 score bits. */
    memset(&s,0,sizeof s);
    uint8_t part[]={USCORE_OPEN_PART,'J','O','U'};
    assert(uscores_command(&s,part,4,0,out)==1 && !out[0] && !s.bound);
    part[0]=USCORE_OPEN_PART|6;part[1]='8';part[2]='0';
    assert(uscores_command(&s,part,3,0,out)==1 && out[0]==USCORE_INVALID && !s.bound);
    part[0]=USCORE_OPEN_PART|3;memcpy(part+1,"ST7",3);
    assert(uscores_command(&s,part,4,0,out)==1 && !out[0] && !s.bound);
    part[0]=USCORE_OPEN_PART|6;memcpy(part+1,"80",2);
    assert(uscores_command(&s,part,3,0,out)==1 && !out[0] && !memcmp(s.rom,"JOUST780",8));
    uint8_t small[]={USCORE_SUBMIT24|127,255,255,255};
    assert(uscores_command(&s,small,4,0,out)==5);
    assert(uscores_next(&s,0,request) && request[14]==127 && get(request+15)==0xffffff);
    puts("PASS: compact atomic ROM binding and maximum 24-bit score/board");
    puts("PASS: score queue, exact retry coalescing, persistence statuses, malformed atomicity, ties, cached rows, context isolation, timeout and ID/clock wrap");
}
