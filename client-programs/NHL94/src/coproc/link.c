/* Native ESP8266 client. The firmware compiles the verified gameplay model;
 * numeric data/poses remain in its flash cache, graphics in SPI RAM. */
#include <uzebox.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <string.h>
#include <petitfatfs/pff.h>
#include "uzenet_coproc.h"
#include "un_coproc_boot.h"
#include "link.h"
#include "game_vm.h"
#include "nhl94_native_config.h"
#include "package.h"
#include "net.h"
#include "sfx.h"
#include "native/presentation.h"
volatile uint16_t nhl_fields,nhl_logic_ticks,nhl_vm_steps,nhl_poll_busy;
volatile uint8_t nhl_error,nhl_ready,nhl_running,nhl_online,nhl_latest;
uint8_t nhl_snapshot[2][280];
extern volatile uint8_t nhl_rx[128],nhl_rx_head,nhl_rx_tail;
extern volatile uint8_t video_ready,sync_phase,sync_pulse;
static FATFS filesystem;
static uint8_t seq,reply[288],reply_op;
static volatile uint8_t inflight,rpc_busy;
volatile uint8_t nhl_rpc_op,nhl_reply_fault[12];
static uint16_t reply_length;
static uint8_t input[28];
static uint8_t start_armed;
static volatile uint8_t pose_requested,pose_active;
static uint16_t last_kick,inflight_out;
static uint32_t model_flash;
volatile uint8_t nhl_stats_page;
volatile uint32_t nhl_model_fault;
/* A field counter is written by one ISR. Re-read rather than stopping sync. */
static uint16_t field_count(void){uint16_t a,b;do{a=nhl_fields;b=nhl_fields;}while(a!=b);return a;}
void NhlWaitFields(uint8_t n){uint16_t start=field_count();while((uint16_t)(field_count()-start)<n){} }

/* HSYNC drains bytes into the ring. Foreground polling shares the hardware
 * only in short critical sections away from the next sync edge. */
static inline void tx_drain(void){
    if(!(UCSR0A&_BV(RXC0)))return;
    uint8_t saved=SREG;
    if((saved&_BV(SREG_I))&&TCNT1>=(sync_phase?1720:800))return;
    cli();uint8_t status=UCSR0A;
    if(status&_BV(RXC0)){
        uint8_t value=UDR0,next=(nhl_rx_head+1)&127;
        if((status&_BV(DOR0))||next==nhl_rx_tail)nhl_uart_faults++;
        if(next!=nhl_rx_tail){nhl_rx[nhl_rx_head]=value;nhl_rx_head=next;}
    }
    SREG=saved;
}
void NhlSendByte(uint8_t b){while(!(UCSR0A&_BV(UDRE0)))tx_drain();UDR0=b;}
uint8_t NhlTrySendByte(uint8_t b){
    tx_drain();if(!(UCSR0A&_BV(UDRE0)))return 0;UDR0=b;return 1;
}
void NhlForward(uint8_t b){NhlSendByte(b);}
int16_t NhlReceiveByte(void){
    uint8_t tail=nhl_rx_tail;
    if(tail!=nhl_rx_head){uint8_t value=nhl_rx[tail];nhl_rx_tail=(tail+1)&127;return value;}
    if(!(UCSR0A&_BV(RXC0)))return -1;
    uint8_t saved=SREG;if((saved&_BV(SREG_I))&&TCNT1>=(sync_phase?1720:800))return -1;
    cli();
    if(nhl_rx_tail!=nhl_rx_head){SREG=saved;return -1;}
    uint8_t status=UCSR0A;
    if(status&_BV(RXC0)){uint8_t value=UDR0;SREG=saved;if(status&_BV(DOR0))nhl_uart_faults++;return value;}
    SREG=saved;return -1;
}
static inline __attribute__((always_inline)) uint8_t get(uint8_t *b){
    uint16_t wait=30000;
    if(!video_ready){
        while(wait--){
            if(nhl_rx_tail!=nhl_rx_head){*b=nhl_rx[nhl_rx_tail];nhl_rx_tail=(nhl_rx_tail+1)&127;return 1;}
            uint8_t status=UCSR0A;
            if(status&_BV(RXC0)){if(status&_BV(DOR0))nhl_uart_faults++;*b=UDR0;return 1;}
        }
    }else{
        while(wait--){
            uint8_t tail=nhl_rx_tail;
            if(tail!=nhl_rx_head){*b=nhl_rx[tail];nhl_rx_tail=(tail+1)&127;return 1;}
            if(!(UCSR0A&_BV(RXC0)))continue;
            if(TCNT1>=(sync_phase?1720:800))continue;
            uint8_t saved=SREG;cli();
            if(nhl_rx_tail!=nhl_rx_head){SREG=saved;continue;}
            uint8_t status=UCSR0A;
            if(status&_BV(RXC0)){uint8_t value=UDR0;SREG=saved;*b=value;if(status&_BV(DOR0))nhl_uart_faults++;return 1;}
            SREG=saved;
        }
    }
    nhl_error=22;return 0;
}
static void header(uint8_t op,uint8_t flags,uint16_t n){
    if(nhl_online)NhlNetFlush();
    nhl_rpc_op=op;
    NhlSendByte(COPROC_SYNC_MAGIC);NhlSendByte(op);NhlSendByte(++seq);NhlSendByte(flags|COPROC_FLAG_NO_CRC);NhlSendByte(n);NhlSendByte(n>>8);
}
static uint8_t receive(void){
    uint8_t b=0,s=0,flags=0,hi=0;
    for(uint8_t i=0;i<80;i++){
        if(!get(&b))return 0;
        if(nhl_online&&(b==0x7e||NhlNetBusy())){NhlNetByte(b);continue;}
        if(b==COPROC_SYNC_MAGIC||b==COPROC_SYNC_SHORT)break;
        if(nhl_online)NhlNetByte(b);
    }
    if(b!=COPROC_SYNC_MAGIC&&b!=COPROC_SYNC_SHORT){nhl_error=23;return 0;}
    if(!get(&reply_op))return 0;
    if(b==COPROC_SYNC_SHORT){if(!get(&b))return 0;reply_length=b;s=seq;flags=COPROC_FLAG_NO_CRC;}
    else{if(!get(&s)||!get(&flags)||!get(&b)||!get(&hi))return 0;reply_length=b|((uint16_t)hi<<8);}
    if(s!=seq||!(flags&COPROC_FLAG_NO_CRC)||reply_length>sizeof(reply)){
        nhl_reply_fault[0]=b;nhl_reply_fault[1]=s;nhl_reply_fault[2]=seq;nhl_reply_fault[3]=flags;
        nhl_reply_fault[4]=reply_length;nhl_reply_fault[5]=reply_length>>8;nhl_reply_fault[6]=reply_op;
        nhl_reply_fault[7]=nhl_uart_faults;nhl_reply_fault[8]=nhl_rpc_op;nhl_reply_fault[9]=pose_active;
        nhl_reply_fault[10]=nhl_rx_head;nhl_reply_fault[11]=nhl_rx_tail;
        nhl_error=24;return 0;
    }
    for(uint16_t i=0;i<reply_length;i++)if(!get(reply+i))return 0;
    if(reply_op==COPROC_RSP_ERROR){nhl_error=40+reply[0];return 0;}return 1;
}
static uint8_t request(uint8_t op,const void *p,uint16_t n,uint8_t expected){
    uint8_t saved=SREG;rpc_busy=1;
    if(!video_ready)cli();
    else{
        /* Equalizing sync pulses hold interrupts too long for high-baud RX.
         * Start bulk responses in the regular-HSYNC top border instead. */
        uint16_t bytes=expected==COPROC_RSP_FLASH_DATA?((const coproc_cmd_flash_read_t*)p)->byte_len:
            (expected==COPROC_RSP_VM_RESULT?(inflight?inflight_out:280):32);
        uint8_t earliest=212+(((bytes+22)*160u+8000u+1819u)/1820u);
        while(!sync_phase||sync_pulse<earliest){}
    }
    header(op,0,n);const uint8_t *b=p;while(n--)NhlSendByte(*b++);
    uint8_t ok=receive()&&reply_op==expected;rpc_busy=0;SREG=saved;return ok;
}
uint8_t NhlReadData(uint32_t offset,void *p,uint16_t n){
    uint16_t got;if(pf_lseek(61952UL+offset)!=FR_OK||pf_read(p,n,&got)!=FR_OK||got!=n){nhl_error=30;return 0;}return 1;
}
uint8_t NhlStorage(void){
    if(pf_mount(&filesystem)!=FR_OK){nhl_error=6;return 0;}
    if(pf_open("NHL94.UZE")!=FR_OK){nhl_error=7;return 0;}
    uint8_t magic[8];if(filesystem.fsize!=61952UL+PACKAGE_BYTES||!NhlReadData(0,magic,8)||memcmp(magic,"NH94CP04",8)){nhl_error=8;return 0;}return 1;
}
static uint16_t packed(uint16_t pad,uint8_t slot){
    if(!(pad&8))start_armed|=1<<slot;
    if(!(start_armed&(1<<slot)))pad&=(uint16_t)~8;
    uint16_t raw=0;for(uint8_t i=0;i<12;i++)if(pad&((uint16_t)1<<i))raw|=0x8000u>>i;
    return raw;
}
static uint8_t cache_model(void){
    coproc_cmd_flash_slot_t slot;memset(&slot,0,sizeof(slot));
    memcpy(slot.tag,"NH94NAT4",8);slot.byte_len=FLASH_IMAGE_BYTES;slot.crc32=FLASH_IMAGE_CRC;
    if(!request(COPROC_CMD_FLASH_SLOT,&slot,sizeof(slot),COPROC_RSP_FLASH_SLOT)||reply_length!=sizeof(coproc_rsp_flash_slot_t))return 0;
    coproc_rsp_flash_slot_t result;memcpy(&result,reply,sizeof(result));model_flash=result.flash_offset;
    if(result.status==COPROC_FSLOT_ST_HIT)return 1;
    if(result.status!=COPROC_FSLOT_ST_MISS){nhl_error=31;return 0;}
    for(uint32_t at=0;at<FLASH_IMAGE_BYTES;){
        uint16_t n=FLASH_IMAGE_BYTES-at>256?256:(uint16_t)(FLASH_IMAGE_BYTES-at);
        if(!NhlReadData(FLASH_IMAGE_OFFSET+at,reply,n))return 0;
        coproc_cmd_flash_write_t write={model_flash+at,n,0};uint8_t saved=SREG;if(!video_ready)cli();rpc_busy=1;
        header(COPROC_CMD_FLASH_WRITE,0,sizeof(write)+n);const uint8_t *b=(const uint8_t*)&write;
        for(uint8_t i=0;i<sizeof(write);i++)NhlSendByte(b[i]);for(uint16_t i=0;i<n;i++)NhlSendByte(reply[i]);
        uint8_t ok=receive()&&reply_op==COPROC_RSP_ACK;rpc_busy=0;SREG=saved;if(!ok)return 0;at+=n;
    }
    slot.op=COPROC_FSLOT_OP_COMMIT;
    if(!request(COPROC_CMD_FLASH_SLOT,&slot,sizeof(slot),COPROC_RSP_FLASH_SLOT)||reply_length!=sizeof(result))return 0;
    memcpy(&result,reply,sizeof(result));return result.status==COPROC_FSLOT_ST_COMMITTED||result.status==COPROC_FSLOT_ST_HIT;
}
static uint8_t step_packet(uint8_t reset,uint8_t deferred){
    (void)reset;
    uint8_t packet[sizeof(coproc_cmd_native_model_t)+sizeof(input)];
    uint16_t out=(input[8]||(nhl_snapshot[nhl_latest][2]&69))?280:120;
    coproc_cmd_native_model_t step={NHL94_NATIVE_MODEL_ID,NHL94_NATIVE_COMPAT,sizeof(input),out};
    inflight_out=out;input[24]=nhl_stats_page;memcpy(packet,&step,sizeof(step));memcpy(packet+sizeof(step),input,sizeof(input));
    if(!deferred)return request(COPROC_CMD_NATIVE_MODEL,packet,sizeof(packet),COPROC_RSP_VM_RESULT);
    header(COPROC_CMD_NATIVE_MODEL,COPROC_FLAG_DEFER_RSP,sizeof(packet));
    for(uint8_t i=0;i<sizeof(packet);i++)NhlSendByte(packet[i]);inflight=1;return 1;
}
static uint8_t result_status(coproc_rsp_vm_result_t *result){
    if(reply_length<sizeof(*result)){nhl_error=27;return 0;}
    memcpy(result,reply,sizeof(*result));
    if(result->fault_code||(result->out_bytes!=120&&result->out_bytes!=280)||reply_length!=sizeof(*result)+result->out_bytes){nhl_error=27;return 0;}
    if(result->status!=COPROC_VM_STATUS_HALTED){nhl_error=27;return 0;}
    return 1;
}
uint8_t NhlCoprocBoot(uint8_t online,uint8_t humans,uint32_t seed,const NhlMatchConfig *cfg){
    nhl_online=online;
    if(!online){ucp_boot_pong_t pong;uint8_t e=ucp_boot_open_exact(UCP_BAUD_1790K,8192,0,&pong);if(e){nhl_error=e;return 0;}}
    if(!request(COPROC_CMD_PING,0,0,COPROC_RSP_PONG)||reply_length<20){nhl_error=4;return 0;}
    coproc_rsp_pong_t pong;memcpy(&pong,reply,sizeof(pong));
    if(pong.arena_cap<GAME_VM_g_SIZE+3){nhl_error=5;return 0;}
    coproc_cmd_native_model_t probe={NHL94_NATIVE_MODEL_ID,NHL94_NATIVE_COMPAT,0,0};
    if(!request(COPROC_CMD_NATIVE_MODEL,&probe,sizeof(probe),COPROC_RSP_VM_RESULT)){if(!nhl_error)nhl_error=69;return 0;}
    if(!cache_model()||!request(COPROC_CMD_ARENA_RESET,0,0,COPROC_RSP_ACK))return 0;
    memset(input,0,sizeof(input));input[8]=1;input[9]=humans;memcpy(input+10,&seed,4);
    uint32_t ro=model_flash+MODEL_RO_FLASH_OFFSET;memcpy(input+14,&ro,4);
    if(online||!cfg){
        input[18]=11;input[19]=10;input[20]=0;input[21]=1;input[22]=2;input[23]=0;input[25]=NHL_FEATURE_ICON_PASS|NHL_FEATURE_INTERMISSION;
    }else{
        input[18]=cfg->home<28?cfg->home:11;input[19]=cfg->away<28?cfg->away:10;
        input[20]=cfg->perlen<3?cfg->perlen:0;input[21]=cfg->pen<3?cfg->pen:1;
        input[22]=cfg->line<3?cfg->line:2;input[23]=cfg->goalie&1;
        input[25]=(cfg->icon_pass?NHL_FEATURE_ICON_PASS:0)|(cfg->mode==3?NHL_FEATURE_SHOOTOUT:0)|(cfg->mode==1?NHL_FEATURE_PLAYOFF:0)|(cfg->mode==2?NHL_FEATURE_CUP:0)|(cfg->mode!=3?NHL_FEATURE_INTERMISSION:0);
    }
    if(!step_packet(1,0))return 0;
    coproc_rsp_vm_result_t result;if(!result_status(&result))return 0;
    memcpy(nhl_snapshot[0],reply+sizeof(result),280);memcpy(&nhl_model_fault,nhl_snapshot[0]+258,4);
    if(nhl_model_fault){nhl_error=28;return 0;}
    input[8]=0;last_kick=nhl_fields;nhl_ready=1;return 1;
}
static void kick(void){
    if(inflight||!nhl_ready||!nhl_running||nhl_error)return;
    if(pose_requested||(uint16_t)(nhl_fields-last_kick)<2)return;
    if(nhl_online){if(!NhlNetFrame(packed(ReadJoypad(0),0),input))return;}
    else{uint16_t p=packed(ReadJoypad(0),0);memcpy(input,&p,2);p=packed(ReadJoypad(1),1);memcpy(input+2,&p,2);memset(input+4,0,4);}
    last_kick=nhl_fields;step_packet(1,1);
}
void NhlField(void){
    nhl_fields++;NhlSfxTick();if(pose_active||rpc_busy)return;if(nhl_online)NhlNetPoll();
    if(!nhl_ready||!nhl_running||nhl_error)return;
    if(inflight){
        if(nhl_online&&(uint16_t)(nhl_fields-last_kick)<2)return;
        if(nhl_online&&!NhlNetQuiescent())return;
        if(!request(COPROC_CMD_ASYNC_POLL,0,0,COPROC_RSP_VM_RESULT))return;
        coproc_rsp_vm_result_t result;if(!result_status(&result))return;
        uint8_t index=nhl_latest^1;
        if(result.out_bytes==120){memcpy(nhl_snapshot[index],reply+sizeof(result),96);memcpy(nhl_snapshot[index]+256,reply+sizeof(result)+96,24);}
        else memcpy(nhl_snapshot[index],reply+sizeof(result),280);
        memcpy(&nhl_model_fault,nhl_snapshot[index]+258,4);if(nhl_model_fault){nhl_error=28;return;}
        if(!(nhl_snapshot[index][2]&1)){
            uint8_t sv=nhl_snapshot[index][VIEW_SFX];
            if(sv&15)NhlSfxQueue(sv&15);
            else if(sv&VIEW_SFX_ORGAN)NhlSfxQueue(NHL_SFX_ORGAN);
        }
        nhl_latest=index;nhl_vm_steps=result.steps_run;nhl_logic_ticks++;inflight=0;
    }
    kick();
}
/* Bounded direct flash reads never reconfigure or overwrite gameplay state. */
uint8_t NhlPoseBegin(uint16_t frame,NhlPoseCrop *crop){
    if(!frame||frame>976){nhl_error=29;return 0;}
    pose_requested=1;
    while((inflight||(nhl_online&&!NhlNetQuiescent()))&&!nhl_error&&!nhl_net_error)NhlWaitFields(1);
    if(nhl_error){pose_requested=0;return 0;}pose_active=1;
    extern void NhlReadPoseIndex(uint16_t,NhlPoseCrop*);
    NhlReadPoseIndex(frame,crop);
    if((crop->height&&!crop->width)||crop->x+crop->width>12||crop->y+crop->height>24||crop->offset<976UL*8||
       crop->offset>SPRITE_IMAGE_BYTES||(uint16_t)crop->width*crop->height>SPRITE_IMAGE_BYTES-crop->offset){nhl_error=29;return 0;}
    return 1;
}
uint8_t NhlPoseRows(const NhlPoseCrop *crop,uint8_t row,uint8_t count,uint8_t *out){
    uint16_t bytes=(uint16_t)count*crop->width;
    if(!count||row+count>crop->height||bytes>144){nhl_error=29;return 0;}
    coproc_cmd_flash_read_t read={model_flash+SPRITE_FLASH_OFFSET+crop->offset+(uint16_t)row*crop->width,bytes,0};
    uint8_t ok=request(COPROC_CMD_FLASH_READ,&read,sizeof(read),COPROC_RSP_FLASH_DATA)&&reply_length==bytes;
    if(ok)memcpy(out,reply,bytes);if(!ok&&!nhl_error)nhl_error=29;return ok;
}
void NhlPoseEnd(void){
    pose_active=pose_requested=0;rpc_busy=1;if(!nhl_error)kick();rpc_busy=0;
}
