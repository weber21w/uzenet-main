"""Run the actual browser adapter with READY/ROSTER reordered or duplicated."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parent
firmware=root.parent/'custom-firmware'
with tempfile.TemporaryDirectory() as directory:
 p=Path(directory)
 (p/'emscripten.h').write_text('''#define EMSCRIPTEN_KEEPALIVE
#define EM_JS(ret,name,args,...) ret name args;
double emscripten_get_now(void);
''')
 (p/'test.c').write_text('''#include <assert.h>
#include <stdio.h>
#include "browser_endpoint.c"
double emscripten_get_now(void){return 1000;}
void web_packet_send(unsigned k,const uint8_t *p,unsigned n){(void)k;(void)p;(void)n;}
void web_uart_reply(unsigned v){(void)v;}
void web_nonce(uint8_t *p){memset(p,1,4);}
int web_profile_name(uint8_t *p){memcpy(p,"TEST",4);return 4;}
int web_uart_push(unsigned v){(void)v;return 1;}
int web_uart_output_idle(void){return 1;}
unsigned web_uart_queued(void){return 0;}
unsigned web_uart_is_paused(void){return 0;}
static void deliver(unsigned type,unsigned seq){
 uint8_t data[8]={1,0,0,0,0,0,0,0};
 assert(ur_seal(incoming,client.key,1,client.match,0,type,seq,0,0,1,data));
 assert(web_net_receive(2,48));
}
int main(void){
 for(unsigned order=0;order<2;order++){
  web_endpoint_connect(1);client.state=UC_BINDING;client.protocol=UR_PROFILE_DROPIN;
  client.lease_ms=3600000;client.last_rx=1000;client.config[17]=2;
  assert(ur_history_init(&client.history,3,1,1));
  for(unsigned i=0;i<4;i++)client.service.peer[i].mask=1u<<i;
  endpoint.configured=1;endpoint.delay=2;
  deliver(order?UR_ROSTER:UR_READY,1);
  for(unsigned n=0;n<10;n++)web_net_tick();
  assert(!client.services.active && !client.service.pending);
  deliver(order?UR_READY:UR_ROSTER,2);deliver(UR_READY,3);
  assert(client.state==UC_READY && client.history.all==1);
  assert(client.services.active && !client.service.pending);
  assert(us_barrier(&client,1,0,1000)==1);web_net_tick();
  assert(us_barrier(&client,1,0,1000)==2 && !client.service.pending);
 }
 puts("Browser drop-in: both packet orders, duplicate READY, solo barrier passed");
}
''')
 sources=[str(firmware/'src'/('un_'+n+'.c')) for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob')]
 subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-I'+str(p),'-I'+str(root),'-I'+str(firmware/'include'),str(p/'test.c'),*sources,'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
