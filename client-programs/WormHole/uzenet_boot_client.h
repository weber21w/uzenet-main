#ifndef UZENET_BOOT_CLIENT_H
#define UZENET_BOOT_CLIENT_H
#include <stdint.h>

/* UNTool owns Wi-Fi, hostname, PKI, saved SSL passthrough, reconnect policy,
 * and the persistent 9600-baud UART default. Games begin directly on the raw
 * mutually-authenticated TLS stream. */
#define UZENET_BOOT_BAUD                 9600UL
#define UZENET_BOOT_PROBE_BYTES          14u
#define UZENET_BOOT_MAX_RSVP_BYTES       10u
#define UZENET_CMD_ROM_IDENTIFY          0x20u
#define UZENET_CMD_SET_AUTO_FILTER       0x26u
#define UZENET_CMD_CHECK_RSVP            0x35u
#define UZENET_EVT_RSVP_RESULT           0x36u
#define UZENET_CMD_LINK_PING              0x37u
#define UZENET_EVT_LINK_PONG              0x38u
#define UZENET_PROBE_MODE_TCP_GAMEPLAY    0x20u

typedef enum { UZENET_BOOT_OK=0,UZENET_BOOT_NO_LINK,UZENET_BOOT_LINK_FAILED,
    UZENET_BOOT_SEND_FAILED,UZENET_BOOT_BAD_REPLY,UZENET_BOOT_BAUD_FAILED,UZENET_BOOT_CANCELLED,
    UZENET_BOOT_NO_WIFI,UZENET_BOOT_NOT_SET_UP } UzenetBootResult;
typedef struct { uint8_t length; uint8_t bytes[UZENET_BOOT_MAX_RSVP_BYTES]; } UzenetBootReply;
typedef struct {
    uint8_t saved;
    uint8_t state;
    uint8_t wifi_connected;
    uint8_t tls_open;
    uint32_t build_id;
} UzenetLinkInfo;

int16_t UzenetPlatformUartGet(void);
void UzenetPlatformUartPut(uint8_t byte);
void UzenetPlatformUartReopen(uint32_t baud);
void UzenetPlatformUartFlushRx(void);
void UzenetPlatformWaitFrame(void);
/* PA7/ESP GPIO0 for deferred-link start and binary session handshakes:
 * LinkPin(1) drives low (open drain), LinkPin(0) releases high-Z.
 * LinkPinRead() returns non-zero when PA7 is high. Both have weak AVR defaults. */
void UzenetPlatformLinkPin(uint8_t low);
uint8_t UzenetPlatformLinkPinRead(void);
/* Optional cooperative cancel hook; the shared implementation defaults to zero. */
uint8_t UzenetPlatformCancelled(void);

void UzenetBootOpenDefault(void);
/* Send raw LINK_PING and wait for authenticated LINK_PONG. ESP-AT's persisted
 * CIPRECONNINTV performs any reconnect; this function changes no configuration. */
UzenetBootResult UzenetBootWaitForLink(uint16_t timeout_frames);
/* Compatibility name for long-running programs: now simply waits for the
 * firmware-managed saved-link reconnect instead of sending an AT reconnect. */
UzenetBootResult UzenetBootRetriggerLink(uint16_t timeout_frames);
/* LINK_PING/PONG, then the raw 14-byte ROM/RSVP probe on the same TLS stream. */
UzenetBootResult UzenetBootIdentify(const uint8_t rom_id[8],uint16_t auto_filter,
    uint8_t probe_mode,uint16_t send_timeout_frames,uint16_t reply_timeout_frames,UzenetBootReply *reply);
/* Binary PA7 session query (UN_LINK_CTRL 0x0B + UN_EXIT 0x03 mode 0). */
UzenetBootResult UzenetBootQueryLink(uint16_t timeout_frames,UzenetLinkInfo *info);
/* Binary PA7 session configuration (no AT): optionally queries link state,
 * applies UN_SET_FEATURES (0x0A) and/or UN_SET_BAUD (0x09), exits with mode=1
 * (keep baud & features, start held link into passthrough), and if
 * verify_timeout_frames > 0 proves the link with LINK_PING/PONG. */
UzenetBootResult UzenetBootConfigurePassthrough(uint32_t baud,uint8_t set_features,
    uint16_t features_mask,uint16_t settle_frames,uint16_t verify_timeout_frames,
    UzenetLinkInfo *info);
/* Optional high-bandwidth path using binary PA7 UN_SET_BAUD + UN_EXIT(1)
 * passthrough (no AT commands), then proves link with LINK_PING/PONG. */
UzenetBootResult UzenetBootSetCurrentBaud(uint32_t baud,uint16_t settle_frames,uint16_t verify_timeout_frames);
UzenetBootResult UzenetBootRestoreDefaultBaud(uint16_t settle_frames,uint16_t verify_timeout_frames);
const char *UzenetBootResultText(UzenetBootResult result);
#endif
