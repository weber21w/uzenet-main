/*
 * UzeNetRadio: Internet Radio Client for Uzebox
 * Lee Weber (D3thAdd3r)
 *
 * Pass: UzeSpy-style popup editor, VSync keyboard, 16-entry lists, and custom Super Mouse UI.
 *
 * Native47: CRC-checked adaptive ADPCM at three samples per scanline.
 * Packets decode into a 128 KiB SPI-RAM reserve. Three 264-byte SRAM banks
 * feed the renderer and blanking audio slots at 47,202.79 samples/second.
 */

#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <uzebox.h>
#include <spiram.h>
#include <bootlib.h>
#include <keyboard.h>

#include "radio_client_protocol.h"
#include "radio_input_decode.h"
#include "radio_wallclock.h"
static ur_wallclock_t wall_clock={255u,0u,0u,0u,0u,29u,0};
#include "radio_uart.h"
#include "radio_boot_task.h"
#include "radio_text_edit.h"
#include "radio_config.h"
#include "radio_recovery.h"
#define UR_RADIO_DYNAMIC_LAYOUT
#include "radio_jitter_layout.h"
uint32_t ur_radio_ram_bytes = UR_RADIO_BASE_RAM_BYTES;
#include "radio_spi_init.h"
#include "uzenet_boot_handoff.h"
#include "uzenet_boot_client.h"
#include "uzenet_rom_identity.h"

/* Compile the decoder beside its SPI sample sink so AVR-GCC can eliminate
 * the indirect per-sample callback. Host tests compile this module normally. */
#define UR_INLINE_DECODER
#include "radio_client_protocol.c"

#define RADIO_BANK_SAMPLES       MIX_BANK_SIZE
#define RADIO_PREBUFFER_SAMPLES  UR_RADIO_PREBUFFER_SAMPLES
#define RADIO_STRETCH_BELOW       16032UL
#define RADIO_DECIMATE_ABOVE      (UR_RADIO_JITTER_BYTES - UR_RADIO_JITTER_BYTES / 8UL)
#define RADIO_FEEDBACK_FRAMES      4u
#define RADIO_INFO_REPORTS       150u
#define RADIO_BUFFER_REPORT_LEN   16u
#define RADIO_SEARCH_ENTRY       64u
#define RADIO_SEARCH_MAX         16u
#define RADIO_FAVORITE_ENTRY     32u
#define RADIO_FAVORITE_MAX       16u
#define RADIO_HISTORY_ENTRY      32u
#define RADIO_HISTORY_MAX         8u
#define RADIO_STATUS_CHARS       54u
#define RADIO_STATION_CHARS      72u
#define RADIO_META_CHARS         72u
#define RADIO_SCROLL_WIDTH       30u
#define RADIO_SCROLL_GAP          4u
#define RADIO_SCROLL_HOLD         8u
#define RADIO_UI_FRAMES          12u
#define RADIO_AT_TIMEOUT_FRAMES  120u
#define RADIO_STALL_NONE             0u
#define RADIO_STALL_PING             1u
#define RADIO_STALL_RESTART          2u
#define RADIO_MAX_AUTO_FAILURES     3u
#define RADIO_GAIN_MAX              8u
#define RADIO_HANDOFF_BYTES         UZ_BOOT_HANDOFF_SIZE
#define RADIO_RENAME_MAX            62u
#define RADIO_POLICY_BALANCED        0u
#define RADIO_POLICY_RELIABLE        1u
#define RADIO_POLICY_QUALITY         2u
#define RADIO_POLICY_FIXED_1         3u
#define RADIO_POLICY_FIXED_4         6u
#define RADIO_TONE_FLAT               0u
#define RADIO_TONE_WARM               1u
#define RADIO_TONE_BRIGHT             2u
#define RADIO_UPDATE_UNKNOWN      0xffu
#define RADIO_LOGIN_FRAMES       900u
#define RADIO_TUNNEL_TAG         0xF1u
#define RADIO_CURATED_GENRES       7u
#include "radio_layout.h"

#define RADIO_BUTTON_COUNT          6u
#define RADIO_BUTTON_LABEL_BYTES    64u
#define RADIO_BUTTON_LABEL_CHARS    63u
#define RADIO_BUTTON_X              1u
#define RADIO_BUTTON_CELL_W        15u

#define RADIO_POINTER_MIN_X         1u
#define RADIO_POINTER_MAX_X        30u
#define RADIO_POINTER_MIN_Y         1u
#define RADIO_POINTER_MAX_Y        RADIO_STATUS_ROW
#define RADIO_MOUSE_CELL_STEP       4
#define RADIO_VK_COLS              13u
#define RADIO_VK_ROWS               4u
#define RADIO_EDITOR_X              0u
#define RADIO_EDITOR_Y               2u
#define RADIO_EDITOR_W              32u
#define RADIO_EDITOR_H               12u
#define RADIO_VK_X                  2u
#define RADIO_VK_Y                  6u
#define RADIO_VK_CELL_W              2u
#define RADIO_EDITOR_TEXT_X         2u
#define RADIO_EDITOR_TEXT_Y          4u
#define RADIO_EDITOR_CURSOR_Y       5u
#define RADIO_EDITOR_COMMAND_Y      11u
#define RADIO_EDITOR_TEXT_W         28u
#define RADIO_EDITOR_SAVE_BYTES    (RADIO_EDITOR_W * RADIO_EDITOR_H)
#define RADIO_EDITOR_CAPACITY      (RADIO_RENAME_MAX + 1u)
#define RADIO_MOUSE_LEFT_MASK      0x0200u
#define RADIO_MOUSE_RIGHT_MASK     0x0100u


#if RADIO_EDITOR_SAVE_BYTES > UR_RADIO_HANDOFF_BYTES
#error Radio editor overlay exceeds the transient SPI-RAM save page.
#endif
#if (RADIO_BUTTON_COUNT * RADIO_BUTTON_LABEL_BYTES) > UR_RADIO_BUTTON_BYTES
#error Radio button labels exceed the reserved SPI-RAM display slab.
#endif

#if MIX_BANK_SIZE != RADIO_BANK_SAMPLES
#error UzeNet Radio PCM bank configuration mismatch.
#endif



extern volatile uint8_t mix_buf[];
extern volatile uint8_t mix_bank;
extern volatile uint16_t mix_pos;

#if RADIO_FRAME_GUARD
/* Foreground publishes readiness; the first visible-line ISR chooses the
 * field's height once. Never restore a taller window midway through a field. */
volatile uint8_t radio_frame_ready;
uint8_t radio_frame_height=128u;
extern volatile uint8_t render_lines_count;
#define radio_frame_complete() (radio_frame_ready=1u)
#else
#define radio_frame_complete() ((void)0)
#endif

#include "data/radio_mode3_tiles.h"
static uint8_t browser_visible, preset_focus, ui_ink, modal_visible;
static uint8_t preset_lengths[6];
static uint8_t transport_pressed=0xffu, transport_pressed_frame;


typedef struct {
    ur_room_parser_t room_parser;
    /* station_text doubles as the modal rename/search edit buffer. Status and
     * metadata live in the SPI-RAM display slab below. */
    char station_text[RADIO_STATION_CHARS + 1u];
} radio_runtime_workspace_t;

/* Keep only parsers plus the one actively editable text field in static SRAM.
 * Bootlib borrows the stopped UART ring so PCM remains live during SD reads. */
static radio_runtime_workspace_t radio_workspace;

#define room_parser   (radio_workspace.room_parser)
#define station_text  (radio_workspace.station_text)

static uint32_t spectrum_played;
static uint16_t spectrum_head, spectrum_tail;
static uint8_t spectrum_levels[16];
static uint8_t spectrum_dirty=1u,spectrum_active;
static uint8_t radio_button_dirty=63u;
static uint8_t ui_page=255u,transport_paint=254u,notice_paint=255u;
static uint16_t buffer_paint=0xffffu;
static uint8_t tooltip_paint=254u;
static uint8_t spectrum_limit = 60u;
static uint8_t spectrum_requested;
static uint32_t jitter_head;
static uint32_t jitter_tail;
static uint32_t jitter_count;
static uint16_t packet_drops;
static uint16_t underruns;
/* Foreground-only notices: leave the ISR's sticky fault history intact. */
static uint8_t audio_notice, rx_overflow_shown;
static uint16_t audio_notice_frame;
static uint16_t stretches;
static uint16_t decimates;
static uint8_t playback_started;
static uint8_t station_connecting;
static uint8_t paused;
static uint8_t last_safe_bank;
static uint8_t audio_ring_epoch;
static uint8_t audio_bank_frame;
static uint16_t audio_missed_banks, audio_overlapped_refills;
static uint8_t streaming_requested;
static uint8_t list_count;
static uint8_t list_selected;
static uint8_t favorite_move_target = 0xffu;
static uint8_t list_mode;
static uint8_t current_bits = 1u;
static uint8_t playback_notice;
static uint8_t current_rate_high;
static uint8_t received_bits;
static uint8_t preference_sample_rate = 1u;
static uint8_t last_feedback_frame;
static uint8_t info_report_count;
static uint16_t buttons_old;
static uint16_t client_frame_clock;
static uint16_t last_audio_tick;
static uint16_t local_reconnects;
static uint16_t server_reconnects;
static int16_t server_rate_ppm;
static uint16_t server_audio_age_ms = 0xffffu;
static uint8_t server_endpoint_index;
static uint8_t server_endpoint_count;
static uint8_t stall_stage;
static uint8_t server_pong_received;
static uint16_t recovery_tick;
static uint8_t auto_failures;
static uint8_t stream_failure;
static uint8_t stop_requested;
static uint8_t startup_resume_pending;
static uint8_t primary_network_error, primary_source_error;
static uint8_t pending_action;
static uint8_t diagnostics_visible;
static uint8_t audio_gain;
static uint8_t audio_gain_target;
static uint8_t preference_policy = RADIO_POLICY_BALANCED;
static uint8_t preference_volume = 100u;
static uint8_t preference_tone = RADIO_TONE_FLAT;
static uint8_t preference_normalize = 1u;
static uint8_t preference_auto_resume = 1u;
static uint8_t curated_genre_index;
static uint8_t capabilities_received;
static uint8_t protocol_incompatible;
static uint8_t server_protocol_version;
static uint16_t server_features;
static uint8_t radio_fast_baud;
static uint8_t radio_boot_attempted;
static uint8_t bootstrap_owns_uart=1u;
#if defined(RADIO_STREAM_DIAGNOSTICS) && RADIO_STREAM_DIAGNOSTICS
static uint8_t radio_gpio_low_seen;
#endif
static uint8_t rom_update_status = RADIO_UPDATE_UNKNOWN;
static uint8_t radio_button_count;
static uint8_t radio_button_active = 0xffu;

/* Input is polled exactly once per video frame.  The normal 16-bit controller
 * word is read first, then the P1 SNES mouse extension is clocked before the
 * P2 keyboard transaction relatches the shared controller bus. */
static uint16_t input_buttons;
static uint16_t input_button_hits;
static uint8_t input_poll_frame = 0xffu;
static uint8_t input_key;
static volatile uint8_t mouse_present;
static uint8_t mouse_left;
static uint8_t mouse_right;
static uint8_t mouse_left_hit;
static uint8_t mouse_right_hit;
static int16_t mouse_cell_accum_x;
static int16_t mouse_cell_accum_y;
static uint8_t pointer_x = 4u;
static uint8_t pointer_y = RADIO_BUTTON_ROW;

static uint8_t pointer_drawn;
static uint8_t pointer_enabled=1u;
static uint8_t keyboard_pointer_mode=1u;


typedef struct {
    uint8_t offset;
    uint8_t hold;
    uint8_t divider;
} scroll_state_t;

static scroll_state_t preset_scroll, browser_scroll;
static scroll_state_t station_scroll;
static scroll_state_t metadata_scroll;
static scroll_state_t status_scroll;
static uint8_t status_length, status_has_bit_depth;
static uint16_t status_hash;
static uint8_t metadata_length;
static uint16_t metadata_hash;

static const char cfg_stream[] PROGMEM = UZENET_RADIO_DEFAULT_STREAM;
static const char cfg_search[] PROGMEM = UZENET_RADIO_DEFAULT_SEARCH;

/* Machine-readable release identity embedded in the UZE program payload.
 * The shared contract guarantees exact bytes and explicit little-endian build. */
UZENET_ROM_IDENTITY_DEFINE(radio_release_metadata, UZENET_RADIO_ROM_ID, UZENET_RADIO_BUILD);

static const char station_unknown[] PROGMEM = "(station unknown)";
static const char metadata_unknown[] PROGMEM = "(no track information)";

static const char genre_all[] PROGMEM = "ALL";
static const char genre_c64[] PROGMEM = "C64";
static const char genre_zx[] PROGMEM = "ZX SPECTRUM";
static const char genre_demo[] PROGMEM = "DEMOSCENE";
static const char genre_tracker[] PROGMEM = "TRACKER";
static const char genre_game[] PROGMEM = "GAME MUSIC";
static const char genre_remix[] PROGMEM = "C64 REMIX";

static const char *curated_genre_P(uint8_t index)
{
    switch(index){
    case 1u: return genre_c64;
    case 2u: return genre_zx;
    case 3u: return genre_demo;
    case 4u: return genre_tracker;
    case 5u: return genre_game;
    case 6u: return genre_remix;
    default: return genre_all;
    }
}

typedef enum {
    RADIO_NET_OK = 0u,
    RADIO_NET_ESP,
    RADIO_NET_WIFI,
    RADIO_NET_ROOM,
    RADIO_NET_LOGIN,
    RADIO_NET_PROTOCOL,
    RADIO_NET_BAUD,
    RADIO_NET_SETUP /* Wi-Fi works, but the ESP has no saved UzeNet link */
} radio_network_result_t;

typedef enum {
    RADIO_BOOT_ERROR_NONE = 0u,
    RADIO_BOOT_ERROR_SD,
    RADIO_BOOT_ERROR_NOT_FOUND,
    RADIO_BOOT_ERROR_READ,
    RADIO_BOOT_ERROR_BAD_UZE
} radio_boot_error_t;

typedef enum {
    RADIO_BOOT_TARGET_UNTOOL = 0u,
    RADIO_BOOT_TARGET_UZESPY
} radio_boot_target_t;

typedef enum {
    RADIO_LIST_FAVORITES = 0u,
    RADIO_LIST_RECENT,
    RADIO_LIST_TRACKS,
    RADIO_LIST_CURATED,
    RADIO_LIST_SEARCH,
    RADIO_LIST_COUNT
} radio_list_mode_t;

typedef enum {
    RADIO_ACTION_NONE = 0u,
    RADIO_ACTION_FAVORITES,
    RADIO_ACTION_RESUME_LAST,
    RADIO_ACTION_RECONNECT_NETWORK,
    RADIO_ACTION_PLAY_SELECTED
} radio_pending_action_t;

static uint8_t network_ui, network_background;
static uint8_t queued_preset=0xffu;
static uint8_t search_editing;
#define RADIO_EDITOR_STATION_BASE (UR_RADIO_HANDOFF_BASE + RADIO_EDITOR_SAVE_BYTES)
#if RADIO_EDITOR_SAVE_BYTES + RADIO_STATION_CHARS + 1u > UR_RADIO_HANDOFF_BYTES
#error Editor station backup exceeds the transient SPI-RAM page
#endif
static uint8_t network_screen(void){return network_ui && !network_background;}
static uint8_t player_page(void){return !network_screen() && !browser_visible && !diagnostics_visible;}
static uint8_t footer_row(void){return RADIO_FOOTER_FIRST_ROW-2u*player_page();}
static uint8_t status_row(void){return RADIO_STATUS_ROW-2u*player_page();}

#include "radio_throughput_probe.h"

static void play_radio_button(uint8_t slot);
static void network_begin(uint8_t reconnecting);
static void network_request_utility(uint8_t target);
static void service_audio_bank(void);
static void radio_encoded_reset(void);
static uint32_t radio_encoded_capacity(void);
static void radio_input_poll(void);
static void refresh_waiting_ui(void);
static void draw_clock(void);

static uint8_t display_ascii(uint8_t c)
{
    return (uint8_t)((c >= 32u && c < 127u) ? c : ' ');
}

static uint16_t display_hash_byte(uint16_t hash, uint8_t c)
{
    /* djb2-style 16-bit hash: enough to avoid restarting the metadata scroll
     * on periodic identical Info refreshes without keeping a 73-byte SRAM copy. */
    return (uint16_t)(((uint16_t)(hash << 5) + hash) ^ c);
}

static void spi_text_write_ram(uint32_t base, uint8_t capacity,
                               const uint8_t *src, uint8_t len,
                               uint8_t *length_out, uint16_t *hash_out)
{
    if(!capacity) return;
    uint8_t n = len;
    if(n >= capacity) n = (uint8_t)(capacity - 1u);
    uint16_t hash = 5381u;
    SpiRamSeqWriteStart(ur_radio_spi_bank(base), ur_radio_spi_offset(base));
    for(uint8_t i = 0u; i < n; ++i){
        const uint8_t c = display_ascii(src[i]);
        SpiRamSeqWriteU8(c);
        hash = display_hash_byte(hash, c);
    }
    SpiRamSeqWriteU8(0u);
    SpiRamSeqWriteEnd();
    if(length_out) *length_out = n;
    if(hash_out) *hash_out = hash;
}

static void spi_text_write_P(uint32_t base, uint8_t capacity,
                             const char *src_P, uint8_t *length_out,
                             uint16_t *hash_out)
{
    if(!capacity) return;
    uint8_t n = 0u;
    uint16_t hash = 5381u;
    SpiRamSeqWriteStart(ur_radio_spi_bank(base), ur_radio_spi_offset(base));
    while(n < (uint8_t)(capacity - 1u)){
        const uint8_t raw = pgm_read_byte(src_P + n);
        if(!raw) break;
        const uint8_t c = display_ascii(raw);
        SpiRamSeqWriteU8(c);
        hash = display_hash_byte(hash, c);
        ++n;
    }
    SpiRamSeqWriteU8(0u);
    SpiRamSeqWriteEnd();
    if(length_out) *length_out = n;
    if(hash_out) *hash_out = hash;
}

static void reset_scroll(scroll_state_t *state);

static void status_written(uint8_t length, uint16_t hash)
{
    /* Repeated reports must not keep restarting a long error message. */
    if(length != status_length || hash != status_hash)
        reset_scroll(&status_scroll);
    status_length = length;
    status_hash = hash;
}

#if defined(RADIO_FIRMWARE_DEBUG) && RADIO_FIRMWARE_DEBUG
#include "radio_firmware_debug.h"
static radio_fw_debug_t firmware_debug;
static void firmware_debug_store(uint16_t offset,uint8_t value)
{
    uint32_t at=UR_RADIO_HANDOFF_BASE+offset;
    SpiRamWriteU8(ur_radio_spi_bank(at),ur_radio_spi_offset(at),value);
}
void UzenetPlatformDiagnosticByte(uint8_t value)
{
    if(!modal_visible)radio_fw_debug_feed(&firmware_debug,value,firmware_debug_store);
}
#endif

static const char radio_text_shared_41[] PROGMEM="DBG\1";
static const char radio_text_shared_42[] PROGMEM="Info";
static const char radio_text_shared_62[] PROGMEM="SEARCH";
static const char radio_text_shared_121[] PROGMEM="STREAM COMMAND FAILED";
static const char radio_text_shared_141[] PROGMEM="BACK";
static const char radio_text_shared_146[] PROGMEM="STATIONS";
static const char radio_text_shared_149[] PROGMEM="UZENET RADIO";
static const char radio_text_shared_182[] PROGMEM="OFF";
static const char radio_text_shared_191[] PROGMEM="PLAY";
/* Shared flash strings avoid duplicate PSTR objects in repeated actions. */
static const char radio_text_resume[] PROGMEM="Resume";
static const char radio_text_pause[] PROGMEM="Pause";
static const char radio_text_favorites_failed[] PROGMEM="FAVORITES REQUEST FAILED";
static const char radio_text_search[] PROGMEM="Search ";
static const char radio_text_playing[] PROGMEM="PLAYING";

static void set_status_P(const char *p)
{
    status_has_bit_depth = 0u;
    uint8_t length;
    uint16_t hash;
    spi_text_write_P(UR_RADIO_STATUS_BASE, (uint8_t)UR_RADIO_STATUS_BYTES,
                     p, &length, &hash);
    status_written(length, hash);
}

static void set_status_text(const uint8_t *src, uint8_t len)
{
    status_has_bit_depth = 0u;
    for(uint8_t i=0u; i+4u<=len; ++i){
        if(src[i]=='-' && src[i+1u]=='B' && src[i+2u]=='I' && src[i+3u]=='T'){
            status_has_bit_depth = 1u;break;
        }
    }
    uint8_t length;
    uint16_t hash;
    spi_text_write_ram(UR_RADIO_STATUS_BASE, (uint8_t)UR_RADIO_STATUS_BYTES,
                       src, len, &length, &hash);
    status_written(length, hash);
}

static uint8_t payload_text_equals_P(const uint8_t *src, uint8_t len,
                                     const char *expected_P)
{
    uint8_t i = 0u;
    while(i < len){
        const uint8_t expected = pgm_read_byte(expected_P + i);
        if(!expected || display_ascii(src[i]) != expected) return 0u;
        ++i;
    }
    return pgm_read_byte(expected_P + i) == 0u;
}

static void reset_scroll(scroll_state_t *state)
{
    state->offset = 0u;
    state->hold = RADIO_SCROLL_HOLD;
    state->divider = 255u; /* First paint, even for an unscrolled label. */
}

static void set_display_text(char *dst, uint8_t cap, scroll_state_t *scroll,
                             const uint8_t *src, uint8_t len)
{
    if(cap == 0u) return;
    uint8_t n = len;
    uint8_t changed = 0u;
    if(n >= cap) n = (uint8_t)(cap - 1u);
    for(uint8_t i = 0u; i < n; ++i){
        const uint8_t c = src[i];
        const char normalized = (char)display_ascii(c);
        if(dst[i] != normalized) changed = 1u;
        dst[i] = normalized;
    }
    if(dst[n] != 0) changed = 1u;
    dst[n] = 0;
    if(changed) reset_scroll(scroll);
}

static void set_station_text(const uint8_t *src, uint8_t len)
{
    if(search_editing){
        spi_text_write_ram(RADIO_EDITOR_STATION_BASE,sizeof(station_text),src,len,NULL,NULL);
        return;
    }
    set_display_text(station_text, sizeof(station_text), &station_scroll, src, len);
}

static void set_metadata_text(const uint8_t *src, uint8_t len)
{
    uint8_t new_length = 0u;
    uint16_t new_hash = 0u;
    spi_text_write_ram(UR_RADIO_METADATA_BASE, (uint8_t)UR_RADIO_METADATA_BYTES,
                       src, len, &new_length, &new_hash);
    if(new_length != metadata_length || new_hash != metadata_hash)
        reset_scroll(&metadata_scroll);
    metadata_length = new_length;
    metadata_hash = new_hash;
}

static void set_display_text_P(char *dst, uint8_t cap, scroll_state_t *scroll,
                               const char *src)
{
    uint8_t n = 0u;
    uint8_t changed = 0u;
    if(cap == 0u) return;
    while(n < (uint8_t)(cap - 1u)){
        const char c = (char)pgm_read_byte(src + n);
        if(c == 0) break;
        if(dst[n] != c) changed = 1u;
        dst[n++] = c;
    }
    if(dst[n] != 0) changed = 1u;
    dst[n] = 0;
    if(changed) reset_scroll(scroll);
}

static void set_station_text_P(const char *src)
{
    set_display_text_P(station_text, sizeof(station_text), &station_scroll, src);
}

static void set_metadata_text_P(const char *src)
{
    uint8_t new_length = 0u;
    uint16_t new_hash = 0u;
    spi_text_write_P(UR_RADIO_METADATA_BASE, (uint8_t)UR_RADIO_METADATA_BYTES,
                     src, &new_length, &new_hash);
    if(new_length != metadata_length || new_hash != metadata_hash)
        reset_scroll(&metadata_scroll);
    metadata_length = new_length;
    metadata_hash = new_hash;
}

static void uart_put(uint8_t v)
{
    while(!(UCSR0A & _BV(UDRE0))) { }
    UDR0 = v;
}
#if defined(RADIO_STREAM_DIAGNOSTICS) && RADIO_STREAM_DIAGNOSTICS
static void radio_stream_boot_marker(uint8_t phase,uint8_t banks)
{
    uart_put(0xe7u);uart_put('R');uart_put('B');uart_put(phase);uart_put(banks);
    uart_put(radio_spi_mode_before);uart_put(radio_spi_mode_after);
    uart_put(0xa5u^phase^banks^radio_spi_mode_before^radio_spi_mode_after);
}
#endif

static void uart_send_P(const char *p)
{
    for(;;){
        uint8_t c = pgm_read_byte(p++);
        if(!c) return;
        uart_put(c);
    }
}

static void uart_send_ram(const char *p)
{
    while(*p) uart_put((uint8_t)*p++);
}

static void uart_send_progmem_bytes(const char *p, uint8_t n)
{
    while(n--) uart_put(pgm_read_byte(p++));
}

static void pump_uart(void)
{
#if defined(RADIO_THROUGHPUT_BENCH) && RADIO_THROUGHPUT_BENCH && !defined(RADIO_THROUGHPUT_NO_MEASURE)
    radio_probe_rx();
#endif
#if defined(RADIO_STREAM_DIAGNOSTICS) && RADIO_STREAM_DIAGNOSTICS
    /* Passive observation in every UI state, without driving the flow pin. */
    if(!network_ui && !(PINA&_BV(PA7)))radio_gpio_low_seen=1u;
#endif
    if(bootstrap_owns_uart){radio_frame_complete();return;}
    uint16_t budget=RADIO_RX_BYTES;
    while(budget){
        if(room_parser.logged_in && room_parser.frame_state==ROOM_WAIT_PAYLOAD &&
           room_parser.frame_pos+1u<room_parser.frame_len){
            uint8_t count=room_parser.frame_len-room_parser.frame_pos-1u;
            if(count>budget)count=budget;
            uint8_t got=RadioUartReadBlock(room_parser.frame_payload+room_parser.frame_pos,count);
            if(!got)break;
            room_parser.frame_pos+=got;budget-=got;
            service_audio_bank();
        }else{
            int16_t c=RadioUartRead();
            if(c<0)break;
            ur_room_parser_feed(&room_parser,(uint8_t)c);--budget;
            if(!(budget&31u))service_audio_bank();
        }
    }
    radio_frame_complete();
}

/* UzeSpy-style frame wait: keep draining ESP/UART traffic and servicing the
 * two PCM banks until the next VSync instead of letting an entire +IPD burst
 * accumulate in the interrupt ring. */
static void radio_wait_vsync_pump(void)
{
    for(;;){
        pump_uart();
        service_audio_bank();
        if(GetVsyncFlag()){
            ClearVsyncFlag();
            return;
        }
    }
}

static void radio_wait_frames_pump(uint8_t frames)
{
    while(frames--) radio_wait_vsync_pump();
}

void UzenetRadioBootWaitFrame(void)
{
    /* Do not call pump_uart() here: the common boot client must consume its
     * own AT/CIPSEND/RSVP bytes. Video/audio/input callbacks still run. */
    WaitVsync(1u);
    service_audio_bank();
    refresh_waiting_ui();
}

static uint8_t esp_begin_send(uint16_t bytes)
{
    /* Custom firmware retains the provisioned transparent TLS stream outside
     * its opt-in UART v4 gameplay mode. Tunnel bytes go directly to Room. */
    return bytes != 0u && !bootstrap_owns_uart;
}

static uint8_t send_tunnel_short_P(const char *cmd)
{
    uint8_t len = (uint8_t)strlen_P(cmd);
    if(!len || !esp_begin_send((uint16_t)len + 2u)) return 0u;
    uart_put(RADIO_TUNNEL_TAG);
    uart_put(len);
    uart_send_progmem_bytes(cmd, len);
    return 1u;
}

static uint8_t send_tunnel_ram(const char *cmd)
{
    uint8_t len = (uint8_t)strlen(cmd);
    if(!len || len > UR_MAX_TUNNEL_PAYLOAD ||
       !esp_begin_send((uint16_t)len + 2u)) return 0u;
    uart_put(RADIO_TUNNEL_TAG);
    uart_put(len);
    uart_send_ram(cmd);
    return 1u;
}

static uint8_t hex_digit(uint8_t value)
{
    value &= 15u;
    return value < 10u ? (uint8_t)(0x30u + value) : (uint8_t)(0x41u + value - 10u);
}

static uint32_t audio_received_total;
static uint8_t list_dirty = 1u;
static uint8_t list_loading, list_failed;
static uint16_t list_since;

static uint8_t send_hello(void)
{
    static const char prefix[] PROGMEM = "Hello ";
    const uint8_t payload_len = 12u;
    if(UR_PROTOCOL_VERSION > 9u ||
       !esp_begin_send((uint16_t)payload_len + 2u)) return 0u;
    uart_put(RADIO_TUNNEL_TAG);
    uart_put(payload_len);
    audio_received_total = 0u;
    uart_send_progmem_bytes(prefix, 6u);
    uart_put((uint8_t)(0x30u + UR_PROTOCOL_VERSION));
    uart_put((uint8_t)' ');
    uart_put(hex_digit((uint8_t)(UR_FEATURE_ALL >> 12)));
    uart_put(hex_digit((uint8_t)(UR_FEATURE_ALL >> 8)));
    uart_put(hex_digit((uint8_t)(UR_FEATURE_ALL >> 4)));
    uart_put(hex_digit((uint8_t)UR_FEATURE_ALL));
    return 1u;
}

static uint8_t send_rom_update_check(void)
{
    const uint8_t payload_len = 1u + 8u + 4u;
    const uint32_t build = UzenetRomIdentityBuildP(&radio_release_metadata);
    if(!esp_begin_send((uint16_t)payload_len + 2u)) return 0u;
    uart_put((uint8_t)(0xf0u | UR_TUNNEL_UPDATER));
    uart_put(payload_len);
    uart_put(UR_UPDATER_CMD_CHECK);
    uart_send_progmem_bytes(radio_release_metadata.room_rom_id, 8u);
    uart_put((uint8_t)build);
    uart_put((uint8_t)(build >> 8));
    uart_put((uint8_t)(build >> 16));
    uart_put((uint8_t)(build >> 24));
    return 1u;
}

static uint8_t send_startup(void)
{
    if(!send_tunnel_short_P(PSTR("Startup"))) return 0u;
    startup_resume_pending = 1u;
    stream_failure = 0u;
    stall_stage = RADIO_STALL_NONE;
    last_audio_tick = client_frame_clock;
    set_status_P(PSTR("LOADING ACCOUNT SETTINGS"));
    return 1u;
}

static uint8_t send_settings_request(void)
{
    return send_tunnel_short_P(PSTR("Settings"));
}

static uint8_t send_button_request(void)
{
    return send_tunnel_short_P(PSTR("Buttons"));
}


static uint8_t decimal_digits_u8(uint8_t value)
{
    return value >= 100u ? 3u : value >= 10u ? 2u : 1u;
}

static void uart_send_decimal_u8(uint8_t value)
{
    uint8_t hundreds=value>=100u;
    if(hundreds){uart_put((uint8_t)('0'+value/100u));value%=100u;}
    if(hundreds || value>=10u)uart_put((uint8_t)('0'+value/10u));
    uart_put((uint8_t)('0'+value%10u));
}

static uint8_t send_index_command_P(const char *prefix, uint8_t prefix_len,
                                    uint8_t index)
{
    if(index >= RADIO_SEARCH_MAX) return 0u;
    const uint8_t digits = decimal_digits_u8(index);
    const uint8_t payload_len = (uint8_t)(prefix_len + digits);
    if(!esp_begin_send((uint16_t)payload_len + 2u)) return 0u;
    uart_put(RADIO_TUNNEL_TAG);
    uart_put(payload_len);
    uart_send_progmem_bytes(prefix, prefix_len);
    uart_send_decimal_u8(index);
    return 1u;
}

static uint8_t send_two_index_command_P(const char *prefix, uint8_t prefix_len,
                                        uint8_t slot, uint8_t index)
{
    if(slot >= RADIO_BUTTON_COUNT || index >= RADIO_SEARCH_MAX) return 0u;
    const uint8_t slot_number = (uint8_t)(slot + 1u);
    const uint8_t payload_len = (uint8_t)(prefix_len + decimal_digits_u8(slot_number) +
                                          1u + decimal_digits_u8(index));
    if(!esp_begin_send((uint16_t)payload_len + 2u)) return 0u;
    uart_put(RADIO_TUNNEL_TAG);
    uart_put(payload_len);
    uart_send_progmem_bytes(prefix, prefix_len);
    uart_send_decimal_u8(slot_number);
    uart_put(' ');
    uart_send_decimal_u8(index);
    return 1u;
}

static uint8_t send_button_play(uint8_t slot)
{
    if(slot >= RADIO_BUTTON_COUNT ||
       !send_index_command_P(PSTR("ButtonPlay "), 11u, (uint8_t)(slot + 1u)))
        return 0u;
    primary_source_error = 0u;
    streaming_requested = 1u;
    station_connecting = 1u;
    paused = 0u;
    info_report_count = 0u;
    stream_failure = 0u;
    stall_stage = RADIO_STALL_NONE;
    stop_requested = 0u;
    last_audio_tick = client_frame_clock;
    set_metadata_text((const uint8_t *)"", 0u);
    return 1u;
}

static uint8_t send_button_set_current(uint8_t slot)
{
    return slot < RADIO_BUTTON_COUNT &&
           send_index_command_P(PSTR("ButtonSetCurrent "), 17u, (uint8_t)(slot + 1u));
}

static uint8_t send_button_set_selected(uint8_t slot)
{
    if(slot >= RADIO_BUTTON_COUNT || !list_count) return 0u;
    if(list_mode == RADIO_LIST_FAVORITES)
        return send_two_index_command_P(PSTR("ButtonSetFavorite "), 18u, slot, list_selected);
    if(list_mode == RADIO_LIST_RECENT)
        return send_two_index_command_P(PSTR("ButtonSetRecent "), 16u, slot, list_selected);
    if(list_mode == RADIO_LIST_SEARCH || list_mode == RADIO_LIST_CURATED)
        return send_two_index_command_P(PSTR("ButtonSetIndex "), 15u, slot, list_selected);
    return 0u;
}

static void list_begin(uint8_t mode)
{
    list_loading=1u;list_failed=0u;list_dirty=1u;list_since=client_frame_clock;
    list_mode = mode;
    list_count = 0u;
    list_selected = 0u;
    if(!streaming_requested){
        set_station_text((const uint8_t *)"", 0u);
        set_metadata_text((const uint8_t *)"", 0u);
    }
}

static uint8_t send_curated_request(void)
{
    if(curated_genre_index == 0u)
        return send_tunnel_short_P(PSTR("Curated"));
    const char *genre = curated_genre_P(curated_genre_index);
    const uint8_t genre_len = (uint8_t)strlen_P(genre);
    const uint8_t payload_len = (uint8_t)(8u + genre_len);
    if(!esp_begin_send((uint16_t)payload_len + 2u)) return 0u;
    uart_put(RADIO_TUNNEL_TAG);
    uart_put(payload_len);
    uart_send_P(PSTR("Curated "));
    uart_send_progmem_bytes(genre, genre_len);
    return 1u;
}

static uint8_t send_list_request(uint8_t mode)
{
    list_begin(mode);
    if(mode == RADIO_LIST_FAVORITES)
        return send_tunnel_short_P(PSTR("Favorites"));
    if(mode == RADIO_LIST_RECENT)
        return send_tunnel_short_P(PSTR("Recent"));
    if(mode == RADIO_LIST_TRACKS)
        return send_tunnel_short_P(PSTR("Tracks"));
    if(mode == RADIO_LIST_CURATED)
        return send_curated_request();
    return 0u;
}

static uint8_t send_resume_last(void)
{
    if(!send_tunnel_short_P(PSTR("ResumeLast"))) return 0u;
    radio_button_active = 0xffu;
    streaming_requested = 1u;
    station_connecting = 1u;
    startup_resume_pending = 1u;
    stream_failure = 0u;
    stall_stage = RADIO_STALL_NONE;
    last_audio_tick = client_frame_clock;
    return 1u;
}

static uint8_t send_ping(void)
{
    if(!send_tunnel_short_P(PSTR("Ping"))) return 0u;
    server_pong_received = 0u;
    recovery_tick = client_frame_clock;
    stall_stage = RADIO_STALL_PING;
    set_status_P(PSTR("CHECKING UZENET RADIO SERVICE"));
    return 1u;
}

static uint8_t send_restart(void)
{
    if(!send_tunnel_short_P(PSTR("Restart"))) return 0u;
    ++local_reconnects;
    stall_stage = RADIO_STALL_RESTART;
    station_connecting = 1u;
    stream_failure = 0u;
    last_audio_tick = client_frame_clock;
    recovery_tick = client_frame_clock;
    set_status_P(PSTR("RESTARTING STATION SOURCE"));
    return 1u;
}

static uint8_t send_diag_request(void)
{
    return send_tunnel_short_P(PSTR("Diag"));
}

static uint8_t send_stream_command(void)
{
    uint16_t raw_url_len = (uint16_t)strlen_P(cfg_stream);
    if(raw_url_len == 0u || raw_url_len > 232u) return 0u;
    uint8_t url_len = (uint8_t)raw_url_len;
    uint8_t payload_len = (uint8_t)(7u + url_len);
    if(!esp_begin_send((uint16_t)payload_len + 2u)) return 0u;
    uart_put(RADIO_TUNNEL_TAG);
    uart_put(payload_len);
    uart_send_P(PSTR("Stream "));
    uart_send_progmem_bytes(cfg_stream, url_len);
    radio_button_active = 0xffu;
    streaming_requested = 1u;
    station_connecting = 1u;
    info_report_count = 0u;
    stream_failure = 0u;
    stall_stage = RADIO_STALL_NONE;
    last_audio_tick = client_frame_clock;
    set_station_text((const uint8_t *)"", 0u);
    set_metadata_text((const uint8_t *)"", 0u);
    return 1u;
}

static uint8_t send_search_command(void)
{
    uint16_t raw_len = (uint16_t)strlen_P(cfg_search);
    if(raw_len == 0u || raw_len > 80u) return 0u;
    uint8_t qlen = (uint8_t)raw_len;
    uint8_t payload_len = (uint8_t)(7u + qlen);
    if(!esp_begin_send((uint16_t)payload_len + 2u)) return 0u;
    uart_put(RADIO_TUNNEL_TAG); uart_put(payload_len);
    uart_send_P((radio_text_search+0));
    uart_send_progmem_bytes(cfg_search, qlen);
    list_begin(RADIO_LIST_SEARCH);
    return 1u;
}

static uint8_t send_search_ram(const char *query)
{
    if(!query) return 0u;
    uint8_t qlen = (uint8_t)strlen(query);
    if(!qlen || qlen > RADIO_RENAME_MAX) return 0u;
    uint8_t payload_len = (uint8_t)(7u + qlen);
    if(!esp_begin_send((uint16_t)payload_len + 2u)) return 0u;
    uart_put(RADIO_TUNNEL_TAG); uart_put(payload_len);
    uart_send_P((radio_text_search+0));
    uart_send_ram(query);
    list_begin(RADIO_LIST_SEARCH);
    return 1u;
}

static uint8_t send_play_index(uint8_t index)
{
    uint8_t ok;
    if(list_mode == RADIO_LIST_FAVORITES)
        ok = send_index_command_P(PSTR("PlayFavorite "), 13u, index);
    else if(list_mode == RADIO_LIST_RECENT)
        ok = send_index_command_P(PSTR("PlayRecent "), 11u, index);
    else
        ok = send_index_command_P(PSTR("PlayIndex "), 10u, index);
    if(ok){
        streaming_requested = 1u;
        station_connecting = 1u;
        info_report_count = 0u;
        stream_failure = 0u;
        stall_stage = RADIO_STALL_NONE;
        last_audio_tick = client_frame_clock;
        set_metadata_text((const uint8_t *)"", 0u);
    }
    return ok;
}

static uint8_t send_favorite_add(uint8_t index)
{
    return send_index_command_P(PSTR("FavoriteAdd "), 12u, index);
}

static uint8_t send_favorite_delete(uint8_t index)
{
    return send_index_command_P(PSTR("FavoriteDelete "), 15u, index);
}

static uint8_t send_favorite_restore(void)
{
    return send_tunnel_short_P(PSTR("FavoriteRestore Missing"));
}

static uint8_t send_favorite_move(uint8_t index, int8_t direction)
{
    if(index >= RADIO_FAVORITE_MAX || (direction != -1 && direction != 1))
        return 0u;
    const uint8_t digits = decimal_digits_u8(index);
    const uint8_t payload_len = (uint8_t)(13u + digits + 2u);
    if(!esp_begin_send((uint16_t)payload_len + 2u)) return 0u;
    uart_put(RADIO_TUNNEL_TAG);
    uart_put(payload_len);
    uart_send_P(PSTR("FavoriteMove "));
    uart_send_decimal_u8(index);
    uart_put(' ');
    uart_put(direction < 0 ? 'U' : 'D');
    favorite_move_target = (uint8_t)(direction < 0 ? index - 1u : index + 1u);
    return 1u;
}

static uint8_t send_favorite_rename(uint8_t index, const char *name)
{
    uint8_t name_len = (uint8_t)strlen(name);
    while(name_len && name[name_len - 1u] == ' ') --name_len;
    if(index >= RADIO_FAVORITE_MAX || !name_len || name_len > RADIO_RENAME_MAX)
        return 0u;
    const uint8_t digits = decimal_digits_u8(index);
    const uint8_t payload_len = (uint8_t)(15u + digits + 1u + name_len);
    if(payload_len > UR_MAX_TUNNEL_PAYLOAD ||
       !esp_begin_send((uint16_t)payload_len + 2u)) return 0u;
    uart_put(RADIO_TUNNEL_TAG);
    uart_put(payload_len);
    uart_send_P(PSTR("FavoriteRename "));
    uart_send_decimal_u8(index);
    uart_put(' ');
    for(uint8_t i = 0u; i < name_len; ++i) uart_put((uint8_t)name[i]);
    return 1u;
}

static uint8_t __attribute__((noinline)) send_policy(uint8_t policy)
{
    if(policy == RADIO_POLICY_BALANCED)
        return send_tunnel_short_P(PSTR("SetPolicy Balanced"));
    if(policy == RADIO_POLICY_RELIABLE)
        return send_tunnel_short_P(PSTR("SetPolicy Reliable"));
    if(policy == RADIO_POLICY_QUALITY)
        return send_tunnel_short_P(PSTR("SetPolicy Quality"));
    if(policy >= RADIO_POLICY_FIXED_1 && policy <= RADIO_POLICY_FIXED_4){
        if(!esp_begin_send(13u))return 0u;
        uart_put(RADIO_TUNNEL_TAG);uart_put(11u);
        uart_send_P(PSTR("SetPolicy "));
        uart_put((uint8_t)('1'+policy-RADIO_POLICY_FIXED_1));
        return 1u;
    }
    return 0u;
}

static uint8_t send_volume(uint8_t volume)
{
    /* Stream the bounded ASCII command. A local formatting array made GCC
     * allocate a frame with CLI in the mouse action's inline prologue. */
    uint8_t length=10u+decimal_digits_u8(volume);
    if(!esp_begin_send((uint16_t)length+2u))return 0u;
    uart_put(RADIO_TUNNEL_TAG);uart_put(length);
    uart_send_P(PSTR("SetVolume "));uart_send_decimal_u8(volume);
    return 1u;
}

static uint8_t send_tone(uint8_t tone)
{
    return send_tunnel_short_P(tone == RADIO_TONE_WARM ? PSTR("SetTone Warm") :
                               tone == RADIO_TONE_BRIGHT ? PSTR("SetTone Bright") :
                               PSTR("SetTone Flat"));
}

static uint8_t send_normalize(uint8_t enabled)
{
    return send_tunnel_short_P(enabled ? PSTR("SetNormalize On") :
                                         PSTR("SetNormalize Off"));
}

static uint8_t send_auto_resume(uint8_t enabled)
{
    return send_tunnel_short_P(enabled ? PSTR("SetAutoResume On") :
                                         PSTR("SetAutoResume Off"));
}

static uint8_t send_buffer_report(void)
{
    if(!room_parser.logged_in || !streaming_requested) return 0u;
    if(!esp_begin_send((uint16_t)RADIO_BUFFER_REPORT_LEN + 2u)) return 0u;

    const uint8_t flags = (uint8_t)((playback_started ? 1u : 0u) |
                                    (paused ? 2u : 0u)
#if defined(RADIO_STREAM_DIAGNOSTICS) && RADIO_STREAM_DIAGNOSTICS
                                    | (radio_gpio_low_seen ? 4u : 0u)
#endif
                                    /* ATmega644 sticky software/FE/DOR/UPE
                                     * faults occupy the existing spare bits. */
                                    | ((radio_rx_faults & 0x1du) << 3)
                                    );
    uart_put(RADIO_TUNNEL_TAG);
    uart_put(RADIO_BUFFER_REPORT_LEN);
    uart_put(UR_MSG_BUFFER);
    uart_put((uint8_t)jitter_count);
    uart_put((uint8_t)(jitter_count >> 8));
    uart_put((uint8_t)(jitter_count >> 16));
    uint32_t capacity=radio_encoded_capacity();
    uart_put((uint8_t)capacity);
    uart_put((uint8_t)(capacity >> 8));
    uart_put((uint8_t)(capacity >> 16));
    uart_put((uint8_t)underruns);
    uart_put((uint8_t)(underruns >> 8));
    uart_put((uint8_t)packet_drops);
    uart_put((uint8_t)(packet_drops >> 8));
    uart_put(flags);
    for(uint8_t i=0u;i<4u;++i) uart_put((uint8_t)(audio_received_total >> (8u*i)));
    uint8_t rate = received_bits >= 4u ? 60u : received_bits == 3u ? 30u : received_bits == 2u ? 15u : 5u;
    if(rate > spectrum_limit) rate = spectrum_limit;
    if((server_features & UR_FEATURE_SPECTRUM) && esp_begin_send(5u)){
        uart_put(RADIO_TUNNEL_TAG);uart_put(3u);uart_put(UR_MSG_SPECTRUM);uart_put(rate);uart_put(32u);
        spectrum_requested = rate;
    }
    return 1u;
}

static void service_firmware_debug(void)
{
#if defined(RADIO_FIRMWARE_DEBUG) && RADIO_FIRMWARE_DEBUG
    if(network_ui || bootstrap_owns_uart || !room_parser.logged_in || !firmware_debug.pending)return;
    uint8_t page=0u;
    while(!(firmware_debug.pending&(1u<<page)))++page;
    if(!esp_begin_send(RADIO_FW_DEBUG_FRAME_BYTES+2u))return;
    uart_put(RADIO_TUNNEL_TAG);uart_put(RADIO_FW_DEBUG_FRAME_BYTES);
    uart_send_P((radio_text_shared_41+0));uart_put(page);
    uint32_t at=UR_RADIO_HANDOFF_BASE+(uint16_t)page*RADIO_FW_DEBUG_BYTES;
    uint8_t chunk[8];
    for(uint8_t i=0u;i<RADIO_FW_DEBUG_BYTES;i+=sizeof(chunk)){
        SpiRamReadInto(ur_radio_spi_bank(at+i),ur_radio_spi_offset(at+i),chunk,sizeof(chunk));
        for(uint8_t j=0u;j<sizeof(chunk);++j)uart_put(chunk[j]);
    }
    firmware_debug.pending&=(uint16_t)~(1u<<page);
#endif
}

/* Sparse numeric timing evidence, separate from retained ESP UNDIAG pages.
 * No PCM bytes are transmitted. The kernel counter is read only after a bank
 * changes; the ordinary fast polling path has no additional work. */
static void __attribute__((optimize("O2"))) send_audio_timing_report(void)
{
    if(!esp_begin_send(31u))return;
    const uint32_t words[6]={0x32445541UL,
        (uint16_t)GetVsyncCounter() | ((uint32_t)client_frame_clock<<16),
        audio_missed_banks,audio_overlapped_refills,
        stretches | ((uint32_t)decimates<<16),
        radio_rx_peak | ((uint32_t)radio_rx_faults<<16)};
    uart_put(RADIO_TUNNEL_TAG);uart_put(29u);
    uart_send_P((radio_text_shared_41+0));uart_put(11u);
    /* AVR stores these words in the protocol's little-endian byte order. */
    const uint8_t *bytes=(const uint8_t *)words;
    for(uint8_t i=0u;i<sizeof(words);++i)uart_put(bytes[i]);
}

/* Modals and the main player share the same credit/keepalive cadence. */
static void service_stream_feedback(void)
{
    if(network_ui || bootstrap_owns_uart || !streaming_requested)return;
    uint8_t now=GetVsyncCounter();
    if((uint8_t)(now-last_feedback_frame)<RADIO_FEEDBACK_FRAMES)return;
    last_feedback_frame=now;
    if(send_buffer_report() && ++info_report_count>=RADIO_INFO_REPORTS){
        info_report_count=0u;
        (void)send_tunnel_short_P((radio_text_shared_42+0));
        if(!modal_visible){(void)send_diag_request();send_audio_timing_report();}
    }
}

static void jitter_reset(void)
{
    jitter_head = jitter_tail = jitter_count = 0u;
    radio_encoded_reset();
    spectrum_played=0u;spectrum_head=spectrum_tail=0u;
    spectrum_dirty=1u;
    memset(spectrum_levels,0,sizeof(spectrum_levels));
    playback_started = 0u;
    playback_notice = 0u;
}

/* Spectrum records share the PCM timeline; no wall-clock timestamps or
 * server/client clock synchronization are needed on the ordered tunnel. */
static void spectrum_accept(const uint8_t *levels)
{
    uint16_t next=spectrum_head+1u;
    if(next>=UR_RADIO_SPECTRUM_SLOTS)next=0u;
    if(next==spectrum_tail)return; /* Never compromise audio for a visual. */
    uint32_t addr=UR_RADIO_SPECTRUM_BASE+(uint32_t)spectrum_head*UR_RADIO_SPECTRUM_RECORD_BYTES;
    SpiRamSeqWriteStart(ur_radio_spi_bank(addr),ur_radio_spi_offset(addr));
    SpiRamSeqWriteU32(spectrum_played+jitter_count);
    for(uint8_t i=0;i<16;i++)SpiRamSeqWriteU8(levels[i]);
    SpiRamSeqWriteEnd();spectrum_head=next;
}

static void spectrum_render(uint8_t force)
{
#if defined(RADIO_THROUGHPUT_BENCH) && RADIO_THROUGHPUT_BENCH
    if(radio_bench_static_ui)return;
#endif
    uint32_t newest=0u;
    while(spectrum_tail!=spectrum_head){
        uint32_t addr=UR_RADIO_SPECTRUM_BASE+(uint32_t)spectrum_tail*UR_RADIO_SPECTRUM_RECORD_BYTES;
        uint32_t spectrum_due=SpiRamReadU32(ur_radio_spi_bank(addr),ur_radio_spi_offset(addr));
        if((int32_t)(spectrum_played-spectrum_due)<0)break;
        newest=addr+4u;
        if(++spectrum_tail>=UR_RADIO_SPECTRUM_SLOTS)spectrum_tail=0u;
    }
    /* Skip obsolete levels after a delay; read only the newest due record. */
    if(newest){
        SpiRamReadInto(ur_radio_spi_bank(newest),ur_radio_spi_offset(newest),spectrum_levels,16u);
        spectrum_dirty=1u;
    }
    uint8_t active=playback_started && !paused && spectrum_requested;
    if(active!=spectrum_active){spectrum_active=active;spectrum_dirty=1u;}
    if(force)spectrum_dirty=1u;
    if(!spectrum_dirty || network_screen() || diagnostics_visible || browser_visible || modal_visible)return;
    if(!force && (client_frame_clock & 1u))return;
    spectrum_dirty=0u;
    for(uint8_t i=0;i<32u;i++){
        uint8_t x=i;
        uint8_t q=(spectrum_levels[i/2u]>>((i&1u)*4u))&15u;
        if(!active)q=0;
        uint8_t h=q+(q>>1)+(q>=8u); /* 0..15 -> 0..23, peak -> 24 */
        if(q==15u)h=24u;
        for(uint8_t row=0u;row<RADIO_ANALYZER_ROWS;++row){
            uint8_t base=(RADIO_ANALYZER_ROWS-1u-row)*8u;
            uint8_t pixels=h>base?(uint8_t)(h-base):0u;if(pixels>8u)pixels=8u;
            uint16_t at=(RADIO_PLAYER_ANALYZER_ROW+row)*RADIO_UI_WIDTH+x;
            uint8_t tile=RADIO_TILE_BAR+pixels;
            if(row==RADIO_ANALYZER_ROWS-1u)
                tile=pgm_read_byte(&radio_eq_border_tiles[i==0u?1u:i==31u?2u:0u][pixels]);
            uint8_t value=RAM_TILES_COUNT+tile;
            if(vram[at]!=value)vram[at]=value;
        }
    }
}

#include "../../uzenet-common/uzenet-radio-pcm.h"
#include "radio_encoded_buffer.h"

static uint8_t __attribute__((noinline,optimize("O2"))) accept_audio_impl(const uint8_t *payload,uint8_t len)
{
    if(len<UR_AUDIO_HEADER || payload[0]!=UR_MSG_AUDIO){RADIO_NOTE_DROP(FORMAT);return 0u;}
    uint8_t bits=payload[2]&15u;
    if((payload[2]&0xf0u)!=0x40u || bits<1u || bits>4u){RADIO_NOTE_DROP(FORMAT);return 0u;}
    audio_received_total+=payload[1];
    uint8_t result=radio_encoded_store(payload,len);
    if(result!=RADIO_ENCODED_OK){
        __asm__ __volatile__(".global radio_bad_audio\nradio_bad_audio:");
        if(result==RADIO_ENCODED_FULL){RADIO_NOTE_DROP(CAPACITY);}
        else if(result==RADIO_ENCODED_CRC){RADIO_NOTE_DROP(CRC);}
        else {RADIO_NOTE_DROP(FORMAT);}
        return 0u;
    }
    received_bits=bits;
    if(!playback_started)current_bits=bits;
    current_rate_high=2u;
    service_audio_bank();
    return 1u;
}

#if defined(RADIO_THROUGHPUT_BENCH) && RADIO_THROUGHPUT_BENCH
static uint8_t accept_audio(const uint8_t *payload,uint8_t len)
{
#if !defined(RADIO_THROUGHPUT_NO_MEASURE)
    uint16_t start=radio_probe_clock();radio_probe_phase=1u;
#endif
    uint8_t accepted=accept_audio_impl(payload,len);
#if !defined(RADIO_THROUGHPUT_NO_MEASURE)
    radio_probe_phase=0u;
    uint16_t end=radio_probe_clock();
    uint16_t elapsed=end>=start?end-start:22528u-start+end;
    radio_probe.processing_lines+=elapsed;
    if(elapsed>radio_probe.processing_max_lines)radio_probe.processing_max_lines=elapsed;
#endif
    if(accepted)++radio_probe.packets;
    return accepted;
}
#else
#define accept_audio accept_audio_impl
#endif

static void set_playing_status(void)
{
    set_status_P(current_bits==1u?PSTR("PLAYING 1-BIT @47.20KHZ"):
                 current_bits==2u?PSTR("PLAYING 2-BIT @47.20KHZ"):
                 current_bits==3u?PSTR("PLAYING 3-BIT @47.20KHZ"):
                                 PSTR("PLAYING 4-BIT @47.20KHZ"));
}

static uint32_t button_label_addr(uint8_t slot)
{
    return UR_RADIO_BUTTON_BASE + (uint32_t)slot * RADIO_BUTTON_LABEL_BYTES;
}

static void button_cache_clear(void)
{
    SpiRamSeqWriteStart(ur_radio_spi_bank(UR_RADIO_BUTTON_BASE),
                        ur_radio_spi_offset(UR_RADIO_BUTTON_BASE));
    for(uint16_t i = 0u; i < UR_RADIO_BUTTON_BYTES; ++i) SpiRamSeqWriteU8(0u);
    SpiRamSeqWriteEnd();
    radio_button_dirty=63u;
    radio_button_count = 0u;
    radio_button_active = 0xffu;
}

static void button_store(uint8_t slot, const uint8_t *name, uint8_t len)
{
    if(slot >= RADIO_BUTTON_COUNT) return;
    const char *full=NULL;
    if(payload_text_equals_P(name,len,PSTR("ZZAP")))full=PSTR("ZZAP RADIO - C64 SID");
    if(payload_text_equals_P(name,len,PSTR("CRASH")))full=PSTR("CRASH RADIO - ZX SPECTRUM");
    if(payload_text_equals_P(name,len,PSTR("ERICADE")))full=PSTR("ERICADE - TRACKED MUSIC");
    if(payload_text_equals_P(name,len,PSTR("SLAY")))full=PSTR("SLAY RADIO - C64 REMIXES");
    if(payload_text_equals_P(name,len,PSTR("NECTAR")))full=PSTR("NECTARINE - DEMOSCENE RADIO");
    if(payload_text_equals_P(name,len,PSTR("SEGA")))full=PSTR("RADIOSEGA - VIDEO GAME MUSIC");
    if(full)len=strlen_P(full);
    if(len > RADIO_BUTTON_LABEL_CHARS) len = RADIO_BUTTON_LABEL_CHARS;
    preset_lengths[slot]=len;
    const uint32_t addr = button_label_addr(slot);
    SpiRamSeqWriteStart(ur_radio_spi_bank(addr), ur_radio_spi_offset(addr));
    for(uint8_t i = 0u; i < RADIO_BUTTON_LABEL_BYTES; ++i){
        uint8_t c = i < len ? (full?pgm_read_byte(full+i):name[i]) : 0u;
        if(c && (c < 32u || c >= 127u)) c = ' ';
        SpiRamSeqWriteU8(c);
    }
    SpiRamSeqWriteEnd();
    radio_button_dirty=1u;
}

static uint8_t button_pointer_slot(void)
{
    if(browser_visible || diagnostics_visible || pointer_y<RADIO_BUTTON_ROW || pointer_y>=RADIO_BUTTON_ROW+3u) return 0xffu;
    uint8_t row=(pointer_y-RADIO_BUTTON_ROW);
    if(pointer_x<1u || pointer_x>30u) return 0xffu;
    return row*2u+(pointer_x>=16u);
}

static uint32_t list_cache_base(uint8_t mode)
{
    if(mode == RADIO_LIST_FAVORITES) return UR_RADIO_FAVORITE_BASE;
    if(mode == RADIO_LIST_RECENT) return UR_RADIO_RECENT_BASE;
    if(mode == RADIO_LIST_TRACKS) return UR_RADIO_TRACK_BASE;
    return UR_RADIO_SEARCH_BASE;
}

static uint8_t list_entry_bytes(uint8_t mode)
{
    return (mode == RADIO_LIST_SEARCH || mode == RADIO_LIST_CURATED)
         ? RADIO_SEARCH_ENTRY : (mode == RADIO_LIST_FAVORITES
         ? RADIO_FAVORITE_ENTRY : RADIO_HISTORY_ENTRY);
}

static uint8_t list_capacity(uint8_t mode)
{
    return (mode == RADIO_LIST_SEARCH || mode == RADIO_LIST_CURATED)
         ? RADIO_SEARCH_MAX : (mode == RADIO_LIST_FAVORITES
         ? RADIO_FAVORITE_MAX : RADIO_HISTORY_MAX);
}

static uint8_t list_view_top(void)
{
    if(list_count <= RADIO_LIST_VISIBLE_ROWS || list_selected < RADIO_LIST_VISIBLE_ROWS)
        return 0u;
    uint8_t top = (uint8_t)(list_selected - (RADIO_LIST_VISIBLE_ROWS - 1u));
    const uint8_t max_top = (uint8_t)(list_count - RADIO_LIST_VISIBLE_ROWS);
    if(top > max_top) top = max_top;
    return top;
}

static void station_store(uint8_t mode, uint8_t index,
                          const uint8_t *name, uint8_t len)
{
    list_dirty = 1u;
    const uint8_t entry = list_entry_bytes(mode);
    if(index >= list_capacity(mode)) return;
    if(len >= entry) len = (uint8_t)(entry - 1u);
    const uint32_t addr = list_cache_base(mode) + (uint32_t)index * entry;
    SpiRamSeqWriteStart(ur_radio_spi_bank(addr), ur_radio_spi_offset(addr));
    for(uint8_t i = 0u; i < len; ++i) SpiRamSeqWriteU8(name[i]);
    SpiRamSeqWriteU8(0u);
    SpiRamSeqWriteEnd();
}

static void station_show_selected(void)
{
    if(streaming_requested) return; /* Browsing must not replace now-playing text. */
    if(!list_count){
        set_station_text((const uint8_t *)"", 0u);
        set_metadata_text((const uint8_t *)"", 0u);
        return;
    }
    const uint8_t entry = list_entry_bytes(list_mode);
    const uint32_t addr = list_cache_base(list_mode) +
                          (uint32_t)list_selected * entry;
    SpiRamReadInto(ur_radio_spi_bank(addr), ur_radio_spi_offset(addr),
                   (uint8_t *)station_text, entry);
    station_text[entry - 1u] = 0;
    for(uint8_t i = 0u; station_text[i]; ++i){
        const uint8_t c = (uint8_t)station_text[i];
        if(c < 32u || c >= 127u) station_text[i] = ' ';
    }
    reset_scroll(&station_scroll);
    set_metadata_text((const uint8_t *)"", 0u);
}

static void list_complete(uint8_t mode, uint8_t count)
{
    list_loading=0u;list_dirty=1u;
    list_mode = mode;
    const uint8_t capacity = list_capacity(mode);
    list_count = count > capacity ? capacity : count;
    if(mode == RADIO_LIST_FAVORITES && favorite_move_target != 0xffu &&
       favorite_move_target < list_count)
        list_selected = favorite_move_target;
    else
        list_selected = 0u;
    favorite_move_target = 0xffu;
    if(mode == RADIO_LIST_FAVORITES && startup_resume_pending){
        startup_resume_pending = 0u;
        if(preference_auto_resume && list_count && !streaming_requested)
            pending_action = RADIO_ACTION_PLAY_SELECTED;
    }
    if(!streaming_requested) station_show_selected();
}

static void source_connecting(void)
{
            station_connecting = 1u;
            streaming_requested = 1u;
            stream_failure = 0u;
            /* CONNECTING acknowledges a source restart; it is not evidence
             * of audio progress and must not erase that restart's deadline. */
            if(stall_stage != RADIO_STALL_RESTART){
                stall_stage = RADIO_STALL_NONE;
                last_audio_tick = client_frame_clock;
            }
}

static void __attribute__((optimize("Os"))) room_message(void *opaque, uint8_t tunnel,
                         const uint8_t *payload, uint8_t len)
{
    (void)opaque;
    if(!len) return;
    if(tunnel == UR_TUNNEL_UPDATER){
        if(len == UR_UPDATER_CHECK_RESPONSE_LEN && payload[0] == UR_UPDATER_MSG_CHECK){
            rom_update_status = payload[1];
        }
        return;
    }
    if(tunnel != UR_TUNNEL_RADIO) return;
    if(payload[0] == UR_MSG_AUDIO_SPECTRUM || payload[0] == UR_MSG_AUDIO_SPECTRUM32){
        uint8_t prefix=payload[0]==UR_MSG_AUDIO_SPECTRUM32?UR_AUDIO_SPECTRUM32_PREFIX:UR_AUDIO_SPECTRUM_PREFIX;
        if(len < prefix + UR_AUDIO_HEADER || payload[prefix] != UR_MSG_AUDIO){
            RADIO_NOTE_DROP(WRAPPER);
            return;
        }
        /* Retained legacy packets may precede our G rate 32 request.
         * Keep their audio; only new real 32-band records drive this display. */
        if(prefix==UR_AUDIO_SPECTRUM32_PREFIX)spectrum_accept(payload+1u);
        payload += prefix;len -= prefix;
    }
    if(payload[0] == UR_MSG_AUDIO){
        uint8_t old_bits=current_bits;
        if(accept_audio(payload, len)){
            station_connecting = 0u;
            last_audio_tick = client_frame_clock;
            if((stall_stage == RADIO_STALL_PING || (old_bits!=current_bits && playback_started)) && !primary_network_error && !primary_source_error)
                set_playing_status();
            stall_stage = RADIO_STALL_NONE;
            auto_failures = 0u;
            stream_failure = 0u;
            startup_resume_pending = 0u;
        }
    }else if(payload[0] == UR_MSG_ACK_SYNC){
        uint32_t end;
        if(ur_credit_sync_accept(payload,len,&end)){
            if(end!=audio_received_total)RADIO_NOTE_DROP(CREDIT);
            audio_received_total=end;
        }
    }else if(payload[0] == 'C'){
        if(ur_wallclock_accept(&wall_clock,payload,len,GetVsyncCounter()))draw_clock();
    }else if(payload[0] == UR_MSG_SPECTRUM32 && len==17u){
        spectrum_accept(payload+1u);
    }else if(payload[0] == UR_MSG_CAPABILITIES && len == UR_CAPABILITIES_LEN){
        server_protocol_version = payload[1];
        server_features = (uint16_t)payload[4] | ((uint16_t)payload[5] << 8);
        capabilities_received = 1u;
        protocol_incompatible =
            server_protocol_version != UR_PROTOCOL_VERSION ||
            payload[2] != UR_PROTOCOL_VERSION ||
            payload[3] < UR_MAX_TUNNEL_PAYLOAD ||
            server_features != UR_FEATURE_ALL ||
            payload[6] != UR_MIN_AUDIO_BITS || payload[7] != UR_MAX_AUDIO_BITS;
    }else if(payload[0] == UR_MSG_STATUS && len >= 2u){
        /* Recovery PONG is control traffic, not a user-facing status string. */
        if(payload[1] == UR_STATUS_OK && len == 6u &&
           payload[2] == 'P' && payload[3] == 'O' &&
           payload[4] == 'N' && payload[5] == 'G'){
            server_pong_received = 1u;
            recovery_tick=client_frame_clock;
            return;
        }
        const uint8_t status_len = (uint8_t)(len - 2u);
        const uint8_t connecting = payload_text_equals_P(payload + 2u, status_len,
                                                          PSTR("CONNECTING"));
        const uint8_t no_last = payload_text_equals_P(payload + 2u, status_len,
                                                       PSTR("NO LAST STATION"));
        /* Volume already has a dedicated readout beside the controls. */
        const uint8_t volume_ack = payload[1] == UR_STATUS_OK &&
            status_len >= 9u && status_len <= 11u &&
            payload_text_equals_P(payload + 2u, 7u, PSTR("VOLUME ")) &&
            payload[len - 1u] == '%';
        if(payload[1] == UR_STATUS_ERROR &&
           (list_loading || (list_mode == RADIO_LIST_SEARCH && !list_count))){
            list_loading=0u;list_failed=1u;list_dirty=1u;
        }
        const uint8_t search_error=payload[1]==UR_STATUS_ERROR &&
            ((status_len>=6u && payload_text_equals_P(payload+2u,6u,(radio_text_shared_62+0))) ||
             (status_len>=14u && payload_text_equals_P(payload+2u,14u,PSTR("STATION SEARCH"))) ||
             (status_len>=13u && payload_text_equals_P(payload+2u,13u,PSTR("RADIO BROWSER"))) ||
             payload_text_equals_P(payload+2u,status_len,PSTR("SERVER SEARCH LIMIT")));
        const uint8_t no_source = payload_text_equals_P(payload + 2u,status_len,PSTR("NO ACTIVE SOURCE"));
        const uint8_t history_failed = payload_text_equals_P(payload + 2u,status_len,PSTR("HISTORY READ FAILED"));
        if(!volume_ack && !primary_network_error && !primary_source_error){
            if(!playback_started && status_len>=7u &&
               payload_text_equals_P(payload+2u,7u,(radio_text_playing+0)))
                set_status_P(PSTR("BUFFERING AUDIO"));
            else if(payload_text_equals_P(payload+2u,status_len,(radio_text_playing+0)))
                set_playing_status();
            else set_status_text(payload + 2u, status_len);
        }
        if(payload[1] == UR_STATUS_ERROR && (no_source || no_last || history_failed)){
            /* Missing server history/source is not a broken TLS transport. */
            if(!no_last)primary_source_error = 1u;
            streaming_requested = 0u;stream_failure = 0u;
            stall_stage = RADIO_STALL_NONE;pending_action = RADIO_ACTION_NONE;
        }
        /* This ordered marker follows any old stream's in-flight packets.
         * A local pre-command clear alone can retain those late old samples. */
        if(connecting){jitter_reset();source_connecting();}
        if(startup_resume_pending && payload[1] == UR_STATUS_ERROR && no_last){
            streaming_requested = 0u;
            pending_action = RADIO_ACTION_FAVORITES;
        }
        if(payload[1] == UR_STATUS_ERROR || payload[1] == UR_STATUS_IDLE){
            if(stop_requested){
                stop_requested = 0u;
                streaming_requested = 0u;
                stream_failure = 0u;
            }else if(streaming_requested && !search_error){
                stream_failure = 1u;
            }
        }
    }else if(payload[0] == UR_MSG_STATION){
        set_station_text(payload + 1u, (uint8_t)(len - 1u));
    }else if(payload[0] == UR_MSG_METADATA){
        set_metadata_text(payload + 1u, (uint8_t)(len - 1u));
    }else if(payload[0] == UR_MSG_RESULT && len >= 2u){
        station_store(list_mode == RADIO_LIST_CURATED ? RADIO_LIST_CURATED : RADIO_LIST_SEARCH,
                      payload[1], payload + 2u, (uint8_t)(len - 2u));
    }else if(payload[0] == UR_MSG_RESULT_END && len == 2u){
        list_complete(list_mode == RADIO_LIST_CURATED ? RADIO_LIST_CURATED : RADIO_LIST_SEARCH,
                      payload[1]);
    }else if(payload[0] == UR_MSG_FAVORITE && len >= 2u){
        station_store(RADIO_LIST_FAVORITES, payload[1], payload + 2u,
                      (uint8_t)(len - 2u));
    }else if(payload[0] == UR_MSG_FAVORITE_END && len == 2u){
        list_complete(RADIO_LIST_FAVORITES, payload[1]);
    }else if(payload[0] == UR_MSG_RECENT && len >= 2u){
        station_store(RADIO_LIST_RECENT, payload[1], payload + 2u,
                      (uint8_t)(len - 2u));
    }else if(payload[0] == UR_MSG_RECENT_END && len == 2u){
        list_complete(RADIO_LIST_RECENT, payload[1]);
    }else if(payload[0] == UR_MSG_TRACK && len >= 2u){
        station_store(RADIO_LIST_TRACKS, payload[1], payload + 2u,
                      (uint8_t)(len - 2u));
    }else if(payload[0] == UR_MSG_TRACK_END && len == 2u){
        list_complete(RADIO_LIST_TRACKS, payload[1]);
    }else if(payload[0] == UR_MSG_BUTTON && len >= 2u){
        button_store(payload[1], payload + 2u, (uint8_t)(len - 2u));
    }else if(payload[0] == UR_MSG_BUTTON_END && len == 2u){
        radio_button_count = payload[1] > RADIO_BUTTON_COUNT ? RADIO_BUTTON_COUNT : payload[1];
    }else if(payload[0] == UR_MSG_SETTINGS && len == 7u){
        preference_sample_rate=payload[6]<3u?payload[6]:1u;
        preference_policy = payload[1];
        preference_volume = payload[2] <= 150u ? payload[2] : 100u;
        preference_tone = payload[3] <= RADIO_TONE_BRIGHT ? payload[3] : RADIO_TONE_FLAT;
        preference_normalize = payload[4] ? 1u : 0u;
        preference_auto_resume = payload[5] ? 1u : 0u;
    }else if(payload[0] == UR_MSG_DIAGNOSTIC && len == 9u){
        server_rate_ppm = (int16_t)((uint16_t)payload[1] |
                                    ((uint16_t)payload[2] << 8));
        server_endpoint_index = payload[3];
        server_endpoint_count = payload[4];
        server_reconnects = (uint16_t)payload[5] |
                            ((uint16_t)payload[6] << 8);
        server_audio_age_ms = (uint16_t)payload[7] |
                              ((uint16_t)payload[8] << 8);
    }
}

static void fill_silence_bank(uint8_t bank)
{
    memset((void *)(mix_buf + ((uint16_t)bank * RADIO_BANK_SAMPLES)), 0x80, RADIO_BANK_SAMPLES);
}

static void jitter_read_bank(uint8_t bank)
{
    uint8_t *dst=(uint8_t *)(mix_buf+((uint16_t)bank*RADIO_BANK_SAMPLES));
    if(!radio_encoded_read_samples(dst,RADIO_BANK_SAMPLES)){
        ++packet_drops;jitter_reset();audio_gain_target=0u;
        fill_silence_bank(bank);
    }else{
        if(current_bits!=encoded_state[5])playback_notice=1u;
        current_bits=encoded_state[5];current_rate_high=2u;
    }
}

static void apply_audio_gain(uint8_t bank)
{
    uint8_t *dst = (uint8_t *)(mix_buf + ((uint16_t)bank * RADIO_BANK_SAMPLES));
    if(audio_gain >= RADIO_GAIN_MAX) return;
    for(uint16_t i = 0u; i < RADIO_BANK_SAMPLES; ++i){
        int16_t centered = (int16_t)dst[i] - 128;
        centered = (int16_t)(centered * audio_gain) / RADIO_GAIN_MAX;
        dst[i] = (uint8_t)(centered + 128);
    }
}

/* Snapshot the ISR-owned pointer without masking interrupts. Reading the
 * high byte twice rejects a carry, and the epoch rejects a full-ring wrap. */
static uint8_t audio_active_bank(uint8_t *epoch)
{
    uint8_t first,hi,lo,again;
    volatile uint8_t *pos=(volatile uint8_t *)&mix_pos;
    do {
        first=mix_bank;hi=pos[1];lo=pos[0];again=pos[1];
    }while(hi!=again || first!=mix_bank);
    *epoch=first;
    uint16_t offset=((uint16_t)hi<<8)|lo;
    offset-=(uint16_t)mix_buf;
    return offset>=2u*RADIO_BANK_SAMPLES?2u:offset>=RADIO_BANK_SAMPLES?1u:0u;
}

static void service_audio_bank_slow(void)
{
#if RADIO_HARDWARE_BENCH
    return;
#endif
    uint8_t frame=(uint8_t)GetVsyncCounter();
    uint8_t elapsed=frame-audio_bank_frame;
    if(elapsed){
        client_frame_clock+=elapsed;audio_bank_frame=frame;
        if(audio_gain<audio_gain_target)++audio_gain;
        else if(audio_gain>audio_gain_target)--audio_gain;
    }
    uint8_t epoch,active=audio_active_bank(&epoch);
    if(audio_ring_epoch==0xffu){last_safe_bank=epoch;audio_ring_epoch=active;return;}
    uint8_t completed=(uint8_t)(epoch-last_safe_bank);
    if(!completed)return;
    if(completed>=3u){
        if(playback_started && !paused)audio_missed_banks+=completed-2u;
        completed=2u;
    }
    uint8_t safe=audio_ring_epoch;
    if(completed==2u){safe=active+1u;if(safe==3u)safe=0u;}
    last_safe_bank=epoch;audio_ring_epoch=active;
    do {
        if(paused)fill_silence_bank(safe);
        else {
            if(!playback_started && jitter_count>=RADIO_PREBUFFER_SAMPLES){
                playback_started=1u;playback_notice=1u;audio_gain_target=RADIO_GAIN_MAX;
            }
            if(!playback_started)fill_silence_bank(safe);
            else if(jitter_count<RADIO_BANK_SAMPLES){
                ++underruns;playback_started=0u;playback_notice=0u;
                audio_notice=1u;audio_notice_frame=client_frame_clock;
                audio_gain_target=0u;fill_silence_bank(safe);
            }else{jitter_read_bank(safe);apply_audio_gain(safe);}
        }
        uint8_t now_epoch,now=audio_active_bank(&now_epoch);
        if(now==safe || (uint8_t)(now_epoch-epoch)>=3u)++audio_overlapped_refills;
        if(++safe==3u)safe=0u;
    }while(--completed);
    if(elapsed)spectrum_render(0u);
}

static void service_audio_bank(void)
{
    if(mix_bank!=last_safe_bank)service_audio_bank_slow();
}

static void fade_out_and_clear(void)
{
    audio_gain_target = 0u;
    for(uint8_t i = 0u; i < RADIO_GAIN_MAX + 2u && audio_gain; ++i){
        pump_uart();
        service_audio_bank();
        radio_wait_vsync_pump();
    }
    audio_gain = 0u;
    jitter_reset();
    fill_silence_bank(0u);
    fill_silence_bank(1u);
    fill_silence_bank(2u);
}

/* One row of staging replaces the removed VRAM row. Commit only changed
 * cells after formatting, so SPI reads cannot leave text visibly blank. */
static uint8_t ui_row[RADIO_UI_WIDTH], ui_row_y=255u;
static void ui_commit(void)
{
    if(ui_row_y==255u) return;
    uint8_t *dst=vram+(uint16_t)ui_row_y*RADIO_UI_WIDTH;
    for(uint8_t x=0;x<RADIO_UI_WIDTH;++x) if(dst[x]!=ui_row[x]) dst[x]=ui_row[x];
    ui_row_y=255u;
}
static void ui_stage(uint8_t y)
{
    ui_commit();
    pump_uart();
    service_audio_bank();
    radio_input_poll();
    memcpy(ui_row,vram+(uint16_t)y*RADIO_UI_WIDTH,RADIO_UI_WIDTH);
    ui_row_y=y;
}
static void ui_char(uint8_t x,uint8_t y,char c)
{
    if(x>=RADIO_UI_WIDTH || y>=RADIO_UI_HEIGHT) return;
    if(c>='a' && c<='z')c-='a'-'A';
    c=(c>=32 && c<127) ? c-32+RAM_TILES_COUNT+ui_ink : RAM_TILES_COUNT+ui_ink;
    uint8_t *dst=ui_row_y==y ? ui_row+x : vram+(uint16_t)y*RADIO_UI_WIDTH+x;
    if(*dst!=(uint8_t)c) *dst=(uint8_t)c;
}
static void ui_text(uint8_t x,uint8_t y,const char *s,uint8_t flash)
{
    char c;
    while(x<RADIO_UI_WIDTH && (c=flash ? pgm_read_byte(s++) : *s++)) ui_char(x++,y,c);
}
#define GetFont(x,y) (vram[(uint16_t)(y)*RADIO_UI_WIDTH+(x)])
#define SetFont(x,y,c) (vram[(uint16_t)(y)*RADIO_UI_WIDTH+(x)]=(c))
#define PrintChar(x,y,c) ui_char(x,y,c)
#define Print(x,y,s) ui_text(x,y,(const char *)(s),1u)
#define PrintRam(x,y,s) ui_text(x,y,(const char *)(s),0u)

/* UI coordinates are the left edge of each value. Kernel PrintInt/PrintByte
 * instead erase a fixed-width field to the left, overwriting nearby labels. */
static void ui_print_number(uint8_t x, uint8_t y, uint16_t value, uint8_t unused)
{
    (void)unused;
    char digits[5];
    uint8_t count = 0u;
    do{
        digits[count++] = (char)('0' + value % 10u);
        value /= 10u;
    }while(value);
    while(count) PrintChar(x++, y, digits[--count]);
}

static void ui_pointer_hide(void);

static void ui_fill_chars(uint8_t x, uint8_t y, uint8_t width, char value)
{
    ui_pointer_hide();
    for(uint8_t i = 0u; i < width; ++i) PrintChar((uint8_t)(x + i), y, value);
}

static void ui_clear_inside(uint8_t x, uint8_t y, uint8_t width)
{
    ui_fill_chars(x, y, width, ' ');
}

static void ui_tile(uint8_t x,uint8_t y,uint8_t tile)
{
    if(x>=32u || y>=RADIO_UI_HEIGHT)return;
    uint8_t *at=ui_row_y==y?ui_row+x:vram+(uint16_t)y*32u+x;
    *at=RAM_TILES_COUNT+tile;
}
static void ui_box(uint8_t x,uint8_t y,uint8_t width,uint8_t height,const char *title_P)
{
    if(width<2u || height<2u)return;
    ui_tile(x,y,RADIO_TILE_FRAME_TL);ui_tile(x+width-1u,y,RADIO_TILE_FRAME_TR);
    ui_tile(x,y+height-1u,RADIO_TILE_FRAME_BL);ui_tile(x+width-1u,y+height-1u,RADIO_TILE_FRAME_BR);
    for(uint8_t i=1u;i<width-1u;i++){ui_tile(x+i,y,RADIO_TILE_FRAME_T);ui_tile(x+i,y+height-1u,RADIO_TILE_FRAME_B);}
    for(uint8_t i=1u;i<height-1u;i++){ui_tile(x,y+i,RADIO_TILE_FRAME_L);ui_tile(x+width-1u,y+i,RADIO_TILE_FRAME_R);}
    if(title_P)Print(x+2u,y,title_P);
}

static void ui_pointer_hide(void)
{
    /* Sprite composition restores the background automatically at VSync. */
}
static void ui_pointer_show(void)
{
    sprites[0].flags=pointer_enabled ? 0u : SPRITE_OFF;
    sprites[0].x=pointer_x*8u+mouse_cell_accum_x*2;
    sprites[0].y=pointer_y*8u+mouse_cell_accum_y*2;
    pointer_drawn=pointer_enabled;
}

static void ui_pointer_move(int8_t dx, int8_t dy)
{
    int16_t x=(int16_t)pointer_x*8+mouse_cell_accum_x*2+(int16_t)dx*2;
    int16_t y=(int16_t)pointer_y*8+mouse_cell_accum_y*2+(int16_t)dy*2;
    if(x<RADIO_POINTER_MIN_X*8)x=RADIO_POINTER_MIN_X*8;
    if(y<RADIO_POINTER_MIN_Y*8)y=RADIO_POINTER_MIN_Y*8;
    if(x>RADIO_POINTER_MAX_X*8+6)x=RADIO_POINTER_MAX_X*8+6;
    uint8_t bottom=status_row()*8u+6u;
    if(y>bottom)y=bottom;
    pointer_x=x/8;pointer_y=y/8;
    mouse_cell_accum_x=(x&7)/2;mouse_cell_accum_y=(y&7)/2;
    ui_pointer_show();
}

/* Shared latch/clock must not be touched by the VSync keyboard callback
 * between the mouse's standard and extended words. This byte is atomic. */
static volatile uint8_t controller_bus_busy;
static uint8_t controller_audio_decoded;

static void radio_vsync_keyboard_poll(void)
{
#if RADIO_FRAME_GUARD
#if defined(RADIO_THROUGHPUT_BENCH) && RADIO_THROUGHPUT_BENCH
    if(render_lines_count==1u)++radio_bench_short_fields;
#endif
    radio_frame_ready=0u;
    SetRenderingParameters(FIRST_RENDER_LINE,1u);
#endif
    /* Host presentation only: RJMP over the marker costs two AVR cycles.
     * Reassert once per field so restoring a state reacquires the cadence. */
    EmulatorHint(EMU_HINT_AUDIO_RATE, RADIO_AUDIO_SAMPLES_PER_LINE);

#if RADIO_ENABLE_UZEBUS_KEYBOARD
    if(!controller_bus_busy && !mouse_present) KeyboardPoll();
#endif
}

#include "radio_controller_work.h"
#include "radio_controller_read.h"

static void radio_input_poll(void)
{
    if(controller_bus_busy)return;
    const uint8_t frame = GetVsyncCounter();
    if(frame == input_poll_frame) return;
    uint8_t elapsed=(uint8_t)(frame-input_poll_frame);
    if(elapsed>4u)elapsed=4u;
    input_poll_frame = frame;

    controller_bus_busy = 1u;
    controller_audio_decoded=0u;
    uint16_t standard[2],extended[2];
    radio_read_controllers(standard,extended);
    ur_pointer_packet_t packet;
    const uint16_t buttons=ur_decode_dual_input(standard,extended,&packet);
    const uint8_t old_left = mouse_left;
    const uint8_t old_right = mouse_right;
    mouse_present = packet.present;
    controller_bus_busy = 0u;
    mouse_left = packet.left;
    mouse_right = packet.right;
    mouse_left_hit |= (uint8_t)(mouse_left && !old_left);
    mouse_right_hit |= (uint8_t)(mouse_right && !old_right);
    pointer_enabled = 1u;
    if(mouse_present) ui_pointer_move(packet.dx, packet.dy);
    {
        int8_t dx=(buttons&BTN_RIGHT?1:0)-(buttons&BTN_LEFT?1:0);
        int8_t dy=(buttons&BTN_DOWN?1:0)-(buttons&BTN_UP?1:0);
        if(dx || dy)ui_pointer_move(dx*elapsed,dy*elapsed);
    }
    input_button_hits |= buttons & ~input_buttons;
    input_buttons = buttons;

    if(!input_key && KeyboardHasKey()) input_key = KeyboardGetKey(true);
    ui_pointer_show();
}

static uint16_t radio_input_buttons(void)
{
    radio_input_poll();
    return input_buttons;
}

static uint16_t radio_input_take_hits(void)
{
    uint16_t hits=input_button_hits;
    input_button_hits=0u;
    return hits;
}

static uint8_t radio_take_key(void)
{
    radio_input_poll();
    const uint8_t key = input_key;
    input_key = 0u;
    return key;
}

static uint8_t radio_take_mouse_left(void)
{
    radio_input_poll();
    const uint8_t hit = mouse_left_hit;
    mouse_left_hit = 0u;
    return hit;
}

static uint8_t radio_take_mouse_right(void)
{
    radio_input_poll();
    const uint8_t hit = mouse_right_hit;
    mouse_right_hit = 0u;
    return hit;
}

/* Called at the UI cadence. Hold/divider updates are cheaper than an SPI
 * read and full text formatting. 255 invalidates a field without extra RAM. */
static uint8_t scroll_paint(scroll_state_t *state,uint8_t len,uint8_t width)
{
    if(state->divider==255u){state->divider=0u;return 1u;}
    if(len<=width)return 0u;
    if(state->hold){--state->hold;return 0u;}
    if(++state->divider<2u)return 0u;
    state->divider=0u;
    if(++state->offset>=len+RADIO_SCROLL_GAP){state->offset=0u;state->hold=RADIO_SCROLL_HOLD;}
    return 1u;
}

static void draw_scrolling_line(uint8_t x, uint8_t y, uint8_t width,
                                const char *text, const char *fallback_P,
                                scroll_state_t *state)
{
    /* Render in eight-character chunks so scrolling never allocates a full
     * screen-width line on the ATmega644 stack. Fallback strings stay in ROM. */
    char chunk[9u];
    const uint8_t use_fallback = (uint8_t)(!text || !text[0]);
    const uint8_t len = use_fallback ? (uint8_t)strlen_P(fallback_P)
                                     : (uint8_t)strlen(text);
    const uint8_t cycle = len > width ? (uint8_t)(len + RADIO_SCROLL_GAP) : 0u;
    if(!scroll_paint(state,len,width))return;
    ui_stage(y);

    for(uint8_t base = 0u; base < width; base = (uint8_t)(base + 8u)){
        uint8_t count = (uint8_t)(width - base);
        if(count > 8u) count = 8u;
        for(uint8_t i = 0u; i < count; ++i){
            uint8_t pos = (uint8_t)(base + i + (cycle ? state->offset : 0u));
            if(cycle) while(pos >= cycle) pos = (uint8_t)(pos - cycle);
            if(pos < len)
                chunk[i] = use_fallback ? (char)pgm_read_byte(fallback_P + pos)
                                        : text[pos];
            else
                chunk[i] = ' ';
        }
        chunk[count] = 0;
        PrintRam((uint8_t)(x + base), y, (unsigned char *)chunk);
    }

    ui_commit();
}

static void draw_spi_text(uint8_t x, uint8_t y, uint8_t width,
                          uint32_t base, uint8_t length)
{
    char chunk[9u];
    ui_stage(y);
    ui_clear_inside(x, y, width);
    uint8_t shown = length < width ? length : width;
    for(uint8_t offset = 0u; offset < shown; offset = (uint8_t)(offset + 8u)){
        uint8_t count = (uint8_t)(shown - offset);
        if(count > 8u) count = 8u;
        SpiRamReadInto(ur_radio_spi_bank(base + offset),
                       ur_radio_spi_offset(base + offset),
                       (uint8_t *)chunk, count);
        chunk[count] = 0;
        PrintRam((uint8_t)(x + offset), y, (unsigned char *)chunk);
    }
    ui_commit();
}

/* The rate comes from accepted audio packet headers, including Auto changes.
 * Keep server status storage unchanged; append the live label when rendering. */
static const char *audio_rate_P(void)
{
    return PSTR("@47.20KHZ");
}

static void __attribute__((optimize("Os"))) draw_scrolling_spi_line(uint8_t x, uint8_t y, uint8_t width,
                                    uint32_t base, uint8_t len,
                                    const char *fallback_P,
                                    scroll_state_t *state)
{
    char chunk[9u];
    const uint8_t use_fallback = (uint8_t)(len == 0u);
    if(use_fallback) len = (uint8_t)strlen_P(fallback_P);
    const uint8_t text_len = len;
    const uint8_t show_rate = base==UR_RADIO_STATUS_BASE && status_has_bit_depth && len;
    if(show_rate)len=(uint8_t)(len+10u); /* Space and live rate. */
    const uint8_t cycle = len > width ? (uint8_t)(len + RADIO_SCROLL_GAP) : 0u;
    if(!scroll_paint(state,len,width))return;
    ui_stage(y);

    for(uint8_t base_out = 0u; base_out < width; base_out += 8u){
        uint8_t count = (uint8_t)(width - base_out);
        if(count > 8u) count = 8u;
        memset(chunk, ' ', count);
        uint8_t out = 0u;
        uint8_t pos = (uint8_t)(base_out + (cycle ? state->offset : 0u));
        if(cycle) while(pos >= cycle) pos = (uint8_t)(pos - cycle);
        while(out < count){
            if(show_rate && pos>=text_len && pos<len){
                chunk[out++] = pos==text_len ? ' ' : (char)pgm_read_byte(audio_rate_P()+pos-text_len-1u);
                ++pos;
            }else if(pos < text_len){
                uint8_t run = (uint8_t)(text_len - pos);
                if(run > (uint8_t)(count - out)) run = (uint8_t)(count - out);
                if(use_fallback){
                    for(uint8_t i = 0u; i < run; ++i)
                        chunk[out + i] = (char)pgm_read_byte(fallback_P + pos + i);
                }else{
                    SpiRamReadInto(ur_radio_spi_bank(base + pos),
                                   ur_radio_spi_offset(base + pos),
                                   (uint8_t *)chunk + out, run);
                    for(uint8_t i = 0u; i < run; ++i){
                        const uint8_t c = (uint8_t)chunk[out + i];
                        if(c < 32u || c >= 127u) chunk[out + i] = ' ';
                    }
                }
                out = (uint8_t)(out + run);
                pos = (uint8_t)(pos + run);
            }else{
                if(!cycle) break;
                uint8_t run = (uint8_t)(cycle - pos);
                if(run > (uint8_t)(count - out)) run = (uint8_t)(count - out);
                out = (uint8_t)(out + run);
                pos = (uint8_t)(pos + run);
            }
            if(cycle && pos >= cycle) pos = 0u;
        }
        chunk[count] = 0;
        PrintRam((uint8_t)(x + base_out), y, (unsigned char *)chunk);
    }

    ui_commit();
}

static const char *list_name_P(void)
{
    if(list_mode == RADIO_LIST_FAVORITES) return PSTR("FAVORITES");
    if(list_mode == RADIO_LIST_RECENT) return PSTR("RECENT");
    if(list_mode == RADIO_LIST_TRACKS) return PSTR("TRACKS");
    if(list_mode == RADIO_LIST_CURATED) return PSTR("CURATED");
    return (radio_text_shared_62+0);
}

static void draw_status(void)
{
    /* The RX fault is sticky until UART reset: announce its first detection
     * once per link, rather than redisplaying old history every UI refresh. */
    uint8_t overflow=radio_rx_faults&1u;
    if(overflow && !rx_overflow_shown){
        audio_notice=2u;audio_notice_frame=client_frame_clock;
    }
    rx_overflow_shown=overflow;
    if((uint16_t)(client_frame_clock-audio_notice_frame)>=180u)audio_notice=0u;
    uint8_t notice=(!network_ui && !primary_network_error && !primary_source_error)?audio_notice:0u;
    if(notice){
        if(notice==notice_paint)return;
        ui_stage(status_row());ui_clear_inside(1u,status_row(),30u);
        Print(1u,status_row(),notice==2u?PSTR("RX OVERFLOW"):PSTR("AUDIO UNDERFLOW"));
        ui_commit();status_scroll.divider=255u;
    }else draw_scrolling_spi_line(1u,status_row(),30u,UR_RADIO_STATUS_BASE,status_length,PSTR("READY"),&status_scroll);
    notice_paint=notice;
}

#include "radio_mode3_ui.h"

static void refresh_waiting_ui(void)
{
    if(network_ui==4u)return; /* The RAM-failure screen uses only ROM/VRAM. */
    static uint8_t last_frame;
    uint8_t frame = GetVsyncCounter();
    if((uint8_t)(frame - last_frame) < 8u) return;
    last_frame = frame;
    if(network_background){refresh_ui();return;}
    /* Blocking bootstrap/recovery loops do not reach the main UI refresh.
     * Refresh only these lines, preserving their action prompt and raw UART. */
    draw_scrolling_line(1u,3u,30u,station_text,station_unknown,&station_scroll);
    service_audio_bank();
    draw_scrolling_spi_line(1u,5u,30u,UR_RADIO_METADATA_BASE,metadata_length,metadata_unknown,&metadata_scroll);
    service_audio_bank();
    draw_status();
}

static void reset_runtime_workspace(void)
{
    wall_clock.hour=255u;wall_clock.age=29u;
    wall_clock.subframe=0u;wall_clock.frame=GetVsyncCounter();
    memset(&radio_workspace, 0, sizeof(radio_workspace));
    ur_room_parser_init(&room_parser, room_message, NULL);
    reset_scroll(&station_scroll);
    reset_scroll(&metadata_scroll);
    status_length = status_has_bit_depth = 0u;
    metadata_length = 0u;
    metadata_hash = 0u;
}

static void silence_for_boot(void)
{
    paused = 1u;
    streaming_requested = 0u;
    jitter_reset();
    fill_silence_bank(0u);
    fill_silence_bank(1u);
    fill_silence_bank(2u);
}

static const char *boot_file_name(radio_boot_target_t target)
{
    return target == RADIO_BOOT_TARGET_UZESPY ? PSTR("UZESPY.UZE") : PSTR("UN_TOOL.UZE");
}

static void show_boot_error(radio_boot_error_t error, radio_boot_target_t target)
{
    /* Rebuild parser/UI state before resuming normal Radio service. */
    reset_runtime_workspace();
    draw_ui();
    /* One message per error; the station line names the file. */
    switch(error){
        case RADIO_BOOT_ERROR_SD:
            set_status_P(PSTR("SD CARD OR FAT FILESYSTEM ERROR"));
            set_metadata_text_P(PSTR("CHECK THE SD CARD, THEN PRESS A/B"));
            break;
        case RADIO_BOOT_ERROR_NOT_FOUND:
            set_status_P(PSTR("FILE NOT FOUND IN SD ROOT"));
            set_metadata_text_P(PSTR("COPY IT TO THE SD ROOT; PRESS A/B"));
            break;
        case RADIO_BOOT_ERROR_READ:
            set_status_P(PSTR("FAILED TO READ THE FILE"));
            set_metadata_text_P(PSTR("CHECK OR REPLACE THE FILE; PRESS A/B"));
            break;
        case RADIO_BOOT_ERROR_BAD_UZE:
            set_status_P(PSTR("FILE HAS AN INVALID HEADER"));
            set_metadata_text_P(PSTR("EXPECTED A PACKED UZEBOX IMAGE; PRESS A/B"));
            break;
        default:
            set_status_P(PSTR("BOOT REQUEST FAILED"));
            break;
    }
    set_station_text_P(boot_file_name(target));
    refresh_ui();
    ui_clear_inside(1u, RADIO_HELP_ROW, 30u);
    Print(2u, RADIO_HELP_ROW, PSTR("PRESS A/B/START/SELECT TO RETURN"));
    buttons_old = radio_input_buttons();
    input_button_hits=0u;
    network_ui=3u;
    draw_ui();
    refresh_ui();
}

static void boot_sd_utility(radio_boot_target_t target, uint8_t reason)
{
    sdc_struct_t sd;
    uint32_t cluster;
    radio_boot_error_t error = RADIO_BOOT_ERROR_NONE;

    silence_for_boot();
    set_status_P(PSTR("LOADING FROM SD ROOT"));
    set_station_text_P(boot_file_name(target));
    set_metadata_text_P(PSTR("DO NOT REMOVE POWER OR THE SD CARD"));
    refresh_ui();
    ui_clear_inside(1u, RADIO_HELP_ROW, 30u);
    Print(2u, RADIO_HELP_ROW, target == RADIO_BOOT_TARGET_UZESPY
                      ? PSTR("LOCATING UZESPY UPDATER...")
                      : PSTR("LOCATING SETUP UTILITY..."));


    /* This handoff has stopped the network. Borrow the UART allocation with
     * RX disabled; the PCM banks and all audio/video interrupts remain live. */
    uint8_t saved_uart_control;
    uint8_t *boot_sector=RadioUartBorrowForSd(&saved_uart_control);
    if(target != RADIO_BOOT_TARGET_UZESPY){
        /* Tell UN_TOOL which setup step failed and how to come back. The
         * sector buffer is free until FS_Init, so no stack is used. */
        memcpy_P(boot_sector+UZ_BOOT_HANDOFF_SIZE,PSTR("UN_RADIOUZE"),UZ_BOOT_HANDOFF_TARGET_LEN);
        uz_boot_handoff_build(boot_sector,reason,boot_sector+UZ_BOOT_HANDOFF_SIZE);
        SpiRamSeqWriteStart(UZ_BOOT_HANDOFF_BANK,UZ_BOOT_HANDOFF_ADDR);
        for(uint8_t i=0u;i<UZ_BOOT_HANDOFF_SIZE;++i)SpiRamSeqWriteU8(boot_sector[i]);
        SpiRamSeqWriteEnd();
    }
    memset(&sd, 0, sizeof(sd));
    sd.bufp = boot_sector;
    if(FS_Init(&sd) != 0u){
        error = RADIO_BOOT_ERROR_SD;
    }else{
        if(target == RADIO_BOOT_TARGET_UZESPY){
            /* FAT 8.3 name is "UZESPY  UZE" (two spaces pad the basename). */
            cluster = FS_Find(&sd,
                ((uint16_t)'U' << 8) | (uint16_t)'Z',
                ((uint16_t)'E' << 8) | (uint16_t)'S',
                ((uint16_t)'P' << 8) | (uint16_t)'Y',
                ((uint16_t)' ' << 8) | (uint16_t)' ',
                ((uint16_t)'U' << 8) | (uint16_t)'Z',
                ((uint16_t)'E' << 8));
        }else{
            /* FAT 8.3 name is "UN_TOOL UZE" (one space pads the basename). */
            cluster = FS_Find(&sd,
                ((uint16_t)'U' << 8) | (uint16_t)'N',
                ((uint16_t)'_' << 8) | (uint16_t)'T',
                ((uint16_t)'O' << 8) | (uint16_t)'O',
                ((uint16_t)'L' << 8) | (uint16_t)' ',
                ((uint16_t)'U' << 8) | (uint16_t)'Z',
                ((uint16_t)'E' << 8));
        }
        if(cluster == 0u){
            error = RADIO_BOOT_ERROR_NOT_FOUND;
        }else{
            FS_Select_Cluster(&sd, cluster);
            if(FS_Read_Sector(&sd) != 0u){
                error = RADIO_BOOT_ERROR_READ;
            }else if(memcmp_P(boot_sector,
                               PSTR("UZEBOX"), 6u) != 0){
                error = RADIO_BOOT_ERROR_BAD_UZE;
            }
        }
    }

    if(error != RADIO_BOOT_ERROR_NONE){
        RadioUartReleaseFromSd(saved_uart_control);
        fill_silence_bank(0u);
        fill_silence_bank(1u);
    fill_silence_bank(2u);
        show_boot_error(error, target);
        paused = 0u;
        return;
    }

    /* FS_Read_Sector does not advance the selected file position; this is the
     * same sequence used by the official BootDemo before Bootld_Request(). */
    Bootld_Request(&sd);
    for(;;) { }
}

static void boot_esp_setup(uint8_t reason)
{
    (void)reason;
    network_request_utility(RADIO_BOOT_TARGET_UNTOOL);
}

static void boot_uzespy(void)
{
    /* UzeSpy owns the official ROM updater. No UNTOOL return record is
     * written: UzeSpy opens normally and lets the user choose/install a ROM. */
    network_request_utility(RADIO_BOOT_TARGET_UZESPY);


}

static void draw_network_recovery(radio_network_result_t result)
{
    draw_changed_ui();
    if(result == RADIO_NET_LOGIN){
        set_status_P(PSTR("ROOM LOGIN RESPONSE FAILED"));
        if(!network_background)set_station_text_P(PSTR("SSL OK; RETRYING ROOM LOGIN"));
    }else if(result == RADIO_NET_PROTOCOL){
        set_status_P(PSTR("UZENET RADIO PROTOCOL MISMATCH"));
        if(!network_background)set_station_text_P(PSTR("UPDATE RADIO CLIENT AND SERVER TOGETHER"));
    }else if(result == RADIO_NET_ESP){
        set_status_P(PSTR("ESP8266 UZENET BOOTSTRAP NOT RESPONDING"));
        if(!network_background)set_station_text_P(PSTR("RUN UNTOOL TO CHECK FIRMWARE AND UART"));
    }else if(result == RADIO_NET_BAUD){
        set_status_P(PSTR("AUDIO BAUD LINK CHECK FAILED"));
        if(!network_background)set_station_text_P(PSTR("INITIAL SSL LOGIN SUCCEEDED; CHECK LIVE UART BAUD"));
    }else if(result == RADIO_NET_WIFI){
        set_status_P(PSTR("WI-FI NOT CONNECTED"));
        if(!network_background)set_station_text_P(PSTR("RETRYING; A: WI-FI SETUP IN UN_TOOL"));
    }else if(result == RADIO_NET_SETUP){
        set_status_P(PSTR("UZENET CERTIFICATE NOT SET UP"));
        if(!network_background)set_station_text_P(PSTR("PRESS A TO SET IT UP IN UN_TOOL"));
    }else{
        /* Wi-Fi and a saved link exist (or the ESP could not say). */
        set_status_P(PSTR("UZENET SERVER NOT ANSWERING"));
        if(!network_background)set_station_text_P(PSTR("RETRYING; A: CHECK LINK IN UN_TOOL"));
    }
    if(network_background){refresh_ui();return;}
    set_metadata_text_P(PSTR("START/A: UNTOOL    B: RETRY ONCE"));
    refresh_ui();
    ui_clear_inside(1u, RADIO_HELP_ROW, 30u);
    Print(2u, RADIO_HELP_ROW, PSTR("A: UN_TOOL   B: RETRY"));
}

#include "radio_network_task.h"

static uint8_t request_list(uint8_t mode)
{
    if(mode == RADIO_LIST_SEARCH){
        if(pgm_read_byte(cfg_search)) return send_search_command();
        list_begin(RADIO_LIST_SEARCH);
        set_status_P(PSTR("PRESS X OR CLICK SEARCH TO ENTER A QUERY"));
        return 1u;
    }
    return send_list_request(mode);
}

static void cycle_list(void)
{
    browser_visible=1u;reset_scroll(&browser_scroll);
    uint8_t next = (uint8_t)(list_mode + 1u);
    if(next >= RADIO_LIST_COUNT) next = RADIO_LIST_FAVORITES;
    if(!request_list(next)) set_status_P(PSTR("LIST REQUEST FAILED"));
}

static void toggle_diagnostics(void)
{
    diagnostics_visible ^= 1u;
    draw_ui();
    if(diagnostics_visible && room_parser.logged_in){
        (void)send_settings_request();
        (void)send_diag_request();
    }
    refresh_ui();
}

static const char vk_row0[] PROGMEM = "1234567890-+=";
static const char vk_row1[] PROGMEM = "QWERTYUIOP[] ";
static const char vk_row2[] PROGMEM = "ASDFGHJKL;'  ";
static const char vk_row3[] PROGMEM = "ZXCVBNM,./   ";

static const char *virtual_row_P(uint8_t row)
{
    if(row == 0u) return vk_row0;
    if(row == 1u) return vk_row1;
    if(row == 2u) return vk_row2;
    return vk_row3;
}

static char virtual_key_char(uint8_t row, uint8_t col)
{
    if(row >= RADIO_VK_ROWS || col >= RADIO_VK_COLS) return 0;
    char c = (char)pgm_read_byte(virtual_row_P(row) + col);
    if(c == ' ') return 0;
    if(c >= 'A' && c <= 'Z') c = (char)(c + ('a' - 'A'));
    return c;
}

static char editor_apply_shift(char c)
{
    switch(c){
    case '1': return '!'; case '2': return '@'; case '3': return '#';
    case '4': return '$'; case '5': return '%'; case '6': return '^';
    case '7': return '&'; case '8': return '*'; case '9': return '(';
    case '0': return ')'; case '-': return '_'; case '=': return '+';
    case '[': return '{'; case ']': return '}'; case ';': return ':';
    case '\'': return '"'; case ',': return '<'; case '.': return '>';
    case '/': return '?'; default: return c;
    }
}

static char editor_key_char(uint8_t row, uint8_t col, uint8_t shifted,
                            uint8_t caps)
{
    char c = virtual_key_char(row, col);
    if(!c) return 0;
    if(c >= 'a' && c <= 'z'){
        if(caps ^ shifted) c = (char)(c - ('a' - 'A'));
    }else if(shifted){
        c = editor_apply_shift(c);
    }
    return c;
}

static void editor_save_rect(void)
{
#if defined(RADIO_FIRMWARE_DEBUG) && RADIO_FIRMWARE_DEBUG
    firmware_debug.pending=0u;
#endif
    modal_visible=1u;
    ui_pointer_hide();
    SpiRamSeqWriteStart(ur_radio_spi_bank(UR_RADIO_HANDOFF_BASE),
                        ur_radio_spi_offset(UR_RADIO_HANDOFF_BASE));
    for(uint8_t y = 0u; y < RADIO_EDITOR_H; ++y)
        for(uint8_t x = 0u; x < RADIO_EDITOR_W; ++x)
            SpiRamSeqWriteU8(GetFont((char)(RADIO_EDITOR_X + x),
                                    (char)(RADIO_EDITOR_Y + y)));
    SpiRamSeqWriteEnd();
}

static void editor_restore_rect(void)
{
    ui_pointer_hide();
    SpiRamSeqReadStart(ur_radio_spi_bank(UR_RADIO_HANDOFF_BASE),
                       ur_radio_spi_offset(UR_RADIO_HANDOFF_BASE));
    for(uint8_t y = 0u; y < RADIO_EDITOR_H; ++y)
        for(uint8_t x = 0u; x < RADIO_EDITOR_W; ++x)
            SetFont((char)(RADIO_EDITOR_X + x), (char)(RADIO_EDITOR_Y + y),
                    SpiRamSeqReadU8());
    SpiRamSeqReadEnd();
    modal_visible=0u;
    pointer_drawn = 0u;
    ui_pointer_show();
}

static uint8_t editor_text_start(uint8_t len, uint8_t cursor)
{
    if(len <= RADIO_EDITOR_TEXT_W) return 0u;
    uint8_t start = cursor >= RADIO_EDITOR_TEXT_W
                  ? (uint8_t)(cursor - RADIO_EDITOR_TEXT_W + 1u) : 0u;
    const uint8_t max_start = (uint8_t)(len - RADIO_EDITOR_TEXT_W);
    if(start > max_start) start = max_start;
    return start;
}

static void editor_draw_text(const char *text, uint8_t len, uint8_t cursor)
{
    const uint8_t start = editor_text_start(len, cursor);
    ui_clear_inside((uint8_t)(RADIO_EDITOR_X + 1u), RADIO_EDITOR_TEXT_Y,
                    (uint8_t)(RADIO_EDITOR_W - 2u));
    ui_clear_inside((uint8_t)(RADIO_EDITOR_X + 1u), RADIO_EDITOR_CURSOR_Y,
                    (uint8_t)(RADIO_EDITOR_W - 2u));
    if(start) PrintChar((uint8_t)(RADIO_EDITOR_X + 1u), RADIO_EDITOR_TEXT_Y, '<');
    for(uint8_t i = 0u; i < RADIO_EDITOR_TEXT_W && (uint8_t)(start + i) < len; ++i)
        PrintChar((uint8_t)(RADIO_EDITOR_TEXT_X + i), RADIO_EDITOR_TEXT_Y,
                  text[start + i]);
    if((uint8_t)(start + RADIO_EDITOR_TEXT_W) < len)
        PrintChar((uint8_t)(RADIO_EDITOR_X + RADIO_EDITOR_W - 2u),
                  RADIO_EDITOR_TEXT_Y, '>');
    const uint8_t cx = (uint8_t)(RADIO_EDITOR_TEXT_X + cursor - start);
    if(cx < RADIO_EDITOR_X + RADIO_EDITOR_W - 1u)
        PrintChar(cx, RADIO_EDITOR_CURSOR_Y, '^');
}

static const uint8_t editor_command_x[6] PROGMEM = {1u,6u,11u,16u,21u,25u};
static const uint8_t editor_command_w[6] PROGMEM = {5u,5u,5u,5u,4u,6u};

static void editor_draw_commands(uint8_t selected_col)
{
    ui_clear_inside((uint8_t)(RADIO_EDITOR_X + 1u), RADIO_EDITOR_COMMAND_Y,
                    (uint8_t)(RADIO_EDITOR_W - 2u));
    Print(1u, RADIO_EDITOR_COMMAND_Y, PSTR(" SPC  DEL  SHFT CAPS OK  CANCEL"));
    if(selected_col < 6u)
        PrintChar(pgm_read_byte(editor_command_x + selected_col),
                  RADIO_EDITOR_COMMAND_Y, '>');
}

static void editor_draw_keys(uint8_t selected_row, uint8_t selected_col,
                             uint8_t shifted, uint8_t caps)
{
    for(uint8_t row = 0u; row < RADIO_VK_ROWS; ++row){
        ui_clear_inside((uint8_t)(RADIO_EDITOR_X + 1u),
                        (uint8_t)(RADIO_VK_Y + row),
                        (uint8_t)(RADIO_EDITOR_W - 2u));
        for(uint8_t col = 0u; col < RADIO_VK_COLS; ++col){
            const uint8_t x = (uint8_t)(RADIO_VK_X + col * RADIO_VK_CELL_W);
            const char c = editor_key_char(row, col, shifted, caps);
            PrintChar(x, (uint8_t)(RADIO_VK_Y + row),
                      selected_row == row && selected_col == col ? '>' : ' ');
            PrintChar((uint8_t)(x + 1u), (uint8_t)(RADIO_VK_Y + row), c ? c : ' ');

        }
    }
    if(selected_row == RADIO_VK_ROWS) editor_draw_commands(selected_col);
    else editor_draw_commands(0xffu);
}

static uint8_t editor_mouse_command(uint8_t *row, uint8_t *col)
{
    if(pointer_y >= RADIO_VK_Y && pointer_y < RADIO_VK_Y + RADIO_VK_ROWS &&
       pointer_x >= RADIO_VK_X && pointer_x < RADIO_VK_X + RADIO_VK_COLS * RADIO_VK_CELL_W){
        *row = (uint8_t)(pointer_y - RADIO_VK_Y);
        *col = (uint8_t)((pointer_x - RADIO_VK_X) / RADIO_VK_CELL_W);
        return 1u;
    }
    if(pointer_y == RADIO_EDITOR_COMMAND_Y){
        for(uint8_t i = 0u; i < 6u; ++i){
            const uint8_t x = pgm_read_byte(editor_command_x + i);
            const uint8_t w = pgm_read_byte(editor_command_w + i);
            if(pointer_x >= x && pointer_x < (uint8_t)(x + w)){
                *row = RADIO_VK_ROWS;
                *col = i;
                return 1u;
            }
        }
    }
    return 0u;
}

static uint8_t text_editor_modal(const char *title_P, char *text,
                               uint8_t capacity) __attribute__((optimize("Os")));
static uint8_t text_editor_modal(const char *title_P, char *text,
                                 uint8_t capacity)
{
    if(!text || capacity < 2u) return 0u;
    uint8_t len = (uint8_t)strlen(text);
    if(len >= capacity){ len = (uint8_t)(capacity - 1u); text[len] = 0; }
    uint8_t cursor = len;
    uint8_t vk_row = 1u;
    uint8_t vk_col = 0u;
    uint8_t shifted = 0u;
    uint8_t caps = 0u;
    uint8_t save = 0u;
    uint8_t dirty_text = 1u;
    uint8_t dirty_keys = 1u;

    uint16_t old = radio_input_buttons();
    input_button_hits=0u;

    editor_save_rect();
    for(uint8_t y=RADIO_EDITOR_Y+1u;y<RADIO_EDITOR_Y+RADIO_EDITOR_H-1u;++y)ui_clear_inside(RADIO_EDITOR_X+1u,y,RADIO_EDITOR_W-2u);
    ui_box(RADIO_EDITOR_X, RADIO_EDITOR_Y, RADIO_EDITOR_W, RADIO_EDITOR_H, title_P);
    editor_draw_text(text, len, cursor);
    editor_draw_keys(vk_row, vk_col, shifted, caps);
    ui_pointer_show();

    for(;;){
        pump_uart();
        service_audio_bank();
        service_stream_feedback();
        radio_input_poll();
        uint8_t hover_row=vk_row,hover_col=vk_col;
        if(editor_mouse_command(&hover_row,&hover_col) && (hover_row!=vk_row || hover_col!=vk_col)){
            vk_row=hover_row;vk_col=hover_col;dirty_keys=1u;
        }
        if(dirty_text){ editor_draw_text(text, len, cursor); dirty_text = 0u; }
        if(dirty_keys){ editor_draw_keys(vk_row, vk_col, shifted, caps); dirty_keys = 0u; }
        ui_pointer_show();

        const uint16_t buttons = radio_input_buttons();
        uint16_t hit = (uint16_t)(buttons & ~old) | radio_input_take_hits();
        old = buttons;
        uint8_t activate = 0u;
        if(hit & (BTN_SELECT | BTN_B)) break;
        if(hit & BTN_START){ save = len != 0u; break; }
        if(hit & BTN_Y){ shifted ^= 1u; dirty_keys = 1u; }
        if(hit & BTN_SL){
            if(ur_text_command(text, capacity, &len, &cursor, UR_EDIT_LEFT)) dirty_text = 1u;
        }
        if(hit & BTN_SR){
            if(ur_text_command(text, capacity, &len, &cursor, UR_EDIT_RIGHT)) dirty_text = 1u;
        }
        if(hit & BTN_X){
            if(ur_text_command(text, capacity, &len, &cursor, UR_EDIT_BACKSPACE)) dirty_text = 1u;
        }

        if(radio_take_mouse_right()) break;
        if(radio_take_mouse_left() || (hit & BTN_A)){
            if(pointer_y == RADIO_EDITOR_TEXT_Y &&
               pointer_x >= RADIO_EDITOR_TEXT_X &&
               pointer_x < RADIO_EDITOR_TEXT_X + RADIO_EDITOR_TEXT_W){
                const uint8_t start = editor_text_start(len, cursor);
                uint8_t target = (uint8_t)(start + pointer_x - RADIO_EDITOR_TEXT_X);
                cursor = target > len ? len : target;
                dirty_text = 1u;
            }else if(editor_mouse_command(&vk_row, &vk_col)){
                dirty_keys = 1u;
                activate = 1u;
            }
        }

        const uint8_t key = radio_take_key();
        if(key){
            if(key >= 32u && key < 127u){
                if(ur_text_insert(text, capacity, &len, &cursor, (char)key)) dirty_text = 1u;
            }else if(key == KB_LEFT){
                if(ur_text_command(text, capacity, &len, &cursor, UR_EDIT_LEFT)) dirty_text = 1u;
            }else if(key == KB_RIGHT){
                if(ur_text_command(text, capacity, &len, &cursor, UR_EDIT_RIGHT)) dirty_text = 1u;
            }else if(key == KB_HOME){
                if(ur_text_command(text, capacity, &len, &cursor, UR_EDIT_HOME)) dirty_text = 1u;
            }else if(key == KB_END){
                if(ur_text_command(text, capacity, &len, &cursor, UR_EDIT_END)) dirty_text = 1u;
            }else if(key == KB_BCKSP){
                if(ur_text_command(text, capacity, &len, &cursor, UR_EDIT_BACKSPACE)) dirty_text = 1u;
            }else if(key == KB_DEL){
                if(ur_text_command(text, capacity, &len, &cursor, UR_EDIT_DELETE)) dirty_text = 1u;
            }else if(key == KB_ENTER){ save = len != 0u; break; }
            else if(key == KB_ESC) break;
        }

        if(activate){
            if(vk_row < RADIO_VK_ROWS){
                const char c = editor_key_char(vk_row, vk_col, shifted, caps);
                if(c && ur_text_insert(text, capacity, &len, &cursor, c)){
                    dirty_text = 1u;
                    shifted = 0u;
                    dirty_keys = 1u;
                }
            }else if(vk_col == 0u){
                if(ur_text_insert(text, capacity, &len, &cursor, ' ')) dirty_text = 1u;
                shifted = 0u; dirty_keys = 1u;
            }else if(vk_col == 1u){
                if(ur_text_command(text, capacity, &len, &cursor, UR_EDIT_BACKSPACE)) dirty_text = 1u;
            }else if(vk_col == 2u){
                shifted ^= 1u; dirty_keys = 1u;
            }else if(vk_col == 3u){
                caps ^= 1u; dirty_keys = 1u;
            }else if(vk_col == 4u){
                save = len != 0u; break;
            }else{
                break;
            }
        }
        radio_wait_vsync_pump();
    }

    if(save) while(len && text[len - 1u] == ' ') text[--len] = 0;
    editor_restore_rect();
    buttons_old = radio_input_buttons();
    input_button_hits=0u;
    return (uint8_t)(save && len != 0u);
}

static void favorite_rename_editor(void)
{
    if(list_mode != RADIO_LIST_FAVORITES || !list_count || streaming_requested ||
       !room_parser.logged_in) return;
    station_show_selected();
    station_text[RADIO_RENAME_MAX] = 0;
    const uint8_t saved = text_editor_modal(PSTR("RENAME FAVORITE"), station_text,
                                              RADIO_EDITOR_CAPACITY);
    if(saved){
        favorite_move_target = list_selected;
        if(!send_favorite_rename(list_selected, station_text))
            set_status_P(PSTR("FAVORITE RENAME FAILED"));
    }else{
        station_show_selected();
    }
    refresh_ui();
}

static void stop_playback(void);

static void search_text_editor(void)
{
    if(!room_parser.logged_in) return;
    /* The editor reuses the SRAM station field. Keep now-playing text in the
     * unused tail of its SPI overlay page, including Info updates mid-edit. */
    spi_text_write_ram(RADIO_EDITOR_STATION_BASE,sizeof(station_text),
                       (const uint8_t*)station_text,strlen(station_text),NULL,NULL);
    search_editing=1u;
    station_text[0] = 0;
    if(pgm_read_byte(cfg_search)){
        uint8_t i = 0u;
        while(i < RADIO_RENAME_MAX){
            char c = (char)pgm_read_byte(cfg_search + i);
            station_text[i++] = c;
            if(!c) break;
        }
        station_text[RADIO_RENAME_MAX] = 0;
    }
    const uint8_t searched = text_editor_modal(PSTR("RADIO BROWSER SEARCH"), station_text,
                                                 RADIO_EDITOR_CAPACITY);
    if(searched){
        if(!send_search_ram(station_text)) set_status_P(PSTR("SEARCH REQUEST FAILED"));
    }
    search_editing=0u;
    SpiRamReadInto(ur_radio_spi_bank(RADIO_EDITOR_STATION_BASE),
                   ur_radio_spi_offset(RADIO_EDITOR_STATION_BASE),
                   (uint8_t*)station_text,sizeof(station_text));
    reset_scroll(&station_scroll);
    refresh_ui();
}

static void play_selected(void)
{
    if(!room_parser.logged_in) return;
    if(list_mode == RADIO_LIST_TRACKS){
        set_status_P(PSTR("TRACK HISTORY IS DISPLAY ONLY"));
        return;
    }
    fade_out_and_clear();
    primary_source_error = 0u;
    paused = 0u;
    stop_requested = 0u;
    browser_visible=0u;
    radio_button_active = 0xffu;
    if(list_count){
        if(!send_play_index(list_selected))
            set_status_P(PSTR("PLAY COMMAND FAILED"));
    }else if(pgm_read_byte(cfg_stream)){
        if(!send_stream_command()) set_status_P((radio_text_shared_121+0));
    }else{
        set_status_P(PSTR("NO STATION SELECTED"));
    }
}

static void stop_playback(void)
{
    fade_out_and_clear();
    if(room_parser.logged_in){
        stop_requested = 1u;
        (void)send_tunnel_short_P(PSTR("Stop"));
    }
    streaming_requested = 0u;
    paused = 0u;
    stream_failure = 0u;
    stall_stage = RADIO_STALL_NONE;
    station_show_selected();
}

static void perform_pending_action(void)
{
    const uint8_t action = pending_action;
    if(action == RADIO_ACTION_NONE) return;
    pending_action = RADIO_ACTION_NONE;

    if(action == RADIO_ACTION_PLAY_SELECTED){play_selected();return;}
    if(action == RADIO_ACTION_FAVORITES){
        if(!request_list(RADIO_LIST_FAVORITES))
            set_status_P((radio_text_favorites_failed+0));
        return;
    }
    if(action == RADIO_ACTION_RESUME_LAST){
        if(!send_resume_last())
            pending_action = RADIO_ACTION_RECONNECT_NETWORK;
        return;
    }
    if(action == RADIO_ACTION_RECONNECT_NETWORK){
        /* The service probe failed. Do not spend another AT timeout trying
         * to restore baud on an unresponsive ESP. Reset restores its saved
         * UART/TLS profile; buffered PCM keeps playing during the task. */
        radio_boot_attempted=0u;radio_fast_baud=0u;
        network_begin(1u);
    }
}

static void service_stream_recovery(void)
{
    /* perform_pending_action can hand UART ownership to network_begin in
     * this same main-loop iteration. The expired old Ping must not schedule
     * another reconnect while that network task is already running. */
    if(network_ui || !streaming_requested || paused ||
       pending_action != RADIO_ACTION_NONE)
        return;

    const uint16_t audio_age = (uint16_t)(client_frame_clock - last_audio_tick);
    if(stall_stage == RADIO_STALL_NONE &&
       radio_recovery_probe_due(audio_age,jitter_count,playback_started,station_connecting,stream_failure)){
        /* First prove Room + sidecar + TLS are alive. A PONG means only the
         * station worker needs restarting; silence/no PONG escalates to link. */
        if(room_parser.logged_in && send_ping()) return;
        pending_action = RADIO_ACTION_RECONNECT_NETWORK;
        return;
    }

    if(stall_stage == RADIO_STALL_PING){
#if defined(RADIO_DIAG_LINK_GRACE_FRAMES) && RADIO_DIAG_LINK_GRACE_FRAMES
        /* Bench comparison: allow the existing Wi-Fi/TLS session to recover
         * without an AVR-forced reset. New audio still cancels this probe. */
        if(!server_pong_received && audio_age<RADIO_DIAG_LINK_GRACE_FRAMES)return;
#endif
        if(server_pong_received){
            /* After a delayed PONG the first queued audio can arrive behind
             * it. Allow that traffic to clear the probe before killing its
             * source worker and discarding the useful buffer. */
            if((uint16_t)(client_frame_clock-recovery_tick)<RADIO_STALL_PONG_GRACE_FRAMES)return;
            if(!radio_recovery_restart_due(audio_age,jitter_count,stream_failure))return;
            server_pong_received = 0u;
            if(send_restart()) return;
            pending_action = RADIO_ACTION_RECONNECT_NETWORK;
            return;
        }
        if((uint16_t)(client_frame_clock - recovery_tick) >= radio_recovery_pong_frames(jitter_count))
            pending_action = RADIO_ACTION_RECONNECT_NETWORK;
        return;
    }

    if(stall_stage == RADIO_STALL_RESTART &&
       (uint16_t)(client_frame_clock-recovery_tick) >= RADIO_STALL_NETWORK_FRAMES)
        pending_action = RADIO_ACTION_RECONNECT_NETWORK;
}

static void play_radio_button(uint8_t slot)
{
    if(network_ui){
        if(network_background && slot<radio_button_count && preset_lengths[slot]){
            queued_preset=slot;preset_focus=slot;
            set_status_P(PSTR("PRESET SELECTED; RECONNECTING"));
        }
        return;
    }
    if(!room_parser.logged_in) return;
    if(slot >= radio_button_count){
        set_status_P(PSTR("RADIO BUTTONS NOT READY"));
        return;
    }
    fade_out_and_clear();
    if(send_button_play(slot)){
        radio_button_active = slot;
    }else{
        radio_button_active = 0xffu;
        set_status_P(PSTR("RADIO BUTTON FAILED"));
    }
}

static void assign_radio_button(uint8_t slot)
{
    if(!room_parser.logged_in || slot >= RADIO_BUTTON_COUNT) return;
    uint8_t ok;
    if(streaming_requested && !browser_visible) ok = send_button_set_current(slot);
    else if(list_mode == RADIO_LIST_TRACKS){
        set_status_P(PSTR("TRACK HISTORY CANNOT BE A RADIO BUTTON"));
        return;
    }else ok = send_button_set_selected(slot);
    if(!ok) set_status_P(PSTR("RADIO BUTTON ASSIGN FAILED"));
}

static void radio_button_assign_modal(void)
{
    if(!room_parser.logged_in) return;
    uint8_t chosen = 0xffu;
    uint16_t old = radio_input_buttons();
    input_button_hits=0u;

    editor_save_rect();
    for(uint8_t y=RADIO_EDITOR_Y+1u;y<RADIO_EDITOR_Y+RADIO_EDITOR_H-1u;++y)ui_clear_inside(RADIO_EDITOR_X+1u,y,RADIO_EDITOR_W-2u);
    ui_box(RADIO_EDITOR_X, RADIO_EDITOR_Y, RADIO_EDITOR_W, RADIO_EDITOR_H,
           PSTR("ASSIGN PRESET"));
    Print(2u,8u,PSTR("[1]       [2]       [3]"));
    Print(2u,10u,PSTR("[4]       [5]       [6]"));
    Print(2u, 12u, PSTR("CHOOSE A PRESET TO REPLACE"));
    Print(2u, 14u, PSTR("START / SELECT: CANCEL"));

    for(;;){
        pump_uart();
        service_audio_bank();
        service_stream_feedback();
        radio_input_poll();
        const uint16_t buttons = radio_input_buttons();
        const uint16_t hit = (uint16_t)(buttons & ~old) | radio_input_take_hits();
        old = buttons;
        if(hit & (BTN_START | BTN_SELECT)) break;
        if((hit & BTN_A) || radio_take_mouse_left()){
            if((pointer_y==8u || pointer_y==10u) && pointer_x>=2u && pointer_x<=24u){
                uint8_t col=(pointer_x-2u)/10u;
                if(col<3u)chosen=(pointer_y==10u?3u:0u)+col;
            }
        }
        if(hit & BTN_B) chosen = 1u;
        else if(hit & BTN_X) chosen = 2u;
        else if(hit & BTN_Y) chosen = 3u;
        else if(hit & BTN_SL) chosen = 4u;
        else if(hit & BTN_SR) chosen = 5u;
        if(radio_take_mouse_right()) break;
        const uint8_t key = radio_take_key();
        if(key == KB_ESC) break;
        if(key >= '1' && key <= '6') chosen = (uint8_t)(key - '1');
        if(chosen != 0xffu){
            assign_radio_button(chosen);
            break;
        }
        radio_wait_vsync_pump();
    }
    editor_restore_rect();
    buttons_old = radio_input_buttons();
    input_button_hits=0u;
}

static uint16_t keyboard_button_bits(uint8_t key)
{
    if(key == KB_UP) return BTN_UP;
    if(key == KB_DOWN) return BTN_DOWN;
    if(key == KB_LEFT) return BTN_LEFT;
    if(key == KB_RIGHT) return BTN_RIGHT;
    if(key == KB_ENTER) return BTN_START;
    if(key == KB_SPACE) return BTN_START;
    if(key == KB_TAB) return BTN_SELECT;
    if(key == KB_ESC) return BTN_B;
    /* Delete is not a destructive main-screen shortcut. */
    return 0u;
}

static void mouse_save_action(void)
{
    if(!room_parser.logged_in) return;
    if((list_mode == RADIO_LIST_SEARCH || list_mode == RADIO_LIST_CURATED) && list_count)
        (void)send_favorite_add(list_selected);
    else if(streaming_requested) return;
    else if(list_mode == RADIO_LIST_FAVORITES && list_count)
        favorite_rename_editor();
    else if(list_mode == RADIO_LIST_FAVORITES)
        (void)send_favorite_restore();
    else if(list_mode == RADIO_LIST_TRACKS)
        (void)send_tunnel_short_P(PSTR("TrackClear"));
}

static void __attribute__((optimize("Os"))) mouse_primary_action(void)
{
    if(pointer_y==footer_row()){
        uint8_t action=footer_action();
        if(action==1u){browser_visible^=1u;diagnostics_visible=0u;draw_ui();}
        else if(action==2u){search_text_editor();browser_visible=1u;draw_ui();}
        else if(action==3u)toggle_diagnostics();
        return;
    }
    if(diagnostics_visible){
        if(mode3_button_hit(2u,3u,28u)){boot_esp_setup(0u);}
        else if(mode3_button_hit(14u,6u,17u)){preference_policy=(preference_policy+1u)%7u;(void)send_policy(preference_policy);}
        else if(mode3_button_hit(19u,7u,12u)){preference_tone=(preference_tone+1u)%3u;(void)send_tone(preference_tone);}
        else if(mode3_button_hit(19u,8u,12u)){set_status_P(PSTR("47.20KHZ AUTO 1-4 BIT"));}
        else if(mode3_button_hit(23u,9u,8u)){preference_normalize^=1u;(void)send_normalize(preference_normalize);}
        else if(mode3_button_hit(23u,RADIO_SETTINGS_RESUME_ROW,8u)){preference_auto_resume^=1u;(void)send_auto_resume(preference_auto_resume);}
        else if(pointer_y==RADIO_SETTINGS_UPDATE_ROW && rom_update_status==UR_UPDATER_CHECK_UPDATE) boot_uzespy();
        return;
    }
    if(browser_visible){
        if(pointer_x<1u || pointer_x>30u)return;
        if(mode3_button_hit(1u,3u,14u)){cycle_list();draw_ui();return;}
        if(pointer_y==4u && list_mode==RADIO_LIST_CURATED){
            curated_genre_index=pointer_x<16u?(curated_genre_index?curated_genre_index-1u:RADIO_CURATED_GENRES-1u):(curated_genre_index+1u)%RADIO_CURATED_GENRES;
            (void)request_list(RADIO_LIST_CURATED);return;
        }
        if(pointer_y==RADIO_BROWSER_NAV_ROW && list_count){
            if(mode3_button_hit(1u,RADIO_BROWSER_NAV_ROW,14u))list_selected=list_selected?list_selected-1u:0u;
            else if(mode3_button_hit(16u,RADIO_BROWSER_NAV_ROW,15u) && list_selected+1u<list_count)++list_selected;
            station_show_selected();return;
        }
        if(pointer_y>=RADIO_LIST_FIRST_ROW && pointer_y<RADIO_LIST_FIRST_ROW+RADIO_LIST_VISIBLE_ROWS){
            uint8_t index=list_view_top()+pointer_y-RADIO_LIST_FIRST_ROW;
            if(index<list_count){if(index==list_selected)play_selected();else{list_selected=index;station_show_selected();reset_scroll(&browser_scroll);}}
        }
        if(pointer_y==RADIO_BROWSER_ACTION_ROW){if(pointer_x<10u)play_selected();else if(pointer_x<19u)mouse_save_action();else radio_button_assign_modal();}
        return;
    }
    uint8_t slot=button_pointer_slot();
    if(slot!=0xffu){preset_focus=slot;reset_scroll(&preset_scroll);play_radio_button(slot);return;}
    if(pointer_y>=RADIO_PLAYER_CONTROL_ROW && pointer_y<RADIO_PLAYER_CONTROL_ROW+2u &&
       pointer_x>=1u && pointer_x<=20u){
        uint8_t action=(pointer_x-1u)/2u;
        transport_pressed=action;transport_pressed_frame=GetVsyncCounter();draw_transport();
        if(action==0u || action==4u){
            uint8_t count=radio_button_count;if(count>RADIO_BUTTON_COUNT)count=RADIO_BUTTON_COUNT;
            if(count){
                uint8_t next=radio_button_active<count?radio_button_active:preset_focus;
                if(next>=count)next=0u;
                /* Skip unassigned slots; wrap through the user's preset order. */
                for(uint8_t i=0u;i<count;++i){
                    next=action==0u?(next?next-1u:count-1u):(next+1u<count?next+1u:0u);
                    if(preset_lengths[next]){preset_focus=next;reset_scroll(&preset_scroll);play_radio_button(next);break;}
                }
            }
        }else if(action==1u || action==2u){
            if(streaming_requested){
                paused=action==1u;audio_gain_target=paused?0u:RADIO_GAIN_MAX;
                (void)send_tunnel_short_P(paused?(radio_text_pause+0):(radio_text_resume+0));
            }else if(action==2u)play_radio_button(preset_focus);
        }else if(action==3u)stop_playback();
        else if(action==5u){browser_visible=1u;draw_ui();}
        else if(action==6u || action==7u){
            preference_volume=action==6u?(preference_volume>=10u?preference_volume-10u:0u):
                (preference_volume<=140u?preference_volume+10u:150u);
            (void)send_volume(preference_volume);
        }else{
            /* The same port-mask tint used by UzeMOD/Uze2A03. No pixel work. */
            static const uint8_t skins[] PROGMEM={255u,63u,199u,248u,7u,56u,192u};
            uint8_t skin=0u;
            while(skin<sizeof(skins)-1u && pgm_read_byte(skins+skin)!=DDRC)++skin;
            skin=action==8u?(skin?skin-1u:sizeof(skins)-1u):(skin+1u)%sizeof(skins);
            DDRC=pgm_read_byte(skins+skin);
        }
    }
}

static uint8_t __attribute__((optimize("Os"))) handle_keyboard_shortcut(uint8_t key)
{
    if(!key) return 0u;
    const uint8_t modifiers = KeyboardGetModifiers();

    if(key == KB_F5 || ((modifiers & KB_FLAG_CTRL) && (key == 'r' || key == 'R'))){
        if(streaming_requested){
            (void)send_tunnel_short_P((radio_text_shared_42+0));
            (void)send_diag_request();
        }else if(!request_list(list_mode)){
            set_status_P(PSTR("REFRESH FAILED"));
        }
        return 1u;
    }

    if(!diagnostics_visible && (modifiers & KB_FLAG_CTRL) && key >= '1' && key <= '6'){
        assign_radio_button((uint8_t)(key - '1'));
        return 1u;
    }

    if(key == KB_LEFT || key == KB_RIGHT || key == KB_UP || key == KB_DOWN){
        const int8_t step = (modifiers & KB_FLAG_SHIFT)
                          ? (int8_t)(RADIO_MOUSE_CELL_STEP * 5)
                          : (int8_t)RADIO_MOUSE_CELL_STEP;
        if(!keyboard_pointer_mode){
            mouse_cell_accum_x = 0;
            mouse_cell_accum_y = 0;
        }
        keyboard_pointer_mode = 1u;
        pointer_enabled = 1u;
        if(key == KB_LEFT) ui_pointer_move((int8_t)-step, 0);
        else if(key == KB_RIGHT) ui_pointer_move(step, 0);
        else if(key == KB_UP) ui_pointer_move(0, (int8_t)-step);
        else ui_pointer_move(0, step);
        return 1u;
    }

    if(!(modifiers & KB_FLAG_CTRL)) return 0u;

    if(key == 'f' || key == 'F'){
        if(!streaming_requested && !request_list(RADIO_LIST_FAVORITES))
            set_status_P((radio_text_favorites_failed+0));
        return 1u;
    }
    if(key == 'l' || key == 'L'){
        if(!streaming_requested) cycle_list();
        return 1u;
    }
    if(key == 's' || key == 'S'){
        mouse_save_action();
        return 1u;
    }
    if(key == 'd' || key == 'D'){
        if(!streaming_requested && list_mode == RADIO_LIST_FAVORITES && list_count &&
           room_parser.logged_in)
            (void)send_favorite_delete(list_selected);
        return 1u;
    }
    if(key == 'p' || key == 'P'){
        if(streaming_requested){
            paused ^= 1u;
            audio_gain_target = paused ? 0u : RADIO_GAIN_MAX;
            if(room_parser.logged_in)
                (void)send_tunnel_short_P(paused ? (radio_text_pause+0) : (radio_text_resume+0));
        }else play_selected();
        return 1u;
    }
    if(key == 't' || key == 'T'){
        toggle_diagnostics();
        return 1u;
    }
    return 0u;
}


#include "radio_ssl_fault.h"

#if RADIO_HARDWARE_BENCH
#include "radio_hardware_bench.h"
#endif

#if defined(RADIO_THROUGHPUT_BENCH) && RADIO_THROUGHPUT_BENCH
#include "radio_throughput_bench.h"
#endif

int __attribute__((optimize("Os"))) main(void)
{
    SetTileTable((const char*)radio_mode3_tiles);
    SetFontTilesIndex(0u);
    SetSpritesTileTable((const char*)radio_mode3_tiles);
    sprites[0].tileIndex=RADIO_TILE_CURSOR;
    sprites[0].flags=SPRITE_OFF;

#if defined(RADIO_THROUGHPUT_BENCH) && RADIO_THROUGHPUT_BENCH
    radio_throughput_bench();
    return 0;
#endif

    #if RADIO_HARDWARE_BENCH
    radio_hardware_bench();
    return 0;
    #endif

    reset_runtime_workspace();
#if defined(RADIO_STREAM_DIAGNOSTICS) && RADIO_STREAM_DIAGNOSTICS
    UzenetBootOpenDefault();radio_stream_boot_marker(0u,0u);
#endif
    SetUserPostVsyncCallback(&radio_vsync_keyboard_poll);
    uint8_t ram_banks=radio_spi_initialize_128k()?2u:0u;
#if defined(RADIO_STREAM_DIAGNOSTICS) && RADIO_STREAM_DIAGNOSTICS
    radio_stream_boot_marker(1u,ram_banks);
#endif
    if(ram_banks>=2u){
        button_cache_clear();
        set_status_P(PSTR("BOOTING"));
        set_metadata_text((const uint8_t *)"", 0u);
    }
    jitter_reset();
    reset_scroll(&station_scroll);
    reset_scroll(&metadata_scroll);
    list_mode = RADIO_LIST_FAVORITES;
    curated_genre_index = 0u;
    audio_gain = 0u;
    audio_gain_target = 0u;
    radio_fast_baud = 0u;
    radio_boot_attempted = 0u;
    rom_update_status = RADIO_UPDATE_UNKNOWN;

    /* The custom mixer initializes mix_buf/mix_pos/mix_bank in .init6, before
       uzeboxCore enables interrupts.  Do not rewrite its live pointer here. */
    last_safe_bank = 0xFFu;
    audio_ring_epoch=0xffu;

    if(ram_banks<2u)network_ui=4u;
    draw_ui();
    if(ram_banks>=2u)network_begin(0u);
#if defined(RADIO_STREAM_DIAGNOSTICS) && RADIO_STREAM_DIAGNOSTICS
    if(ram_banks<2u)radio_stream_boot_marker(2u,ram_banks);
#endif

    const uint8_t ram_failure_frame = GetVsyncCounter();
    uint8_t last_ui_frame = ram_failure_frame;
    wall_clock.frame=last_ui_frame;
    last_feedback_frame = last_ui_frame;
    buttons_old = radio_input_buttons();
    input_button_hits=0u;
    for(;;){
        pump_uart();
        service_audio_bank();
        if(playback_notice){
            playback_notice=0u;
            if(!network_ui && !primary_network_error && !primary_source_error)
                set_playing_status();
        }
#if defined(RADIO_SSL_FAULT_PHASE) && RADIO_SSL_FAULT_PHASE
        if(!radio_ssl_fault_uart_busy())network_poll();
        radio_ssl_fault_poll();
#else
        network_poll();
#endif
        if(!network_ui){perform_pending_action();service_stream_recovery();}
        service_firmware_debug();
        uint8_t clock_changed=ur_wallclock_tick(&wall_clock,GetVsyncCounter());
        if(clock_changed){
            if(!wall_clock.second)draw_clock();
            if(!network_ui && capabilities_received && (clock_changed&2u))
                (void)send_tunnel_short_P(PSTR("Time"));
        }

        uint16_t buttons = radio_input_buttons();
        if(transport_pressed!=0xffu && !mouse_left && !(buttons&BTN_A) &&
           GetVsyncCounter()!=transport_pressed_frame){
            transport_pressed=0xffu;
            if(!network_ui && !browser_visible && !diagnostics_visible && !modal_visible)draw_transport();
        }
        uint16_t hit = (uint16_t)(buttons & ~buttons_old) | radio_input_take_hits();
        buttons_old = buttons;
        uint8_t key = radio_take_key();
        if(network_ui){
            if(key==KB_LEFT || key==KB_RIGHT || key==KB_UP || key==KB_DOWN)
                (void)handle_keyboard_shortcut(key);
            uint8_t click=radio_take_mouse_left();
            uint8_t right=radio_take_mouse_right();
            if(key==KB_ENTER || key==KB_SPACE)click=1u;
            if(hit&BTN_A)click=1u;
            uint8_t footer=footer_action();
            if(network_background){
                if(key>='1' && key<='6')play_radio_button(key-'1');
                if(click){uint8_t slot=button_pointer_slot();if(slot!=0xffu)play_radio_button(slot);}
                refresh_waiting_ui();ui_pointer_show();continue;
            }
            if(network_ui!=4u){
                if(network_ui==3u){
                    if(click && footer==2u)
                        network_request_utility(network_utility_target);
                    else if(click || right || (hit&(BTN_B|BTN_START|BTN_SELECT))){
                        network_begin(network_reconnecting);
                    }
                }else if((click && footer==2u) || (hit&BTN_B) || key=='r' || key=='R'){
                    DDRD&=(uint8_t)~_BV(PD3);
                    radio_boot_attempted=0u;radio_fast_baud=0u;
                    network_begin(network_reconnecting);
                }else if((click && footer==1u) || (hit&BTN_START) ||
                         (network_ui==2u && (hit&BTN_A))){
                    network_request_utility(RADIO_BOOT_TARGET_UNTOOL);
                }
            }
            refresh_waiting_ui();
            ui_pointer_show();
            /* Match the other SPI-RAM players' four-second startup retry.
             * Keep the normal cooperative UI and interrupts running until
             * the kernel performs its watchdog soft reset. */
            if(network_ui==4u &&
               (uint8_t)(GetVsyncCounter()-ram_failure_frame)>=240u)
                SoftReset();
            continue;
        }
        if(handle_keyboard_shortcut(key)) key = 0u;
        if(diagnostics_visible && rom_update_status == UR_UPDATER_CHECK_UPDATE &&
           (key == 'u' || key == 'U')){
            boot_uzespy();
            key = 0u;
        }
        if(!diagnostics_visible && key >= '1' && key <= '6'){
            play_radio_button((uint8_t)(key - '1'));
            key = 0u;
        }
        if(key == KB_F1){
            toggle_diagnostics();
            key = 0u;
        }else if(keyboard_pointer_mode && (key == KB_ENTER || key == KB_SPACE)){
            mouse_primary_action();
            key = 0u;
        }else if(key == '/' && !diagnostics_visible){
            search_text_editor();
            key = 0u;
        }else if(key == KB_HOME && !diagnostics_visible &&
                 list_count){
            list_selected = 0u;
            station_show_selected();
            key = 0u;
        }else if(key == KB_END && !diagnostics_visible &&
                 list_count){
            list_selected = (uint8_t)(list_count - 1u);
            station_show_selected();
            key = 0u;
        }
        /* The web keyboard can also drive the virtual joypad. Its serial
         * keyboard event may arrive many frames after the joypad edge. Only
         * suppress duplicates across sources; repeated joypad presses and
         * standalone keyboard repeats remain responsive. */
        static uint16_t recent_pad, recent_key;
        static uint8_t pad_frame, key_frame;
        const uint8_t input_now=GetVsyncCounter();
        if((uint8_t)(input_now-pad_frame)>=30u) recent_pad=0u;
        if((uint8_t)(input_now-key_frame)>=30u) recent_key=0u;
        uint16_t key_hit=keyboard_button_bits(key);
        const uint16_t pad_hit=hit;
        if((uint8_t)(input_now-key_frame)<30u) hit &= (uint16_t)~recent_key;
        if(pad_hit){recent_pad=pad_hit;pad_frame=input_now;}
        key_hit &= (uint16_t)~buttons;
        if((uint8_t)(input_now-pad_frame)<30u) key_hit &= (uint16_t)~recent_pad;
        if(key_hit){recent_key=key_hit;key_frame=input_now;}
        hit |= key_hit;
        hit &= (uint16_t)~(BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT);
        if(hit & BTN_A){mouse_primary_action();hit &= (uint16_t)~BTN_A;}

        if(pointer_enabled && browser_visible && !diagnostics_visible &&
           pointer_y >= RADIO_LIST_FIRST_ROW &&
           pointer_y < RADIO_LIST_FIRST_ROW + RADIO_LIST_VISIBLE_ROWS){
            const uint8_t row = (uint8_t)(pointer_y - RADIO_LIST_FIRST_ROW);
            const uint8_t index = (uint8_t)(list_view_top() + row);
            if(index < list_count && index != list_selected){
                list_selected = index;
                station_show_selected();
            }
        }
        if(radio_take_mouse_left()) mouse_primary_action();
        if(radio_take_mouse_right()){
            if(diagnostics_visible) toggle_diagnostics();
            else{
                const uint8_t slot = button_pointer_slot();
                if(slot != 0xffu) assign_radio_button(slot);
                else if(streaming_requested) stop_playback();
                else cycle_list();
            }
        }

        /* Controller-only access to the two mouse/keyboard-oriented tools. */
        if((hit & BTN_SL) && !diagnostics_visible){
            browser_visible^=1u;draw_ui();
            hit &= (uint16_t)~BTN_SL;
        }
        if((hit & BTN_SR) && !diagnostics_visible && streaming_requested){
            radio_button_assign_modal();
            hit &= (uint16_t)~BTN_SR;
        }
        if((hit & BTN_SR) && !diagnostics_visible && !streaming_requested){
            mouse_save_action();
            hit &= (uint16_t)~BTN_SR;
        }
        if((hit & BTN_SR) && diagnostics_visible &&
           rom_update_status == UR_UPDATER_CHECK_UPDATE){
            boot_uzespy();
            hit &= (uint16_t)~BTN_SR;
        }

        if(diagnostics_visible){
            if(room_parser.logged_in){
                if(hit & BTN_SL){
                    spectrum_limit = spectrum_limit==60u ? 30u : spectrum_limit==30u ? 15u : spectrum_limit==15u ? 0u : 60u;
                    (void)send_buffer_report();
                }
                if(hit & BTN_Y){
                    preference_tone = preference_tone >= RADIO_TONE_BRIGHT
                                    ? RADIO_TONE_FLAT : (uint8_t)(preference_tone + 1u);
                    (void)send_tone(preference_tone);
                }
                if(hit & BTN_START){
                    preference_auto_resume ^= 1u;
                    (void)send_auto_resume(preference_auto_resume);
                }
            }
            if(hit & (BTN_SELECT | BTN_X | BTN_B)) toggle_diagnostics();
        }else{
            if(hit & BTN_START){
                if(streaming_requested){
                    paused ^= 1u;
                    audio_gain_target=paused ? 0u : RADIO_GAIN_MAX;
                    if(room_parser.logged_in)
                        (void)send_tunnel_short_P(paused ? (radio_text_pause+0) : (radio_text_resume+0));
                }else play_selected();
            }
            if(hit & BTN_B) stop_playback();
            if(hit & BTN_X){browser_visible=1u;search_text_editor();draw_ui();}
            if(hit & BTN_Y){cycle_list();draw_ui();}
            if(hit & BTN_SELECT) toggle_diagnostics();
        }

        {
            uint8_t now = GetVsyncCounter();
            service_stream_feedback();
            if(list_loading && (uint16_t)(client_frame_clock-list_since)>=3600u){
                list_loading=0u;list_failed=1u;list_dirty=1u;
                set_status_P(PSTR("STATION LIST TIMED OUT; RETRY SEARCH"));
            }
            if((uint8_t)(now - last_ui_frame) >= RADIO_UI_FRAMES){
                last_ui_frame = now;
                refresh_ui();
            }
        }
    }
}







