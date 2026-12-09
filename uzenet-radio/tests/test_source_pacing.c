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
    assert(argc==2);
    setvbuf(stdout,NULL,_IONBF,0);
    for(unsigned credited=0;credited<10;++credited){
        radio_session_t *s=find_session_locked(7,1);
        s->sample_rate_high=1;s->sample_rate_policy=UZENET_RADIO_RATE_HIGH;
        s->quality_auto=0;s->quality_bits=credited>=7?credited-6:credited==5?8:credited>=3?4:1;
        s->high_depth_link=credited>=6?7:credited==5?5:credited==4?4:credited==3?3:credited==2?2:1;
        s->link_wire_budget=credited>=7?40000u:0u;
        s->client_features=credited?UZENET_RADIO_FEATURE_ALL:0;
        s->credit_valid=1;s->client_buffer_capacity=4194304;
        s->client_buffer_samples=0;s->audio_sent_total=s->audio_received_total=0;
        s->rate_adjust_ppm=0;s->spectrum_rate=credited>=4?60:0;
        worker_arg_t w={0};w.uid=7;w.generation=s->generation;
        int pair[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));
        g_room_fd=pair[0];reader_t reader={pair[1],0,credited>=6};
        pthread_t thread;assert(!pthread_create(&thread,NULL,read_packets,&reader));
        test_now_ns=100000000000u;
        int had_audio=0;assert(!stream_attempt(&w,argv[1],&had_audio));
        double elapsed=(test_now_ns-100000000000u)/1000000000.0;
        shutdown(pair[0],SHUT_WR);pthread_join(thread,NULL);
        close(pair[0]);close(pair[1]);g_room_fd=-1;
        unsigned expected=12u*(credited>=6?47203u:31469u);
        if(credited>=6)expected=(expected+239u)/240u*240u;
        assert(had_audio && reader.samples==expected);
        printf("Real FFmpeg %s: %u samples in %.6f pacing seconds\n",
               credited>=7?"447443 encoded native47 lower-depth refill":credited==6?"native47 four-bit refill":credited==5?"447443 PCM8 refill":credited==4?"inline spectrum four-bit refill":credited==3?"298295/128 four-bit refill":credited==2?"298295 refill":credited?"223460 refill":"legacy playback",reader.samples,elapsed);
        if(credited==7){assert(elapsed>6.0 && elapsed<7.0);}
        else if(credited==8){assert(elapsed>7.95 && elapsed<8.10);}
        else if(credited==9){assert(elapsed>9.95 && elapsed<10.10);}
        else if(credited==6){assert(elapsed>10.95 && elapsed<11.05);}
        else if(credited==5){assert(elapsed>9.95 && elapsed<10.05);}
        else if(credited>=3){
            assert(elapsed>10.85 && elapsed<10.95);
        }else if(credited==2){
            assert(elapsed>9.95 && elapsed<10.05);
        }else if(credited){
            /* Catch-up must reach the source loop, not just the packet timer. */
            assert(elapsed>11.60 && elapsed<11.80);
        }else assert(elapsed>11.95 && elapsed<12.05);
    }
}
