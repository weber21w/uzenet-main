"""Compile actual AVR acceptance with the encoded FIFO and a byte SPI model.

FIFO arithmetic/decoding uses the dedicated sanitizer test; this verifies the
acceptance boundary, rejection without publication, credit and received depth.
"""
from pathlib import Path
import re,subprocess,tempfile
root=Path(__file__).resolve().parents[1]
server=root.parents[1]/'uzenet-radio'
source=(root/'UzenetRadio.c').read_text()
start=re.search(r'static uint8_t [^\n]*accept_audio_impl\(',source).start()
body=source[start:source.index('static void set_playing_status(')]
fixture=(root/'tests/test_encoded_buffer.c').read_text().replace('int main(void)','int fifo_suite(void)')
fixture=fixture.replace('    puts("PASS: actual encoded FIFO, all depths, partial banks, CRC damage, full capacity, delayed/wrapped credit, 64KiB and ring boundaries");','    return 0;')
preamble=r'''
static uint32_t audio_received_total;
static uint16_t packet_drops;
#define RADIO_NOTE_DROP(reason) (++packet_drops)
static uint8_t current_bits,current_rate_high,received_bits,playback_started;
static unsigned services;
static void service_audio_bank(void){++services;}
'''
main=r'''
int main(void){
 assert(!fifo_suite());
 uint8_t samples[240],p[144];
 for(unsigned i=0;i<240;++i)samples[i]=(uint8_t)(i*17+13);
 for(unsigned depth=1;depth<=4;++depth)for(unsigned count=1;count<=240;++count){
  uzenet_radio_adpcm_state_t codec={128,2};
  unsigned len=uzenet_radio_adpcm_encode_packet(&codec,0x40|depth,samples,count,p,sizeof p);
  for(unsigned wrap=0;wrap<2;++wrap){
   unsigned start=wrap?UR_RADIO_JITTER_BYTES-1:65535;
   reset(start);packet_drops=0;audio_received_total=0;services=0;
   assert(accept_audio(p,len)==(count==240));
   assert(audio_received_total==count && jitter_count==(count==240?240:0));
   if(count!=240){assert(packet_drops==1 && jitter_head==start && !services);continue;}
   assert(!packet_drops && services==1 && current_bits==depth && received_bits==depth && current_rate_high==2);
   assert(jitter_head==(start+len+1)%UR_RADIO_JITTER_BYTES);
   assert(ram[start]==len);
   for(unsigned i=0;i<len;++i)assert(ram[(start+1+i)%UR_RADIO_JITTER_BYTES]==p[i]);
  }
  if(count!=240)continue;
  reset(65535);jitter_tail=(jitter_head+len)%UR_RADIO_JITTER_BYTES;packet_drops=services=0;
  assert(!accept_audio(p,len) && packet_drops==1 && !services && jitter_head==65535 && !jitter_count);
  for(unsigned byte=0;byte<len;++byte)for(unsigned bit=0;bit<8;++bit){
   p[byte]^=1u<<bit;reset(65535);packet_drops=audio_received_total=services=0;
   assert(!accept_audio(p,len) && !services && packet_drops==1);
   assert(!jitter_count && jitter_head==65535);
   for(unsigned i=65535;i<66015;++i)assert(ram[i]==0);
   p[byte]^=1u<<bit;
  }
 }
 puts("PASS: actual native47 acceptance, full records only, all depths, bank/ring crossing, capacity rejection and every damaged bit preserve reserve");
}
'''
with tempfile.TemporaryDirectory(prefix='radio-receive-') as folder:
 c=Path(folder)/'test.c';exe=Path(folder)/'test';c.write_text(fixture+preamble+body+main)
 subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-I'+str(root/'tests'),'-I'+str(root),'-I'+str(server),str(c),str(root/'radio_client_protocol.c'),str(server/'uzenet-radio-protocol.c'),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
