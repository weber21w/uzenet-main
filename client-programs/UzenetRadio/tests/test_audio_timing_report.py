"""Execute the real sparse timing serializer and compare every wire byte."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
import re
s=(root/'UzenetRadio.c').read_text()
# The definition, whatever its attributes (the declaration has no body).
start=re.search(r'static void[^;{]*\bsend_audio_timing_report\(void\)[^;{]*\{',s).start()
end=s.index('{',start)+1;depth=1
while depth:depth+=(s[end]=='{')-(s[end]=='}');end+=1
body=r'''
#include <stdint.h>
#include <assert.h>
#include <string.h>
#define RADIO_TUNNEL_TAG 0xf1
static uint16_t client_frame_clock=0x5678,radio_rx_peak=1100;
static uint8_t radio_rx_faults=4;
static uint32_t audio_missed_banks=0x11223344,audio_overlapped_refills=0x55667788;
static uint16_t stretches=0x1234,decimates=0xabcd;
static const char radio_text_shared_41[]="DBG\1";
static uint8_t wire[31];static unsigned used;
static uint16_t GetVsyncCounter(void){return 0x1234;}
static uint8_t esp_begin_send(uint8_t n){assert(n==31);return 1;}
static void uart_put(uint8_t b){assert(used<31);wire[used++]=b;}
static void uart_send_P(const char *p){while(*p)uart_put((uint8_t)*p++);}
'''+s[start:end]+r'''
int main(void){
 send_audio_timing_report();assert(used==31 && wire[0]==0xf1 && wire[1]==29 && !memcmp(wire+2,"DBG\1\13",5));
 uint32_t expected[]={0x32445541,0x56781234,0x11223344,0x55667788,0xabcd1234,0x0004044c};
 for(unsigned i=0;i<24;i++)assert(wire[7+i]==(uint8_t)(expected[i/4]>>(8*(i%4))));
 return 0;
}
'''
with tempfile.TemporaryDirectory(prefix='radio-timing-wire-')as t:
 p=Path(t);(p/'test.c').write_text(body)
 subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror',str(p/'test.c'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
print('PASS: actual AUD2 timing serializer, every byte, ring peak and sticky UART flags')
