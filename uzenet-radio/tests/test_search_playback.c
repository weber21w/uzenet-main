#define UZENET_RADIO_TEST_MODE 1
#define UZENET_RADIO_TEST_SEARCH_HOLD_MS 150
#define PREFERENCES_ROOT "/nonexistent-radio-test/preferences"
#define LEGACY_SETTINGS_ROOT "/nonexistent-radio-test/legacy"
#define STATE_ROOT "/nonexistent-radio-test/state"
#define main radio_daemon_main
#include "../uzenet-radio-server.c"
#undef main
#include <assert.h>
#include <sys/time.h>

int main(void)
{
    int pair[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));
    struct timeval timeout={3,0};
    assert(!setsockopt(pair[1],SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout)));
    g_room_fd=pair[0];
    radio_session_t *s=find_session_locked(7,1);
    s->protocol_ready=1;s->client_features=UZENET_RADIO_FEATURE_ALL;
    s->generation=41;s->paused=1;s->feedback_valid=s->credit_valid=1;
    s->client_buffer_samples=90000;s->audio_sent_total=123456;
    strcpy(s->station_name,"Still playing");strcpy(s->metadata,"Existing track");
    handle_command(7,(const uint8_t*)"Search techno",13);
    assert(s->generation==41 && s->paused==1);
    assert(!strcmp(s->station_name,"Still playing") && !strcmp(s->metadata,"Existing track"));
    assert(s->feedback_valid && s->credit_valid && s->client_buffer_samples==90000 && s->audio_sent_total==123456);
    uint32_t search=s->search_generation;
    /* Changing or stopping the station must not silently cancel a catalogue reply. */
    start_session(7,"https://example.invalid/test","New station");
    assert(s->search_generation==search && s->generation==42);
    stop_session(7);
    assert(s->search_generation==search && s->generation==43);
    unsigned results=0;int ended=0;
    while(!ended){
        uint8_t header[5],payload[512];
        assert(recv(pair[1],header,5,MSG_WAITALL)==5);
        unsigned n=((unsigned)header[3]<<8)|header[4];assert(n && n<=sizeof(payload));
        assert(recv(pair[1],payload,n,MSG_WAITALL)==(ssize_t)n);
        if(payload[0]==UZENET_RADIO_MSG_RESULT)++results;
        if(payload[0]==UZENET_RADIO_MSG_RESULT_END){assert(n==2 && payload[1]==UZENET_RADIO_SEARCH_MAX_RESULTS);ended=1;}
    }
    assert(results==UZENET_RADIO_SEARCH_MAX_RESULTS);
    for(unsigned i=0;i<300;++i){
        pthread_mutex_lock(&g_session_lock);
        int done=!g_stream_workers && !g_search_workers;
        pthread_mutex_unlock(&g_session_lock);
        if(done)break;
        sleep_ms(10);
    }
    assert(!g_stream_workers && !g_search_workers);
    close(pair[0]);close(pair[1]);g_room_fd=-1;
    puts("PASS: search preserves audio, pause, metadata and credit; start/stop preserve search completion");
    return 0;
}
