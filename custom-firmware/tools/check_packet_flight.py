"""Sanitizer exercise of actual flight observer, not a model of the ring."""
from pathlib import Path
import ast,tempfile,subprocess,json,argparse
ap=argparse.ArgumentParser();ap.add_argument("--records-output",type=Path);args=ap.parse_args()
R=Path(__file__).resolve().parents[1]
tree=ast.parse((R/'tools/check_packet_path.py').read_text());values={}
for node in ast.walk(tree):
 if isinstance(node,ast.Assign)and len(node.targets)==1 and isinstance(node.targets[0],ast.Name)and node.targets[0].id in('files','harness'):values[node.targets[0].id]=ast.literal_eval(node.value)
files=values['files'];files['sdkconfig.h']+='#define CONFIG_UN_PACKET_FLIGHT 1\n'
h=values['harness'];h=h[:h.index('int main(void){')]
h=h.replace('static uint32_t ticks;','static uint32_t ticks,send_delay;static int bench_peer;')
h=h.replace('(void)a;(void)b;(void)c;return -1;','(void)a;(void)c;if(!bench_peer)return -1;struct sockaddr_in *p=(struct sockaddr_in *)b;p->sin_family=AF_INET;p->sin_port=htons(18081);return 0;')
h=h.replace('(void)f;(void)p;(void)flags;return n;','(void)f;(void)p;(void)flags;ticks+=send_delay;return n;')
h+=r'''
static void event(unsigned seq,unsigned status){
 uint8_t *b=packet(0);be32(b+38,seq);struct pbuf p={0,b,1054,1054};int token=un_uart_packet_tx_begin(&p,&p,0);
 un_uart_packet_tx_done(&p,status);free(b);un_uart_packet_tx_return(token,0);
}
static uint32_t word(uint8_t *p,unsigned n){return (uint32_t)p[n*4]|((uint32_t)p[n*4+1]<<8)|((uint32_t)p[n*4+2]<<16)|((uint32_t)p[n*4+3]<<24);}
static void reset(void){memset(pk_events,0,sizeof pk_events);memset((void *)pk_count,0,sizeof pk_count);memset((void *)pk_kept,0,sizeof pk_kept);memset((void *)pk_bad,0,sizeof pk_bad);memset((void *)pk_status,0,sizeof pk_status);pk_frozen=0;pk_trigger[0]=pk_trigger[1]=0;}
int main(void){
 uint8_t out[24],saved[32][24];reset();
 for(unsigned i=0;i<80;i++){ticks=i*10;event(10000+i,i==60?2:1);}
 assert(pk_count[2]==80&&pk_count[3]==80&&pk_count[4]==80);
 for(unsigned i=0;i<32;i++){assert(un_uart_packet_record(3,i,saved[i]));assert(word(saved[i],1)==10048+i);}
 assert(!un_uart_packet_record(3,32,out));
 /* Only a bench send at the real wrapper freezes the actual observer. */
 bench_peer=1;send_delay=499;ticks=9000;uint8_t bytes[16]={0};assert(__wrap_lwip_send(1,bytes,sizeof bytes,0)==16);assert(pk_frozen==0);
 send_delay=751;ticks=10000;assert(__wrap_lwip_send(1,bytes,sizeof bytes,0)==16);assert(pk_frozen==1&&pk_trigger[0]==10000&&pk_trigger[1]==10751);
 for(unsigned i=0;i<100;i++){ticks++;event(20000+i,i%2?1:2);}
 assert(pk_count[2]==180&&pk_count[3]==180&&pk_count[4]==180);
 for(unsigned i=0;i<32;i++){assert(un_uart_packet_record(3,i,out));assert(!memcmp(out,saved[i],24));}
 uint8_t *b=packet(0);struct pbuf bad={0,b,10,10};un_uart_packet_tx_done(&bad,4);free(b);assert(pk_bad[4]==1);
 for(unsigned stage=1;stage<=5;stage++){
  assert(un_uart_packet_record(stage,255,out));assert(word(out,0)==0x55504b32);assert(word(out,2)==32);assert((word(out,5)&255)==2);assert(((word(out,5)>>8)&255)==1);
  if(stage>=3)assert((word(out,5)>>16)==32);
  if(stage==1)assert(word(out,4)==10000);if(stage==2)assert(word(out,4)==10751);
  if(stage==3)assert(word(out,4)==129);if(stage==4)assert(word(out,4)==51);if(stage==5){assert(word(out,4)==1);assert(word(out,1)==181);}
 }
 for(unsigned stage=1;stage<=5;stage++)for(unsigned index=0;index<=255;index++){if(!un_uart_packet_record(stage,index,out))continue;printf("RECORD %u %u",stage,index);for(unsigned k=0;k<6;k++)printf(" %u",word(out,k));puts("");}
 un_uart_packet_seal();assert(pk_frozen==1&&pk_trigger[1]==10751);
 /* A short run still seals before AT chunk reads, even without a stall. */
 reset();for(unsigned i=0;i<8;i++)event(30000+i,1);un_uart_packet_seal();assert(pk_frozen==2);event(40000,2);
 assert(un_uart_packet_record(3,255,out));assert(word(out,1)==9&&(word(out,5)>>16)==8&&((word(out,5)>>8)&255)==2);
 for(unsigned i=0;i<8;i++){assert(un_uart_packet_record(3,i,out));assert(word(out,1)==30000+i);}assert(!un_uart_packet_record(3,8,out));
 puts("actual flight observer: rolling order, early payload free, real send trigger, immutable freeze, end seal, post-freeze totals and all TX statuses PASS");return 0;
}
'''
# Keep single-line conditionals explicit under -Werror.
h=h.replace(';if(stage', ';\n  if(stage')
with tempfile.TemporaryDirectory()as directory:
 t=Path(directory)
 for name,text in files.items():p=t/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_text(text)
 (t/'test.c').write_text(h)
 cmd=['gcc','-O1','-g','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-pie','-no-pie','-I'+str(t),'-I'+str(R/'include'),'-I'+str(R/'firmware'),str(t/'test.c'),str(R/'src/un_uart_path.c'),'-o',str(t/'test')]
 subprocess.run(cmd,check=True);result=subprocess.run([str(t/'test')],check=True,text=True,capture_output=True);records=[]
 for line in result.stdout.splitlines():
  if line.startswith('RECORD '):
   v=list(map(int,line.split()[1:]));records.append(dict(kind='packet-event',sample=1,stage=v[0],index=v[1],words=v[2:]))
  else:print(line)
 if args.records_output:args.records_output.write_text(json.dumps(dict(physical_records=records),indent=2)+'\n')
print(json.dumps(dict(passed=True,ASan_UBSan=True,record_capacity_per_boundary=32,packet_storage_bytes=3928,trigger_ms=500)))
