/* Functional protocol tests for the optional compiled profile. */
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "uzenet_coproc.h"
#include "nhl94_native.h"
#include "nhl94_native_config.h"
static coproc_ctx_t ctx;static uint8_t arena[8192],response[COPROC_MAX_PAYLOAD];
static unsigned opcode,length,calls;
#define REQUIRE(x) do{if(!(x)){fprintf(stderr,"line %u: %s\n",__LINE__,#x);exit(1);}}while(0)
static void reply(void *u,uint8_t op,uint8_t seq,const void *p,uint16_t n){(void)u;(void)seq;REQUIRE(n<=sizeof(response));opcode=op;length=n;if(n)memcpy(response,p,n);}
static void cmd(unsigned op,const void *p,unsigned n,unsigned flags){coproc_hdr_t h={COPROC_SYNC_MAGIC,op,7,COPROC_FLAG_NO_CRC|flags,n};opcode=0;coproc_handle_packet(&ctx,&h,p,reply);}
static int read_flash(void *u,uint32_t off,uint8_t *dst,uint16_t n){(void)u;calls++;if(off>4096||n>4096-off)return -1;for(unsigned i=0;i<n;i++)dst[i]=(uint8_t)(off+i);return 0;}
static void error(unsigned value){REQUIRE(opcode==COPROC_RSP_ERROR&&length>=1&&response[0]==value);}
int main(void){
 coproc_platform_t plat={0};coproc_ctx_init(&ctx,&plat,arena,sizeof(arena));memset(arena,0xa5,sizeof(arena));
 coproc_cmd_native_model_t model={NHL94_NATIVE_MODEL_ID,NHL94_NATIVE_COMPAT,0,0};
 cmd(COPROC_CMD_NATIVE_MODEL,&model,12,0);error(COPROC_ERR_UNSUPPORTED);
 ctx.plat.native_model_fn=nhl94_native_step;
 cmd(COPROC_CMD_NATIVE_MODEL,&model,12,0);REQUIRE(opcode==COPROC_RSP_VM_RESULT&&length==sizeof(coproc_rsp_vm_result_t));
 model.output_bytes=12;cmd(COPROC_CMD_NATIVE_MODEL,&model,12,0);REQUIRE(opcode==COPROC_RSP_VM_RESULT&&length==sizeof(coproc_rsp_vm_result_t)+12);
 uint32_t compat;memcpy(&compat,response+sizeof(coproc_rsp_vm_result_t),4);REQUIRE(compat==NHL94_NATIVE_COMPAT);
 model.compatibility++;cmd(COPROC_CMD_NATIVE_MODEL,&model,12,0);error(COPROC_ERR_UNSUPPORTED);model.compatibility--;
 model.model_id++;cmd(COPROC_CMD_NATIVE_MODEL,&model,12,0);error(COPROC_ERR_UNSUPPORTED);model.model_id--;
 model.input_bytes=1;cmd(COPROC_CMD_NATIVE_MODEL,&model,12,0);error(COPROC_ERR_BAD_LENGTH);model.input_bytes=0;
 model.output_bytes=11;cmd(COPROC_CMD_NATIVE_MODEL,&model,12,0);error(COPROC_ERR_BAD_LENGTH);
 for(unsigned i=0;i<sizeof(arena);i++)REQUIRE(arena[i]==0xa5);
 model.output_bytes=12;cmd(COPROC_CMD_NATIVE_MODEL,&model,12,COPROC_FLAG_DEFER_RSP);REQUIRE(opcode==0);
 cmd(COPROC_CMD_ASYNC_POLL,0,0,0);REQUIRE(opcode==COPROC_RSP_VM_RESULT&&length==sizeof(coproc_rsp_vm_result_t)+12);
 coproc_cmd_flash_read_t read={123,156,0};cmd(COPROC_CMD_FLASH_READ,&read,8,0);error(COPROC_ERR_UNSUPPORTED);
 ctx.plat.flash_read_fn=read_flash;cmd(COPROC_CMD_FLASH_READ,&read,8,0);REQUIRE(opcode==COPROC_RSP_FLASH_DATA&&length==156);for(unsigned i=0;i<156;i++)REQUIRE(response[i]==(uint8_t)(123+i));
 unsigned before=calls;read.reserved=1;cmd(COPROC_CMD_FLASH_READ,&read,8,0);error(COPROC_ERR_BAD_LENGTH);REQUIRE(calls==before);
 read.reserved=0;read.flash_offset=UINT32_MAX-2;cmd(COPROC_CMD_FLASH_READ,&read,8,0);error(COPROC_ERR_BAD_LENGTH);REQUIRE(calls==before);
 read.flash_offset=4090;cmd(COPROC_CMD_FLASH_READ,&read,8,0);error(COPROC_ERR_FLASH_RANGE);
 read.byte_len=0;cmd(COPROC_CMD_FLASH_READ,&read,8,0);REQUIRE(opcode==COPROC_RSP_FLASH_DATA&&length==0);
 for(unsigned i=0;i<sizeof(arena);i++)REQUIRE(arena[i]==0xa5);
#ifdef NHL_LEAN_PROFILE_TEST
 REQUIRE(coproc_ctx_capabilities(&ctx)==0u);REQUIRE(!coproc_ctx_ext_capabilities(&ctx));
 coproc_cmd_vm_step_t unused={0};cmd(COPROC_CMD_VM_STEP,&unused,sizeof(unused),0);error(COPROC_ERR_BAD_OPCODE);
#endif
 coproc_ctx_free(&ctx);puts("{\"passed\":true,\"optional_profile\":true,\"version_probe\":true,\"arena_preserved_on_queries\":true,\"deferred_result\":true,\"bounded_flash_reads\":true}");return 0;
}
