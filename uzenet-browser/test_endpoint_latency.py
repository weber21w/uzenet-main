"""A UART input must send without waiting for the browser's maintenance timer."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parent
fw = root.parent / 'custom-firmware'
with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    (work / 'emscripten.h').write_text('''
#define EMSCRIPTEN_KEEPALIVE
#define EM_JS(result,name,args,...) result name args
double emscripten_get_now(void);
''')
    (work / 'test.c').write_text('''
#include <assert.h>
#include <stdio.h>
#include "browser_endpoint.c"
static uint8_t uart[256],sent[UR_PACKET_MAX];
static unsigned used,packets,cancels,opens;
double emscripten_get_now(void){return 100;}
int web_uart_push(unsigned value){assert(used<sizeof uart);uart[used++]=value;return 1;}
int web_uart_output_idle(void){return !used;}
unsigned web_uart_queued(void){return used;}
unsigned web_uart_is_paused(void){return 0;}
void web_uart_reply(unsigned value){(void)value;}
void web_nonce(uint8_t *p){memset(p,0,4);}
int web_profile_name(uint8_t *p){(void)p;return -1;}
void web_packet_send(unsigned kind,const uint8_t *p,unsigned n){
    if(kind==3){assert(!n);cancels++;}
    if(kind==1){assert(n==25);opens++;}
    if(kind==2 && n>=UV3_PACKET_MIN && p[UV3_HEADER_SIZE]==UV3_REC_INPUT){assert(n==UV3_HEADER_SIZE+2u+22u+UV3_MAC_SIZE);memcpy(sent,p,n);packets++;}
}
int main(void){
    web_endpoint_connect(1);
    assert(ur_history_init(&client.history,3,1,3));
    client.state=UC_READY;client.protocol=UR_PROFILE;client.lease_ms=3600000;
    client.services.active=client.services.ready=1;
    endpoint.configured=endpoint.running=1;
    /* Maintenance already ran at this exact wall-clock millisecond. */
    serviced=1;last_service=100;
    const uint8_t command[]={1,UE_INPUT_SEND,0,0,0,0,0x25,0,0};
    un_send(UE_REQUEST,command,sizeof command);
    uint8_t request[256];unsigned n=used;memcpy(request,uart,n);used=0;
    for(unsigned i=0;i+1<n;i++)web_endpoint_byte(request[i]);
    assert(!packets);
    web_endpoint_byte(request[n-1]);
    assert(packets==1 && sent[UV3_HEADER_SIZE+8u]==0x25 && client.next==1);
    for(unsigned i=0;i<n;i++)web_endpoint_byte(request[i]);
    assert(packets==1 && client.next==1);
    used=0;un_send(UN_CANCEL,0,0);unsigned cancel_n=used;memcpy(request,uart,cancel_n);used=0;
    for(unsigned i=0;i<cancel_n;i++)web_endpoint_byte(request[i]);
    assert(cancels==1 && endpoint.cancelling==1);
    assert(web_net_receive(3,0) && client.state==UC_IDLE);
    used=0;for(unsigned i=0;i<cancel_n;i++)web_endpoint_byte(request[i]);
    assert(cancels==1 && endpoint.cancelling==2);
    uint8_t fresh[23]={1,UE_START};fresh[18]=1;fresh[19]=2;fresh[20]=1;
    used=0;un_send(UE_REQUEST,fresh,sizeof fresh);n=used;uint8_t next[64];memcpy(next,uart,n);used=0;
    for(unsigned i=0;i<n;i++)web_endpoint_byte(next[i]);
    assert(opens==1 && client.state==UC_TICKET && endpoint.tag==1);
    used=0;for(unsigned i=0;i<cancel_n;i++)web_endpoint_byte(request[i]);
    assert(cancels==2 && endpoint.cancelling==1);
    assert(web_net_receive(1,UR_TICKET) && client.state==UC_TICKET); /* old ticket is discarded */
    assert(web_net_receive(3,0) && client.state==UC_IDLE);
    puts("PASS: local browser cancel/CLOSE fence, tag-1 rejoin, stale-ticket discard without UART reconnect");
    puts("PASS: complete UART input sends immediately in the same maintenance millisecond; retry does not resubmit");
}
''')
    names = ('wire', 'endpoint', 'services', 'game', 'client', 'direct', 'relay', 'pace', 'oob')
    subprocess.run(['cc', '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror',
                    '-I'+str(work), '-I'+str(root), '-I'+str(fw/'include'),
                    str(work/'test.c'), *[str(fw/'src'/('un_'+n+'.c')) for n in names],
                    '-o', str(work/'test')], check=True)
    subprocess.run([str(work/'test')], check=True)
