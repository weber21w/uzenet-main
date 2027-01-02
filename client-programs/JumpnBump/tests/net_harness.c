#define JNB_HOST_TEST 1
#define JNB_UZENET 1
#define JNB_NET_TEST 1
#include "../JumpnBump.c"
#include "../JnbUzeNet.c"
#include <assert.h>
#include <string.h>
#include <stdio.h>
SpriteStruct sprites[MAX_SPRITES];
static u8 vram[SCREEN_TILES_V][SCREEN_TILES_H];
static u8 oob_write;
static u8 bad_tile;
static u16 joypads[MAX_PLAYERS];

void SetTile(u8 x,u8 y,unsigned int tile){
    if(x >= SCREEN_TILES_H || y >= SCREEN_TILES_V){ oob_write = 1u; return; }
    if(tile >= JNB_BG_TILE_COUNT) bad_tile = 1u;
    vram[y][x] = (u8)tile;
}
void ClearVram(void){ memset(vram,0,sizeof(vram)); }
void SetTileTable(const char *table){ (void)table; }
void SetSpritesTileBank(u8 bank,const char *table){ (void)bank; (void)table; }
void InitMusicPlayer(const void *patches){ (void)patches; }
void SetMasterVolume(u8 volume){ (void)volume; }
void TriggerFx(u8 patch,u8 volume,bool retrig){ (void)patch; (void)volume; (void)retrig; }
u16 ReadJoypad(u8 port){ return port < MAX_PLAYERS ? joypads[port] : 0u; }
void WaitVsync(u8 frames){ (void)frames; }


static u16 clock_ms;
static unsigned transmitted;
static UnRx transmitted_rx;
static u8 written[4][UN_BODY_MAX], written_length[4], written_count, written_read;
u16 JnbNetTime(void){return clock_ms;}
/* Bytes on the wire from the module, when a test sends any. */
static u8 wire[256];
static u8 wire_head,wire_tail;
s16 JnbNetRead(void){return wire_tail==wire_head?-1:wire[wire_tail++];}
u8 JnbNetFree(void){return 31;}
void JnbNetBegin(void){}
void um_drive(u8 v){(void)v;}
u8 um_pin(void){return 1;}
u8 um_write(u8 v){
    transmitted++;
    u8 n=un_receive(&transmitted_rx,v);
    if(n){
        assert(written_count<4);
        memcpy(written[written_count],transmitted_rx.data,n);
        written_length[written_count++]=n;
    }
    return 1;
}
void un_put(u8 v){wire[wire_head++]=v;}
/* The TLS harness forwards CRC-decoded UART records from the game scheduler
 * to the real ESP endpoint, including full-duplex snapshot traffic. */
void game_begin(void){
    memset(&transmitted_rx,0,sizeof transmitted_rx);written_count=written_read=0;
    JnbInitGame();JnbUzeNet_Init();net.serial.phase=UM_READY;
    net.tx=4;net.configured=1; /* TLS harness has already delivered START's config. */
}
void game_service(unsigned now,unsigned pad){
    clock_ms=now;joypads[0]=pad;
    assert(written_count==written_read);written_count=written_read=0;
    JnbUzeNet_Service(pad);
}
unsigned game_request(u8 *out){
    if(written_read==written_count)return 0;
    unsigned n=written_length[written_read];
    memcpy(out,written[written_read++],n);
    return n;
}
void game_reply(const u8 *v,unsigned n){
    assert(n<=sizeof net.serial.rx.data);memcpy(net.serial.rx.data,v,n);
    if(v[0]==UM_REPLY)net.serial.pending=net.serial.length=0;
    accept(n);
    sample((u8)joypads[0]);
}
void game_step(void){(void)JnbStepGame();}
unsigned game_stage(void){return jnb_un_stage;}
unsigned game_error(void){return jnb_un_error;}
void game_stats(unsigned slot,u8 out[12]){memcpy(out,stats_text+12*slot,12);}
unsigned game_mask(void){return jnb_un_network_mask;}
unsigned game_local(void){return jnb_un_local_mask;}
unsigned game_epoch(void){return net.epoch;}
unsigned game_score(unsigned i){return player[i].bumps;}
void game_set_score(unsigned i,unsigned v){player[i].bumps=v;}
unsigned game_bot_mask(void){return bot_enabled;}
unsigned game_x(unsigned i){return player[i].x;}
unsigned game_pad(unsigned i){return player[i].pad;}
#ifndef JNB_NET_LIBRARY
static void reset(u8 local,u8 mask){
    game_begin();jnb_un_local_mask=local;roster(mask,2,7);net.started=1;
}
/* One console in a running match, from the stream request onwards. Every byte
 * from the module is framed and decoded as on the console. `beat` and `bytes`
 * are what it sends, in milliseconds between roster reports (0: none) and noise
 * bytes per field. Returns how long the match lasted, up to `limit`. */
static u32 quiet_match(u16 start,u8 phase,u8 answer,u16 beat,u8 noise,u32 limit){
    u8 out[4],q[26],n,asked=0;u16 next=beat;
    reset(1,1);roster(1,phase,7);net.sent=clock_ms=start;wire_head=wire_tail=0;
    for(u32 t=0;t<limit;t+=17){
        game_service((u16)(start+t),t&BTN_RIGHT);
        if(jnb_un_stage==JNB_NET_ERROR){
            assert(jnb_un_error==1 && !jnb_un_active && !run && net.serial.phase==UM_FAULT);
            return t;
        }
        assert(jnb_un_stage==(phase==2?JNB_NET_PLAY:JNB_NET_SYNC));
        while((n=(u8)game_request(q))!=0)if(q[0]==UM_REQUEST){
            assert(n==4 && q[2]==UM_SNAPSHOT_STREAM && q[3]==1);
            if(answer && !asked){u8 ok[3]={q[1],UM_OK,0};un_send(UM_REPLY,ok,2);asked=1;}
        }
        if(beat && t>=next){
            u8 v[13]={7,0,255,1,0,phase,0};un_send(UN_SNAPSHOT_FRAME,v,13);next=(u16)(next+beat);
        }
        for(u8 i=0;i<noise;i++)un_put((u8)(t*7u+i*29u));
        (void)JnbUzeNet_Field(0,out);
    }
    assert(net.stream);
    return limit;
}
/* The module reports at least once a second while a stream runs. Like the
 * console with its menu open, this build makes no chat requests, so nothing
 * but the stream itself can show that the module is gone. */
static void silent_module(void){
    static const u16 starts[3]={0,40000u,63000u}; /* the clock wraps at 65,536 */
    for(u8 i=0;i<3;i++)for(u8 phase=1;phase<=2;phase++){
        u32 t=quiet_match(starts[i],phase,1,0,0,20000);
        assert(t>5000 && t<5100);                       /* silent from the start */
        t=quiet_match(starts[i],phase,1,0,9,20000);
        assert(t>5000 && t<5100);                       /* only line noise */
        t=quiet_match(starts[i],phase,0,0,0,20000);
        assert(t>5000 && t<5100);                       /* request never answered */
        assert(quiet_match(starts[i],phase,1,1000,0,60000)==60000); /* nobody moves */
        assert(quiet_match(starts[i],phase,1,4000,0,60000)==60000); /* and reports get lost */
    }
    /* It can go quiet later, too, and START connects from scratch. */
    (void)quiet_match(0,2,1,1000,0,30000);
    u32 t=30000;u8 q[26];
    while(jnb_un_stage==JNB_NET_PLAY && t<50000){
        t+=17;game_service((u16)t,0);
        while(game_request(q)){}
    }
    assert(jnb_un_stage==JNB_NET_ERROR && t>33900 && t<35100);
    game_service((u16)(t+17),BTN_START);
    assert(jnb_un_stage==JNB_NET_CONNECT && jnb_un_active && !net.stream && net.serial.phase!=UM_READY);
}
int main(void){
    u8 out[4],record[11],state[8];
    for(u8 local=1;local<=8;local<<=1){
        reset(local,local);net.stream=1;
        for(u8 i=0;i<4;i++){
            player[i].x=(32+64*i)*64;player[i].y=32*64;
        }
        /* All four human seats, including the first, only display authority. */
        net.changed=1;sample(BTN_RIGHT);player_t before[4];memcpy(before,player,sizeof before);
        assert(JnbStepGame() && !memcmp(before,player,sizeof before));
        assert(!JnbUzeNet_Field(0,out));
        s16 xy[2]={100*64+17,-65};memcpy(state,xy,4);
        state[4]=42;state[5]=STATE_INVINCIBLE;state[6]=ANIM_JUMP;state[7]=1;
        jnb_stream_pack(record,0,state,2,19);
        net.serial.rx.data[0]=UN_SNAPSHOT_FRAME;net.serial.rx.data[1]=7;net.serial.rx.data[2]=0;
        memcpy(net.serial.rx.data+3,record,11);stream_frame(14);
        assert(player[0].x==xy[0] && player[0].y==xy[1] && player[0].bumps==42);
        sample(0);assert(JnbUzeNet_Field(0,out));
        player_t current=player[0];net.serial.rx.data[1]=6;stream_frame(14);
        assert(!memcmp(&current,player,sizeof current));
    }
    reset(1,1);net.stream=1;
    net.serial.rx.data[0]=UN_SNAPSHOT_FRAME;net.serial.rx.data[1]=7;net.serial.rx.data[2]=0;
    net.serial.rx.data[3]=254;net.serial.rx.data[4]=3;
    memcpy(net.serial.rx.data+5,"025 KPH00180",12);stream_frame(17);
    assert(!memcmp(stats_text+36,"025 KPH00180",12));
    /* Cold boot sends UN_SET_BAUD(298295 with audio, cap=12) before UM_START, and paces UM_POLL. */
    um_session_reusable=0;memset(&transmitted_rx,0,sizeof transmitted_rx);written_count=written_read=0;
    clock_ms=100;JnbInitGame();JnbUzeNet_Init();
    net.serial.phase=UM_READY;
    game_service(100,0);
    {
        u8 q[26];unsigned n=game_request(q);
        assert(n==6 && q[0]==UN_SET_BAUD && q[5]==12);
        u32 baud=(u32)q[1]|((u32)q[2]<<8)|((u32)q[3]<<16)|((u32)q[4]<<24);
        assert(baud==(JNB_AUDIO?298295UL:115200UL));
        u8 rep[6]={UN_SET_BAUD_REPLY,q[1],q[2],q[3],q[4],12};
        assert(net.serial.pending==3);
        net.serial.pending=net.serial.length=0;
        memcpy(net.serial.rx.data,rep,6);accept(6);
        assert(net.tx==4 && fast_ubrr==JNB_NET_FAST_UBRR);
        game_service(117,0);
        n=game_request(q);
        assert(n==24 && q[0]==UM_REQUEST && q[2]==UM_START && !memcmp(q+3,"JNBBOT01",8));
        /* WAIT reply -> UM_POLL is throttled to 100 ms. */
        u8 wait_rep[3]={UM_REPLY,q[1],0};game_reply(wait_rep,3);
        game_service(150,0);assert(!game_request(q));
        game_service(220,0);n=game_request(q);assert(n==3 && q[2]==UM_POLL);
        /* Room error triggers UM_STATUS_TEXT v2 (2-chunk, \n -> space, uppercase). */
        status_text[0]=0;
        u8 err_rep[4]={UM_REPLY,q[1],UM_ERROR,10};game_reply(err_rep,4);
        game_service(237,0);n=game_request(q);
        assert(n==7 && q[2]==UM_STATUS_TEXT && q[3]==28 && q[4]==2 && q[5]==UM_TXT_WAIT_PLAYER && q[6]==0);
        u8 st0[25]={UM_REPLY,q[1],UM_OK,7,0x25,20,0};
        memcpy(st0+7,"No reply\nfrom serv",18);
        game_reply(st0,25);
        assert(jnb_un_stage!=JNB_NET_ERROR);
        game_service(254,0);n=game_request(q);
        assert(n==7 && q[2]==UM_STATUS_TEXT && q[6]==18);
        u8 st1[9]={UM_REPLY,q[1],UM_OK,7,0x25,20,18,'e','r'};
        game_reply(st1,9);
        assert(jnb_un_stage==JNB_NET_ERROR && !strcmp((char *)status_text,"NO REPLY FROM SERVER"));
    }
    /* UN_ERROR on 6-byte UN_SET_BAUD(149148,12) falls back to 5-byte 115200 bps. */
    um_session_reusable=0;memset(&transmitted_rx,0,sizeof transmitted_rx);written_count=written_read=0;
    clock_ms=300;JnbInitGame();JnbUzeNet_Init();net.serial.phase=UM_READY;
    game_service(300,0);
    {
        u8 q[26];unsigned n=game_request(q);assert(n==6 && q[0]==UN_SET_BAUD && q[5]==12);
        u8 err[3]={UN_ERROR,UN_SET_BAUD,1};
        net.serial.pending=net.serial.length=0;memcpy(net.serial.rx.data,err,3);accept(3);
        assert(net.tx==2);
        game_service(317,0);n=game_request(q);
        u32 baud=(u32)q[1]|((u32)q[2]<<8)|((u32)q[3]<<16)|((u32)q[4]<<24);
        assert(n==5 && q[0]==UN_SET_BAUD && baud==115200UL && net.tx==3);
        u8 rep[6]={UN_SET_BAUD_REPLY,q[1],q[2],q[3],q[4],12};
        net.serial.pending=net.serial.length=0;memcpy(net.serial.rx.data,rep,6);accept(6);
        assert(net.tx==4 && fast_ubrr==JNB_NET_FALLBACK_UBRR);
    }
    /* Session reuse skips UN_SET_BAUD and immediately sends UM_START. */
    um_session_reusable=1;memset(&transmitted_rx,0,sizeof transmitted_rx);written_count=written_read=0;
    clock_ms=500;JnbInitGame();JnbUzeNet_Init();
    assert(net.serial.phase==UM_READY && net.tx==4 && !um_session_reusable);
    game_service(500,0);
    {
        u8 q[26];unsigned n=game_request(q);
        assert(n==24 && q[0]==UM_REQUEST && q[2]==UM_START);
        /* Older firmware returning UM_ERROR to UM_STATUS_TEXT falls back cleanly. */
        u8 err_rep[4]={UM_REPLY,q[1],UM_ERROR,4};game_reply(err_rep,4);
        status_text[0]=0;
        game_service(517,0);n=game_request(q);assert(n==7 && q[2]==UM_STATUS_TEXT);
        u8 bad_st[4]={UM_REPLY,q[1],UM_ERROR,1};game_reply(bad_st,4);
        assert(jnb_un_stage==JNB_NET_ERROR && status_text[0]==0);
    }
    /* Cold-boot UM_LOW_ACK retries 5 times before faulting on the 6th. */
    um_session_reusable=0;clock_ms=1000;JnbInitGame();JnbUzeNet_Init();
    for(u8 tries=0;tries<5;tries++){
        net.slot=UM_LOW_ACK;net.serial.phase=UM_FAULT;
        game_service((u16)(1000+tries*2000),0);
        assert(jnb_un_stage==JNB_NET_CONNECT && net.serial.phase==UM_HIGH);
    }
    net.slot=UM_LOW_ACK;net.serial.phase=UM_FAULT;
    game_service(11000,0);
    assert(jnb_un_stage==JNB_NET_ERROR && !jnb_un_active);
    silent_module();
    /* Local play keeps bot physics; title selection never starts UART. */
    JnbUzeNet_Title();JnbUzeNet_Service(BTN_START);
    assert(!jnb_un_active && jnb_un_stage==JNB_NET_PLAY && JnbStepGame());
    assert(bot_enabled==14);
    puts("PASS equal authority, UN_SET_BAUD(cap 12), UM_LOW_ACK retry, UM_STATUS_TEXT v2, reuse, silent module, local fallback");
    return 0;
}
#endif
