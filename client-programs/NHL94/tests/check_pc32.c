/* Functional checks of the opt-in PC32 instruction fetch and call ABI. */
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "uzenet_coproc.h"
#define N 70020u
static uint16_t code[N];static uint8_t arena[2048],reply_data[64],reply_op;static uint16_t reply_n;static coproc_ctx_t ctx;
static int flash(void*u,uint32_t at,uint8_t*out,uint16_t n){(void)u;if(at>sizeof(code)||n>sizeof(code)-at)return -1;memcpy(out,(uint8_t*)code+at,n);return 0;}
static void send(void*u,uint8_t op,uint8_t seq,const void*p,uint16_t n){(void)u;(void)seq;reply_op=op;reply_n=n;if(n>sizeof(reply_data))abort();if(n)memcpy(reply_data,p,n);}
static void cmd(uint8_t op,const void*p,uint16_t n){coproc_hdr_t h={COPROC_SYNC_MAGIC,op,1,COPROC_FLAG_NO_CRC,n};reply_op=0;coproc_handle_packet(&ctx,&h,p,send);}
static void require(int ok,const char*label){if(!ok){fprintf(stderr,"PC32 check failed: %s (op=%u bytes=%u)\n",label,reply_op,reply_n);exit(1);}}
static void map(uint8_t flags,uint32_t bytes){uint8_t p[12];coproc_cmd_flash_load_t h={0,0,COPROC_SLOT_VM_XIP,COPROC_BUF_VM_CODE|flags};memcpy(p,&h,8);memcpy(p+8,&bytes,4);cmd(COPROC_CMD_FLASH_LOAD,p,12);}
static uint16_t ins(unsigned op,unsigned d,unsigned a,unsigned b){return op<<12|d<<8|a<<4|b;}
static void imm32(unsigned *p,unsigned r,uint32_t v){code[(*p)++]=ins(15,11,0,r);code[(*p)++]=v;code[(*p)++]=v>>16;}
static void store(unsigned*p,unsigned r,unsigned offset){code[(*p)++]=ins(13,r,0,offset/4);}
static void configure(void){
 uint8_t p[518]={0};coproc_cmd_arena_load_t a={1,COPROC_BUF_VM_DATA,0,512};memcpy(p,&a,sizeof(a));cmd(COPROC_CMD_ARENA_LOAD,p,sizeof(p));require(reply_op==COPROC_RSP_ACK,"data slot");
 coproc_cmd_vm_config_t cfg={COPROC_SLOT_VM_XIP,1,0,512,0};cmd(COPROC_CMD_VM_CONFIG,&cfg,sizeof(cfg));require(reply_op==COPROC_RSP_ACK,"configuration");
}
static uint32_t word(const uint8_t*p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static coproc_rsp_vm_result_t run(void){coproc_cmd_vm_step_t s={1000,0,0,0,20,1,0};cmd(COPROC_CMD_VM_STEP,&s,sizeof(s));require(reply_op==COPROC_RSP_VM_RESULT,"step result");coproc_rsp_vm_result_t r;memcpy(&r,reply_data,sizeof(r));return r;}
int main(void){
 coproc_platform_t p={0};p.flash_read_fn=flash;coproc_ctx_init(&ctx,&p,arena,sizeof(arena));
 unsigned at=0;code[at++]=ins(2,13,0,0);code[at++]=512;imm32(&at,14,65534);code[at++]=ins(15,14,0,14);
 code[20]=0x0102;code[21]=ins(15,1,0,0); /* addi r1,2; ret */
 at=65534;imm32(&at,1,0x12345678);store(&at,1,0);
 imm32(&at,14,70000);code[at++]=ins(15,2,0,14);store(&at,1,4);
 imm32(&at,14,20);code[at++]=ins(15,2,0,14);store(&at,1,8);
 code[at++]=0x1203;unsigned loop=at;code[at++]=0x0101;code[at++]=0x02ff;
 code[at]=0xe100|((loop-(at+1))&255);at++;store(&at,1,12);imm32(&at,2,65536);code[at++]=ins(15,15,3,2);store(&at,3,16);code[at++]=0;
 at=70000;code[at++]=0x0101;imm32(&at,14,20);code[at++]=ins(15,2,0,14);code[at++]=ins(15,1,0,0);
 map(COPROC_FLOAD_FLAG_WIDE_XIP|COPROC_FLOAD_FLAG_PC32,sizeof(code));require(reply_op==COPROC_RSP_ACK&&ctx.vm_xip_pc32,"large image binding");configure();
 coproc_rsp_vm_result_t r=run();require(r.status==COPROC_VM_STATUS_HALTED&&!r.fault_code,"large program halt");
 const uint8_t*out=reply_data+sizeof(r);require(word(out)==0x12345678&&word(out+4)==0x1234567b&&word(out+8)==0x1234567d&&word(out+12)==0x12345680&&word(out+16)==0x1234,"cross-boundary immediate, far nested calls/returns and backwards branch");require(ctx.vm.r[13]==512,"32-bit stack restored");
 uint32_t saved=ctx.vm_xip_bytes;
 map(COPROC_FLOAD_FLAG_PC32,4);require(reply_op==COPROC_RSP_ERROR&&ctx.vm_xip_bytes==saved&&ctx.vm_xip_pc32,"PC32 requires explicit wide packet");
 map(COPROC_FLOAD_FLAG_WIDE_XIP|COPROC_FLOAD_FLAG_PC32,sizeof(code)-1);require(reply_op==COPROC_RSP_ERROR&&ctx.vm_xip_bytes==saved,"odd size rejected without replacing code");
 map(COPROC_FLOAD_FLAG_WIDE_XIP,sizeof(code));require(reply_op==COPROC_RSP_ERROR&&ctx.vm_xip_bytes==saved,"legacy wide bound retained");
 map(COPROC_FLOAD_FLAG_WIDE_XIP|COPROC_FLOAD_FLAG_PC32,2);require(reply_op==COPROC_RSP_ACK,"short image binding");code[0]=ins(15,11,0,1);configure();r=run();require(r.status==COPROC_VM_STATUS_FAULT&&r.fault_code==1,"truncated immediate bounded");
 memset(code,0,sizeof(code));at=0;code[at++]=ins(2,13,0,0);code[at++]=512;code[at++]=0x1107;code[at++]=ins(2,14,0,0);code[at++]=20;code[at++]=ins(15,2,0,14);store(&at,1,0);code[at++]=0;code[20]=0x0102;code[21]=ins(15,1,0,0);
 map(COPROC_FLOAD_FLAG_WIDE_XIP,64);require(reply_op==COPROC_RSP_ACK&&!ctx.vm_xip_pc32,"legacy bind resets width");configure();r=run();require(!r.fault_code&&r.status==COPROC_VM_STATUS_HALTED&&word(reply_data+sizeof(r))==9&&ctx.vm.r[13]==512,"legacy 2-byte stack ABI");
 coproc_ctx_free(&ctx);puts("{\"passed\":true,\"code_words\":70020,\"immediate_across_ffff\":true,\"nested_far_calls\":true,\"backwards_branch\":true,\"legacy_abi\":true,\"invalid_bindings_preserve_state\":true,\"truncated_fetch_bounded\":true}");return 0;
}
