#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
#include "uos_spi.h"
#include "uos_audio.h"
#include "uos_vm.h"
#include "window_server.h"
#include "vm/generated/calculator.inc"
#include "vm/generated/minesweeper.inc"
#include "vm/generated/puzzle2048.inc"

/* Opcode map: register families encode V0..V7 in the low three opcode bits.
 * Structured IFs carry a forward skip byte. FORLT carries bodyBytes so a false
 * initial condition skips the body without scanning for END. */
#define OP_SET8_BASE       0x10u
#define OP_INC_BASE        0x18u
#define OP_DEC_BASE        0x20u
#define OP_ADD8_BASE       0x28u
#define OP_IFLT8_BASE      0x30u
#define OP_IFEQ8_BASE      0x38u
#define OP_IFNE8_BASE      0x40u
#define OP_IFGE8_BASE      0x48u
#define OP_FORLT8_BASE     0x50u
#define OP_NEXT            0x58u
#define OP_JMP8            0x59u
#define OP_CALL8           0x5au
#define OP_RET             0x5bu
#define OP_YIELD           0x5cu
#define OP_HALT            0x5du
#define OP_MOV_BASE        0x60u
#define OP_ADDR_BASE       0x68u
#define OP_LLOCAL_BASE     0x70u
#define OP_SLOCAL_BASE     0x78u
#define OP_SET16_BASE      0x80u
#define OP_ADD16_BASE      0x88u
#define OP_MUL8_BASE       0x90u
#define OP_SUB8_BASE       0x98u
#define OP_SUBR_BASE       0xa0u
#define OP_LLOCALR_BASE     0xa8u
#define OP_SLOCALR_BASE     0xb0u
#define OP_UOS_YIELD       0xc0u
#define OP_UOS_GET_INPUT   0xc1u
#define OP_UOS_SUBMIT_DRAW 0xc2u
#define OP_UOS_ADPCM1_START 0xc3u
#define OP_UOS_ADPCM2_START 0xc4u
#define OP_UOS_ADPCM4_START 0xc5u
#define OP_UOS_AUDIO_STOP   0xc6u
#define OP_UOS_AUDIO_STATUS 0xc7u
#define OP_UOS_WAIT_MESSAGE 0xc8u
#define OP_UOS_DRAW_NUMBER  0xc9u
#define OP_UOS_DRAW_MINE_CELL 0xcau
#define OP_UOS_DRAW_MINES     0xcbu
#define OP_UOS_DRAW_2048      0xccu
#define OP_UOS_2048_RESET     0xcdu
#define OP_UOS_2048_MOVE      0xceu

static uint8_t code_cache[UOS_VM_CODE_CACHE_BYTES];
static uint16_t cache_base;
static uint8_t cache_owner;
static uint8_t cache_valid;
static UosPointerInput vm_input;
static UosVmStats vm_stats;

static uint8_t load_cache(UosVmTask *t){
    uint16_t base=(uint16_t)(t->pc & (uint16_t)~(UOS_VM_CODE_PAGE-1u));
    uint32_t phys=((uint32_t)t->program_bank<<16)+(uint32_t)t->program_addr+base;
    if(!UosSpiTryRead((uint8_t)(phys>>16),(uint16_t)phys,
                      code_cache,UOS_VM_CODE_CACHE_BYTES)){
        t->state=UOS_VM_WAIT_CODE;
        ++vm_stats.cache_waits;
        return 0;
    }
    cache_base=base;
    cache_owner=t->id;
    cache_valid=1;
    t->state=UOS_VM_READY;
    ++vm_stats.cache_refills;
    return 1;
}

static uint8_t ensure_cache(UosVmTask *t){
    uint16_t page=(uint16_t)(t->pc & (uint16_t)~(UOS_VM_CODE_PAGE-1u));
    if(cache_valid && cache_owner==t->id && cache_base==page) return 1;
    return load_cache(t);
}

static uint8_t *iptr(UosVmTask *t){
    return &code_cache[(uint8_t)(t->pc-cache_base)];
}


/* Experimental VM-native helper for the 2048 proof app. Cells are stored as
 * powers of two in locals[0..15]: 0 empty, 1=2, 2=4, ... . Keeping this
 * operation native is intentional: it is the kind of many-instruction inner
 * loop UOSCALL/superinstructions are meant to collapse. */
static void uos_2048_merge4(uint8_t a[4]){
    uint8_t t[4]={0,0,0,0};
    uint8_t n=0,i,j;
    for(i=0;i<4u;i++) if(a[i]) t[n++]=a[i];
    for(i=0;i+1u<n;i++){
        if(t[i]==t[i+1u]){
            if(t[i]<15u) ++t[i];
            for(j=(uint8_t)(i+1u);j+1u<n;j++) t[j]=t[j+1u];
            --n; t[n]=0;
        }
    }
    for(i=0;i<4u;i++) a[i]=t[i];
}

static uint8_t uos_2048_move(UosVmTask *t,uint8_t dir){
    uint8_t line,k,changed=0;
    if(dir<1u || dir>4u) return 0u;
    for(line=0;line<4u;line++){
        uint8_t a[4],idx[4];
        for(k=0;k<4u;k++){
            uint8_t p;
            if(dir==1u) p=(uint8_t)(line*4u+k);             /* left */
            else if(dir==2u) p=(uint8_t)(line*4u+(3u-k));  /* right */
            else if(dir==3u) p=(uint8_t)(k*4u+line);       /* up */
            else p=(uint8_t)((3u-k)*4u+line);              /* down */
            idx[k]=p; a[k]=t->locals[p];
        }
        uos_2048_merge4(a);
        for(k=0;k<4u;k++) if(t->locals[idx[k]]!=a[k]){ t->locals[idx[k]]=a[k]; changed=1u; }
    }
    if(changed){
        uint8_t start=(uint8_t)((t->locals[16]+5u)&15u);
        for(k=0;k<16u;k++){
            uint8_t p=(uint8_t)((start+k)&15u);
            if(!t->locals[p]){
                t->locals[p]=(uint8_t)(((t->locals[17]++&7u)==7u)?2u:1u);
                t->locals[16]=(uint8_t)((p+1u)&15u);
                break;
            }
        }
    }
    return changed;
}

static void uos_2048_reset(UosVmTask *t){
    uint8_t i;
    for(i=0;i<18u;i++) t->locals[i]=0u;
    t->locals[0]=1u;
    t->locals[5]=1u;
    t->locals[16]=6u;
}

static void native_call(UosVmTask *t,uint8_t op,uint8_t *yielded){
    ++vm_stats.native_calls;
    switch(op){
        case OP_UOS_YIELD:
            *yielded=1;
            break;
        case OP_UOS_GET_INPUT:
            t->v[0]=(uint16_t)vm_input.dx;
            t->v[1]=(uint16_t)vm_input.dy;
            t->v[2]=vm_input.buttons;
            t->v[3]=vm_input.key;
            break;
        case OP_UOS_SUBMIT_DRAW:
            t->v[0]=UosWindowServerSubmitDraw(t);
            ++vm_stats.draw_submits;
            if(t->v[0]) *yielded=1;
            break;
        case OP_UOS_ADPCM1_START:
        case OP_UOS_ADPCM2_START:
        case OP_UOS_ADPCM4_START: {
            uint8_t bits=(op==OP_UOS_ADPCM1_START)?1u:
                         ((op==OP_UOS_ADPCM2_START)?2u:4u);
            uint16_t state=t->v[3];
            t->v[0]=UosAudioStartNative(bits,(uint8_t)t->v[1],t->v[0],t->v[2],
                                        (uint8_t)state,(uint8_t)(state>>8),
                                        (uint8_t)t->v[4]);
            break;
        }
        case OP_UOS_AUDIO_STOP:
            UosAudioStopNative();
            t->v[0]=0;
            break;
        case OP_UOS_AUDIO_STATUS: {
            const UosAudioStats *as=UosAudioGetStats();
            t->v[0]=UosAudioIsEnabled();
            t->v[1]=as->bits;
            t->v[2]=as->last_source_bytes;
            break;
        }
        case OP_UOS_WAIT_MESSAGE:
            if(t->msg_count){
                UosVmMessage *m=&t->messages[t->msg_head];
                t->v[0]=m->type;
                t->v[1]=m->data;
                t->msg_head=(uint8_t)((t->msg_head+1u)%UOS_VM_MSG_DEPTH);
                --t->msg_count;
            }else{
                t->v[0]=0;
                t->v[1]=0;
                /* WAIT_MESSAGE is a real scheduler-blocked state. Leave PC on
                 * the call, then do not dispatch this task again until the
                 * server posts another message. This also avoids thrashing the
                 * one shared code cache between idle applications. */
                --t->pc;
                t->state=UOS_VM_WAIT_MSG;
                ++vm_stats.message_waits;
                *yielded=1;
            }
            break;
        case OP_UOS_DRAW_NUMBER:
            if(t->draw_len<=UOS_VM_DRAW_BYTES-5u){
                uint8_t *d=&t->draw[t->draw_len];
                d[0]=UOS_DRAW_NUMBER;
                d[1]=(uint8_t)t->v[0];
                d[2]=(uint8_t)t->v[1];
                d[3]=(uint8_t)t->v[2];
                d[4]=(uint8_t)(t->v[2]>>8);
                t->draw_len=(uint8_t)(t->draw_len+5u);
                t->v[0]=1u;
            }else t->v[0]=0u;
            break;
        case OP_UOS_DRAW_MINE_CELL:
            if(t->draw_len<=UOS_VM_DRAW_BYTES-3u){
                uint8_t *d=&t->draw[t->draw_len];
                d[0]=UOS_DRAW_MINE_CELL;
                d[1]=(uint8_t)t->v[0];
                d[2]=(uint8_t)t->v[1];
                t->draw_len=(uint8_t)(t->draw_len+3u);
                t->v[0]=1u;
            }else t->v[0]=0u;
            break;
        case OP_UOS_DRAW_MINES:
            if(t->draw_len<=UOS_VM_DRAW_BYTES-17u){
                uint8_t i;
                uint8_t *d=&t->draw[t->draw_len];
                d[0]=UOS_DRAW_MINES;
                for(i=0;i<16u;i++) d[1u+i]=t->locals[i];
                t->draw_len=(uint8_t)(t->draw_len+17u);
                t->v[0]=1u;
            }else t->v[0]=0u;
            break;
        case OP_UOS_DRAW_2048:
            if(t->draw_len<=UOS_VM_DRAW_BYTES-17u){
                uint8_t i;
                uint8_t *d=&t->draw[t->draw_len];
                d[0]=UOS_DRAW_2048;
                for(i=0;i<16u;i++) d[1u+i]=t->locals[i];
                t->draw_len=(uint8_t)(t->draw_len+17u);
                t->v[0]=1u;
            }else t->v[0]=0u;
            break;
        case OP_UOS_2048_RESET:
            uos_2048_reset(t);
            t->v[0]=1u;
            break;
        case OP_UOS_2048_MOVE:
            t->v[0]=uos_2048_move(t,(uint8_t)t->v[0]);
            break;
        default:
            t->state=UOS_VM_HALTED;
            break;
    }
}

uint16_t UosVmCalculatorCodeSize(void){ return UOS_VM_CALCULATOR_CODE_SIZE; }
uint16_t UosVmMinesCodeSize(void){ return UOS_VM_MINES_CODE_SIZE; }
uint16_t UosVm2048CodeSize(void){ return UOS_VM_2048_CODE_SIZE; }

static void install_app(uint16_t addr,uint16_t store_bytes,
                        const uint8_t *code_P,uint16_t code_bytes){
    uint16_t off=0;
    uint8_t temp[32];
    uint8_t fill[32];
    memset(fill,OP_HALT,sizeof(fill));
    while(off<store_bytes){
        uint16_t n=(uint16_t)(store_bytes-off);
        if(n>sizeof(fill)) n=sizeof(fill);
        UosSpiWrite(UOS_VM_APP_BANK,(uint16_t)(addr+off),fill,n);
        off=(uint16_t)(off+n);
    }
    off=0;
    while(off<code_bytes){
        uint8_t n=(uint8_t)(code_bytes-off);
        uint8_t i;
        if(n>sizeof(temp)) n=sizeof(temp);
        for(i=0;i<n;i++) temp[i]=pgm_read_byte(&code_P[off+i]);
        UosSpiWrite(UOS_VM_APP_BANK,(uint16_t)(addr+off),temp,n);
        off=(uint16_t)(off+n);
    }
}

void UosVmInstallApps(void){
    install_app(UOS_VM_CALC_ADDR,UOS_VM_CALC_STORE_BYTES,
                uos_vm_calculator_code,UOS_VM_CALCULATOR_CODE_SIZE);
    install_app(UOS_VM_MINES_ADDR,UOS_VM_MINES_STORE_BYTES,
                uos_vm_mines_code,UOS_VM_MINES_CODE_SIZE);
    install_app(UOS_VM_2048_ADDR,UOS_VM_2048_STORE_BYTES,
                uos_vm_2048_code,UOS_VM_2048_CODE_SIZE);
}

void UosVmInit(void){
    memset(&vm_stats,0,sizeof(vm_stats));
    memset(&vm_input,0,sizeof(vm_input));
    cache_valid=0;
    cache_owner=0xffu;
    cache_base=0;
}

void UosVmInitTask(UosVmTask *t,uint8_t id,uint8_t bank,uint16_t addr,uint16_t size){
    memset(t,0,sizeof(*t));
    t->id=id;
    t->program_bank=bank;
    t->program_addr=addr;
    t->program_size=size;
    t->state=UOS_VM_READY;
}

void UosVmSetInput(const UosPointerInput *input){
    if(input) vm_input=*input;
}

uint8_t UosVmPostMessage(UosVmTask *t,uint8_t type,uint16_t data){
    UosVmMessage *m;
    if(!t || !type || t->msg_count>=UOS_VM_MSG_DEPTH) return 0u;
    m=&t->messages[t->msg_tail];
    m->type=type; m->data=data;
    t->msg_tail=(uint8_t)((t->msg_tail+1u)%UOS_VM_MSG_DEPTH);
    ++t->msg_count;
    if(t->state==UOS_VM_WAIT_MSG) t->state=UOS_VM_READY;
    ++vm_stats.messages_posted;
    return 1u;
}

uint8_t UosVmRunnable(const UosVmTask *t){
    if(!t || t->state==UOS_VM_HALTED) return 0u;
    if(t->state==UOS_VM_WAIT_MSG && !t->msg_count) return 0u;
    return 1u;
}

uint16_t UosVmRunSlice(UosVmTask *t){
    uint16_t executed=0;
    uint8_t yielded=0;
    if(!t || t->state==UOS_VM_HALTED) return 0;
    if(t->state==UOS_VM_WAIT_MSG){
        if(!t->msg_count) return 0;
        t->state=UOS_VM_READY;
    }
    if(t->state==UOS_VM_WAIT_CODE) t->state=UOS_VM_READY;

    while(!uos_spi_video_request && !uos_spi_video_active &&
          uos_audio_bank_ready && !yielded && executed!=0xffffu){
        uint8_t *p,op,r;
        if(t->pc>=t->program_size){ t->state=UOS_VM_HALTED; break; }
        if(!ensure_cache(t)) break;
        p=iptr(t);
        op=*p++;
        ++t->pc;
        ++executed;

        if(op>=OP_SET8_BASE && op<OP_SET8_BASE+8u){
            r=(uint8_t)(op&7u); t->v[r]=*p; ++t->pc;
        }else if(op>=OP_INC_BASE && op<OP_INC_BASE+8u){
            ++t->v[op&7u];
        }else if(op>=OP_DEC_BASE && op<OP_DEC_BASE+8u){
            --t->v[op&7u];
        }else if(op>=OP_ADD8_BASE && op<OP_ADD8_BASE+8u){
            r=(uint8_t)(op&7u); t->v[r]=(uint16_t)(t->v[r]+*p); ++t->pc;
        }else if(op>=OP_IFLT8_BASE && op<OP_IFLT8_BASE+8u){
            uint8_t imm=p[0],skip=p[1]; t->pc=(uint16_t)(t->pc+2u);
            if(!(t->v[op&7u] < imm)) t->pc=(uint16_t)(t->pc+skip);
        }else if(op>=OP_IFEQ8_BASE && op<OP_IFEQ8_BASE+8u){
            uint8_t imm=p[0],skip=p[1]; t->pc=(uint16_t)(t->pc+2u);
            if(!(t->v[op&7u] == imm)) t->pc=(uint16_t)(t->pc+skip);
        }else if(op>=OP_IFNE8_BASE && op<OP_IFNE8_BASE+8u){
            uint8_t imm=p[0],skip=p[1]; t->pc=(uint16_t)(t->pc+2u);
            if(!(t->v[op&7u] != imm)) t->pc=(uint16_t)(t->pc+skip);
        }else if(op>=OP_IFGE8_BASE && op<OP_IFGE8_BASE+8u){
            uint8_t imm=p[0],skip=p[1]; t->pc=(uint16_t)(t->pc+2u);
            if(!(t->v[op&7u] >= imm)) t->pc=(uint16_t)(t->pc+skip);
        }else if(op>=OP_FORLT8_BASE && op<OP_FORLT8_BASE+8u){
            uint8_t limit=p[0],step=p[1],body=p[2];
            r=(uint8_t)(op&7u); t->pc=(uint16_t)(t->pc+3u);
            if(!step || t->v[r]>=limit){
                t->pc=(uint16_t)(t->pc+body+1u);
            }else if(t->loop_depth>=UOS_VM_LOOP_DEPTH){
                t->state=UOS_VM_HALTED; break;
            }else{
                UosVmLoop *lp=&t->loop_stack[t->loop_depth++];
                lp->body_pc=t->pc; lp->reg=r; lp->limit=limit; lp->step=step;
            }
        }else if(op==OP_NEXT){
            UosVmLoop *lp;
            if(!t->loop_depth){ t->state=UOS_VM_HALTED; break; }
            lp=&t->loop_stack[t->loop_depth-1u];
            t->v[lp->reg]=(uint16_t)(t->v[lp->reg]+lp->step);
            if(t->v[lp->reg]<lp->limit) t->pc=lp->body_pc;
            else --t->loop_depth;
        }else if(op==OP_JMP8){
            int8_t rel=(int8_t)*p; ++t->pc; t->pc=(uint16_t)(t->pc+rel);
        }else if(op==OP_CALL8){
            int8_t rel=(int8_t)*p; ++t->pc;
            if(t->call_depth>=UOS_VM_CALL_DEPTH){ t->state=UOS_VM_HALTED; break; }
            t->call_stack[t->call_depth++]=t->pc;
            t->pc=(uint16_t)(t->pc+rel);
        }else if(op==OP_RET){
            if(!t->call_depth){ t->state=UOS_VM_HALTED; break; }
            t->pc=t->call_stack[--t->call_depth];
        }else if(op==OP_YIELD){
            yielded=1;
        }else if(op==OP_HALT){
            t->state=UOS_VM_HALTED;
        }else if(op>=OP_MOV_BASE && op<OP_MOV_BASE+8u){
            r=(uint8_t)(op&7u); t->v[r]=t->v[*p&7u]; ++t->pc;
        }else if(op>=OP_ADDR_BASE && op<OP_ADDR_BASE+8u){
            r=(uint8_t)(op&7u); t->v[r]=(uint16_t)(t->v[r]+t->v[*p&7u]); ++t->pc;
        }else if(op>=OP_LLOCAL_BASE && op<OP_LLOCAL_BASE+8u){
            r=(uint8_t)(op&7u); if(*p>=UOS_VM_FAST_LOCAL_BYTES){ t->state=UOS_VM_HALTED; break; }
            t->v[r]=t->locals[*p++]; ++t->pc;
        }else if(op>=OP_SLOCAL_BASE && op<OP_SLOCAL_BASE+8u){
            r=(uint8_t)(op&7u); if(*p>=UOS_VM_FAST_LOCAL_BYTES){ t->state=UOS_VM_HALTED; break; }
            t->locals[*p++]=(uint8_t)t->v[r]; ++t->pc;
        }else if(op>=OP_SET16_BASE && op<OP_SET16_BASE+8u){
            r=(uint8_t)(op&7u); t->v[r]=(uint16_t)p[0]|((uint16_t)p[1]<<8); t->pc=(uint16_t)(t->pc+2u);
        }else if(op>=OP_ADD16_BASE && op<OP_ADD16_BASE+8u){
            uint16_t v=(uint16_t)p[0]|((uint16_t)p[1]<<8); r=(uint8_t)(op&7u);
            t->v[r]=(uint16_t)(t->v[r]+v); t->pc=(uint16_t)(t->pc+2u);
        }else if(op>=OP_MUL8_BASE && op<OP_MUL8_BASE+8u){
            r=(uint8_t)(op&7u); t->v[r]=(uint16_t)(t->v[r]*(uint16_t)*p); ++t->pc;
        }else if(op>=OP_SUB8_BASE && op<OP_SUB8_BASE+8u){
            r=(uint8_t)(op&7u); t->v[r]=(uint16_t)(t->v[r]-(uint16_t)*p); ++t->pc;
        }else if(op>=OP_SUBR_BASE && op<OP_SUBR_BASE+8u){
            r=(uint8_t)(op&7u); t->v[r]=(uint16_t)(t->v[r]-t->v[*p&7u]); ++t->pc;
        }else if(op>=OP_LLOCALR_BASE && op<OP_LLOCALR_BASE+8u){
            uint8_t ir=(uint8_t)(*p&7u),idx=(uint8_t)t->v[ir];
            r=(uint8_t)(op&7u); ++t->pc;
            if(idx>=UOS_VM_FAST_LOCAL_BYTES){ t->state=UOS_VM_HALTED; break; }
            t->v[r]=t->locals[idx];
        }else if(op>=OP_SLOCALR_BASE && op<OP_SLOCALR_BASE+8u){
            uint8_t ir=(uint8_t)(*p&7u),idx=(uint8_t)t->v[ir];
            r=(uint8_t)(op&7u); ++t->pc;
            if(idx>=UOS_VM_FAST_LOCAL_BYTES){ t->state=UOS_VM_HALTED; break; }
            t->locals[idx]=(uint8_t)t->v[r];
        }else if(op>=0xc0u){
            native_call(t,op,&yielded);
        }else{
            t->state=UOS_VM_HALTED;
        }
    }

    vm_stats.last_slice_ops=executed;
    if(executed>vm_stats.max_slice_ops) vm_stats.max_slice_ops=executed;
    return executed;
}

const UosVmStats *UosVmGetStats(void){ return &vm_stats; }
uint16_t UosVmTaskBytes(void){ return (uint16_t)sizeof(UosVmTask); }
