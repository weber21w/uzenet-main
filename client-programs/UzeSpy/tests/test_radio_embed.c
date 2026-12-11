#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../Radio.h"
#include "../Network.h"
#include "../../../uzenet-radio/uzenet-radio-protocol.h"

#define BANK_BYTES 65536u
static uint8_t spiram[2][BANK_BYTES];
static uint8_t seq_bank;
static uint16_t seq_addr;
static int net_ready;
static uint8_t last_tid;
static uint8_t last_tx[80];
static uint8_t last_tx_len;

volatile u8 mix_buf[524];
volatile u8 mix_bank;
volatile u16 uzenet_state;
volatile u8 uzenet_step;
volatile u8 uzenet_error;
const char UN_ROM_IDENTIFIER[] = "UZESPY00";

u8 SpiRamReadU8(u8 bank, u16 addr){ return spiram[bank & 1u][addr]; }
void SpiRamWriteU8(u8 bank, u16 addr, u8 val){ spiram[bank & 1u][addr] = val; }
void SpiRamReadInto(u8 bank, u16 addr, void *dst, u16 len){ memcpy(dst, &spiram[bank & 1u][addr], len); }
void SpiRamWriteFrom(u8 bank, u16 addr, void *src, u16 len){ memcpy(&spiram[bank & 1u][addr], src, len); }
void SpiRamSeqReadStart(u8 bank, u16 addr){ seq_bank = bank & 1u; seq_addr = addr; }
u8 SpiRamSeqReadU8(void){ return spiram[seq_bank][seq_addr++]; }
void SpiRamSeqReadEnd(void){}
void SpiRamSeqWriteStart(u8 bank, u16 addr){ seq_bank = bank & 1u; seq_addr = addr; }
void SpiRamSeqWriteU8(u8 val){ spiram[seq_bank][seq_addr++] = val; }
void SpiRamSeqWriteEnd(void){}

u8 Uzenet_IsNetReady(void){ return (u8)net_ready; }
u8 Uzenet_TxIdle(void){ return 1u; }
void Uzenet_WaitVsyncPump(void){ spiram[0][0x1000]='S'; spiram[0][0x1001]=3; Radio_OnSuspendedFrameSpi(0x1000,2); }
void Uzenet_ServiceUart(void){}
u8 Uzenet_TrySendTunnelFrame(u8 tid, const void *src, u8 len){
    if(!net_ready || len > sizeof(last_tx)) return 0;
    last_tid = tid;
    last_tx_len = len;
    memcpy(last_tx, src, len);
    return 1;
}

/* Unused Network API symbols required only because Network.h declares them. */
void Uzenet_SendTunnelFrame(u8 tid, const void *src, u8 len){ (void)Uzenet_TrySendTunnelFrame(tid, src, len); }

static void put_frame(uint16_t base, const uint8_t *p, uint8_t n){ memcpy(&spiram[0][base], p, n); }
static void expect_tx(const char *s){
    size_t n = strlen(s);
    assert(last_tid == US_TUNNEL_RADIO);
    assert(last_tx_len == n);
    assert(memcmp(last_tx, s, n) == 0);
    last_tx_len = 0;
}


int main(void){
    const uint16_t scratch = UN_SPIR_SSLRX_BASE;
    memset(spiram, 0, sizeof(spiram));
    memset((void *)mix_buf, 0, sizeof(mix_buf));

    Radio_Init(2);
    assert(Radio_Available());
    for(size_t i=0; i<sizeof(mix_buf); ++i) assert(mix_buf[i] == 0x80);

    net_ready = 1;
    Radio_Tick(); expect_tx("Hello 5 03FF");
    const uint8_t caps[8]={'V',5,5,80,0xff,3,1,4};
    put_frame(scratch,caps,8); Radio_OnTunnelFrameSpi(scratch,8);
    Radio_Tick(); expect_tx("Favorites");

    {
        /* The room expires a non-game client after 30 seconds without client
         * traffic.  Radio sends a tunneled Ping every four seconds, while its
         * PONG must not replace useful UI status. */
        for(unsigned i=0; i<240u; ++i) Radio_Tick();
        expect_tx("Ping");

        char before[64], after[64];
        Radio_CopyStatus(before, sizeof(before));
        const uint8_t pong[] = { 'S', 0, 'P','O','N','G' };
        put_frame(scratch, pong, sizeof(pong));
        Radio_OnTunnelFrameSpi(scratch, sizeof(pong));
        Radio_CopyStatus(after, sizeof(after));
        assert(strcmp(before, after) == 0);
    }

    {
        const uint8_t f0[] = { 'F', 0, 'K','E','X','P',' ','J','a','z','z' };
        const uint8_t f1[] = { 'F', 1, 'S','o','m','a','F','M' };
        const uint8_t done[] = { 'E', 2 };
        put_frame(scratch, f0, sizeof(f0)); Radio_OnTunnelFrameSpi(scratch, sizeof(f0));
        put_frame(scratch, f1, sizeof(f1)); Radio_OnTunnelFrameSpi(scratch, sizeof(f1));
        put_frame(scratch, done, sizeof(done)); Radio_OnTunnelFrameSpi(scratch, sizeof(done));
        assert(Radio_ListCount() == 2);
        char name[64];
        Radio_CopyEntry(0, name, sizeof(name)); assert(strcmp(name, "KEXP Jazz") == 0);
        Radio_MoveSelection(+1);
        Radio_CopyEntry(1, name, sizeof(name)); assert(strcmp(name, "SomaFM") == 0);
        Radio_ActivateSelection();
        Radio_Tick();
        expect_tx("PlayFavorite 1");
        Radio_CopyCurrent(name, sizeof(name)); assert(strcmp(name, "SomaFM") == 0);
    }

    {
        /* Search command is read from UzeSpy bank-0 editor storage. */
        const char q[] = "synthwave";
        memcpy(&spiram[0][0x4400], q, sizeof(q)-1);
        Radio_SearchFromSpi(0, 0x4400, (u8)(sizeof(q)-1));
        Radio_Tick();
        expect_tx("Search synthwave");

        for(uint8_t i = 0; i < US_RADIO_SEARCH_MAX_RESULTS; ++i){
            uint8_t row[] = { 'R', i, 'S','t','a','t','i','o','n','0','0' };
            row[9] = (uint8_t)('0' + (i / 10u));
            row[10] = (uint8_t)('0' + (i % 10u));
            put_frame(scratch, row, sizeof(row));
            Radio_OnTunnelFrameSpi(scratch, sizeof(row));
        }
        const uint8_t rend[] = { 'L', US_RADIO_SEARCH_MAX_RESULTS };
        put_frame(scratch, rend, sizeof(rend)); Radio_OnTunnelFrameSpi(scratch, sizeof(rend));
        assert(Radio_ListCount() == US_RADIO_SEARCH_MAX_RESULTS);
        Radio_MoveSelection(-1);
        assert(Radio_Selected() == 31u);
        char name[64];
        Radio_CopyEntry(31u, name, sizeof(name));
        assert(strcmp(name, "Station31") == 0);
        assert(Radio_AddSelectionToFavorites());
        Radio_Tick();
        expect_tx("FavoriteAdd 31");
        Radio_ActivateSelection();
        Radio_Tick();
        expect_tx("PlayIndex 31");
    }

    {
        /* Independently encode/decode all four depths with CURRENT server code.
         * Exercise predictor saturation, 3-bit byte boundaries and jitter wrap. */
        uint8_t pcm[240],packet[80],reference[240];
        for(unsigned bits=1;bits<=4;bits++){
            for(unsigned k=0;k<250;k++){
                Radio_Stop(); Radio_Tick(); expect_tx("Stop");
                Radio_ActivateSelection(); Radio_Tick(); expect_tx("PlayIndex 31");
                size_t n=uzenet_radio_adpcm_max_samples(bits);
                for(unsigned i=0;i<n;i++) pcm[i]=(uint8_t)((i*31+k*97)^(i>>2));
                uzenet_radio_adpcm_state_t state={(uint8_t)k,(uint8_t)(2+k%126)};
                size_t len=uzenet_radio_adpcm_encode_packet(&state,bits,pcm,n,packet,sizeof(packet));
                assert(len && uzenet_radio_adpcm_decode_packet(packet,len,reference,sizeof(reference),NULL,NULL)==n);
                put_frame(scratch,packet,len); Radio_OnTunnelFrameSpi(scratch,len);
                assert(Radio_BufferedSamples()==n);
                assert(!memcmp(spiram[US_RADIO_BANK],reference,n));
            }
        }
        Radio_Stop(); Radio_Tick(); expect_tx("Stop");
        Radio_ActivateSelection(); Radio_Tick(); expect_tx("PlayIndex 31");
        /* Enough decoded PCM to cross the prebuffer threshold and both banks. */
        uint8_t reference_ring[1200];
        uzenet_radio_adpcm_state_t state={128,4};
        size_t len=uzenet_radio_adpcm_encode_packet(&state,2,pcm,240,packet,sizeof(packet));
        for(unsigned k=0;k<4;k++){
            assert(uzenet_radio_adpcm_decode_packet(packet,len,reference_ring+k*240,240,NULL,NULL)==240);
            put_frame(scratch,packet,len); Radio_OnTunnelFrameSpi(scratch,len);
        }
        assert(Radio_BufferedSamples()==960);
        mix_bank=1; Radio_ServiceAudio();
        assert(!memcmp((const void *)(mix_buf+262),reference_ring,262));
        mix_bank=0; Radio_ServiceAudio();
        assert(!memcmp((const void *)mix_buf,reference_ring+262,262));
        assert(Radio_BufferedSamples()==436);
        for(unsigned i=0;i<60;i++) Radio_Tick();
        assert(last_tx_len==12 && last_tx[0]=='B');
        assert((last_tx[1]|last_tx[2]<<8)==436);
        assert((last_tx[4]|last_tx[5]<<8)==32768);
        last_tx_len=0;
        packet[2]=0; /* malformed depth must never decode */
        put_frame(scratch,packet,len); Radio_OnTunnelFrameSpi(scratch,len);
        assert(Radio_Drops()==1);
    }

    {
        Radio_TogglePause(); Radio_Tick(); expect_tx("Pause");
        assert(Radio_IsPaused());
        Radio_TogglePause(); Radio_Tick(); expect_tx("Resume");
        assert(!Radio_IsPaused());

        /* Updater suspension bypasses bank-1 pending storage and waits for the
         * direct Stop transaction to drain before SD work begins. */
        assert(Radio_SuspendForUpdater()); expect_tx("Stop");
        assert(!Radio_IsPlaying());

        Radio_ActivateSelection(); Radio_Tick(); expect_tx("PlayIndex 31");
        Radio_Stop(); Radio_Tick(); expect_tx("Stop");
        assert(!Radio_IsPlaying());
    }

    {
        /* Delete is valid only in Favorites and the server's following E frame
         * clamps selection after the shorter refreshed list arrives. */
        Radio_RequestFavorites(); Radio_Tick(); expect_tx("Favorites");
        const uint8_t f0[] = { 'F', 0, 'K','E','X','P' };
        const uint8_t f1[] = { 'F', 1, 'S','o','m','a','F','M' };
        const uint8_t done2[] = { 'E', 2 };
        put_frame(scratch, f0, sizeof(f0)); Radio_OnTunnelFrameSpi(scratch, sizeof(f0));
        put_frame(scratch, f1, sizeof(f1)); Radio_OnTunnelFrameSpi(scratch, sizeof(f1));
        put_frame(scratch, done2, sizeof(done2)); Radio_OnTunnelFrameSpi(scratch, sizeof(done2));
        Radio_MoveSelection(+1);
        assert(Radio_DeleteSelectedFavorite());
        Radio_Tick();
        expect_tx("FavoriteDelete 1");
        const uint8_t done1[] = { 'E', 1 };
        put_frame(scratch, done1, sizeof(done1)); Radio_OnTunnelFrameSpi(scratch, sizeof(done1));
        assert(Radio_ListCount() == 1);
        assert(Radio_Selected() == 0);
    }

    {
        /* A queued command must reject a second state-changing command. */
        Radio_ActivateSelection();
        assert(Radio_IsPlaying());
        Radio_TogglePause();
        assert(!Radio_IsPaused());
        Radio_Tick();
        expect_tx("PlayFavorite 0");

        /* Stop replaces that unsent pause/play command and always wins. */
        Radio_ActivateSelection();
        assert(Radio_IsPlaying());
        Radio_Stop();
        assert(!Radio_IsPlaying());
        Radio_Tick();
        expect_tx("Stop");
    }

    /* Keep a live stream across multiple 32 KiB write/read wraps. */
    Radio_ActivateSelection(); Radio_Tick(); expect_tx("PlayFavorite 0");
    Radio_ServiceAudio();
    uint8_t expected_stream[84000], pcm_wrap[240], packet_wrap[80];
    size_t produced=0,consumed=0;
    uzenet_radio_adpcm_state_t wrap_state={128,4};
    for(unsigned k=0;k<350u;k++){
        for(unsigned j=0;j<240u;j++) pcm_wrap[j]=(uint8_t)(k*17u+j*3u);
        size_t n=uzenet_radio_adpcm_encode_packet(&wrap_state,2,pcm_wrap,240,packet_wrap,sizeof(packet_wrap));
        assert(uzenet_radio_adpcm_decode_packet(packet_wrap,n,expected_stream+produced,240,NULL,NULL)==240);
        produced+=240;
        put_frame(scratch,packet_wrap,n);Radio_OnTunnelFrameSpi(scratch,n);
        while(Radio_BufferedSamples()>=786u){
            mix_bank^=1u;Radio_ServiceAudio();
            assert(!memcmp((const void*)(mix_buf+mix_bank*262u),expected_stream+consumed,262));
            consumed+=262;
        }
    }
    assert(consumed>65536u && produced-consumed==Radio_BufferedSamples());

    net_ready = 0;
    Radio_Tick();
    assert(!Radio_IsPlaying());

    puts("PASS: embedded Radio tunnel/list/PCM regression");
    return 0;
}
