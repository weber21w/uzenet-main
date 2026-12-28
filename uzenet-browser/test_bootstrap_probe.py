"""Exercise the real published browser UART adapter's cartridge bootstrap."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

R = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('--source', type=Path, default=Path(__file__).with_name('browser_uart.inc'))
parser.add_argument('--report', type=Path, default=R/'build/browser-bootstrap-checks.json')
args = parser.parse_args()
source = args.source.read_text()
functions = source[source.index('static void web_at_reply('):source.index('static void web_ucp_reply_short(')] + source[source.index('static void web_at_byte('):source.index('auint cu_esp_uzebox_status(')]
harness = r'''
#include <stdint.h>
#include <string.h>
#include <assert.h>
typedef uint8_t uint8;
typedef uint32_t auint;
typedef uint32_t uint32;
#define WRAP32(x) ((uint32_t)(x))
static unsigned web_phase, web_radio, web_connected;
static unsigned web_at_size, web_at_overflow, web_passthrough, web_pluses;
static unsigned web_unmux_mode, web_coproc, web_ucp_state, web_umx_qh, web_umx_qt;
static auint web_last_raw, web_tx_at;
static char web_at_line[160];
static uint8_t rx[512], tx[512], endpoint[512];
static unsigned nr, nt, ne;
static unsigned web_uart_byte_cycles(void){return 2480;}
static void web_uart_push(unsigned b){assert(nr<sizeof(rx));rx[nr++]=b;}
static void web_send_byte(unsigned b){assert(nt<sizeof(tx));tx[nt++]=b;}
static void web_endpoint_byte(unsigned b){assert(ne<sizeof(endpoint));endpoint[ne++]=b;}
static void web_unmux_open_js(const char *s){(void)s;}
static void web_unmux_close_js(void){}
static void web_ucp_byte(uint8_t v){(void)v;}
static int web_ucp_probe_byte(uint8_t v){(void)v;return 0;}
''' + functions + r'''
static auint cycle;
static void send(unsigned b){cycle+=30000;cu_esp_uzebox_write(b,cycle);}
static void command(const char *text,const char *expected){
 nr=0;
 while(*text)send((uint8_t)*text++);
 assert(nr==strlen(expected) && !memcmp(rx,expected,nr));
}
int main(void){
 /* No transport means no fabricated link confirmation. */
 send(0x37);assert(!nr && !nt && !ne);
 web_connected=1;
 for(unsigned phase=0;phase<3;phase++){
  web_phase=phase;nr=0;
  send(0x37);send(0x37);
  assert(nr==2 && rx[0]==0x38 && rx[1]==0x38);
  assert(!web_at_size && !nt && !ne);
 }
 web_phase=0;
 command("+++","\r\nOK\r\n");
 command("AT\r\n","\r\nOK\r\n");
 command("AT+UART_CUR=115200,8,1,0,0\r\n","\r\nOK\r\n");
 command("AT+UART_CUR=57600,8,1,0,0\r\n","\r\nOK\r\n");
 command("AT+UART_CUR=223460,8,1,0,0\r\n","\r\nOK\r\n");
 command("AT\r\n","\r\nOK\r\n");
 command("AT+CIPSEND\r\n","\r\nOK\r\n>");
 assert(web_passthrough);
 nr=0;send(0x37);assert(nr==1 && rx[0]==0x38 && !web_at_size);
 /* The same octet is opaque payload once UART game framing owns it. */
 nr=nt=0;web_phase=3;send(0x37);
 assert(!nr && nt==1 && ne==1 && endpoint[0]==0x37);
 /* Radio owns a transparent byte stream and receives no local pong. */
 nr=nt=ne=0;web_radio=1;web_passthrough=1;send(0x37);
 assert(!nr && nt==1 && !ne && tx[0]==0x37);
 return 0;
}
'''
with tempfile.TemporaryDirectory(prefix='contra-browser-bootstrap-') as temp:
    path = Path(temp)
    (path/'probe.c').write_text(harness)
    subprocess.run(['cc','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',
                    str(path/'probe.c'),'-o',str(path/'probe')],check=True)
    subprocess.run([str(path/'probe')],check=True,
                   env={**os.environ,'ASAN_OPTIONS':'detect_leaks=0'})
report = dict(passed=True, browser_uart_sha256=hashlib.sha256(source.encode()).hexdigest(),
    cases=['offline probe is silent','authenticated pre-entry probe replies',
           'repeated probes do not contaminate AT text','escape and current-baud bootstrap',
           'digit 7 inside AT baud commands remains text','post-entry octet remains game data',
           'Radio octet remains transparent data'])
args.report.parent.mkdir(parents=True,exist_ok=True)
args.report.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
