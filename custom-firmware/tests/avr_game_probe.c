/* Link-size measurement of optional helpers + codec. This is not the game
 * integration or a functioning UART driver. Volatile inputs prevent folding. */
#include "un_gamepad.h"
#ifdef UN_OOB_PROBE
#include "un_oob_client.h"
volatile uint16_t message_id;
volatile uint32_t received_id;
#endif
UnRx parser;
volatile uint8_t source_byte,sink,observed,operation,frame,consumed,wanted,pad[2];
void un_put(uint8_t b){sink=b;}
int main(void){
    for(;;){
        uint8_t n=un_receive(&parser,source_byte);
        if(n)observed=(parser.data[0]==(UN_TICK|128) && n>=5)?UnGameCanRun(parser.data[2]):0;
        uint8_t input[2]={pad[0],pad[1]};
        switch(operation){
        case 0:UnGamePlay(frame,1);break;
        case 1:UnGameCredit(frame,32);break;
        case 2:UnGameLink(frame);break;
        case 3:UnGameRead(wanted);break;
#ifdef UN_OOB_PROBE
        case 5:UnOobWrite(message_id,frame,0,consumed,wanted,input,2);break;
        case 6:UnOobRead(frame,wanted,14);break;
        case 7:UnOobAck(frame,received_id);break;
        case 8:UnOobStatus();break;
#endif
        default:UnGameTick(frame,consumed,wanted,input,2);break;
        }
    }
}
