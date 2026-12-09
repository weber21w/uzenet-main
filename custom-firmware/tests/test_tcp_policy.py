"""Exercise the actual overlaid lwIP automatic port allocator in isolation."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
source=(root/'upstream/esp-at/esp-idf/components/lwip/lwip/src/core/tcp.c').read_text()
start=source.index('static u16_t\ntcp_new_port(void)');end=source.index('\n/**',start)
function=source[start:end]
# A small private range makes exhaustive collision testing cheap; the original
# production allocator and all its collision/search branches are compiled.
harness='''
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
typedef uint16_t u16_t;typedef uint8_t u8_t;
#define CONFIG_UN_LOW_LATENCY 1
#define TCP_LOCAL_PORT_RANGE_START 49152
#define TCP_LOCAL_PORT_RANGE_END 49168
#define TCP_ENSURE_LOCAL_PORT_RANGE(p) ((u16_t)(49152+((p)&15)))
static uint32_t random_value;
#define LWIP_RAND() (random_value)
struct tcp_pcb {u16_t local_port;struct tcp_pcb *next;};
static struct tcp_pcb *active,*bound;
#define NUM_TCP_PCB_LISTS 2
static struct tcp_pcb **tcp_pcb_lists[]={&active,&bound};
static u16_t tcp_port;
'''+function+'''
int main(void){
 random_value=0;assert(tcp_new_port()==49153);
 random_value=8;assert(tcp_new_port()==49161);
 struct tcp_pcb a={49161,0},b={49162,0};active=&a;bound=&b;
 assert(tcp_new_port()==49163); /* both lists checked */
 active=bound=0;random_value=15;assert(tcp_new_port()==49152); /* wrap */
 struct tcp_pcb full[16];
 for(int i=0;i<16;++i){full[i].local_port=49152+i;full[i].next=i<15?&full[i+1]:0;}
 active=full;assert(tcp_new_port()==0); /* exhaustion remains bounded */
 puts("PASS: actual lwIP allocator uses connection-time randomness, checks active/bound collisions, wraps and fails boundedly on exhaustion");
}
'''
with tempfile.TemporaryDirectory() as tmp:
 c=Path(tmp)/'test.c';exe=Path(tmp)/'test';c.write_text(harness)
 subprocess.run(['cc','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-no-pie',str(c),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
