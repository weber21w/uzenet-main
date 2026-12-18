#define main radio_daemon_main
#include "../uzenet-radio-server.c"
#undef main
#include <assert.h>

static void *cancel_wait(void *arg)
{
    worker_arg_t *w=arg;
    struct timespec delay={0,50000000};nanosleep(&delay,NULL);
    pthread_mutex_lock(&g_session_lock);
    find_session_locked(w->uid,0)->generation++;
    pthread_mutex_unlock(&g_session_lock);
    return NULL;
}
static void *renegotiate_wait(void *arg)
{
    worker_arg_t *w=arg;
    struct timespec delay={0,50000000};nanosleep(&delay,NULL);
    handle_command(w->uid,(const uint8_t *)"Hello 5 1FFF",12);
    return NULL;
}
static void quality_feedback_flags(uint32_t level,uint16_t underruns,uint16_t drops,uint8_t flags)
{
    uint8_t p[16]={'B'};
    for(unsigned i=0;i<3;++i){p[1+i]=(uint8_t)(level>>(8*i));p[4+i]=(uint8_t)(119680u>>(8*i));}
    p[7]=(uint8_t)underruns;p[8]=(uint8_t)(underruns>>8);
    p[9]=(uint8_t)drops;p[10]=(uint8_t)(drops>>8);p[11]=flags;
    handle_buffer_report(7,p,sizeof(p));
}
static void quality_feedback(uint32_t level,uint16_t underruns,uint16_t drops)
{quality_feedback_flags(level,underruns,drops,1u);}
int main(void)
{
    /* Exercise the local-only A/B switch and actual sample processing. */
    int control[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,control));
    assert(write(control[1],"RAW 7 ON\n",9)==9);handle_control_client(control[0]);
    char response[3];assert(read_full(control[1],response,3)==3 && !memcmp(response,"OK\n",3));
    assert(g_pcm_passthrough_uid==7);
    audio_output_t raw_audio={0};
    for(int sample=-32768;sample<=32767;++sample)
        assert(process_dsp_sample(&raw_audio,(int16_t)sample,150,UZENET_RADIO_TONE_BRIGHT,1,1)==sample);
    uzenet_radio_dsp_t reference;uzenet_radio_dsp_reset(&reference);
    assert(process_dsp_sample(&raw_audio,12345,100,UZENET_RADIO_TONE_FLAT,0,0)==
           uzenet_radio_dsp_process(&reference,12345,100,UZENET_RADIO_TONE_FLAT,0));
    assert(write(control[1],"RAW 7 OFF\n",10)==10);handle_control_client(control[0]);
    assert(read_full(control[1],response,3)==3 && !memcmp(response,"OK\n",3));
    assert(g_pcm_passthrough_uid==0);close(control[0]);close(control[1]);
    radio_session_t *s=find_session_locked(7,1);
    worker_arg_t w={0};w.uid=7;w.generation=s->generation;
    int catchup;
    s->client_features=UZENET_RADIO_FEATURE_ALL;
    assert(!reserve_audio_credit(&w,240,&catchup) && catchup);
    assert(s->audio_sent_total==240);
    s->credit_valid=1;s->client_buffer_capacity=120064;
    s->client_buffer_samples=89000;s->audio_received_total=240;
    assert(!reserve_audio_credit(&w,150,&catchup) && catchup);
    s->client_buffer_samples=91000;
    assert(!reserve_audio_credit(&w,150,&catchup) && !catchup);
    /* Same buffered duration: larger RAM requests more catch-up, without
     * touching the codec quality selection. Demand tapers near the target. */
    s->audio_received_total=s->audio_sent_total;
    s->client_buffer_samples=48096;
    assert(!reserve_audio_credit(&w,150,&catchup));
    int baseline_boost=catchup;
    assert(baseline_boost>400 && baseline_boost<500);
    s->audio_received_total=s->audio_sent_total;
    s->client_buffer_capacity=3929344;
    assert(!reserve_audio_credit(&w,150,&catchup));
    assert(catchup>980 && catchup>baseline_boost);
    s->audio_received_total=s->audio_sent_total;
    s->client_buffer_samples=3929344*3/4-1000;
    assert(!reserve_audio_credit(&w,150,&catchup));
    assert(catchup==0); /* Below one permille: normal speed. */
    s->client_buffer_capacity=120064;
    /* A wrapped cumulative acknowledgement still accounts for in-flight PCM. */
    s->audio_received_total=UINT32_MAX-100;s->audio_sent_total=99;
    s->client_buffer_samples=0;
    assert(!reserve_audio_credit(&w,240,&catchup));
    assert((uint32_t)(s->audio_sent_total-s->audio_received_total)==440);
    /* Full/stale reports block delivery; cancellation must release the worker. */
    s->client_buffer_samples=120064*7/8-440;
    pthread_t thread;assert(!pthread_create(&thread,NULL,cancel_wait,&w));
    assert(reserve_audio_credit(&w,1,&catchup)==-1);
    pthread_join(thread,NULL);
    assert(s->audio_sent_total==339);
    /* A real reconnect Hello must cancel a worker blocked on the previous
     * transport's credit instead of refilling the fresh bootstrap window. */
    w.generation=s->generation;
    s->audio_sent_total=s->audio_received_total=1000;
    s->client_buffer_samples=s->client_buffer_capacity;
    s->feedback_valid=1u;s->last_feedback_ms=123u;
    strcpy(s->source_spec,"https://example.com/radio");
    assert(!pthread_create(&thread,NULL,renegotiate_wait,&w));
    assert(reserve_audio_credit(&w,240,&catchup)==-1);
    pthread_join(thread,NULL);
    assert(s->generation!=w.generation && !s->credit_valid);
    assert(!s->audio_sent_total && !s->audio_received_total);
    assert(!s->feedback_valid && !s->last_feedback_ms);
    assert(!strcmp(s->source_spec,"https://example.com/radio"));
    /* Old clients retain uncredited, real-time delivery. */
    w.generation=s->generation;s->client_features=0x07ff;
    assert(!reserve_audio_credit(&w,240,&catchup) && !catchup);
    /* Negotiate legacy and extended clients through the actual command path. */
    const uint16_t feature_sets[]={0x03ff,0x07ff,0x0fff,0x1fff};
    for(unsigned i=0;i<4;i++){
        send_capabilities(7,5,feature_sets[i]);
        assert(s->protocol_ready && !s->high_depth_link);
        handle_command(7,(const uint8_t *)"Link 223460",11);
        assert(s->high_depth_link==(i==3));
        s->quality_auto=1;s->quality_bits=4;s->quality_cooldown=0;
        s->quality_good_reports=0;s->feedback_valid=0;
        s->audio_sent_total=s->audio_received_total=0;
        /* 70000 buffered samples / 120064 capacity, active playback. */
        uint8_t report[16]={'B',0x70,0x11,1,0x00,0xd5,1,0,0,0,0,1,0,0,0,0};
        for(unsigned n=0;n<20;n++)handle_buffer_report(7,report,i>=2?16:12);
        assert(s->quality_bits==(i==3?7:4));
        handle_command(7,(const uint8_t *)"Link 230400",11);
        assert(s->high_depth_link==(i==3)); /* Unknown baud cannot enable it. */
        handle_command(7,(const uint8_t *)"Link 298295",11);
        assert(s->high_depth_link==(i==3?2:0));
        s->sample_rate_high=1;
        assert(session_max_bits(s)==(i==3?3:2));
        handle_command(7,(const uint8_t *)"Link 298295/128",15);
        assert(s->high_depth_link==(i==3?3:0));
        assert(session_max_bits(s)==(i==3?4:2));
        handle_command(7,(const uint8_t *)"Link 298295/144",15);
        assert(s->high_depth_link==(i==3?4:0));
        s->sample_rate_high=0;
        handle_command(7,(const uint8_t *)"Link 115200",11);
        assert(!s->high_depth_link && s->quality_bits==4);
        for(unsigned n=0;n<20;n++)handle_buffer_report(7,report,i>=2?16:12);
        assert(s->quality_bits==4);
    }
    /* PCM-capable profile promotes directly 4->8, falls back 8->4, and
     * older clients cannot opt into the larger packets with a Link command. */
    handle_command(7,(const uint8_t *)"Hello 5 1FFF",12);
    handle_command(7,(const uint8_t *)"Link 447443/PCM",15);
    assert(!s->high_depth_link && session_max_bits(s)<=4);
    handle_command(7,(const uint8_t *)"Hello 5 3FFF",12);
    assert(s->protocol_ready);
    handle_command(7,(const uint8_t *)"Link 447443/PCM",15);
    assert(s->high_depth_link==5 && session_max_bits(s)==8);
    s->quality_auto=1;s->quality_bits=4;s->quality_good_reports=0;
    s->quality_cooldown=0;s->quality_policy=UZENET_RADIO_POLICY_BALANCED;
    s->sample_rate_policy=UZENET_RADIO_RATE_HIGH;s->sample_rate_high=1;
    for(unsigned i=0;i<8;++i)quality_feedback(80000,0,0);
    assert(s->quality_bits==8);
    quality_feedback(12000,0,0);assert(s->quality_bits==4);
    s->sample_rate_high=0;s->sample_rate_policy=UZENET_RADIO_RATE_AUTO;
    s->high_depth_link=0;s->quality_bits=4;

    /* A fast wire must not force 4-bit catch-up decoding above 16.2 ksample/s.
     * Exercise the real sender, not a copy of its pacing formula. */
    int pair[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));
    g_room_fd=pair[0];w.generation=s->generation;
    s->high_depth_link=1;s->client_features=UZENET_RADIO_FEATURE_ALL;
    s->quality_bits=4;s->quality_auto=0;s->frame_samples=240;
    s->client_buffer_samples=0;s->client_buffer_capacity=120064;
    s->audio_sent_total=s->audio_received_total=0;
    s->credit_valid=1;s->rate_adjust_ppm=0;s->spectrum_rate=0;
    audio_output_t audio={0};audio.sample_rate=UZENET_RADIO_SAMPLE_RATE;audio.pending_count=150;
    memset(audio.pending,128,150);
    uzenet_radio_adpcm_state_t codec;uzenet_radio_adpcm_reset(&codec);
    double before=monotonic_seconds();
    assert(!send_pending_audio(&w,&codec,&audio,0));
    assert(audio.pending_count==0);
    assert(audio.next_packet_time-before>=150.0/16200.0);
    assert(s->audio_sent_total==300);
    /* Seven-bit refill also observes the CPU limit and does not repay scheduler
     * lateness with an immediate second packet. */
    s->quality_bits=7;
    audio.pending_count=uzenet_radio_adpcm_max_samples_for_bytes(7,UZENET_RADIO_LEGACY_AUDIO_BYTES);
    unsigned seven_samples=audio.pending_count;
    memset(audio.pending,128,audio.pending_count);
    before=monotonic_seconds();
    audio.next_packet_time=before-0.002;
    assert(!send_pending_audio(&w,&codec,&audio,0));
    assert(audio.pending_count==0);
    assert(audio.next_packet_time-before>=seven_samples/16200.0);
    /* A high-rate packet reserves one 31.4k tick per sample. Low-rate packets
     * above reserved two, matching the AVR's normalized SPI-RAM queue. */
    s->sample_rate_policy=UZENET_RADIO_RATE_HIGH;s->sample_rate_high=1;
    s->quality_bits=7;s->audio_received_total=s->audio_sent_total;
    audio.sample_rate=UZENET_RADIO_SAMPLE_RATE_HIGH;audio.next_packet_time=0;
    audio.pending_count=200;memset(audio.pending,128,200);
    uint32_t sent_before=s->audio_sent_total;
    assert(!send_pending_audio(&w,&codec,&audio,1));
    assert(s->quality_bits==3 && s->audio_sent_total-sent_before==200);
    /* Even one-bit high-rate refill must respect the decode CPU budget. */
    s->quality_bits=1;s->audio_received_total=s->audio_sent_total;
    audio.pending_count=240;memset(audio.pending,128,240);
    before=monotonic_seconds();audio.next_packet_time=before-0.1;
    assert(!send_pending_audio(&w,&codec,&audio,0));
    assert(audio.next_packet_time-before>=240.0/(31469.0*1.03));
    close(pair[0]);close(pair[1]);g_room_fd=-1;
    /* The wide profile carries 240 four-bit samples in one frame. Its
     * high-rate spectrum is capped at 15 Hz to reduce separate TLS records. */
    assert(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));g_room_fd=pair[0];
    s->high_depth_link=3;s->quality_bits=4;s->spectrum_rate=60;
    s->audio_sent_total=s->audio_received_total=0;
    memset(&audio,0,sizeof(audio));audio.sample_rate=UZENET_RADIO_SAMPLE_RATE_HIGH;
    audio.reported_playing=1; /* This case measures an already-playing stream. */
    unsigned spectrum_packets=0;
    for(unsigned packet_index=0;packet_index<10;++packet_index){
        audio.pending_count=240;memset(audio.pending,128,240);
        before=monotonic_seconds();audio.next_packet_time=before-0.1;
        assert(!send_pending_audio(&w,&codec,&audio,0));
        assert(audio.next_packet_time-before>=240.0/(31469.0*1.10));
        uint8_t header[5],payload[UZENET_RADIO_MAX_AUDIO_BYTES];
        assert(read_full(pair[1],header,5)==5);
        unsigned size=((unsigned)header[3]<<8)|header[4];
        assert(size<=sizeof(payload) && read_full(pair[1],payload,size)==(ssize_t)size);
        if(payload[0]==UZENET_RADIO_MSG_SPECTRUM){
            assert(packet_index==8 && size==9);++spectrum_packets;
            assert(read_full(pair[1],header,5)==5);
            size=((unsigned)header[3]<<8)|header[4];
            assert(size<=sizeof(payload) && read_full(pair[1],payload,size)==(ssize_t)size);
        }
        assert(size==125 && payload[0]=='A' && payload[1]==240 && payload[2]==(0x80|4));
    }
    assert(spectrum_packets==1 && s->audio_sent_total==2400);
    close(pair[0]);close(pair[1]);g_room_fd=-1;s->spectrum_rate=0;
    /* New clients receive the spectrum and the following unchanged ADPCM
     * packet in one framed message, without a separate G/TLS record. */
    assert(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));g_room_fd=pair[0];
    s->high_depth_link=4;s->quality_bits=4;s->spectrum_rate=60;
    s->audio_sent_total=s->audio_received_total=0;
    memset(&audio,0,sizeof(audio));audio.sample_rate=UZENET_RADIO_SAMPLE_RATE_HIGH;
    audio.reported_playing=1;unsigned combined_packets=0;
    for(unsigned index=0;index<10;++index){
        audio.pending_count=240;memset(audio.pending,128,240);
        assert(!send_pending_audio(&w,&codec,&audio,0));
        uint8_t header[5],payload[UZENET_RADIO_MAX_TUNNEL_PAYLOAD];
        assert(read_full(pair[1],header,5)==5);
        unsigned size=((unsigned)header[3]<<8)|header[4];
        assert(size<=sizeof(payload) && read_full(pair[1],payload,size)==(ssize_t)size);
        unsigned offset=0;
        if(payload[0]==UZENET_RADIO_MSG_AUDIO_SPECTRUM){
            assert((index==4 || index==8) && size==134);++combined_packets;
            offset=UZENET_RADIO_AUDIO_SPECTRUM_PREFIX;
        }else assert(size==125);
        assert(payload[offset]=='A' && payload[offset+1]==240 && payload[offset+2]==(0x80|4));
        uint8_t decoded[240];
        assert(uzenet_radio_adpcm_decode_packet(payload+offset,size-offset,decoded,sizeof(decoded),NULL,NULL)==240);
    }
    assert(combined_packets==2 && s->audio_sent_total==2400);
    close(pair[0]);close(pair[1]);g_room_fd=-1;s->spectrum_rate=0;
    /* Replay the observed 3 -> 2 -> 1 oscillation. A falling but non-low
     * reserve must allow the first demotion to reach the client and recover. */
    s->client_features=UZENET_RADIO_FEATURE_ALL;s->high_depth_link=2;
    s->audio_sent_total=s->audio_received_total=0;s->credit_valid=0;
    s->quality_auto=1;s->quality_bits=3;s->quality_cooldown=0;
    s->quality_good_reports=0;s->feedback_valid=0;
    quality_feedback(34000,0,0);quality_feedback(29500,0,0);
    assert(s->quality_bits==2 && s->quality_cooldown==2);
    quality_feedback(27000,0,0);
    assert(s->quality_bits==2 && s->quality_cooldown==1);
    quality_feedback(35000,0,0);
    assert(s->quality_bits==2 && !s->quality_cooldown);
    /* Real low-water, critical, underrun and drop events bypass settling. */
    s->quality_bits=3;s->quality_cooldown=2;
    quality_feedback(10000,0,0);assert(s->quality_bits==2);
    quality_feedback(100,0,0);assert(s->quality_bits==1);
    s->quality_bits=3;s->quality_cooldown=2;
    quality_feedback(50000,1,0);assert(s->quality_bits==1);
    s->quality_bits=3;s->quality_cooldown=2;
    quality_feedback(50000,1,1);assert(s->quality_bits==2);
    puts("PASS: quality settling avoids double demotion; low/critical/underrun/drop remain immediate");
    /* Exercise automatic promotion and fallback through real feedback parsing. */
    s->client_features=0x03ff;s->sample_rate_policy=UZENET_RADIO_RATE_AUTO;
    s->sample_rate_high=0;s->rate_good_reports=0;s->quality_auto=0;s->quality_bits=2;
    s->feedback_valid=0;
    uint8_t feedback[12]={UZENET_RADIO_MSG_BUFFER};
    uint32_t capacity=120064,buffer=80000;
    for(unsigned i=0;i<3;++i){feedback[1+i]=(uint8_t)(buffer>>(8*i));feedback[4+i]=(uint8_t)(capacity>>(8*i));}
    feedback[11]=1;
    for(unsigned i=0;i<5;++i)handle_buffer_report(7,feedback,sizeof(feedback));
    assert(s->sample_rate_high && session_sample_rate(7,w.generation)==31469);
    feedback[1]=100;feedback[2]=feedback[3]=0;
    handle_buffer_report(7,feedback,sizeof(feedback));
    assert(!s->sample_rate_high && !s->rate_good_reports);
    s->sample_rate_high=1;s->quality_bits=1;s->feedback_valid=1;s->last_feedback_ms=1;
    assert(feedback_timeout_locked(s,FEEDBACK_TIMEOUT_MS+2));
    assert(!s->sample_rate_high);

    /* Real sender: low-rate samples consume two normalized playback ticks;
     * high-rate samples consume one. PLAYING follows the first audio frame. */
    int sockets[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,sockets));
    g_room_fd=sockets[0];s->client_features=UZENET_RADIO_FEATURE_ALL;
    s->credit_valid=1;s->client_buffer_capacity=488320;s->client_buffer_samples=0;
    s->audio_sent_total=s->audio_received_total=0;s->feedback_valid=0;
    s->quality_auto=0;s->quality_bits=1;s->spectrum_rate=0;
    for(unsigned rate=0;rate<2;rate++){
        audio_output_t audio={0};audio.sample_rate=rate?31469:15720;
        audio.pending_count=16;memset(audio.pending,128,16);
        uzenet_radio_adpcm_state_t codec;uzenet_radio_adpcm_reset(&codec);
        assert(!send_pending_audio(&w,&codec,&audio,1));
        assert(s->audio_sent_total==(rate?48u:32u));
        uint8_t header[5],payload[128];
        assert(read_full(sockets[1],header,5)==5);
        unsigned n=(unsigned)header[3]*256+header[4];assert(n<=sizeof(payload));
        assert(read_full(sockets[1],payload,n)==(ssize_t)n && payload[0]=='A');
        assert(!!(payload[2]&UZENET_RADIO_AUDIO_RATE_HIGH)==rate);
        assert(read_full(sockets[1],header,5)==5);
        n=(unsigned)header[3]*256+header[4];assert(n<=sizeof(payload));
        assert(read_full(sockets[1],payload,n)==(ssize_t)n && payload[0]=='S');
        assert(n>=9 && !memcmp(payload+2,"PLAYING",7));
    }
    /* Compact PCM retains exact samples, and every 16 packets an ordered
     * marker releases credit even if complete audio frames were lost. */
    s->client_features=UZENET_RADIO_FEATURE_ALL;s->high_depth_link=6;
    s->sample_rate_high=1;s->sample_rate_policy=UZENET_RADIO_RATE_HIGH;
    s->quality_bits=8;s->feedback_valid=0;s->audio_sent_total=s->audio_received_total=0;
    s->spectrum_rate=0;s->client_buffer_samples=0;s->client_buffer_capacity=119680;s->credit_valid=1;
    audio_output_t compact={0};compact.sample_rate=UZENET_RADIO_SAMPLE_RATE_HIGH;compact.reported_playing=1;
    uzenet_radio_adpcm_state_t raw_codec;uzenet_radio_adpcm_reset(&raw_codec);
    for(unsigned k=0;k<16;++k){
        compact.pending_count=123;compact.next_packet_time=0;memset(compact.pending,128,123);
        assert(!send_pending_audio(&w,&raw_codec,&compact,0));
        uint8_t head[5],payload[144],decoded[240];
        assert(read_full(sockets[1],head,5)==5);unsigned n=(unsigned)head[3]*256+head[4];
        assert(n==128 && read_full(sockets[1],payload,n)==(ssize_t)n && payload[0]=='A');
        assert(uzenet_radio_adpcm_decode_packet(payload,n,decoded,sizeof(decoded),NULL,NULL)==123);
        for(unsigned i=0;i<123;++i)assert(decoded[i]==128);
    }
    uint8_t head[5],marker[7];assert(read_full(sockets[1],head,5)==5 && head[4]==7);
    assert(read_full(sockets[1],marker,7)==7);uint32_t received=13u*123u;
    assert(ur_credit_sync_accept(marker,7,&received) && received==16u*123u);
    uint8_t report[16]={'B'};uint32_t kept=13u*123u,cap=119680;
    for(unsigned i=0;i<3;++i){report[1+i]=(uint8_t)(kept>>(8*i));report[4+i]=(uint8_t)(cap>>(8*i));}
    for(unsigned i=0;i<4;++i)report[12+i]=(uint8_t)(received>>(8*i));
    report[11]=1;handle_buffer_report(7,report,sizeof(report));
    assert(s->audio_received_total==s->audio_sent_total && s->client_buffer_samples==kept);
    /* Native47's larger startup reserve fits below its credited ceiling.
     * Reports release the same in-flight credit as audio arrives; neither
     * legacy profiles nor their target/ceiling change. */
    assert(audio_buffer_target(122752u,7u)==115080u);
    assert(audio_buffer_ceiling(122752u,7u)==118916u);
    for(unsigned profile=0;profile<7;++profile){
        assert(audio_buffer_target(122752u,profile)==92064u);
        assert(audio_buffer_ceiling(122752u,profile)==107408u);
    }
    s->high_depth_link=7;s->client_buffer_capacity=122752u;
    s->audio_sent_total=s->audio_received_total=s->client_buffer_samples=0u;
    s->credit_valid=1;s->client_features=UZENET_RADIO_FEATURE_ALL;
    unsigned packets=0;
    while(s->client_buffer_samples<117760u){
        assert(++packets<500u);
        assert(s->client_buffer_samples+240u<=audio_buffer_ceiling(122752u,7u));
        assert(!reserve_audio_credit(&w,240u,&catchup));
        s->client_buffer_samples+=240u;s->audio_received_total=s->audio_sent_total;
    }
    assert(s->client_buffer_samples==117840u);
    /* At four-frame feedback, one report interval's consumption fits the
     * gap between the desired reserve and the safe credited ceiling. */
    assert(audio_buffer_ceiling(122752u,7u)-audio_buffer_target(122752u,7u)>47203u*4u/60u);
    puts("PASS: native47 reaches117760 prebuffer with exact credit; legacy ceilings/targets preserved");
    /* Native47 must shed depth before exhausting the reserve, and recover
     * slowly at15Hz. Reading stream settings must retain the chosen depth. */
    s->quality_auto=1;s->quality_bits=4;s->feedback_valid=0;
    s->quality_policy=UZENET_RADIO_POLICY_BALANCED;
    s->quality_good_reports=s->quality_cooldown=0;
    s->client_features=UZENET_RADIO_FEATURE_ALL;
    s->audio_sent_total=s->audio_received_total=0;
    /* 2.5s ring: levels are capped at half (low) and a quarter (critical). */
    quality_feedback(80000,0,0);assert(s->quality_bits==4);   /* 1.7s left: fine */
    quality_feedback(55000,0,0);assert(s->quality_bits==3);   /* under half */
    uint8_t selected_bits=0;
    assert(session_stream_settings(7,s->generation,NULL,NULL,&selected_bits,NULL,NULL,NULL));
    assert(selected_bits==3);
    quality_feedback(25000,0,0);assert(s->quality_bits==1);   /* under a quarter */
    /* Healthy reports count during the 45-report settle, so each step
     * up takes 46 reports (about 3s at15Hz). */
    for(unsigned n=0;n<45;++n)quality_feedback(110000,0,0);
    assert(s->quality_bits==1);
    quality_feedback(110000,0,0);assert(s->quality_bits==2);
    for(unsigned depth=3;depth<=4;++depth){
        for(unsigned n=0;n<45;++n)quality_feedback(110000,0,0);
        assert(s->quality_bits==depth-1);
        quality_feedback(110000,0,0);
        assert(s->quality_bits==depth);
    }
    quality_feedback_flags(0,1,0,0);assert(s->quality_bits==1); /* Already buffering after an outage. */
    s->quality_auto=0;s->quality_bits=3;
    quality_feedback(1000,1,0);assert(s->quality_bits==3);
    puts("PASS: native47 reduces4->3->1 by reserve left; sustained reserve restores2->3->4; fixed policy preserved");
    /* Audio47 retains the selected wire budget rather than silently
     * reverting the447443 profile to the298295 allowance. */
    handle_command(7,(const uint8_t *)"Hello 5 7FFF",12);
    for(unsigned fast=0;fast<2;++fast){
        const char *link=fast?"Link 447443/PCM128":"Link 298295/PCM128";
        handle_command(7,(const uint8_t *)link,18);
        assert(s->high_depth_link==6 && s->link_wire_budget==(fast?40000u:28000u));
        handle_command(7,(const uint8_t *)"Audio47",7);
        assert(s->high_depth_link==7 && s->link_wire_budget==(fast?40000u:28000u));
    }

    close(sockets[0]);close(sockets[1]);g_room_fd=-1;
    puts("PASS: actual low/high-rate sender credit and audio-before-PLAYING ordering");
    puts("PASS: normalized rate credit, runtime rate limits, auto promotion/fallback, wrap and cancellation");
    return 0;
}
