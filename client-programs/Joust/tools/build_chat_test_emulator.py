"""Private authenticated OOB sender for the paired ROM test; no firmware edits."""
from pathlib import Path
import argparse,shutil,subprocess,shlex
p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('destination',type=Path);p.add_argument('--preserve-chat',action='store_true');a=p.parse_args()
assert a.source.resolve()!=a.destination.resolve()
shutil.copytree(a.source,a.destination,dirs_exist_ok=True)
src=a.destination/'cu_esp_uzenet.c';text=src.read_text()
hook='''
  /* Test-only: feed the existing authenticated OOB transport as an external
   * sender would. Do not modify UART replies, AVR memory, or game inputs. */
  static unsigned chat_sent;
  const char *chat_file=getenv("JOUST_TEST_CHAT_FILE");
  if(!chat_sent && chat_file && un_client.state==UC_READY &&
     (un_client.history.all & ~un_client.history.local)){
   FILE *f=fopen(chat_file,"rb");
   if(f){
    uint8_t data[128];unsigned total=fread(data,1,sizeof data,f);fclose(f);
    if(total && !un_client.oob.pending){
     unsigned id=un_client.oob.id+1;
     for(unsigned offset=0;offset<total;){
      uint8_t in[24];unsigned count=total-offset;if(count>18)count=18;
      in[0]=id;in[1]=id>>8;in[2]=un_client.history.all & ~un_client.history.local;
      in[3]=0;in[4]=total;in[5]=offset;memcpy(in+6,data+offset,count);
      if(uo_write(&un_client,in,count+6,un_now())!=1)abort();
      offset+=count;
     }
     chat_sent=1;fprintf(stderr,"JOUST_TEST_CHAT sent %u bytes\\n",total);
    }
   }
  }
'''
assert text.count('  un_net_poll();')==1
src.write_text(text.replace('  un_net_poll();','  un_net_poll();\n'+hook))
config=dict(line.split('=',1) for line in (a.destination/'_obj_/build-config.txt').read_text().splitlines() if '=' in line)
flags=shlex.split(config['CFSPD'])+['-Ithird_party/uzenet/include']
if a.preserve_chat:
 endpoint=a.destination/'third_party/uzenet/src/un_endpoint.c'
 old=endpoint.read_text();needle='UoPeer *v=c->oob.peer+peer;\n        if(c->history.local!=1'
 assert old.count(needle)==1
 endpoint.write_text(old.replace(needle,'UoPeer *v=c->oob.peer+peer;\n        if(v->rx_channel!=0xcf)continue; /* Leave game chat for READ/NEXT. */\n        if(c->history.local!=1'))
 subprocess.run([config['CC'],*flags,'-c','third_party/uzenet/src/un_endpoint.c','-o','_obj_/uzenet_un_endpoint.o'],cwd=a.destination,check=True)
subprocess.run([config['CC'],*flags,'-c','cu_esp_uzenet.c','-o','_obj_/cu_esp_uzenet.o'],cwd=a.destination,check=True)
subprocess.run([config['CC'],*flags,*shlex.split(config['OBJECTS']),*shlex.split(config['LINK']),'-o','cuzebox'],cwd=a.destination,check=True)
print(a.destination/'cuzebox')
