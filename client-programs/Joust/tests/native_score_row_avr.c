/* Differential fixture for the score ROW branch of build 170's network pump. */
#include <stdint.h>
#include <string.h>
#include "native_net_queries_avr.h"

uint8_t net[JN_STATE_SIZE];
uint8_t joust_network_phase;
static uint8_t workspace[125], reference[125];
volatile uint8_t score_row_result;
volatile uint16_t score_row_cases;
volatile uint8_t network_pump_error;
extern uint8_t JoustNet_TestPump(void);
extern void JoustNet_ScoreRowReply(uint8_t length);

uint8_t *JoustNet_Workspace(void)
{
    return workspace;
}

static void reference_row(uint8_t length, uint8_t *phase, uint8_t *flags)
{
    uint8_t *meta=reference+104;
    if(memcmp(reference+116,meta,4)){
        *phase=JN_SCORE_IDLE;
        return;
    }
    if(length>=4 && net[3]==JN_USCORE_PENDING){
        *phase=JN_SCORE_ROW_NEXT;
        return;
    }
    if(length==6 && net[3]==JN_USCORE_EMPTY){
        meta[4]=net[4];
        meta[6]=JN_USCORE_EMPTY;
    }else if(length<12 || net[3] || net[4]>8 || net[5]!=meta[5] || net[11]>13 || length!=12+net[11]){
        meta[6]=length>=4?net[3]:JN_USCORE_ERROR;
    }else{
        uint8_t *row=reference+13u*net[5];
        row[0]=net[6];
        memset(row+1,' ',8);
        memcpy(row+1,net+12,net[11]>8?8:net[11]);
        memcpy(row+9,net+7,4);
        meta[4]=net[4];
        meta[6]=0;
        if(++meta[5]<meta[4]){
            *phase=JN_SCORE_ROW_NEXT;
            return;
        }
    }
    *flags&=(uint8_t)~JN_SCORE_QUERY;
    *phase=JN_SCORE_IDLE;
}

int main(void)
{
    static const uint8_t lengths[]={0,3,4,6,11,12,13,19,20,23,25,26};
    for(uint8_t seat=0;seat<8;seat++){
        for(uint8_t mode=0;mode<8;mode++){
            for(uint8_t value=0;value<sizeof lengths;value++){
                uint8_t n=lengths[value];
                for(uint8_t i=0;i<sizeof workspace;i++)workspace[i]=i*29u+seat;
                memcpy(workspace+116,workspace+104,4);
                if(mode==1)workspace[119]^=1;
                workspace[109]=seat;
                for(uint8_t i=0;i<26;i++)net[i]=i*13u+value;
                net[3]=mode==2?JN_USCORE_PENDING:mode==3?JN_USCORE_EMPTY:mode==4?17:0;
                net[4]=mode==5?9:mode==7?8:seat+1;
                net[5]=mode==6?seat^1:seat;
                net[11]=n>=12?n-12:0;
                joust_network_phase=JN_SCORE_ROW;
                net[JN_SCORE_FLAGS]=0xfa;
                memcpy(reference,workspace,sizeof workspace);
                uint8_t phase=JN_SCORE_ROW, flags=net[JN_SCORE_FLAGS];
                reference_row(n,&phase,&flags);
                JoustNet_ScoreRowReply(n);
                if(memcmp(reference,workspace,sizeof workspace)||phase!=joust_network_phase||
                   flags!=net[JN_SCORE_FLAGS]){
                    score_row_result=0x5a;
                    for(;;){}
                }
                score_row_cases++;
            }
        }
    }
    network_pump_error=JoustNet_TestPump();
    score_row_result=network_pump_error?0x5a:0xa5;
    for(;;){}
}
