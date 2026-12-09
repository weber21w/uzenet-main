/* Real Room authentication/state machine + module endpoints + RCF1 C client.
 * Local UDP only, deterministic time, and the game's actual compact codec. */
#define UN_ROOM_TEST_CLOCK 1
#define main room_server_main
#include "uzenet-room-server.c"
#undef main
#include "../client-programs/RCF1/rcf1_netplay.h"
#include "../custom-firmware/include/un_endpoint.h"
#include <assert.h>
RcpCar phys[4];RcpProgress race_prog[4];RcpResults results;RcpFrontend ui;uint8_t human_mask;
typedef struct {RcpCar car[4];RcpProgress progress[4];RcpResults result;RcpFrontend front;RcpSeries series;uint8_t humans;} GameState;
static GameState saves[2];static RcpOnline net[2];static UnEndpoint eps[2];static UrClient modules[2];static UrGame games[2];static UnRx rx[2];
static uint8_t uart[2][1024];static unsigned head[2],tail[2],started[2],fd[2],side,now,blocked[2],countdowns[2];
static UnRx drop_rx[2];static unsigned wire_start[2],drop_armed,dropped;
static struct sockaddr_in address[2];
uint64_t un_room_test_now_us(void){return (uint64_t)now*1000;}
static void load(unsigned i){side=i;memcpy(phys,saves[i].car,sizeof phys);memcpy(race_prog,saves[i].progress,sizeof race_prog);results=saves[i].result;ui=saves[i].front;rcp_series=saves[i].series;human_mask=saves[i].humans;}
static void save(unsigned i){memcpy(saves[i].car,phys,sizeof phys);memcpy(saves[i].progress,race_prog,sizeof race_prog);saves[i].result=results;saves[i].front=ui;saves[i].series=rcp_series;saves[i].humans=human_mask;}
void Rcf1NetHumans(uint8_t mask){human_mask=mask;}
void Rcf1NetCountdown(uint8_t seconds){assert(seconds<=3);countdowns[side]|=1u<<seconds;}
void um_drive(uint8_t low){(void)low;}uint8_t um_pin(void){return 1;}void RcpOnlineUartStart(void){}void RcpOnlineUartReset(void){}
uint16_t RcpOnlineTime(void){return now;}uint8_t RcpOnlineFree(void){return 31;}
int16_t RcpOnlineRead(void){return head[side]==tail[side]?-1:uart[side][tail[side]++&1023u];}
void RcpSpiWrite(uint32_t at,uint16_t n,const uint8_t *p){(void)at;(void)n;(void)p;}
void un_put(uint8_t b){
    assert(head[side]-tail[side]<1024);
    unsigned before=head[side];uart[side][head[side]++&1023u]=b;
    unsigned n=un_receive(drop_rx+side,b);
    if(n && !side && drop_armed && drop_rx[side].data[0]==UE_REPLY && eps[side].request[1]==UE_LOBBY){
        head[side]=wire_start[side];drop_armed=0;dropped++;
    }
    if(b==UN_DELIM)wire_start[side]=n?head[side]:before;
}
uint8_t ue_start(const uint8_t cfg[19],uint32_t at){
    uint8_t request[25],ticket[68],nonce[4]={side+1,0,0,0};UrClient *c=modules+side;
    assert(uc_begin(c,cfg,nonce,at,request));ur_room_ticket(clients+side,request,ticket);
    assert(!ticket[5] && uc_ticket(c,ticket,at));started[side]=1;return 0;
}
uint8_t um_write(uint8_t b){
    unsigned n=un_receive(rx+side,b);
    if(n){uint8_t *p=rx[side].data;
        if(p[0]==UN_SNAPSHOT_WRITE)ue_snapshot_write(eps+side,modules+side,p+1,n-1,now);
        else ue_command(eps+side,games+side,modules+side,p+1,n-1,now);
    }return 1;
}
static int local_socket(struct sockaddr_in *out){
    int s=socket(AF_INET,SOCK_DGRAM,0);assert(s>=0);memset(out,0,sizeof *out);
    out->sin_family=AF_INET;out->sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    assert(!bind(s,(struct sockaddr*)out,sizeof *out));socklen_t n=sizeof *out;
    assert(!getsockname(s,(struct sockaddr*)out,&n));assert(!fcntl(s,F_SETFL,O_NONBLOCK));return s;
}
static void poll_network(void){
    for(unsigned i=0;i<2;i++)if(started[i]){
        side=i;uint8_t p[72],dest[6];UrClient *c=modules+i;
        int n;while((n=recv(fd[i],p,sizeof p,0))>0)if(!blocked[i]){
            /* A generation/route transition deliberately rejects stale UDP
             * still queued ahead of the new authenticated roster. */
            (void)uc_receive(c,p,n,now);
        }
        ue_tick(eps+i,c,now);
        if(uc_next(c,now,p) && !blocked[i])assert(ur_room_datagram(p,UR_SIZE(p),address+i));
        if(uo_next(c,now,p,dest) && !blocked[i]){
            assert(ur_room_datagram(p,UR_SIZE(p),address+i));
        }
        if(head[i]==tail[i])ue_service(eps+i,games+i,c,now);
    }
}
static void run(int mode){
    unsigned expire=mode==1,finish=mode==2;
    memset(ur_rooms,0,sizeof ur_rooms);memset(saves,0,sizeof saves);memset(net,0,sizeof net);
    memset(head,0,sizeof head);memset(tail,0,sizeof tail);memset(started,0,sizeof started);
    memset(rx,0,sizeof rx);memset(blocked,0,sizeof blocked);memset(countdowns,0,sizeof countdowns);now=1000;
    memset(drop_rx,0,sizeof drop_rx);drop_armed=dropped=0;
    struct sockaddr_in room_address;udp_fd=local_socket(&room_address);
    setenv("UZENET_UN_RELAY_IPV4","127.0.0.1",1);
    for(unsigned i=0;i<2;i++){
        fd[i]=local_socket(address+i);client_t *p=clients+i;
        p->fd=socket(AF_INET,SOCK_STREAM,0);assert(p->fd>=0);
        struct sockaddr_in control_address=room_address;control_address.sin_port=0;
        assert(!bind(p->fd,(struct sockaddr*)&control_address,sizeof control_address));
        p->using_tls=p->has_client_certificate=1;p->ident.user_id=i+1;
        p->ident.permissions=UZ_PERM_GAMEPLAY_USE|UZ_PERM_ROOM_USE;memset(p->client_pubkey_sha256,i+1,32);
        uc_reset(modules+i);ug_reset(games+i);ue_reset(eps+i);load(i);
        ui.mode=RCP_MODE_NET;ui.screen=RCP_UI_WAIT;RcpOnlineBegin(net+i,4);net[i].serial.phase=UM_READY;save(i);
    }
    unsigned racing[2]={0},cpu_progress=0,outage_at=0;uint16_t before=0;
    for(unsigned frame=0;frame<(expire?1700u:1450u);frame++){
        now+=17;
        if(!outage_at && racing[0] && racing[1])outage_at=frame+300;
        blocked[expire?1:0]=mode<3 && outage_at && frame>=outage_at && (expire || frame<outage_at+400);
        if(mode==3 && outage_at && frame==outage_at+100)drop_armed=1;
        ur_room_expire(un_room_test_now_us());poll_network();
        for(unsigned i=0;i<2;i++){
            load(i);RcpOnline *s=net+i;
            if(!i && s->stage==RCP_NET_LOBBY && s->mask==3 && !s->ready && RcpOnlineHost(s)){s->track=64;RcpOnlineReady(s,1);}
            if(ui.screen==RCP_UI_CAR && s->seen==15){
                RcpSeriesApply(i,32u|8u);
                if(rcp_series.ready==15 && RcpOnlineLoaded(s)){
                    ui.screen=RCP_UI_RACE;racing[i]=1;RcpResultsStart(&results);
                    for(unsigned car=0;car<4;car++){phys[car].x=100+100*car;phys[car].y=200;race_prog[car].wp=10;race_prog[car].lap=2;results.start[car]=50;results.points[car]=100+car;}
                }
            }
            if(racing[i] && ui.screen==RCP_UI_RACE){
                uint8_t pads[4];RcpOnlineTick(s,4,pads);results.clock++;
                for(unsigned car=0;car<4;car++)if(RcpOnlineOwned(s)&(1u<<car)){
                    phys[car].x=(phys[car].x+1)%900;phys[car].speed=45;
                }
                if(finish && outage_at && frame>=outage_at+310 && i==1){
                    results.done=15;
                    for(unsigned car=0;car<4;car++){results.total[car]=1000+100*car;results.place[car]=car+1;}
                }
                if(finish && results.done==15 && frame>=outage_at+370){
                    const uint8_t order[4]={0,1,2,3};results.estimated|=128;RcpResultsFinish(&results,order);ui.screen=RCP_UI_ANALYSIS;
                }
            }
            for(unsigned step=0;step<4;step++){RcpOnlineService(s);poll_network();side=i;}
            if(s->stage==RCP_NET_ERROR)fprintf(stderr,"failure frame=%u side=%u op=%u status=%u module=%u error=%u gen=%u game_ack=%u room_gen=%u room_active=%u phase=%u seen=%u fence=%u ui=%u reply=%u/%u/%u\n",frame,i,s->op,s->serial.rx.data[2],modules[i].state,modules[i].error,modules[i].recovery.generation,modules[i].recovery.game_ack,ur_rooms[0].recovery.generation,ur_rooms[0].active,ur_rooms[0].phase,s->seen,s->fence,ui.screen,s->serial.rx.data[0],s->serial.rx.data[1],s->serial.rx.data[3]);
            assert(s->stage!=RCP_NET_ERROR);save(i);
        }
        if(outage_at && frame==outage_at+200)before=saves[expire?0:1].car[expire?1:0].x;
        if(outage_at && frame==outage_at+300)cpu_progress=saves[expire?0:1].car[expire?1:0].x!=before;
    }
    UrRoom *r=ur_rooms;
    for(unsigned i=0;i<2;i++)if(!racing[i])fprintf(stderr,"not racing peer=%u stage=%u ui=%u ready=%u seen=%u fence=%u sync=%u phase=%u cfgvalid=%x dirty=%x gen=%u ack=%u\n",i,net[i].stage,saves[i].front.screen,saves[i].series.ready,net[i].seen,net[i].fence,net[i].sync,r->phase,modules[i].snapshots.valid,modules[i].snapshots.dirty,modules[i].recovery.generation,modules[i].recovery.game_ack);
    assert(racing[0] && racing[1] && !r->ended && cpu_progress);
    if(expire){assert(r->active==1 && r->claimed==1 && !r->recovery.reserved && r->host==0);}
    else{
        assert(r->active==3 && !r->recovery.reserved);
        if(mode==3){assert(r->host==0 && dropped==1 && !drop_armed);}
        else{
            assert(r->host==1 && !net[0].host && net[1].host && (finish || countdowns[0]==15));
            load(0);assert(RcpOnlineOwned(net)==1);load(1);assert(RcpOnlineOwned(net+1)==14);
        }
    }
    for(unsigned i=0;i<2;i++){
        for(unsigned car=0;car<4;car++){
            if(!finish)assert(saves[i].result.start[car]==50);
            if(finish){
                const uint8_t award[4]={10,6,4,2};assert(saves[i].result.points[car]==100+car+award[car]);
                assert(saves[i].result.total[car]==1000+100*car && saves[i].result.done==15);
            }else assert(saves[i].result.points[car]==100+car);
        }
        assert(saves[i].series.car[i].engine_level==1);close(fd[i]);close(clients[i].fd);
    }
    close(udp_fd);udp_fd=-1;
    puts(mode==3?"PASS game/module/Room: lost UART lobby reply retries while car push frames continue":finish?"PASS game/module/Room: finish during host outage, final times and points restored at intermission":expire?"PASS game/module/Room: guest expiry leaves CPU driving and retains GP stats":"PASS game/module/Room: host loss, checkpoint catch-up, countdown 3/2/1, mid-race return and replacement host retained");
}
int main(void){run(0);run(1);run(2);run(3);return 0;}
