"""Compile the real receive functions with a minimal clock/register fixture."""
import pathlib
import subprocess
import tempfile
import os

source = pathlib.Path(__file__).with_name('browser_uart.inc').read_text()
functions = source[source.index('auint cu_esp_uzebox_status('):source.index('void cu_esp_uzebox_modify(')]
connect = source[source.index('EMSCRIPTEN_KEEPALIVE void web_uart_connect('):source.index('EMSCRIPTEN_KEEPALIVE int web_uart_push(')]
harness = r'''
#include <stdint.h>
#include <assert.h>
typedef uint32_t auint;
typedef int32_t sint32;
#define WRAP32(x) ((uint32_t)(x))
#define UDRE0 5
#define TXC0 6
#define RXC0 7
static unsigned web_rx_head, web_rx_tail, web_rx_wait;
static unsigned web_radio=1, web_phase, web_low;
static auint web_rx_at,web_tx_at;
static unsigned char web_rx[4096];
static unsigned web_connected,web_at_size,web_at_overflow,web_passthrough,web_pluses;
static unsigned web_unmux_mode,web_coproc,web_ucp_state,web_ucp_probe_pos,web_ucp_pa7_gate,web_umx_qh,web_umx_qt;
static auint web_last_raw,web_service_cycle;
static struct {auint cycle;} avr;

#define cu_avr_get_state() (&avr)
#define EMSCRIPTEN_KEEPALIVE
static void web_endpoint_connect(unsigned value){(void)value;}
static void web_endpoint_uart_delivered(void){}
static void web_gpio_tick(auint cycle){(void)cycle;}
static auint web_uart_byte_cycles(void){return 2480;}
''' + connect + functions + r'''
int main(void){

    web_tx_at=2000000000;avr.cycle=0;
    web_uart_connect(1);
    assert(cu_esp_uzebox_status(0)&(1u<<UDRE0));
    web_rx_head=1000;
    assert(!(cu_esp_uzebox_status(0)&(1u<<RXC0)));
    assert(!(cu_esp_uzebox_status(2479)&(1u<<RXC0)));
    /* CPU reads 900 cycles after arrival: next byte still arrives on wire time. */
    cu_esp_uzebox_read(3380);
    assert(web_rx_tail==1 && web_rx_at==4960);
    assert(!(cu_esp_uzebox_status(4959)&(1u<<RXC0)));
    assert(cu_esp_uzebox_status(4960)&(1u<<RXC0));
    for(unsigned i=2;i<=500;i++) cu_esp_uzebox_read(i*2480+900);
    assert(web_rx_tail==500 && web_rx_at==501*2480);
    /* Long service stalls allow one buffered character, never an unbounded burst. */
    cu_esp_uzebox_read(2000000);
    assert(web_rx_at==2000000);
    cu_esp_uzebox_read(2000000);
    assert(web_rx_at==2002480);
    assert(!(cu_esp_uzebox_status(2000000)&(1u<<RXC0)));
    /* Empty queue starts a fresh character. */
    web_rx_head=(web_rx_tail+1)&4095;
    cu_esp_uzebox_read(2002480);
    assert(!web_rx_wait && web_rx_head==web_rx_tail);
    web_rx_head=(web_rx_head+1)&4095;
    assert(!(cu_esp_uzebox_status(3000000)&(1u<<RXC0)));
    assert(web_rx_at==3002480);
    /* Unsigned cycle rollover. */
    web_rx_wait=0;
    assert(!(cu_esp_uzebox_status(UINT32_MAX-1000)&(1u<<RXC0)));
    assert(web_rx_at==1479);
    assert(!(cu_esp_uzebox_status(1478)&(1u<<RXC0)));
    cu_esp_uzebox_read(1479);
    assert(web_rx_head==web_rx_tail);
    return 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    path = pathlib.Path(tmp)
    (path / 'timing.c').write_text(harness)
    subprocess.run([os.environ.get('CC', 'cc'), '-Wall', '-Wextra', '-Werror', str(path / 'timing.c'), '-o', str(path / 'timing')], check=True)
    subprocess.run([str(path / 'timing')], check=True)
print('PASS: UART wire rate, CPU service latency, bounded catch-up, empty queue, rollover')

entry=source[source.index('static void web_gpio_tick(auint cycle){'):source.index('void web_uart_gpio(')]
entry_harness=r'''
#include <stdint.h>
#include <assert.h>
typedef uint32_t auint;typedef uint32_t uint32;typedef uint8_t uint8;
static unsigned web_connected=1,web_radio,web_phase,used,period;
static auint web_service_cycle,web_edge;
static uint8 wire[32];
static unsigned web_uart_byte_cycles(void){return period;}
static void web_net_tick(void){}
static void web_uart_push(unsigned b){wire[used++]=b;}
''' + entry + r'''
int main(void){
 const unsigned periods[]={29840,14960,7440,4960,2480,1280,640,320};
 const unsigned batches[]={1,2,4,6,12,23,45,54};
 for(unsigned i=0;i<8;i++){
  period=periods[i];web_phase=2;used=0;web_edge=web_service_cycle=0;
  web_gpio_tick(1145454U);
  assert(web_phase==3 && wire[0]==126 && wire[used-1]==126);
  assert(wire[9]==batches[i]+1 && wire[10]==batches[i]);
 }
 return 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    path=pathlib.Path(tmp);(path/'entry.c').write_text(entry_harness)
    subprocess.run([os.environ.get('CC','cc'),'-Wall','-Wextra','-Werror',str(path/'entry.c'),'-o',str(path/'entry')],check=True)
    subprocess.run([str(path/'entry')],check=True)
print('PASS: real ENTERED packet advertises baud-dependent tails from 9600 through 921600 baud')

at_source=source[source.index('static void web_at_reply('):source.index('static void web_ucp_reply_short(')] + source[source.index('static void web_at_byte('):source.index('void cu_esp_uzebox_write(')]
at_harness=r'''
#include <stdint.h>
#include <string.h>
#include <assert.h>
typedef uint8_t uint8;
static char web_at_line[160], reply[128];
static unsigned web_at_size,web_at_overflow,web_passthrough,used;
static unsigned web_connected=1,web_radio,web_unmux_mode,web_coproc,web_ucp_state,web_umx_qh,web_umx_qt;
static void web_unmux_open_js(const char *s){(void)s;}
static void web_unmux_close_js(void){}
static void web_uart_push(uint8_t b){assert(used<sizeof(reply)-1);reply[used++]=(char)b;reply[used]=0;}
''' + at_source + r'''
static void check(const char *command,const char *expected){
 used=0;reply[0]=0;
 while(*command)web_at_byte((uint8)*command++);
 assert(strcmp(reply,expected)==0);
}
int main(void){
 check("AT\r\n","\r\nOK\r\n");
 check("ATE0\r\n","\r\nOK\r\n");
 check("ATE1\r\n","\r\nERROR\r\n");
 check("AT+UART_CUR=223460,8,1,0,0\r\n","\r\nOK\r\n");
 check("AT+UART_CUR=223722,8,1,0,0\r\n","\r\nOK\r\n");
 check("AT+UART_CUR=298295,8,1,0,0\r\n","\r\nOK\r\n");
 check("AT+CIPSTAMAC?\r\n","\r\n+CIPSTAMAC:\"02:55:4e:4f:53:01\"\r\nOK\r\n");
 check("AT+UART_CUR=115200,8,1,0,0\r\n","\r\nOK\r\n");
 check("AT+UART_CUR=223460,8,1,0,1\r\n","\r\nERROR\r\n");
 check("AT+UART_DEF=223460,8,1,0,0\r\n","\r\nERROR\r\n");
 check("AT+CIPSEND\r\n","\r\nOK\r\n>");assert(web_passthrough);
 return 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    path=pathlib.Path(tmp);(path/'at.c').write_text(at_harness)
    subprocess.run([os.environ.get('CC','cc'),'-Wall','-Wextra','-Werror',str(path/'at.c'),'-o',str(path/'at')],check=True)
    subprocess.run([str(path/'at')],check=True)
print('PASS: AT/ATE0 bootstrap, Radio 223460 baud, 115200 fallback, unsupported-command rejection')
