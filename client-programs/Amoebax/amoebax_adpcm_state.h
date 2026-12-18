/* Mixer ABI imported from MegaBomber; checked against assembly offsets. */
typedef struct{
    u8 music_fifo[4];
    u8 music_fifo_valid;
    u8 music_pair_terminal; /* semantic: next quad terminal */
    u8 music_current_end;
    u8 music_active;
    u8 music_loop;
    u8 music_volume;
    u8 music_accumulator;
    u8 music_adpcm_state;
    u8 music_refill_pos[3];
    u16 music_refill_pairs; /* semantic: remaining quads */
    u8 music_stream_start[3];
    u16 music_total_pairs; /* semantic: quads */
    u8 music_boundary_pending;
    u8 music_half_valid;
    u8 music_transition_pending;
    u8 sfx_fifo[2];
    u8 sfx_fifo_valid;
    u8 sfx_pair_terminal;
    u8 sfx_current_end;
    u8 sfx_active;
    u8 sfx_pending;
    u8 sfx_volume;
    u8 sfx_pending_volume;
    u8 sfx_accumulator;
    u8 sfx_adpcm_state;
    u8 sfx_refill_pos[3];
    u16 sfx_refill_pairs;
    u8 spi_enabled;
    u8 spi_transaction_open;
    u8 spi_fetch_valid;
} MbMix;
volatile MbMix mb_mix;
#define MBMIX_CHECK(field,OFF) typedef char MbMixLayout_##field[(__builtin_offsetof(MbMix,field)==(OFF))?1:-1]
MBMIX_CHECK(music_fifo,MBMIX_MUSIC_FIFO);
MBMIX_CHECK(music_fifo_valid,MBMIX_MUSIC_FIFO_VALID);
MBMIX_CHECK(music_pair_terminal,MBMIX_MUSIC_PAIR_TERMINAL);
MBMIX_CHECK(music_current_end,MBMIX_MUSIC_CURRENT_END);
MBMIX_CHECK(music_active,MBMIX_MUSIC_ACTIVE);
MBMIX_CHECK(music_loop,MBMIX_MUSIC_LOOP);
MBMIX_CHECK(music_volume,MBMIX_MUSIC_VOLUME);
MBMIX_CHECK(music_accumulator,MBMIX_MUSIC_ACCUMULATOR);
MBMIX_CHECK(music_adpcm_state,MBMIX_MUSIC_ADPCM_STATE);
MBMIX_CHECK(music_refill_pos,MBMIX_MUSIC_REFILL_POS);
MBMIX_CHECK(music_refill_pairs,MBMIX_MUSIC_REFILL_PAIRS);
MBMIX_CHECK(music_stream_start,MBMIX_MUSIC_STREAM_START);
MBMIX_CHECK(music_total_pairs,MBMIX_MUSIC_TOTAL_PAIRS);
MBMIX_CHECK(music_boundary_pending,MBMIX_MUSIC_BOUNDARY_PENDING);
MBMIX_CHECK(music_half_valid,MBMIX_MUSIC_HALF_VALID);
MBMIX_CHECK(music_transition_pending,MBMIX_MUSIC_TRANSITION_PENDING);
MBMIX_CHECK(sfx_fifo,MBMIX_SFX_FIFO);
MBMIX_CHECK(sfx_fifo_valid,MBMIX_SFX_FIFO_VALID);
MBMIX_CHECK(sfx_pair_terminal,MBMIX_SFX_PAIR_TERMINAL);
MBMIX_CHECK(sfx_current_end,MBMIX_SFX_CURRENT_END);
MBMIX_CHECK(sfx_active,MBMIX_SFX_ACTIVE);
MBMIX_CHECK(sfx_pending,MBMIX_SFX_PENDING);
MBMIX_CHECK(sfx_volume,MBMIX_SFX_VOLUME);
MBMIX_CHECK(sfx_pending_volume,MBMIX_SFX_PENDING_VOLUME);
MBMIX_CHECK(sfx_accumulator,MBMIX_SFX_ACCUMULATOR);
MBMIX_CHECK(sfx_adpcm_state,MBMIX_SFX_ADPCM_STATE);
MBMIX_CHECK(sfx_refill_pos,MBMIX_SFX_REFILL_POS);
MBMIX_CHECK(sfx_refill_pairs,MBMIX_SFX_REFILL_PAIRS);
MBMIX_CHECK(spi_enabled,MBMIX_SPI_ENABLED);
MBMIX_CHECK(spi_transaction_open,MBMIX_SPI_TRANSACTION_OPEN);
MBMIX_CHECK(spi_fetch_valid,MBMIX_SPI_FETCH_VALID);
typedef char MbMixLayout_size[(sizeof(MbMix)==MBMIX_SIZE)?1:-1];
#define spiram_adpcm_music_fifo mb_mix.music_fifo
#define spiram_adpcm_music_fifo_valid mb_mix.music_fifo_valid
#define spiram_adpcm_music_pair_terminal mb_mix.music_pair_terminal
#define spiram_adpcm_music_current_end mb_mix.music_current_end
#define spiram_adpcm_music_active mb_mix.music_active
#define spiram_adpcm_music_loop mb_mix.music_loop
#define spiram_adpcm_music_volume mb_mix.music_volume
#define spiram_adpcm_music_accumulator mb_mix.music_accumulator
#define spiram_adpcm_music_adpcm_state mb_mix.music_adpcm_state
#define spiram_adpcm_music_refill_pos mb_mix.music_refill_pos
#define spiram_adpcm_music_refill_pairs mb_mix.music_refill_pairs
#define spiram_adpcm_music_stream_start mb_mix.music_stream_start
#define spiram_adpcm_music_total_pairs mb_mix.music_total_pairs
#define spiram_adpcm_music_boundary_pending mb_mix.music_boundary_pending
#define spiram_adpcm_music_half_valid mb_mix.music_half_valid
#define spiram_adpcm_music_transition_pending mb_mix.music_transition_pending
#define spiram_adpcm_sfx_fifo mb_mix.sfx_fifo
#define spiram_adpcm_sfx_fifo_valid mb_mix.sfx_fifo_valid
#define spiram_adpcm_sfx_pair_terminal mb_mix.sfx_pair_terminal
#define spiram_adpcm_sfx_current_end mb_mix.sfx_current_end
#define spiram_adpcm_sfx_active mb_mix.sfx_active
#define spiram_adpcm_sfx_pending mb_mix.sfx_pending
#define spiram_adpcm_sfx_volume mb_mix.sfx_volume
#define spiram_adpcm_sfx_pending_volume mb_mix.sfx_pending_volume
#define spiram_adpcm_sfx_accumulator mb_mix.sfx_accumulator
#define spiram_adpcm_sfx_adpcm_state mb_mix.sfx_adpcm_state
#define spiram_adpcm_sfx_refill_pos mb_mix.sfx_refill_pos
#define spiram_adpcm_sfx_refill_pairs mb_mix.sfx_refill_pairs
#define spiram_adpcm_spi_enabled mb_mix.spi_enabled
#define spiram_adpcm_spi_transaction_open mb_mix.spi_transaction_open
#define spiram_adpcm_spi_fetch_valid mb_mix.spi_fetch_valid
