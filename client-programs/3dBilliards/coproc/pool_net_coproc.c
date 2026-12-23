/*
 * pool_net_coproc.c - Bridges pool_net.c + un_minimal_avr.S onto the active
 *                     1.79 Mbaud PA7 0x7E/0xA5 muxed UART link.
 */
#include "../pool_net.h"
#include "pool_coproc_link.h"
#include "pool_ccc_audio.h"

extern volatile uint16_t g_vblank_counter;

uint16_t PoolNet_Now(void) {
    return (uint16_t)(g_vblank_counter * 17u);
}

uint8_t um_write(uint8_t byte) {
    return pool_coproc_net_tx(byte);
}

int16_t PoolNet_Read(void) {
    return pool_coproc_net_rx();
}

uint8_t PoolNet_Free(void) {
    return pool_coproc_net_rx_free();
}

uint8_t PoolNet_IoError(void) {
    return 0u;
}

void PoolNet_UartConfig(uint16_t ubrr, uint8_t enabled) {
    /* UART is already owned at 1.79 Mbaud by pool_coproc_link! Never drop it. */
    (void)ubrr;
    (void)enabled;
}

void PoolNet_Reset(void) {
    /* Never toggle ESP reset PD3 when coprocessor link is active! */
    pool_coproc_net_pa7(0u);
}

/* Audio hooks invoked directly by uze_billiards.c physics engine */
void PoolAudio_Init(void) { pool_ccc_audio_init(); }
void PoolAudio_QueueBallHit(uint8_t vol) {
    pool_ccc_audio_play((vol >= 110u) ? CCC_SFX_CLACK_HARD : CCC_SFX_CLACK_SOFT,
                        (vol < 48u) ? 48u : vol);
}
void PoolAudio_QueueRail(uint8_t vol) {
    pool_ccc_audio_play(CCC_SFX_RAIL_THUMP, (vol < 48u) ? 48u : vol);
}
void PoolAudio_QueuePocket(void) {
    pool_ccc_audio_play(CCC_SFX_POCKET, 190u);
}
void PoolAudio_QueueCue(uint8_t vol) {
    pool_ccc_audio_play(CCC_SFX_CUE_STRIKE, (vol < 64u) ? 64u : vol);
}
void PoolAudio_QueueFoul(void) {
    pool_ccc_audio_play(CCC_SFX_FOUL, 180u);
}
void PoolAudio_QueueWin(void) {
    pool_ccc_audio_play(CCC_SFX_WIN, 200u);
}
void PoolAudio_Flush(void) {
    pool_ccc_audio_pump();
}
