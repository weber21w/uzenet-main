"""Sanitizer checks of actual packet parsers and observer, with chained pbufs."""
from pathlib import Path
import tempfile,subprocess,json
R=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory()as directory:
 t=Path(directory)
 files={
 'sdkconfig.h':'#define CONFIG_UN_UART_PATH_TRACE 1\n',
 'un_build.h':'#define UN_BUILD_ID 1\n',
 'freertos/FreeRTOS.h':'#include <stdint.h>\ntypedef uint32_t TickType_t;\n#define portTICK_PERIOD_MS 1\n',
 'freertos/task.h':'#include "FreeRTOS.h"\nTickType_t xTaskGetTickCount(void);\n',
 'driver/uart.h':'#define UART_FIFO_OVF 1\n#define UART_BUFFER_FULL 2\n',
 'lwip/sockets.h':'#include <sys/types.h>\n#include <sys/socket.h>\n#include <netinet/in.h>\n#include <arpa/inet.h>\nint lwip_getpeername(int,struct sockaddr *,socklen_t *);\n',
 'lwip/pbuf.h':'#include <stdint.h>\nstruct pbuf {struct pbuf *next;void *payload;uint16_t len,tot_len;};\nuint16_t pbuf_copy_partial(const struct pbuf *,void *,uint16_t,uint16_t);\n',
 }
 for name,text in files.items():p=t/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_text(text)
 harness=r'''
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "un_uart_path_trace.c"
static uint32_t ticks;
TickType_t xTaskGetTickCount(void){return ticks;}
int lwip_getpeername(int a,struct sockaddr *b,socklen_t *c){(void)a;(void)b;(void)c;return -1;}
int32_t __real_at_transparent_transmit(uint8_t *p,int32_t n){(void)p;return n;}
ssize_t __real_lwip_send(int f,const void *p,size_t n,int flags){(void)f;(void)p;(void)flags;return n;}
uint16_t pbuf_copy_partial(const struct pbuf *p,void *dst,uint16_t length,uint16_t offset){
 unsigned done=0;while(p&&offset>=p->len){offset-=p->len;p=p->next;}
 while(p&&done<length){unsigned count=p->len-offset;if(count>length-done)count=length-done;memcpy((uint8_t *)dst+done,(uint8_t *)p->payload+offset,count);done+=count;offset=0;p=p->next;}return done;
}
static void be16(uint8_t *p,unsigned n){p[0]=n>>8;p[1]=n;}
static void be32(uint8_t *p,uint32_t n){be16(p,n>>16);be16(p+2,n);}
static uint8_t *packet(unsigned receive){
 uint8_t *b=calloc(1,1054);be16(b+12,0x800);b[14]=0x45;be16(b+16,1040);b[23]=6;
 be16(b+34,receive?18081:50100);be16(b+36,receive?50100:18081);be32(b+38,10000);be32(b+42,123456);b[46]=0x50;b[47]=0x18;return b;
}
int main(void){
 uint8_t out[24];assert(!un_uart_packet_record(0,0,out));assert(!un_uart_packet_record(1,0,out));
 uint8_t *b=packet(0);struct pbuf tail={0,b+34,1020,1020},head={&tail,b,34,1054};
 ticks=10;int index=un_uart_packet_tx_begin(&head,&head,0);assert(index==0);ticks=11;un_uart_packet_tx_done(&head,0x123452);
 free(b);head.payload=NULL;head.next=NULL;/* Completion frees payload before submission returns. */
 ticks=12;un_uart_packet_tx_return(index,-7);
 assert(pk_events[2][0][1]==10000&&pk_events[2][0][2]==123456&&((pk_events[2][0][3]&65535)==1000));
 assert(pk_events[3][0][5]==(uint32_t)-7&&pk_events[4][0][5]==0x123452);
 assert(pk_events[4][0][4]==pk_events[2][0][4]);assert(pk_events[2][0][5]==((1054u<<16)|34u));
 b=packet(1);UnPacketHeader h={0};
 assert(unut_packet_ethernet(b,54,1054,1,&h)==1&&h.seq==10000&&h.ack==123456&&h.length==1000);
 for(unsigned n=0;n<54;n++){uint8_t *shorter=malloc(n?n:1);memcpy(shorter,b,n);assert(unut_packet_ethernet(shorter,n,1054,1,&h)!=1);free(shorter);}
 un_uart_trace_ack_driver(b,1054);un_uart_trace_ack_tcp(b+34,20,1020);assert(pk_count[0]==1&&pk_count[1]==1);
 b[46]=0x60;assert(unut_packet_tcp(b+34,20,1020,1,&h)==1&&h.length==996);
 assert(unut_packet_tcp(b+34,19,1020,1,&h)==-1);b[46]=0x40;assert(unut_packet_tcp(b+34,20,1020,1,&h)==-1);
 free(b);
 /* Transform copies only a head: still record original TCP metadata and the
    actual shorter submission length, not silently lose the trace event. */
 b=packet(0);struct pbuf original={0,b,1054,1054},short_copy={0,b,54,54};index=un_uart_packet_tx_begin(&short_copy,&original,0);assert(index==1);assert(pk_events[2][1][5]==((54u<<16)|54u));assert(pk_events[2][1][3]&(1u<<25));un_uart_packet_tx_return(index,0);free(b);
 for(unsigned n=0;n<40;n++){b=packet(0);struct pbuf p={0,b,1054,1054};index=un_uart_packet_tx_begin(&p,&p,0);un_uart_packet_tx_done(&p,1);free(b);un_uart_packet_tx_return(index,0);}
 assert(pk_count[2]==42&&pk_count[4]==41);assert(un_uart_packet_record(3,31,out));assert(!un_uart_packet_record(3,32,out));assert(un_uart_packet_record(3,255,out));
 /* Callback with unparseable header is retained by identity, explicitly unparsed. */
 b=packet(0);struct pbuf p={0,b,10,10};un_uart_packet_tx_done(&p,4);assert(pk_bad[4]==1);free(b);
 puts("actual parser/observer: chained headers, truncation, status, early free, cap and unparsed callback PASS");return 0;
}
'''
 (t/'test.c').write_text(harness)
 command=['gcc','-O1','-g','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-pie','-no-pie','-I'+str(t),'-I'+str(R/'include'),'-I'+str(R/'firmware'),str(t/'test.c'),str(R/'src/un_uart_path.c'),'-o',str(t/'test')]
 subprocess.run(command,check=True);subprocess.run([str(t/'test')],check=True)
 print(json.dumps(dict(passed=True,ASan_UBSan=True,per_boundary_capacity=32,packet_log_storage_bytes=3884)))
