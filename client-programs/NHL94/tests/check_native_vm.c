#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "game.h"
#include "uzenet_coproc.h"
#include "game_vm.h"
extern int nhl_native_main(void);
extern uint8_t host_input[28],snapshot[280],native_initialized,native_humans,native_start_block,native_finished,native_period_pending,native_pause_state;
extern uint16_t native_music_left;
extern uint16_t native_wait_fields;
extern uint16_t native_stream_left;
extern uint32_t native_sim_fields;
extern uint8_t native_field_phase;
extern uint32_t native_music_cursor;
extern uint32_t native_model_min_sp;
extern uint32_t native_ticks,native_checkpoint,model_fault;
static uint8_t *code,*initial,*packed_ro;static unsigned code_size,data_size,packed_ro_size;
static coproc_ctx_t ctx;static uint8_t response[512],reply_op;static unsigned reply_size,reads;
int __flash_read(unsigned off,void *out,unsigned n){
 if(off>=0x40000&&off-0x40000<=packed_ro_size&&n<=packed_ro_size-(off-0x40000)){memcpy(out,packed_ro+off-0x40000,n);return 0;}return -1;
}
static int flash(void*u,uint32_t off,uint8_t*dst,uint16_t n){(void)u;reads++;if(off<=code_size&&n<=code_size-off){memcpy(dst,code+off,n);return 0;}return __flash_read(off,dst,n);}
static void reply(void*u,uint8_t op,uint8_t seq,const void*p,uint16_t n){(void)u;(void)seq;reply_op=op;reply_size=n;if(n>sizeof(response))exit(3);if(n)memcpy(response,p,n);}
static void command(unsigned op,const void*p,unsigned n){coproc_hdr_t h={COPROC_SYNC_MAGIC,op,1,COPROC_FLAG_NO_CRC,n};reply_op=0;coproc_handle_packet(&ctx,&h,p,reply);if(reply_op==COPROC_RSP_ERROR){fprintf(stderr,"cmd %x error %u\n",op,response[0]);exit(3);}}
static uint8_t *file(const char*name,unsigned*n){FILE*f=fopen(name,"rb");if(!f){perror(name);exit(2);}fseek(f,0,SEEK_END);*n=ftell(f);rewind(f);uint8_t*p=malloc(*n);if(fread(p,1,*n,f)!=*n)exit(2);fclose(f);return p;}
static void load(void){for(unsigned at=0;at<data_size;){unsigned n=data_size-at;if(n>512)n=512;uint8_t p[518];coproc_cmd_arena_load_t a={1,COPROC_BUF_VM_DATA,at,data_size};memcpy(p,&a,sizeof(a));memcpy(p+sizeof(a),initial+at,n);command(COPROC_CMD_ARENA_LOAD,p,sizeof(a)+n);at+=n;}}
static uint32_t u32(const uint8_t*p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void word(unsigned off,unsigned v){host_input[off]=v;host_input[off+1]=v>>8;}
int main(int argc,char**argv){
 if(argc<5||argc>7)return 2;unsigned wide=argc>=6&&atoi(argv[5]);if(sizeof(g)!=GAME_VM_g_SIZE){fprintf(stderr,"stale G %zu / %u\n",sizeof(g),GAME_VM_g_SIZE);return 2;}
 code=file(argv[1],&code_size);initial=file(argv[2],&data_size);packed_ro=file(argv[3],&packed_ro_size);unsigned frames=atoi(argv[4]);
 static uint8_t arena[10496];coproc_platform_t plat={0};plat.flash_read_fn=flash;coproc_ctx_init(&ctx,&plat,arena,sizeof(arena));
 uint8_t x[12];coproc_cmd_flash_load_t fl={0,0,COPROC_SLOT_VM_XIP,COPROC_BUF_VM_CODE|COPROC_FLOAD_FLAG_WIDE_XIP|(argc==7?COPROC_FLOAD_FLAG_PC32:0)};memcpy(x,&fl,8);memcpy(x+8,&code_size,4);command(COPROC_CMD_FLASH_LOAD,x,12);load();
 coproc_cmd_vm_config_t cfg={COPROC_SLOT_VM_XIP,1,GAME_VM_ENTRY_main,GAME_VM_STACK_TOP,0};command(COPROC_CMD_VM_CONFIG,&cfg,sizeof(cfg));
 if(wide){
  coproc_vm_state_t saved=ctx.vm;uint8_t saved_data[10496];memcpy(saved_data,ctx.arena,sizeof(arena));
  for(unsigned test=0;test<3;test++){
   uint8_t packet[16]={0};coproc_cmd_vm_step_t step={65535,0,0,0,0,1,COPROC_VM_STEP_WIDE_FUEL};memcpy(packet,&step,12);
   uint32_t budget=test==1?1048577:0;memcpy(packet+12,&budget,4);
   coproc_hdr_t h={COPROC_SYNC_MAGIC,COPROC_CMD_VM_STEP,1,COPROC_FLAG_NO_CRC,test==2?15:16};
   coproc_handle_packet(&ctx,&h,packet,reply);
   if(reply_op!=COPROC_RSP_ERROR||memcmp(&ctx.vm,&saved,sizeof(saved))||memcmp(ctx.arena,saved_data,sizeof(arena))){fprintf(stderr,"wide fuel validation %u failed\n",test);return 1;}
  }
 }
 uint8_t*data=ctx.arena+ctx.slots[1].offset;uint64_t total=0;unsigned maximum=0,pauses=0,goals=0,penalties=0,periods=0,prev_period=0,prev_score=0;clock_t began=clock();
 memset(host_input,0,28);host_input[8]=1;host_input[9]=15;host_input[10]=0x34;host_input[11]=0x12;host_input[12]=0x78;host_input[13]=0x56;host_input[16]=4;
 host_input[18]=11;host_input[19]=10;host_input[21]=1;host_input[22]=2;
 unsigned ui_step=0;
 for(unsigned frame=0;frame<frames;frame++){
  unsigned ui_active=frame>=500&&ui_step<=30,ui_waiting=native_wait_fields>=2;
  for(unsigned seat=0;seat<4;seat++){
   unsigned p=0;if(frame>1){unsigned phase=(frame/90+seat*3)%8;unsigned dirs[]={0x800,0x900,0x100,0x500,0x400,0x600,0x200,0xa00};p=dirs[phase];
    if((frame+seat*13)%67<5)p|=0x8000;if((frame+seat*23)%91<3)p|=0x80;if((frame+seat*11)%113<4)p|=0x4000;
    if((frame+seat*7)%173<2)p|=0x40;if((frame+seat*17)%211<2)p|=0x30;

   }
   /* UI actions wait for blocking timeout/fade time to elapse. */
   if(seat==0&&ui_active){
    p=0;
    if(ui_step==0||ui_step==30)p=0x1000;
    else if(ui_step==2||ui_step==22)p=0x40;
    else if(ui_step==4||ui_step==8||ui_step==12||ui_step==14||ui_step==18)p=0x80;
    else if(ui_step==6||ui_step==10||ui_step==16)p=0x400;
   }
   word(seat*2,p);
  }
  host_input[24]=(frame/293&1?64:0)|(frame/73%7)|((frame/509&1)?128:0);memcpy(data+GAME_VM_host_input,host_input,28);
  // A different local stats page must not alter simulation or checkpoint state.
  host_input[24]^=0xc1;nhl_native_main();host_input[24]^=0xc1;
  unsigned steps=0;coproc_rsp_vm_result_t result;
  for(unsigned part=0;;part++){
   coproc_cmd_vm_step_t s={65535,0,0,0,0,part?0:1,wide?COPROC_VM_STEP_WIDE_FUEL:0};
   uint8_t request[16];memcpy(request,&s,sizeof(s));uint32_t budget=1048576;memcpy(request+12,&budget,4);
   command(COPROC_CMD_VM_STEP,request,wide?16:12);
   if(reply_op!=COPROC_RSP_VM_RESULT)return 3;memcpy(&result,response,sizeof(result));steps+=result.steps_run;
   if(result.fault_code||result.status==COPROC_VM_STATUS_FAULT){fprintf(stderr,"VM fault %u frame %u pc %u\n",result.fault_code,frame,ctx.vm.r[15]);return 3;}
   if(result.status==COPROC_VM_STATUS_HALTED)break;if(part>100){fprintf(stderr,"runaway frame %u\n",frame);return 3;}
  }
  uint32_t fault=u32(data+GAME_VM_model_fault);
  if(fault||model_fault){fprintf(stderr,"model address fault frame=%u vm=%x native=%x\n",frame,fault,model_fault);return 1;}
  if(memcmp(data+GAME_VM_g,&g,sizeof(g))||data[GAME_VM_cf]!=cf){
   for(unsigned i=0,n=0;i<sizeof(g)&&n<15;i++)if(data[GAME_VM_g+i]!=((uint8_t*)&g)[i]){n++;fprintf(stderr,"state frame %u byte %u VM %x C %x\n",frame,i,data[GAME_VM_g+i],((uint8_t*)&g)[i]);}return 1;
  }
#define BYTE(n) if(data[GAME_VM_##n]!=n){fprintf(stderr,"private state " #n " frame %u\n",frame);return 1;}
  BYTE(native_initialized);BYTE(native_humans);BYTE(native_start_block);BYTE(native_finished);BYTE(native_pause_state);BYTE(native_period_pending);
  BYTE(native_field_phase);
  if(u32(data+GAME_VM_native_sim_fields)!=native_sim_fields||
     (data[GAME_VM_native_wait_fields]|(unsigned)data[GAME_VM_native_wait_fields+1]<<8)!=native_wait_fields){fprintf(stderr,"field budget state frame %u\n",frame);return 1;}
  if(u32(data+GAME_VM_native_music_cursor)!=native_music_cursor)return 1;
  if((data[GAME_VM_native_music_left]|(unsigned)data[GAME_VM_native_music_left+1]<<8)!=native_music_left)return 1;
  if((data[GAME_VM_native_stream_left]|(unsigned)data[GAME_VM_native_stream_left+1]<<8)!=native_stream_left){fprintf(stderr,"stream byte counter frame %u\n",frame);return 1;}
  if(u32(data+GAME_VM_native_ticks)!=native_ticks||u32(data+GAME_VM_native_checkpoint)!=native_checkpoint)return 1;
  for(unsigned i=0;i<280;i++)if((i!=1&&(i<96||i>=256))&&data[GAME_VM_snapshot+i]!=snapshot[i]){fprintf(stderr,"snapshot frame %u byte %u VM %x C %x\n",frame,i,data[GAME_VM_snapshot+i],snapshot[i]);return 1;}
  if(!(host_input[24]&64))for(unsigned t=0;t<2;t++){
   uint8_t *s=data+GAME_VM_snapshot;unsigned a=100+t*2;
   if((s[a]|(unsigned)s[a+1]<<8)!=g.tmPerShots[8+t]){fprintf(stderr,"incorrect shot total frame %u\n",frame);return 1;}
  }
  if(ui_active&&!ui_waiting)ui_step++;
  if(g.sflags&sfpz)pauses++;unsigned score=g.tmscore[0]+g.tmscore[1];if(score>prev_score)goals+=score-prev_score;prev_score=score;penalties=g.tmPenalties[0]+g.tmPenalties[1];if(g.gsp!=prev_period){periods++;prev_period=g.gsp;}
  if(steps>maximum)maximum=steps;total+=steps;host_input[8]=0;
  if(frame%1000==0)fprintf(stderr,"frame=%u clock=%u period=%u score=%u:%u max_steps=%u avg_steps=%llu seconds=%.2f\n",frame,g.gameclock[0],g.gsp,g.tmscore[0],g.tmscore[1],maximum,(unsigned long long)(total/(frame+1)),(double)(clock()-began)/CLOCKS_PER_SEC);
 }
 fprintf(stderr,"fuel_mode=%s\n",wide?"bounded 1048576-instruction batches; reported steps saturate":"65535-instruction slices");
 printf("{\"passes\":%u,\"state_mismatches\":0,\"ui_independent\":true,\"maximum_vm_steps\":%u,\"average_vm_steps\":%llu,\"paused_passes\":%u,\"goals\":%u,\"penalties\":%u,\"period_transitions\":%u,\"flash_reads\":%u,\"host_seconds\":%.3f,\"code_bytes\":%u,\"data_bytes\":%u,\"vm_stack_minimum_sp\":%u,\"vm_stack_margin_bytes\":%u}\n",frames,maximum,(unsigned long long)(total/frames),pauses,goals,penalties,periods,reads,(double)(clock()-began)/CLOCKS_PER_SEC,code_size,data_size,native_model_min_sp,native_model_min_sp-GAME_VM_GLOBALS_END);return 0;
}
