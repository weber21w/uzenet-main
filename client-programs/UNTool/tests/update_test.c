#include <assert.h>
#include <setjmp.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "../update.c"
#ifdef SERVER_PROTOCOL_CHECK
#include "uzenet-roms-protocol.h"
#endif

static u8 target[TOTAL],image_data[TOTAL],ram[WINDOW],workspace[1024];
static u8 *stage=target+STAGE;
static u8 rx[40000],tx[256];
static unsigned rp,rn,tn,target_writes,writes,fail_write,fail_read,reads,wire_error,catalog_old,bad_readback;
static u32 cursor;
static u16 clock_values[12];static u8 clock_count,clock_pos;
static jmp_buf outcome;static char result_log[512];
static u32 file_size=TOTAL;
static u8 command_ok=1;
static u8 ca_valid=1,ca_install=1,public_ready=1,primary_tls=1,secondary_tls=1;
static unsigned at_commands;
static unsigned flushes,fail_flush;
Config g_cfg;u8 g_cfg_dirty;
static u32 reference_crc(const u8 *p,size_t n){
 u32 c=UINT32_MAX;
 while(n--){c^=*p++;for(u8 b=0;b<8;b++)c=(c>>1)^((c&1)?0xedb88320UL:0);}
 return ~c;
}
u8 EspSdOpen(const char *name){assert(!strcmp(name,TARGET));cursor=0;return 1;}
u8 EspSdHasExactSize(u32 size){return size==file_size;}
u8 EspSdSeek(u32 offset){cursor=offset;return offset<=file_size;}
u16 EspSdRead(void *out,u16 count){
 if(++reads==fail_read)return 0;
 assert(cursor+count<=file_size);
 memcpy(out,target+cursor,count);
 if(bad_readback&&cursor==1024)((u8*)out)[0]^=1;
 cursor+=count;return count;
}
FRESULT pf_write(const void *src,UINT count,UINT *written){
 *written=count;if(!count)return ++flushes==fail_flush?1:FR_OK;
 assert(count==512);assert(cursor+count<=file_size);
 if(cursor<IMAGE){
  assert(!memcmp(stage+IMAGE,"UNUPD002",8));
  assert(rd32(stage+IMAGE+20)==reference_crc(stage+IMAGE,20));
  target_writes++;
 }
 if(++writes==fail_write){memcpy(target+cursor,src,count/2);*written=count/2;return 1;}
 memcpy(target+cursor,src,count);cursor+=count;return FR_OK;
}
void SpiRamWriteFrom(u8 bank,u16 pos,void *data,u16 n){assert(!bank&&pos+n<=WINDOW);memcpy(ram+pos,data,n);}
void SpiRamReadInto(u8 bank,u16 pos,void *data,u16 n){assert(!bank&&pos+n<=WINDOW);memcpy(data,ram+pos,n);}
u8 SpiRamInit(void){return 1;}
void UiProgressStats(u16 a,u16 b){(void)a;(void)b;}
void UiProgressUpdate(const char *s){(void)s;}
void UiProgressBegin(void){memset(workspace,' ',sizeof(workspace));}
void UiProgressEnd(void){memset(workspace,' ',sizeof(workspace));}
u8* UiProgressWorkspace(void){return workspace;}
void UiLogClear_P(PGM_P s){strcpy(result_log,s);memset(workspace,' ',sizeof(workspace));}
void UiLogAdd(const char* s){assert(strlen(result_log)+strlen(s)+2<sizeof(result_log));strcat(result_log,"\n");strcat(result_log,s);}
void UiLogAdd_P(PGM_P s){UiLogAdd(s);}
void UiLogWait(void){longjmp(outcome,2);}
u16 InputChooseAB(void){return BTN_A;}
void EspToolLaunch(u8 action){assert(action==ESP_TOOL_RETURN);longjmp(outcome,1);}
u16 GetVsyncCounter(void){static u32 ticks;if(clock_pos<clock_count)return clock_values[clock_pos++];return (u16)(ticks++/256);}
void WaitVsync(int frames){(void)frames;}
u8 UzenetConfigLoadHost(char host[UZENET_HOST_BYTES]){strcpy(host,"uzenet.us");return 1;}
u8 EspAtEnsureCommandMode(void){return command_ok;}
u8 EspAtExitPassthrough(void){return command_ok;}
u8 EspAtRun(const char *cmd,u16 timeout,EspAtResult *result){
 (void)timeout;(void)result;assert(!strstr(cmd,"_DEF"));assert(!strstr(cmd,"SYSSTORE=1"));
 assert(!strstr(cmd,"CIPSSLCCONF=3")&&!strstr(cmd,"34567"));at_commands++;
 if(strstr(cmd,"CIPSTART="))return command_ok && (strstr(cmd,"34568")?primary_tls:secondary_tls);
 return command_ok;
}
UzenetCaResult UzenetCaValidate(const char *path,u32 *size){assert(!strcmp(path,UZENET_CA_PATH));*size=4096;return ca_valid?UZCA_OK:UZCA_BAD_FORMAT;}
UzenetCaResult UzenetCaInstall(const char *path,u16 size,UzenetCaProgressFn progress){assert(!strcmp(path,UZENET_CA_PATH)&&size==4096&&!progress);return ca_install?UZCA_OK:UZCA_INSTALL_FAIL;}
u8 EspAtConnectTls(const char* host,u16 port,u16 frames){
 char cmd[96];sprintf(cmd,"AT+CIPSTART=\"SSL\",\"%s\",%u",host,port);EspAtResult r;
 return EspAtRun(cmd,frames,&r);
}
u8 EspAtRun_P(PGM_P cmd,u16 timeout,EspAtResult *result){return EspAtRun(cmd,timeout,result);}
void EspUartReopen(u32 baud){assert(baud==223460||baud==115200||baud==9600);}
void EspUartFlushRx(void){rp=rn=0;}
void EspUartWrite_P(PGM_P text){while(*text)EspUartPut(*text++);}
static void packet(const u8 *data,u8 count){assert(rn+count+2<sizeof(rx));rx[rn++]=0xf5;rx[rn++]=count;memcpy(rx+rn,data,count);rn+=count;}
void EspUartPut(u8 c){if(c==0x37&&!tn){if(rp==rn)rp=rn=0;assert(rn<sizeof(rx));rx[rn++]=0x38;return;}assert(tn<sizeof(tx));tx[tn++]=c;}
s16 EspUartGet(void){return rp<rn?rx[rp++]:-1;}
u8 EspUartDrain(u16 timeout){
 (void)timeout;
 if(!tn)return 1;
 if(tx[0]!=0xf5){
  rp=rn=0;
  if(!memcmp(tx,"UZTOOL1 ",8)){assert(tn==17&&!memcmp(tx,"UZTOOL1 " ESP_UPDATE_ID "\n",17));memcpy(rx,public_ready?"UZTOOL1 OK\n":"UZTOOL1 NO\n",11);rn=11;}
  else if(tn==12&&!memcmp(tx,"AT+CIPSEND\r\n",12))rx[rn++]='>';
  else assert(!memcmp(tx,"AT+UART_CUR=223460,8,1,0,0\r\n",tn)||!memcmp(tx,"AT+RST\r\n",tn));
  tn=0;return 1;
 }
 assert(tx[0]==0xf5 && tn==tx[1]+2u);rp=rn=0;
 if(tx[2]==2){
  u8 p[80]={0};u8 base=catalog_old?3:4;
  p[0]='E';memcpy(p+base,"UNTOOL00",8);wr32(p+base+8,77);wr32(p+base+12,TOTAL);
  wr32(p+base+16,expected);p[base+20]=11;p[base+21]=6;memcpy(p+base+22,"UN_TOOL.UZEUNTool",17);
  packet(p,base+39);p[0]='L';p[1]=1;p[2]=0;packet(p,3);
 }else{
#ifdef SERVER_PROTOCOL_CHECK
  u8 encoded[25];assert(uzenet_roms_encode_get(encoded,"UNTOOL00",build,rd32(tx+15),rd32(tx+19),18000)==25);
  encoded[0]=4;
  assert(!memcmp(encoded,tx+2,25));
#endif
  assert(tx[1]==25&&tx[2]==4&&!memcmp(tx+3,"UNTOOL00",8)&&rd32(tx+11)==build&&rd32(tx+23)==18000);
  u32 offset=rd32(tx+15),count=rd32(tx+19);u8 p[256];
  for(u32 pos=0;pos<count;pos+=240){
   u8 n=count-pos<240?count-pos:240;p[0]='D';wr32(p+1,offset+pos+(wire_error==1));p[5]=n;
   memcpy(p+6,image_data+offset+pos,n);if(wire_error==2 || (wire_error==5&&offset+pos==960))p[6]^=1;packet(p,wire_error==3?2:n+6);
  }
  assert(offset+count<=IMAGE);
  p[0]='W';wr32(p+1,offset+count);packet(p,5);
  if(wire_error==4)rn=7;
 }
 tn=0;return 1;
}
static void reset(void){
 memset(target,0x55,IMAGE);memset(stage,0xff,TOTAL-STAGE);file_size=TOTAL;
 sector=workspace;frame=workspace+512;build=77;expected=reference_crc(image_data,TOTAL);
 cursor=linked=held=0;rp=rn=tn=target_writes=writes=fail_write=fail_read=reads=wire_error=bad_readback=0;
 flushes=fail_flush=0;
}
int main(int argc,char **argv){
 /* A low-byte/high-byte ISR tear can place a timeout start in the future. */
 clock_values[0]=0x1ff;clock_values[1]=0x100;clock_count=2;
 rp=0;rn=1;rx[0]='X';
 u16 torn=GetVsyncCounter();assert(byte(torn,600)==-1 && rp==0);
 clock_pos=0;clock_count=8;for(u8 i=1;i<8;i++)clock_values[i]=0x100;
 u16 stable=update_ticks();assert(stable==0x100 && byte(stable,600)=='X');
 clock_count=clock_pos=0;
 memset(image_data,0xff,sizeof(image_data));
 for(u32 i=0;i<IMAGE;i++)image_data[i]=(u8)(i*7+(i>>9));
 memcpy(image_data,"UZEBOX",6);image_data[6]=1;image_data[7]=0;
 wr32(image_data+8,60000);wr32(image_data+0x195,ESP_FW_APPENDED_BYTES);
 wr32(image_data+0x14e,reference_crc(image_data+512,60000));
 reset();assert(crc_add(UINT32_MAX,(const u8*)"123456789",9)==~0xcbf43926u);
 assert(connect()&&linked&&g_cfg.at_baud==223460&&at_commands==9);
 assert(restore_link()&&!linked&&g_cfg.at_baud==9600);
 ca_valid=0;assert(!connect()&&!linked);ca_valid=1;
 ca_install=0;assert(!connect()&&!linked);ca_install=1;
 public_ready=0;assert(!connect()&&!linked);public_ready=1;
 primary_tls=0;assert(connect()&&linked);assert(restore_link());
 secondary_tls=0;assert(!connect()&&!linked);primary_tls=secondary_tls=1;
 touched=1;command_ok=0;assert(!restore_link()&&!tn);command_ok=1;
 assert(!commit()&&!target_writes);
 reset();file_size=IMAGE;assert(journal_read()==2&&!download()&&!target_writes);file_size=TOTAL;
 reset();memcpy(stage,image_data,IMAGE);stage[0x14e]^=1;expected=reference_crc(stage,IMAGE);assert(journal_store());
 assert(!commit()&&!target_writes);
 reset();memcpy(stage,image_data,IMAGE);stage[7]=1;expected=reference_crc(stage,IMAGE);assert(journal_store());
 assert(!commit()&&!target_writes);
 memcpy(stage,image_data,IMAGE);assert(journal_store());stage[1000]^=1;
 assert(!commit()&&!target_writes);
 reset();memcpy(stage,image_data,IMAGE);fail_write=1;assert(!journal_store()&&!target_writes);
 reset();memcpy(stage,image_data,IMAGE);assert(journal_store());reads=0;fail_read=3;
 assert(!commit()&&!target_writes);
 reset();memcpy(stage,image_data,IMAGE);assert(journal_store());fail_write=writes+31;
 assert(!commit()&&target_writes==31);assert(journal_read()==1);
 fail_write=0;assert(commit());assert(!memcmp(target,image_data,IMAGE));assert(journal_read()==0);
 /* Dirty staging bytes must not make an installed release look outdated. */
 u32 crc;assert(file_crc(0,&crc)&&crc==expected);
 stage[1234]^=1;assert(file_crc(0,&crc)&&crc==expected);stage[1234]^=1;
 assert(!memcmp(stage,image_data,IMAGE));
 /* Restart the flashed helper after cuts at both ends and a window boundary. */
 const unsigned cuts[]={1,WINDOW/512,IMAGE/512};
 for(unsigned i=0;i<sizeof(cuts)/sizeof(cuts[0]);i++){
  reset();memcpy(stage,image_data,IMAGE);assert(journal_store());fail_write=writes+cuts[i];
  assert(!commit()&&target_writes==cuts[i]);assert(!memcmp(stage,image_data,IMAGE));
  sector=frame=0;build=expected=0;linked=held=0;
  assert(UpdatePending());sector=workspace;frame=workspace+512;fail_write=0;
  assert(commit()&&!memcmp(target,image_data,IMAGE)&&journal_read()==0);
 }
 reset();memcpy(stage,image_data,IMAGE);assert(journal_store());fail_flush=flushes+1;
 assert(!commit()&&journal_read()==1);fail_flush=0;assert(commit());
 reset();memcpy(stage,image_data,IMAGE);assert(journal_store());bad_readback=1;
 assert(!commit()&&journal_read()==1);bad_readback=0;assert(commit());
 reset();memcpy(stage,image_data,IMAGE);assert(journal_store());fail_write=writes+IMAGE/512+1;
 assert(!commit());assert(!memcmp(target,image_data,IMAGE));
 reset();for(catalog_old=0;catalog_old<2;catalog_old++){assert(catalog());assert(build==77);}
 held=1;rp=rn=0;rx[rn++]=0xff;rx[rn++]=0x38;rx[rn++]=0xfe;
 assert(catalog()&&!held);
 assert(download());assert(!memcmp(stage,image_data,IMAGE));assert(!target_writes);assert(journal_read()==0);
 assert(file_crc(STAGE,&crc)&&crc==expected);
 for(unsigned fault=1;fault<=4;fault++){reset();wire_error=fault;assert(!download());assert(!target_writes);assert(journal_read()==0);}
 reset();fail_write=3;assert(!download());assert(!target_writes&&journal_read()==0);
 assert(!strcmp(failure,"SD staging write failed")&&written_bytes==1024);
 /* Exercise the whole foreground flow, including VRAM clearing, confirmation,
  * reconnect, journal, installation and success handoff, rather than only pieces. */
 reset();memcpy(target,image_data,IMAGE);target[300]^=1;
 assert(setjmp(outcome)==0 || !memcmp(target,image_data,IMAGE));
 if(!target_writes)UpdateRun(0);
 assert(target_writes && !memcmp(target,image_data,IMAGE) && journal_read()==0);
 reset();memcpy(target,image_data,IMAGE);target[300]^=1;wire_error=5;
 int result=setjmp(outcome);if(!result)UpdateRun(0);
 assert(result==2 && !target_writes && target[300]!=(u8)image_data[300]);
 assert(strstr(result_log,"Download CRC mismatch") && received_bytes==IMAGE && written_bytes==IMAGE);
 if(argc==2){
  FILE *file=fopen(argv[1],"rb");assert(file);assert(fread(image_data,1,TOTAL,file)==TOTAL);assert(fgetc(file)==EOF);fclose(file);
  reset();memcpy(stage,image_data,IMAGE);assert(journal_store());assert(commit());assert(!memcmp(target,image_data,IMAGE));
 }
 puts("PASS: single-file updater, bounded writes, normalized CRC, torn writes and recovery");
}
