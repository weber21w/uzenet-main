/* Actual game transport + actual ESP endpoint. Network/AVR peripherals are
 * fixtures; no test-only branches are compiled into the cartridge policy. */
#include "../network/online.inc"
#include "un_endpoint.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
uint8_t DDRD,PORTD,DDRA,PORTA;
volatile u8 gauntlet_level,gauntlet_ready,s240_enabled,s240_busy;
u8 gauntlet_demo;
volatile u16 gauntlet_asset_crc;
volatile u8 SpeechEnabled;
volatile u8 player_count,view_player,player_class;
u8 gauntlet_online,save_pending;
u8 s240_workspace[2047];
static u8 other_class,spi[131072],source[GN_SNAPSHOT_BYTES],rxq[256];
static unsigned rd,wr,seat,clock_tick,at_step,at_pos,load_count,save_count,join_count,names,restores;
static unsigned grants,delay_reply,drop_reply,drop_done;
static uint32_t now;
static UnEndpoint endpoint;static UrClient client;static UrGame game;static UnRx parser;
static unsigned max_input,errors,height=192,failure_mode;
static unsigned late_join,admitted,checkpoint,wait_only,join_class_calls;
static u16 other_health;
static unsigned slow_uart,tx_clock,tx_count,missing_module;
static u8 compressed[NET_STATE_MAX];static u16 compressed_size;
u16 GetVsyncCounter(void){return height?clock_tick:++clock_tick;}
void (WaitVsync)(u8 n){clock_tick+=n;}
void WaitFrame(void){++clock_tick;}
void SetRenderingParameters(u8 a,u8 b){(void)a;height=b;}
void GameError(u8 code){fprintf(stderr,"game error %u gn_phase %u link error %u\n",code,gn_phase,link_error);errors++;}
void ApuSilence(void){}
void GameAudioStart(void){}
void RestorePairLut(void){}
void PlayerSetOtherClass(u8 h){other_class=h;}
void PlayerJoinClass(u8 h){other_class=h;other_health=820;join_class_calls++;}
void PlayerJoin(void){player_count=2;join_count++;}
void MonstersInit(void){player_count=1;}
void MonstersSave(void){if(checkpoint)assert(save_pending==2&&other_class==1&&other_health==777);save_count++;}
void MonstersLoad(void){player_count=2;load_count++;if(checkpoint){u32 at=GnSnapshotAddress(238)+124;other_class=spi[at];other_health=spi[at+1]|((u16)spi[at+2]<<8);save_pending=spi[at+3];assert(save_pending==2);}}
u8 LinkLoadLevel(u8 level,u16 crc){assert(!s240_enabled);gauntlet_level=level;gauntlet_asset_crc=crc;memset(spi,0,sizeof spi);return 1;}
u8 LinkVideoRestore(void){s240_enabled=1;height=192;restores++;return 1;}
void LinkRebuildWorld(void){assert(!s240_enabled);}
void LinkJoinProgress(u8 p){assert(p<=100);}
void LinkJoinScreen(void){height=8;s240_enabled=1;}
u8 LinkBaseline(void){memset(spi+NET_BASE,0,43905);return 1;}
u16 BlockCrc(u16 crc,const void *data,u16 n){
 const u8 *p=data;while(n--){crc^=*p++;for(u8 b=0;b<8;b++)crc=(crc>>1)^((crc&1)?0xa001:0);}return crc;
}
void LinkJoined(const u8 *p,u8 n){(void)p;assert(n<=13);names++;}
void SpiReadSmall(u8 bank,u16 a,void *p,u8 n){memcpy(p,spi+((u32)bank<<16)+a,n);}
void SpiWriteSmall(u8 bank,u16 a,void *p,u8 n){memcpy(spi+((u32)bank<<16)+a,p,n);}
void SpiReadSmall0(u16 a,void *p,u8 n){SpiReadSmall(0,a,p,n);}
void SpiReadSmall1(u16 a,void *p,u8 n){SpiReadSmall(1,a,p,n);}
void SpiWriteSmall0(u16 a,void *p,u8 n){SpiWriteSmall(0,a,p,n);}
void SpiWriteSmall1(u16 a,void *p,u8 n){SpiWriteSmall(1,a,p,n);}
void un_put(u8 b){assert(wr-rd<sizeof rxq);rxq[wr++&255]=b;}
void um_drive(u8 low){(void)low;}
u8 um_pin(void){return serial.phase!=UM_LOW_ACK;}
void GnUartStop(void){rd=wr=0;}
void GnUartInit(u16 rate){assert(rate==372||rate==30);rd=wr=0;}
u8 GnUartTxIdle(void){return 1;}
s16 GnUartRead(void){return rd<wr?rxq[rd++&255]:-1;}
void GnUartFlow(UnMinimal *s){
    um_flow(s,31);
    if(s->phase==UM_ENTRY && rd==wr){const u8 p[]={'U','N',4,2,0xe5,0,0,13,12,40};un_send(0x80,p,sizeof p);}
}
u8 ue_start(const u8 cfg[19],uint32_t time){
    (void)time;assert(!memcmp(cfg,"GAUNTLET",8)&&cfg[16]==1&&cfg[17]==2&&cfg[18]==0x12);
    client.state=UC_READY;client.protocol=UR_PROFILE_DROPIN;client.peer=seat;
    assert(ur_history_init(&client.history,late_join?1:3,1u<<seat,2));
    client.lobby.active=late_join?1:3;client.lobby.phase=late_join?0:1;client.lobby.epoch=1;client.join.reset=!late_join;
    for(unsigned i=0;i<4;i++)client.oob.peer[i].mask=client.service.peer[i].mask=1u<<i;
    return 0;
}
u8 um_write(u8 b){
    if(gn_phase==N_BOOT){
        const char *commands[]={"+++","AT\r\n","AT+UART_CUR=115200,8,1,0,0\r\n","AT\r\n","AT+CIPSEND\r\n"};
        assert(at_step<5 && b==(u8)commands[at_step][at_pos++]);
        if(!commands[at_step][at_pos]){
            const char *gn_reply=at_step==4?">":"\r\nOK\r\n";
            if(!missing_module)while(*gn_reply)un_put(*gn_reply++);
            at_step++;at_pos=0;
        }
        return 1;
    }
    if(slow_uart){
        if(tx_clock!=clock_tick){tx_clock=clock_tick;tx_count=0;}
        if(tx_count==4)return 0;
        tx_count++;
    }
    u8 n=un_receive(&parser,b);
    if(n){
        assert(parser.data[0]==UM_REQUEST);
        if(failure_mode==5 && parser.data[2]==26 && n==3){
            /* CRC-valid reply from an older, incompatible snapshot endpoint. */
            u8 old_caps[]={parser.data[1],0x80,1,16,0,0};un_send(0xb1,old_caps,sizeof old_caps);
        }else if(failure_mode==6 && parser.data[2]==1){
            u8 rejected[]={parser.data[1],0x10,4};un_send(0xb1,rejected,sizeof rejected);
        }else if(!(failure_mode==7 && parser.data[2]==1))
            ue_command(&endpoint,&game,&client,parser.data+1,n-1,now);
    }
    return 1;
}
static void peer(void){
    if(client.state==UC_READY){client.services.ready=1;client.services.delay=2;}
    if(late_join && !wait_only && (checkpoint?clock_tick>=500:grants==100) && !admitted){
        admitted=1;u32 base=endpoint.frame+64;
        assert(ur_history_init(&client.history,3,1,2));
        client.history.floor=client.released=client.acked=client.next=base;
        memset(&client.join,0,sizeof client.join);client.join.base=base;client.join.reset=1;
        client.lobby.active=3;client.lobby.phase=1;client.lobby.epoch++;
    }
    if(late_join && !admitted)client.history.floor=client.acked=client.released;
    /* OOB itself is covered by join_stream. Feed/consume its bounded ring. */
    if(client.join.total && client.lobby.phase==1){
        if(!seat){
            /* Production join_tick copied this immutable record to OOB. */
            client.oob.pending=0;client.oob.uploaded=client.oob.total;
        }else{
            if(client.join.total==65535)client.join.total=compressed_size;
            while(client.join.received<client.join.total && client.join.received-client.join.read<=1536-16){
                unsigned off=client.join.received;u8 data[16]={0};
                memcpy(data,compressed+off,16);
                for(unsigned i=0;i<16;i++)client.join.data[(off+i)%1536]=data[i];
                client.join.received+=16;
            }
        }
        if(client.join.ready)client.lobby.phase=2;
    }
    if(client.lobby.phase==2){
        /* Release service/gn_control packets as a responsive remote peer would. */
        client.history.floor=client.acked=client.released;
        unsigned remote=seat^1;client.pace.peer[remote].mask=1u<<remote;
        client.peers[remote].known=1;client.peers[remote].mask=1u<<remote;
        client.pace.peer[remote].seen_at=now;client.pace.peer[remote].frame=endpoint.frame;
        if(endpoint.sampled && (!delay_reply || clock_tick%5==0)){
            u8 pads[8]={0};unsigned f=endpoint.frame;
            u16 value=f<client.join.base+2?0:remote?0x7000:0x80;
            pads[remote*2]=value;pads[remote*2+1]=value>>8;
            assert(ur_merge(&client.history,f,1u<<remote,pads));
        }
        if(client.services.barrier_wait){
            /* Peer has entered the same named simulation fence. */
            client.services.barrier[remote]=client.services.barrier[seat];
            client.services.barrier[remote].mask=1u<<remote;client.services.barrier_send=0;
        }
    }
    ue_service(&endpoint,&game,&client,now);
    if(drop_reply && !drop_done && gn_phase==N_INPUT && endpoint.granted && rd<wr){rd=wr;drop_done=1;}
}
int main(int argc,char **argv){
    unsigned mode=argc>1?atoi(argv[1]):0;
    failure_mode=(mode>=4&&mode<=7)||mode==10?mode:0;missing_module=mode==4;
    checkpoint=mode>=8;wait_only=mode==11;
    seat=mode==1||mode==3||mode==9||mode==10;
    slow_uart=mode==3;
    late_join=mode==2||mode==8||wait_only;
    delay_reply=1;drop_reply=1;
    ue_reset(&endpoint);uc_reset(&client);ug_reset(&game);
    for(unsigned i=0;i<sizeof source;i++)source[i]=(i*17)^(i>>8);
    if(checkpoint){source[30588]=1;source[30589]=777&255;source[30590]=777>>8;source[30591]=2;other_class=1;other_health=777;}
    player_count=1;player_class=3;gauntlet_level=11;gauntlet_asset_crc=0x1234;s240_enabled=1;
    for(unsigned i=0;i<sizeof source;i++)spi[GnSnapshotAddress(i>>7)+(i&127)]=source[i];
    assert(JoinBaseline());compressed_size=JoinCodec(0);assert(compressed_size<=sizeof compressed);
    memcpy(compressed,spi+NET_STREAM,compressed_size);
    LinkInit();gauntlet_online=1;save_pending=checkpoint&&mode!=9?2:0;
    if(failure_mode){
        for(clock_tick=1;clock_tick<4000;clock_tick++){
            u16 a=128,b=0;now=clock_tick*17;
            peer();LinkService();u8 grant=LinkTick(&a,&b);
            if(gn_phase==N_FAILED)assert(!grant && link_state==4 && errors==1);
            else assert(!errors && a==128);
        }
        assert(gn_phase==N_FAILED && link_state==4 && errors==1);
        assert(link_error==(failure_mode==4?1:failure_mode==7?2:3));
        LinkInit();player_count=2;gauntlet_online=0;save_pending=0;
        for(unsigned i=0;i<100;i++){u16 a=128,b=64;assert(LinkTick(&a,&b)==1 && a==128 && b==64 && gn_phase==N_OFF);}
        printf("PASS: network failure mode %u remains visible and blocks silent solo fallback; local mode still works\n",failure_mode);return 0;
    }
    if(wait_only){
        for(clock_tick=1;clock_tick<1000;clock_tick++){
            u16 a=128,b=0;now=clock_tick*17;peer();LinkService();assert(!LinkTick(&a,&b));
            assert(!errors&&save_pending==2&&player_count==1&&other_class==1&&other_health==777);
        }
        assert(at_step==5&&gn_phase>=N_READY&&gn_phase<N_FAILED&&!link_state);
        puts("PASS: restored checkpoint waits for its peer without granting solo updates");return 0;
    }
    for(clock_tick=1;clock_tick<15000 && grants<300;clock_tick++){
        now=clock_tick*17;peer();LinkService();u16 a=128,b=0;
        u8 grant=LinkTick(&a,&b);
        if(input_latched>max_input)max_input=input_latched;
        assert(gn_phase!=N_FAILED && !errors);
        if(grant && (link_state==3 || (late_join&&!admitted&&gn_phase>=N_READY))){
            assert(!gn_control && player_count==((late_join&&!admitted)?1:2));
            if(late_join&&!admitted)assert(a==128 && b==0 && !link_state);
            grants++;
        }
    }
    assert(grants==300 && max_input<=3 && at_step==5 && names==1 && player_count==2);
    if(checkpoint)assert(!save_pending && other_class==1 && other_health==777 && !join_class_calls);
    else assert(other_class==3);
    if(seat){
        assert(load_count==1);
        for(unsigned i=0;i<GN_SNAPSHOT_BYTES;i++)assert(spi[GnSnapshotAddress(i>>7)+(i&127)]==source[i]);
    }else{assert(save_count==1);if(checkpoint)assert(join_count==0);}
    assert(drop_done && link_retries);
    if(checkpoint)printf("PASS: checkpoint %s preserves the saved partner through synchronization and 300 updates\n",seat?"receiver":"host");
    printf("PASS: integrated %s, bootstrap, complete join, character exchange, name/barrier, 300 confirmed updates, delayed/lost replies, queue <=%u\n",slow_uart?"slow UART client":late_join?"late-join host":seat?"client":"host",max_input);
    return 0;
}
