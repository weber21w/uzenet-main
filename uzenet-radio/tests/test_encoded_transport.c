/* Exercise the actual sender with full native47 records, independent of legacy
 * frame sizing, and CRC-checked padded tails. No service/network credentials. */
#define clock_gettime test_clock_gettime
#define nanosleep test_nanosleep
#define main radio_daemon_main
#include "../uzenet-radio-server.c"
#undef main
#undef clock_gettime
#undef nanosleep
#include <assert.h>
static uint64_t now_ns;
int test_clock_gettime(clockid_t id,struct timespec *out){(void)id;out->tv_sec=now_ns/1000000000u;out->tv_nsec=now_ns%1000000000u;return 0;}
int test_nanosleep(const struct timespec *delay,struct timespec *rest){(void)rest;now_ns+=(uint64_t)delay->tv_sec*1000000000u+delay->tv_nsec;return 0;}
int main(void)
{
 int pair[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));g_room_fd=pair[0];
 radio_session_t *s=find_session_locked(7,1);s->protocol_ready=1;
 s->client_features=0;s->high_depth_link=7;s->quality_auto=0;s->frame_samples=32;
 worker_arg_t w={0};w.uid=7;w.generation=s->generation;
 for(unsigned bits=1;bits<=4;++bits)for(unsigned count=1;count<=240;++count){
  s->quality_bits=bits;s->spectrum_rate=0;
  audio_output_t audio={0};audio.sample_rate=47203;audio.pending_count=count;audio.reported_playing=1;
  uint8_t padded[240];memset(padded,128,sizeof padded);
  for(unsigned i=0;i<count;++i)padded[i]=audio.pending[i]=(uint8_t)(i*73+count);
  uzenet_radio_adpcm_state_t state={128,16},expected_state=state;
  if(count<240){assert(!send_pending_audio(&w,&state,&audio,0));assert(audio.pending_count==count);}
  assert(!send_pending_audio(&w,&state,&audio,1));assert(!audio.pending_count);
  uint8_t header[5],actual[255],expected[255];assert(read_full(pair[1],header,5)==5);
  unsigned n=((unsigned)header[3]<<8)|header[4];assert(n==7+30*bits);
  assert(read_full(pair[1],actual,n)==(int)n && actual[1]==240 && ur_audio47_valid(actual,n));
  size_t wanted=uzenet_radio_adpcm_encode_packet(&expected_state,0x40|bits,padded,240,expected,sizeof expected);
  assert(wanted==n && !memcmp(actual,expected,n));
 }
 /* Legacy31k frames retain their partial-final-frame contract. */
 s->quality_bits=4;audio_output_t old={0};old.sample_rate=31469;old.pending_count=13;old.reported_playing=1;
 memset(old.pending,128,13);uzenet_radio_adpcm_state_t state={128,2};
 assert(!send_pending_audio(&w,&state,&old,1));uint8_t header[5],data[255];
 assert(read_full(pair[1],header,5)==5);unsigned n=((unsigned)header[3]<<8)|header[4];
 assert(read_full(pair[1],data,n)==(int)n && data[1]==13 && !old.pending_count);
 close(pair[0]);close(pair[1]);g_room_fd=-1;
 puts("PASS: actual native47 sender, all depths and 240 tail sizes, fixed full records despite legacy frame setting, exact padded CRC payload, legacy tail unchanged");
}
