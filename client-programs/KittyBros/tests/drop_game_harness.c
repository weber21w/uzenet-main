/* Real frontend + AVR adapter + portable UART codec, context-switched like
 * independent consoles. Only platform/UART hardware are modeled here. */
#define KITTY_REAL_NETWORK 1
#include "room_game_harness.c"
#include "../kitty_network.c"
typedef struct {
    KittyTransport transport;
    uint8_t transport_mode,start_guard,stepped,age,live[2];
    PreviewSmooth smooth[2];
    uint8_t rx[32],tx[8],rh,rt,th,tt,started;
    uint16_t video;
    unsigned sequence;
    uint8_t input[2],secondary[10],video_mem[780];
} DropConsole;
static DropConsole consoles[4];
static unsigned selected;
static DropConsole *console(void) { return consoles+selected; }
static void select_console(unsigned i) {
    selected=i;restore_game(i);memcpy(vram,console()->video_mem,sizeof vram);kittyTransport=console()->transport;
    kittyTransportMode=console()->transport_mode;startGuard=console()->start_guard;
    netStepped=console()->stepped;previewAge=console()->age;
    memcpy(previewLive,console()->live,2);memcpy(previewSmooth,console()->smooth,sizeof previewSmooth);
}
static void save_console(void) {
    store_game(selected);memcpy(console()->video_mem,vram,sizeof vram);console()->transport=kittyTransport;
    console()->transport_mode=kittyTransportMode;console()->start_guard=startGuard;
    console()->stepped=netStepped;console()->age=previewAge;
    memcpy(console()->live,previewLive,2);memcpy(console()->smooth,previewSmooth,sizeof previewSmooth);
}
uint8_t UartUnreadCount(void) { return (console()->rh-console()->rt)&31; }
uint8_t IsUartRxBufferEmpty(void) { return console()->rh==console()->rt; }
uint8_t IsUartTxBufferEmpty(void) { return console()->th==console()->tt; }
void InitUartRxBuffer(void) { console()->rh=console()->rt=0; }
void InitUartTxBuffer(void) { console()->th=console()->tt=0; }
int16_t UartReadChar(void) {
    if(IsUartRxBufferEmpty()) return -1;
    uint8_t b=console()->rx[console()->rt];console()->rt=(console()->rt+1)&31;return b;
}
int8_t UartSendChar(uint8_t b) {
    uint8_t next=(console()->th+1)&7;if(next==console()->tt)return -1;
    console()->tx[console()->th]=b;console()->th=next;return 0;
}
void um_drive(uint8_t low) { (void)low; }
uint8_t um_pin(void) { return kittyTransport.drop.serial.phase!=UM_LOW_ACK; }
void un_put(uint8_t b) { (void)b; }
void kb_drop_init(unsigned i,unsigned locals,unsigned millis) {
    selected=i;memset(console(),0,sizeof(*console()));ClearVram();beginHumans(1);
    videoFrame=millis/17;startGuard=3;
    kn_begin((uint8_t *)enemies,locals,0);
    /* UART bootstrap is independently exercised in network_test. Start at
     * its normal binary handoff, preserving the actual borrowed START body. */
    kd_enter((uint8_t *)enemies,locals,(uint16_t)(videoFrame*17));
    mode=CONNECT;save_console();
}
void kb_drop_input(unsigned i,unsigned port,unsigned pad) { consoles[i].input[port]=pad; }
unsigned kb_drop_tick(unsigned i,unsigned millis) {
    select_console(i);videoFrame=millis/17;
    uint8_t phase=kn_phase();unsigned events=0;
    uint8_t foreground=millis%17>=14 || phase==KN_SYNC || phase==KN_PROFILE || kittyTransport.drop.phase==KD_META;
    if(foreground) kn_poll();
    if(foreground && console()->video!=videoFrame) {
        console()->video=videoFrame;
        uint16_t physical[2]={gameButtons(console()->input[0]),gameButtons(console()->input[1])};
        uint8_t local[2]={0,0};
        if(kn_phase()!=KN_LOBBY && kn_phase()!=KN_PROFILE)onlineCapture(physical,local);
        if(kn_phase()==KN_PROFILE)kd_profile_copy(console()->secondary);
        else if(kn_phase()==KN_LOBBY)serviceRoster(physical[0]|physical[1]);
        else if(kn_phase()==KN_SYNC) {
            uint8_t action=kn_sync_action();serviceJoin();
            if(action==KS_BEGIN)events|=2;
            if(action==KS_DONE){events|=4;console()->sequence=0;startRoster(console()->secondary);}
        } else if(kn_room_ready()) {
            if(!console()->started) {
                if(kn_seat()==0) {
                    beginHumans(1);
                    if(kn_local_count()==2)assignCat(0,1);
                    mode=NET_READY;
                } else netStepped=0;
                console()->started=1;
            }
            if(mode==NET_READY)startRoster(console()->secondary);else kn_advance(local,0);
        } else if(kn_phase()==KN_RUN) {
            if(!netStepped) {
                uint8_t pads[4];kn_inputs(pads);applyOnlinePads(pads);
                netStepped=1;kn_stepped();console()->sequence++;events|=1;
            }
            if(kn_advance(local,kn_hash_due()?gameHash():0))netStepped=0;
        }
    }
    save_console();return events;
}
unsigned kb_drop_uart_out(unsigned i,uint8_t *out,unsigned budget) {
    DropConsole *c=consoles+i;unsigned n=0;
    while(n<budget && c->tt!=c->th){out[n++]=c->tx[c->tt];c->tt=(c->tt+1)&7;}return n;
}
void kb_drop_uart_in(unsigned i,uint8_t b) {
    DropConsole *c=consoles+i;uint8_t next=(c->rh+1)&31;
    assert(next!=c->rt);c->rx[c->rh]=b;c->rh=next;
}
unsigned kb_drop_ready(unsigned i) { return consoles[i].transport.drop.serial.ready; }
unsigned kb_drop_entry(unsigned i) { return consoles[i].transport.drop.serial.phase==UM_ENTRY; }
unsigned kb_drop_phase(unsigned i) { select_console(i);return kn_phase(); }
unsigned kb_drop_active(unsigned i) { return consoles[i].transport.drop.active; }
unsigned kb_drop_sequence(unsigned i) { return consoles[i].sequence; }
uint32_t kb_drop_hash(unsigned i) { restore_game(i);return gameHash(); }
unsigned kb_drop_owners(unsigned i) { return room_games[i].catOwners; }
unsigned kb_drop_primary(unsigned i) { select_console(i);return ownedCat(kn_seat(),0); }
unsigned kb_drop_snapshot_size(void) { return KITTY_SNAPSHOT_BYTES; }
unsigned kb_drop_debug(unsigned i) {
    KittyDrop *d=&consoles[i].transport.drop;
    return d->phase|(d->serial.phase<<8)|(d->serial.pending<<16)|(d->serial.length<<24);
}
unsigned kb_drop_stats(unsigned i) {
    KittyDrop *d=&consoles[i].transport.drop;
    return d->work.run.count|(d->work.run.grants<<8)|(d->work.run.check<<16)|(consoles[i].stepped<<24);
}
unsigned kb_drop_last(unsigned i) { return consoles[i].transport.drop.last_reply; }

unsigned kb_drop_roster_known(unsigned i) {select_console(i);return kittyTransportMode==KT_ROSTER?kr_known():0;}
unsigned kb_drop_roster_all(unsigned i) {select_console(i);return kittyTransportMode==KT_ROSTER?kr_all():0;}
unsigned kb_drop_roster_ready(unsigned i) {select_console(i);return kittyTransportMode==KT_ROSTER?kr_ready():0;}
unsigned kb_drop_peer(unsigned i) {select_console(i);return kn_seat();}
unsigned kb_drop_row_peer(unsigned i,unsigned cat) {select_console(i);return rosterPeer(cat);}
unsigned kb_drop_row_port(unsigned i,unsigned cat) {restore_game(i);return (botInputs>>(12+cat))&1;}
int kb_drop_name_check(unsigned i,unsigned cat,const uint8_t *name) {
    select_console(i);unsigned y=7+cat*3;
    for(unsigned j=0;j<10;j++)if(vram[y*30+6+j]!=128+mapped(kr_glyph(name[j])-32))return 0;
    return 1;
}
void kb_drop_roster_preview(unsigned i,const char *path) {
    select_console(i);uint8_t hidden[60];memcpy(hidden,vram+720,60);
    memset(vram+720,128,60);free_tile_index=0;
    SetPalette(kitty_palette,15);SetTileTable(tiles);ProcessSprites();save(path);
    memcpy(vram+720,hidden,60);
}
