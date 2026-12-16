/* Real ESP endpoint with a deterministic in-process transport between two
 * consoles. TLS/UDP/direct/relay have separate live-socket tests. */
#include "un_endpoint.h"
#include <string.h>
#include <assert.h>
static UnEndpoint ep[2];
static UrClient client[2];
static UrGame game[2];
static UnRx rx[2];
static unsigned active;
static uint8_t out[2][256];
static unsigned head[2],tail[2],started[2];
static uint8_t first_config[19];
static unsigned checks[2],names[2],expected_frame[2],expected_hash[2];
static unsigned forced_wait;
static unsigned barriers[2],ends[2],barrier_waits[2];
static unsigned repairs[2];
static unsigned replay_records[2],largest_burst[2],burst_acks[2];
#ifdef SFA2_TEST_WORST
static uint32_t burst_stall_until;
#endif
int us_profile_read(uint8_t local,uint8_t text[24]){
    assert(local==0);memcpy(text,active?"PLAYER TWO":"LEE WEBER 12345678901234",active?10:24);return active?10:24;
}
void fixture_expect(unsigned i,unsigned frame,unsigned hash){expected_frame[i]=frame;expected_hash[i]=hash;}
void un_put(uint8_t b){out[active][head[active]++&255]=b;}
uint8_t ue_start(const uint8_t cfg[19],uint32_t now){
    (void)now;
    if(cfg[16]!=1 || cfg[17]!=2 || cfg[18]!=0x81)return UE_BAD_REQUEST;
    if(started[active^1] && memcmp(cfg,first_config,19))return UE_BAD_REQUEST;
    memcpy(first_config,cfg,19);started[active]=1;
    ur_history_init(&client[active].history,3,1<<active,1);
    client[active].peer=active;client[active].protocol=UR_PROFILE;client[active].match[0]=1;
    UrPeer *p=&client[active].peers[active^1];p->known=p->active=1;p->mask=1<<(active^1);
    p->address[0]=127;p->address[3]=1;p->address[4]=10+(active^1);
    memcpy(p->candidate,p->address,6);
    client[active].state=UC_TICKET;
    return 0;
}
void fixture_reset(void){
    memset(head,0,sizeof head);memset(tail,0,sizeof tail);memset(started,0,sizeof started);
    memset(rx,0,sizeof rx);
    memset(checks,0,sizeof checks);memset(names,0,sizeof names);
    memset(barriers,0,sizeof barriers);memset(ends,0,sizeof ends);memset(barrier_waits,0,sizeof barrier_waits);
    forced_wait=0;
    memset(repairs,0,sizeof repairs);
    memset(replay_records,0,sizeof replay_records);memset(largest_burst,0,sizeof largest_burst);
    memset(burst_acks,0,sizeof burst_acks);
#ifdef SFA2_TEST_WORST
    burst_stall_until=0;
#endif
    for(unsigned i=0;i<2;i++){ue_reset(ep+i);uc_reset(client+i);ug_reset(game+i);}
}
void fixture_byte(unsigned i,uint8_t b,uint32_t now){
    active=i;
    unsigned n=un_receive(rx+i,b);
    if(n && rx[i].data[0]==UE_REQUEST){
        unsigned fresh=rx[i].data[1]!=(uint8_t)ep[i].tag;
        if(rx[i].data[1]!=(uint8_t)ep[i].tag){
            if(rx[i].data[2]==UE_CHECK){
#ifndef SFA2_TEST_ROLLBACK
                assert(n==11 && ep[i].frame==expected_frame[i]+1 && ur_get32(rx[i].data+3)==expected_frame[i] && ur_get32(rx[i].data+7)==expected_hash[i]);checks[i]++;
#else
                assert(n==7 && ep[i].frame==client[i].released);checks[i]++;
#endif
            }
            if(rx[i].data[2]==UE_REPLAY_READ ||
               (rx[i].data[2]==UE_BURST && n==6 && rx[i].data[3]==UE_BURST_REPLAY))repairs[i]++;
            if(rx[i].data[2]==UE_NAME_GET || rx[i].data[2]==UE_DISPLAY_NAME)names[i]++;
            if(rx[i].data[2]==UE_BARRIER)barriers[i]++;
            if(rx[i].data[2]==UE_END)ends[i]++;
        }
        if(!i && !forced_wait && rx[i].data[2]==UE_CHECK && ep[i].frame==
#ifdef SFA2_TEST_ROLLBACK
           128
#else
           128
#endif
           ){
            UsCheck saved[US_CHECK_SLOTS];memcpy(saved,client[i].services.check,sizeof saved);
            for(unsigned k=0;k<US_CHECK_SLOTS;k++){
                UsCheck *slot=&client[i].services.check[k];
                slot->frame=200+k;slot->mask=1;slot->send=0;
            }
            ue_command(ep+i,game+i,client+i,rx[i].data+1,n-1,now);
            assert(ep[i].reply[1]==0);forced_wait=1;
            memcpy(client[i].services.check,saved,sizeof saved);
        }else ue_command(ep+i,game+i,client+i,rx[i].data+1,n-1,now);
        if(fresh && rx[i].data[2]==UE_BURST && ep[i].repair==3){
            replay_records[i]+=ep[i].burst_count;
            if(ep[i].burst_count>largest_burst[i])largest_burst[i]=ep[i].burst_count;
        }
        if(fresh && rx[i].data[2]==UE_BURST_ACK && ep[i].reply[1]==UE_OK)burst_acks[i]++;
    }
}
void fixture_poll(uint32_t now){
#ifdef SFA2_TEST_WORST
    /* One network silence interval fills the complete four-tick prediction
     * window; normal jitter/loss behavior resumes afterward. */
    if(!burst_stall_until && ep[0].frame>=850 && ep[1].frame>=850)burst_stall_until=now+510;
#endif
    if(started[0]&&started[1])for(unsigned i=0;i<2;i++)client[i].state=UC_READY;
    for(unsigned i=0;i<2;i++){
        unsigned j=i^1;
        active=i;ue_tick(ep+i,client+i,now);
        if(client[i].state==UC_READY){
            client[i].peers[j].last_ok=now;
            client[i].pace.peer[j].mask=1<<j;
            client[i].pace.peer[j].seen_at=now;
            /* Synthetic measured path: service negotiation itself is real.
             * Live socket tests separately exercise progress probe RTTs. */
            client[i].pace.peer[j].samples=4;client[i].pace.peer[j].rtt=50;
        }
        if(ep[i].running){
            client[i].pace.peer[j].mask=1<<j;
            client[i].pace.peer[j].seen_at=now;client[i].pace.peer[j].frame=ep[j].frame;
            uint32_t floor=client[i].released<client[j].released?client[i].released:client[j].released;
            client[i].history.floor=client[i].acked=floor;
            for(uint32_t f=client[i].released;f<client[j].next;f++){
#ifdef SFA2_TEST_ROLLBACK
#ifdef SFA2_TEST_WORST
                if(f>820 && now<burst_stall_until)continue;
#endif
                if(f>820 && (now/17)%7!=6)continue;
#endif
                UrFrame *v=ur_frame(&client[j].history,f,0);
                if(v && (v->mask&(1<<j))){
                    /* Network packets carry only their sender's seats. */
                    uint8_t pads[8]={0};memcpy(pads+2*j,v->pads+2*j,1);
                    if(!ur_merge(&client[i].history,f,1<<j,pads))__builtin_trap();
                }
            }
        }
        active=i;ue_service(ep+i,game+i,client+i,now);
        if(ep[i].awaiting && ep[i].request[1]==UE_BARRIER)barrier_waits[i]++;
        uint8_t packet[72],dst[6],from[6]={127,0,0,1,10+i,0};
        if(uo_next(client+i,now,packet,dst)){
            assert(dst[4]==10+j);
            /* Apply the synthetic late-input path to the actual peer packets
             * too; otherwise OOB history bypasses the delayed merge above. */
#ifdef SFA2_TEST_ROLLBACK
            if(ep[i].frame>820 && ep[i].frame<890 && ((now/17)%7!=6
#ifdef SFA2_TEST_WORST
                || now<burst_stall_until
#endif
                ))continue;
#endif
            (void)ud_receive(client+j,packet,UR_SIZE(packet),from,now);
        }
    }
}
int fixture_take(unsigned i){
    if(tail[i]==head[i])return -1;
    return out[i][tail[i]++&255];
}
unsigned fixture_frame(unsigned i){return ep[i].frame;}
unsigned fixture_repairs(unsigned i){return repairs[i];}
unsigned fixture_replay_records(unsigned i){return replay_records[i];}
unsigned fixture_largest_burst(unsigned i){return largest_burst[i];}
unsigned fixture_burst_acks(unsigned i){return burst_acks[i];}
unsigned fixture_opcode(unsigned i){return ep[i].request[1];}
unsigned fixture_state(unsigned i){return client[i].state;}
unsigned fixture_checks(unsigned i){return checks[i];}
unsigned fixture_names(unsigned i){return names[i];}
unsigned fixture_delay(unsigned i){return ep[i].delay;}
unsigned fixture_desync(unsigned i){return client[i].services.desync;}
unsigned fixture_forced_wait(void){return forced_wait;}
unsigned fixture_barriers(unsigned i){return barriers[i];}
unsigned fixture_barrier_waits(unsigned i){return barrier_waits[i];}
unsigned fixture_ends(unsigned i){return ends[i];}
unsigned fixture_end_status(unsigned i,unsigned now){return us_end_status(client+i,now);}

unsigned fixture_next(unsigned i){return client[i].next;}
