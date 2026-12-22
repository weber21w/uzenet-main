/* Native endpoint test for MegaDoom's DoomUzenet.c against real UzeNet
 * session/endpoint/client sources (pure binary PA7, UN_SET_BAUD max_batch cap
 * + 5-byte fallback, cold-boot UM_LOW_ACK retry, UM_NAME_FORMAT, 16-byte
 * UM_JOIN host upload, UM_STATUS_TEXT/ICON v2, and UN_CANCEL/UN_EXIT). */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "un_endpoint.h"
#include "un_session.h"
#include "un_uart_avr.h"
#include "DoomUzenet.h"

/* Simulated board / UART / PA7 state. */
static uint16_t sim_vsync;
static uint8_t sim_fast_baud, sim_rxtx_on, sim_pa7_low, sim_esp_ack_low;
static uint8_t sim_esp_resets, sim_allow_cap = 1, sim_mute_ack;
static uint8_t sim_baud_seen, sim_baud_batch, sim_exit_seen, sim_exiting;
static uint8_t sim_join_max_upload;
static uint32_t sim_esp_baud = 9600UL;
static UnTrigger sim_trigger;
static UnSession sim_session;
static UnEndpoint sim_ep;
static UrClient sim_client;
static UrGame sim_game;
static uint32_t sim_seq;
static uint8_t sim_humans;
static uint8_t sim_drop_once;

/* ESP TX queue to AVR (paced by PA7). */
static uint8_t esp_tx[256];
static unsigned esp_tx_h, esp_tx_t;

/* Host stubs required by un_minimal.c / un_uart_avr.c / DoomUzenet.c. */
UnUart un_uart;
uint16_t GetVsyncCounter(void){ return sim_vsync; }
static void sim_step(void);
void WaitVsync(uint8_t n){ while(n--){ sim_vsync++; sim_step(); } }
void doom_host_uart_setup(uint8_t fast, uint8_t enable){ sim_fast_baud = fast; sim_rxtx_on = enable; }
void doom_host_uart_enable(void){
    if(!sim_rxtx_on){
        un_uart.rx_head = un_uart.rx_tail = 0;
        sim_rxtx_on = 1;
    }
}
void doom_host_esp_reset(void){
    sim_esp_resets++;
    sim_esp_baud = 9600UL;
    memset(&sim_session, 0, sizeof sim_session);
    memset(&sim_trigger, 0, sizeof sim_trigger);
    ue_reset(&sim_ep); uc_reset(&sim_client); ug_reset(&sim_game);
    esp_tx_h = esp_tx_t = 0;
}
void um_drive(uint8_t low){ sim_pa7_low = low ? 1u : 0u; }
uint8_t um_pin(void){ return (sim_pa7_low || sim_esp_ack_low) ? 0u : 1u; }
uint8_t um_write(uint8_t byte){
    uint8_t h = un_uart.tx_head, next = (h + 1u) & (UM_UART_TX_SIZE - 1u);
    if(next == un_uart.tx_tail) return 0;
    un_uart.tx[h] = byte; un_uart.tx_head = next; return 1;
}
void um_uart_flow(void){
    um_flow(&un_uart.serial, (uint8_t)((un_uart.rx_tail - un_uart.rx_head - 1u) & (UM_UART_RX_SIZE - 1u)));
}
uint8_t um_uart_read(void){
    uint8_t t = un_uart.rx_tail;
    if(t == un_uart.rx_head) return 0;
    uint8_t b = un_uart.rx[t]; un_uart.rx_tail = (t + 1u) & (UM_UART_RX_SIZE - 1u);
    return um_byte(&un_uart.serial, b);
}
uint8_t um_uart_request(uint8_t opcode, const uint8_t *args, uint8_t n){
    if(n > UM_UART_ARGS || (un_uart.serial.pending | un_uart.serial.length)) return 0;
    un_uart.request[2] = opcode;
    for(uint8_t i = 0; i < n; i++) un_uart.request[3u + i] = args[i];
    return um_request(&un_uart.serial, un_uart.request, n);
}

/* Game snapshot state hooks (512-byte test state). */
static uint8_t sim_state[512];
static uint8_t sim_state_done;
uint16_t DoomNetStateSize(void){ return sizeof sim_state; }
uint8_t DoomNetStateByte(uint16_t offset, uint8_t write, uint8_t value){
    if(write) sim_state[offset] = value;
    return sim_state[offset];
}
void DoomNetStateDone(void){ sim_state_done++; }

/* ESP firmware hooks called by un_session.c / un_endpoint.c. */
static uint32_t sim_pending_baud;
static uint8_t sim_pending_batch, sim_ack_ticks;
static uint32_t sim_now_ms(void){ return (uint32_t)sim_vsync * 17u; }

void un_put(uint8_t b){
    if(sim_drop_once){ return; }
    assert(((esp_tx_h + 1u) & 255u) != esp_tx_t);
    esp_tx[esp_tx_h] = b; esp_tx_h = (esp_tx_h + 1u) & 255u;
}
int us_profile_read(uint8_t local, uint8_t text[US_NAME_MAX]){
    (void)local;
    memcpy(text, "D3thAdd3r", 9);
    return 9;
}
uint8_t un_session_set_baud(uint32_t baud, uint32_t *actual){
    uint32_t target = baud ? baud : 9600UL;
    if(actual) *actual = target;
    sim_pending_baud = target;
    return 1;
}
uint8_t un_session_set_baud_cap(uint8_t max_batch){
    if(!sim_allow_cap && max_batch) return 0;
    sim_pending_batch = max_batch;
    return 1;
}
uint8_t un_session_can_exit(void){ return 1; }
static void send_roster(uint8_t active, uint8_t pending, uint8_t phase_v, uint16_t epoch, uint32_t base){
    uint8_t p[72], data[8] = {active, pending, phase_v, 0, (uint8_t)epoch, (uint8_t)(epoch >> 8), 0, 0};
    assert(ur_seal(p, sim_client.key, 1, sim_client.match, 0, UR_ROSTER, ++sim_seq, base, 0, 3, data));
    assert(uc_receive(&sim_client, p, 48, sim_now_ms()));
}
uint8_t ue_start(const uint8_t cfg[19], uint32_t now){
    if(cfg[16] != 1 || cfg[17] != 4 || cfg[18] != 0x13) return UE_BAD_REQUEST;
    memcpy(sim_client.config, cfg, 19);
    assert(ur_history_init(&sim_client.history, 15, 1, 3));
    sim_client.peer = 0; sim_client.protocol = UR_PROFILE_DROPIN;
    sim_client.match[0] = 1; sim_client.seed[0] = 0x34; sim_client.seed[1] = 0x12;
    sim_client.state = UC_READY;
    sim_humans = 1;
    send_roster(1, 0, 0, 0, 0);
    (void)now;
    return 0;
}
uint8_t ue_stop(UrClient *c, uint8_t begin, uint32_t now){
    (void)now; if(begin) uc_restart(c); return 1;
}
uint8_t un_session_extension(uint8_t type, const uint8_t *p, uint8_t n){
    if(type == UN_CANCEL && !n){ ue_cancel_control(&sim_ep, &sim_game, &sim_client, sim_now_ms()); return 1; }
    if(type == UE_REQUEST){
        if(n >= 2 && p[1] == UE_JOIN && n > 4){
            uint8_t data_n = (uint8_t)(n - 4u);
            if(data_n > sim_join_max_upload) sim_join_max_upload = data_n;
        }
        if(sim_drop_once){
            /* Drop the first reply to verify 250 ms AVR retry recovery. */
            ue_command(&sim_ep, &sim_game, &sim_client, p, n, sim_now_ms());
            sim_drop_once = 0;
            return 1;
        }
        ue_command(&sim_ep, &sim_game, &sim_client, p, n, sim_now_ms());
        return 1;
    }
    return 0;
}

static void sim_reset_all(void){
    sim_vsync = 10; sim_fast_baud = sim_rxtx_on = sim_pa7_low = sim_esp_ack_low = 0;
    sim_esp_resets = sim_baud_seen = sim_baud_batch = sim_exit_seen = sim_exiting = 0;
    sim_mute_ack = 0;
    sim_join_max_upload = 0; sim_esp_baud = 9600UL; sim_pending_baud = 0;
    sim_pending_batch = 0; sim_ack_ticks = 0; sim_seq = 0; sim_humans = 0; sim_drop_once = 0;
    esp_tx_h = esp_tx_t = 0;
    memset(&sim_trigger, 0, sizeof sim_trigger);
    memset(&sim_session, 0, sizeof sim_session);
    memset(&un_uart, 0, sizeof un_uart);
    ue_reset(&sim_ep); uc_reset(&sim_client); ug_reset(&sim_game);
    for(unsigned i = 0; i < sizeof sim_state; i++) sim_state[i] = (uint8_t)(i * 37u + 5u);
    sim_state_done = 0;
}

static void sim_step(void){
    uint32_t ms = sim_now_ms();
    /* Sample PA7 trigger while ESP session is inactive. */
    if(!sim_session.active){
        if(un_trigger_sample(&sim_trigger, um_pin(), ms)){
            if(sim_mute_ack){
                if(sim_mute_ack < 255u) sim_mute_ack--;
            }else{
                sim_session.capabilities = UN_CAPABILITIES | UN_CAP_RELAY | UN_CAP_GAME | UN_CAP_OOB;
                sim_session.tx_batch = (uint8_t)UN_PA7_TX_BATCH_FOR_BAUD(sim_esp_baud);
                un_session_enter(&sim_session);
                sim_esp_ack_low = 1;
                sim_ack_ticks = 3; /* ~51 ms ACK pulse */
            }
        }
        return;
    }
    if(sim_ack_ticks){
        if(--sim_ack_ticks == 0) sim_esp_ack_low = 0;
        return;
    }
    /* AVR -> ESP bytes (only delivered when baud matches and RXTX enabled). */
    while(un_uart.tx_tail != un_uart.tx_head){
        uint8_t b = un_uart.tx[un_uart.tx_tail];
        un_uart.tx_tail = (un_uart.tx_tail + 1u) & (UM_UART_TX_SIZE - 1u);
        uint32_t avr_baud = sim_fast_baud ? 115200UL : 9600UL;
        if(!sim_rxtx_on || avr_baud != sim_esp_baud) continue;
        uint8_t exiting = un_session_byte(&sim_session, b);
        if(sim_pending_baud && esp_tx_h != esp_tx_t){
            sim_baud_seen++;
            sim_baud_batch = sim_pending_batch ? sim_pending_batch : (uint8_t)UN_PA7_TX_BATCH_FOR_BAUD(sim_pending_baud);
        }
        if(exiting){ sim_exit_seen++; sim_exiting = 1; }
    }
    /* Poll endpoint service. */
    ue_tick(&sim_ep, &sim_client, ms);
    if(esp_tx_h == esp_tx_t) ue_service(&sim_ep, &sim_game, &sim_client, ms);
    /* ESP -> AVR bytes (bounded by tx_batch while PA7 is READY). */
    if(sim_pa7_low && sim_rxtx_on){
        uint32_t avr_baud = sim_fast_baud ? 115200UL : 9600UL;
        unsigned sent = 0;
        while(esp_tx_t != esp_tx_h && sent < sim_session.tx_batch){
            uint8_t b = esp_tx[esp_tx_t];
            esp_tx_t = (esp_tx_t + 1u) & 255u;
            sent++;
            if(avr_baud == sim_esp_baud){
                uint8_t h = un_uart.rx_head, next = (h + 1u) & (UM_UART_RX_SIZE - 1u);
                assert(next != un_uart.rx_tail); /* RX ring must never overflow! */
                un_uart.rx[h] = b; un_uart.rx_head = next;
                um_uart_flow();
            }
        }
        /* Apply pending baud switch or exit once ESP TX drains. */
        if(esp_tx_t == esp_tx_h){
            if(sim_pending_baud){
                sim_esp_baud = sim_pending_baud;
                sim_session.tx_batch = sim_pending_batch ? sim_pending_batch : (uint8_t)UN_PA7_TX_BATCH_FOR_BAUD(sim_esp_baud);
                sim_pending_baud = 0; sim_pending_batch = 0;
            }
            if(sim_exiting && sim_session.active){
                sim_esp_baud = 9600UL;
                sim_session.active = 0;
                sim_exiting = 0;
                memset(&sim_trigger, 0, sizeof sim_trigger);
            }
        }
    }
}

static void pump_until(int (*pred)(void), unsigned max_frames){
    for(unsigned f = 0; f < max_frames; f++){
        if(pred()) return;
        sim_vsync++;
        sim_step();
        DoomNetPoll();
    }
    assert(!"timeout waiting for condition");
}

static uint8_t conn_seat; static uint16_t conn_seed; static uint8_t conn_res;
static int is_connected(void){ conn_res = DoomNetConnect(&conn_seat, &conn_seed); return conn_res != 0; }
static int is_failed(void){ return DoomNetFailed() != 0; }

int main(void){
    /* 1. Cold-boot UM_LOW_ACK retry (2 dropped pulses) + UN_SET_BAUD(115200, 8)
     *    + UM_NAME_FORMAT + UM_START + UM_DISPLAY_NAME + live exchange + retry. */
    sim_reset_all();
    sim_allow_cap = 1;
    sim_mute_ack = 2; /* Ignore first 2 PA7 entry pulses (cold boot) */
    DoomNetBegin(1);
    assert(!sim_rxtx_on); /* Must stay OFF during PA7 entry pulse! */
    pump_until(is_connected, 600);
    assert(conn_res == 1 && conn_seat == 0 && conn_seed == 0x1234);
    assert(sim_baud_seen == 1 && sim_baud_batch == 8);
    assert(sim_esp_baud == 115200UL && sim_fast_baud == 1);
    assert(un_uart.serial.tail == 9 && un_uart.serial.reserve == 11);
    assert(sim_ep.name_mode == UE_UPPERCASE && sim_ep.name_fallback == ' ');

    /* Run 20 live exchanges including 1 dropped reply recovered via 250 ms retry,
     * plus pre-render pipelined DoomNetPreSend() calls for half the ticks. */
    unsigned ticks = 0;
    uint8_t did_drop = 0;
    for(unsigned f = 0; f < 400 && ticks < 20; f++){
        if(ticks == 10 && !did_drop){ sim_drop_once = 1; did_drop = 1; }
        if(ticks >= 5 && ticks < 15){
            DoomNetPreSend((uint8_t)(ticks & 3u), 0, 0);
        }
        sim_vsync++; sim_step();
        const uint8_t *pads = DoomNetExchange((uint8_t)(ticks & 3u), 0, 0);
        if(pads) ticks++;
        assert(!DoomNetFailed());
    }
    assert(ticks == 20 && did_drop && !sim_drop_once);
    /* Verify DoomNetPreSend() allows immediate reply pickup after simulated render frames
     * with zero DoomNetPoll() calls during rendering (matching AVR doom_render_world()). */
    DoomNetPreSend(7u, 1u, -2);
    /* Simulate AVR net_drain_tx() + UDRIE0 ISR finishing TX in <1 ms before render starts. */
    while(un_uart.serial.length){ sim_step(); DoomNetPoll(); }
    for(unsigned r = 0; r < 4; r++){ sim_vsync++; sim_step(); }
    {
        const uint8_t *pads = DoomNetExchange(7u, 1u, -2);
        assert(pads != NULL);
    }
    assert(strcmp(DoomNetName(0), "D3THADD3R") == 0);

    /* 2. 16-byte UM_JOIN host upload test (drop-in seat 1). */
    sim_client.peers[1].known = sim_client.peers[1].active = 1;
    sim_client.peers[1].mask = 2;
    sim_client.oob.peer[1].mask = sim_client.service.peer[1].mask = 2;
    send_roster(1, 2, 0, 0, 0); /* Seat 1 pending -> host requests admission */
    uint8_t joined = 0;
    for(unsigned f = 0; f < 800; f++){
        sim_vsync++; sim_step();
        if(sim_client.join.want && sim_client.lobby.phase != 1){
            send_roster(3, 0, 1, 1, sim_client.join.base);
        }
        if(sim_client.lobby.phase == 1 && sim_client.join.ready){
            send_roster(3, 0, 2, 1, sim_client.join.base);
        }
        const uint8_t *pads = DoomNetExchange(0, 0, 0);
        if(DoomNetJoining()) joined = 1;
        if(joined && pads) break;
        assert(!DoomNetFailed());
    }
    assert(joined && sim_state_done == 1 && sim_join_max_upload == 16);

    /* 3. Error -> UM_STATUS_TEXT v2 + 1-bpp UM_STATUS_ICON fetch before NET_FAILED. */
    sim_client.state = UC_FAILED;
    sim_client.error = 13; /* NETWORK UNAVAILABLE + UE_ICON_ERROR */
    for(unsigned f = 0; f < 100 && !DoomNetFailed(); f++){
        sim_vsync++; sim_step();
        (void)DoomNetExchange(0, 0, 0);
    }
    assert(DoomNetFailed());
    assert(DoomNetStatusText() != NULL && strcmp(DoomNetStatusText(), "NETWORK\nUNAVAILABLE") == 0);
    assert(DoomNetStatusIcon() != NULL);
    {
        unsigned non_zero = 0;
        for(unsigned i = 0; i < 8; i++) non_zero += (DoomNetStatusIcon()[i] != 0);
        assert(non_zero >= 5);
    }
    assert(DoomNetName(0)[0] == 0); /* Aliased name slot hidden during failure */

    /* 4. SerialLink_Stop(): UN_CANCEL + UN_EXIT (DOOM_CHAINLOAD) vs warm reuse (!DOOM_CHAINLOAD). */
    SerialLink_Stop();
    assert(sim_esp_resets == 0);
#if DOOM_CHAINLOAD
    assert(sim_exit_seen == 1 && !sim_session.active && sim_esp_baud == 9600UL);
    /* Verify a subsequent cold entry works immediately on the exited ESP! */
    sim_baud_seen = 0;
    DoomNetBegin(1);
    pump_until(is_connected, 200);
    assert(conn_res == 1 && sim_baud_seen == 1 && sim_esp_baud == 115200UL);
    SerialLink_Stop();
#else
    assert(sim_exit_seen == 0 && sim_session.active && sim_esp_baud == 115200UL);
    /* Verify warm reconnect reuses session at 115200 without re-sending UN_SET_BAUD! */
    sim_baud_seen = 0;
    DoomNetBegin(1);
    pump_until(is_connected, 200);
    assert(conn_res == 1 && sim_baud_seen == 0 && sim_esp_baud == 115200UL);
    assert(un_uart.serial.tail == 9 && un_uart.serial.reserve == 11);
    SerialLink_Stop();
#endif

    /* 5. Older firmware 5-byte UN_SET_BAUD fallback (cap rejected -> 5-byte succeeds). */
    /* Force a non-reusable reset between independent test scenarios. */
    sim_session.active = 0;
    DoomNetBegin(1);
    SerialLink_Stop();
    sim_reset_all();
    sim_allow_cap = 0;
    DoomNetBegin(1);
    pump_until(is_connected, 200);
    assert(conn_res == 1 && sim_baud_seen == 1 && sim_baud_batch == 12);
    assert(un_uart.serial.tail == 13 && un_uart.serial.reserve == 15);
    SerialLink_Stop();

    /* 6. Permanent PA7 silence fails cleanly with error 1 after retries. */
    sim_session.active = 0;
    DoomNetBegin(1);
    SerialLink_Stop();
    sim_reset_all();
    sim_mute_ack = 255;
    DoomNetBegin(1);
    pump_until(is_failed, 1000);
    assert(DoomNetError() == 1);
    SerialLink_Stop();

    printf("PASS (DOOM_CHAINLOAD=%d): PA7 entry/retry, UN_SET_BAUD(115200,8)+fallback, UM_NAME_FORMAT, 16B UM_JOIN, UM_STATUS_TEXT+ICON v2, clean stop\n",
           DOOM_CHAINLOAD);
    return 0;
}
