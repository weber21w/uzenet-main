#define _POSIX_C_SOURCE 200809L
#include "../uzenet-radio-source-policy.h"
/* Run the real FFmpeg/source/sender path with a deterministic pacing clock. */
#define clock_gettime radio_test_clock_gettime
#define nanosleep radio_test_nanosleep
#define main radio_daemon_main
#include "../uzenet-radio-server.c"
#undef main
#undef nanosleep
#undef clock_gettime
#include <assert.h>

static uint64_t test_now_ns;
int radio_test_clock_gettime(clockid_t clock_id, struct timespec *now)
{
    (void)clock_id;
    now->tv_sec=(time_t)(test_now_ns/1000000000u);
    now->tv_nsec=(long)(test_now_ns%1000000000u);
    return 0;
}
int radio_test_nanosleep(const struct timespec *delay, struct timespec *remaining)
{
    (void)remaining;
    test_now_ns+=(uint64_t)delay->tv_sec*1000000000u+(uint64_t)delay->tv_nsec;
    return 0;
}

typedef struct { int fd; unsigned samples; int native47; } reader_t;
static void *read_packets(void *opaque)
{
    reader_t *reader=opaque;
    uint8_t header[5],packet[4096];
    while(read_full(reader->fd,header,sizeof(header))==sizeof(header)){
        unsigned size=((unsigned)header[3]<<8)|header[4];
        assert(size<=sizeof(packet));
        assert(read_full(reader->fd,packet,size)==(ssize_t)size);
        unsigned offset=packet[0]==UZENET_RADIO_MSG_AUDIO_SPECTRUM ? UZENET_RADIO_AUDIO_SPECTRUM_PREFIX : 0u;
        if(packet[offset]==UZENET_RADIO_MSG_AUDIO){
            if(reader->native47){assert(ur_audio47_valid(packet+offset,(uint8_t)(size-offset)));assert(packet[offset+1]==240u);}
            else assert(packet[offset+2]&UZENET_RADIO_AUDIO_RATE_HIGH);
            reader->samples+=packet[offset+1];
        }
    }
    return NULL;
}

int main(int argc,char **argv)
{
    assert(argc==2);signal(SIGPIPE,SIG_IGN);
    assert(!strcmp(uzenet_radio_source_endpoint("https://scenestream.io/necta64.mp3"),"http://scenestream.io/necta64.mp3"));
    const char *custom="https://scenestream.io/necta64.mp3?token=custom";
    assert(uzenet_radio_source_endpoint(custom)==custom);
    assert(!uzenet_radio_source_endpoint(NULL));
    radio_session_t *s=find_session_locked(7,1);
    s->sample_rate_high=2;s->sample_rate_policy=UZENET_RADIO_RATE_HIGH;
    s->quality_auto=0;s->quality_bits=1;s->high_depth_link=7;s->link_wire_budget=40000;
    s->client_features=0;worker_arg_t w={0};w.uid=7;w.generation=s->generation;
    int pair[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));g_room_fd=pair[0];
    reader_t reader={pair[1],0,1};pthread_t thread;assert(!pthread_create(&thread,NULL,read_packets,&reader));
    test_now_ns=100000000000u;int had=0;
    assert(!stream_attempt(&w,argv[1],&had) && had);
    shutdown(pair[0],SHUT_WR);pthread_join(thread,NULL);close(pair[0]);close(pair[1]);g_room_fd=-1;
    assert(s->source_attempts==1 && s->source_exits==1);
    assert(s->source_exit_phase==SOURCE_READ && s->source_exit_error==AVERROR_EOF);
    assert(s->source_read_packets && s->audio_packets && reader.samples);
    assert(s->source_transport==1 && !s->credit_wait_since);
    assert(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));g_room_fd=pair[0];close(pair[1]);
    assert(!stream_attempt(&w,argv[1],&had));close(pair[0]);g_room_fd=-1;
    assert(s->source_attempts==2 && s->source_exits==2);
    assert(s->source_exit_phase==SOURCE_OUTPUT && s->source_exit_error<0);
    unsigned exits=s->source_exits;++s->generation;
    source_observation(&w,2,SOURCE_OPEN,-EIO);assert(s->source_exits==exits);
    puts("PASS: actual FFmpeg EOF vs downstream Room send failure, progress counters, exact source alias, transport and generation isolation");
    return 0;
}
