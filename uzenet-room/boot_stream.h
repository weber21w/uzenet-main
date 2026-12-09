/* Uzenet bootloader byte stream, shared by raw TLS and direct serial servers.
 * GPL-3.0-or-later. ESC service byte, CRC-framed SD/flash requests.
 */
#ifndef UZENET_BOOT_STREAM_H
#define UZENET_BOOT_STREAM_H
#include <stddef.h>
#include <stdint.h>

#define BOOT_HEADER_BYTES 512u
#define BOOT_MAX_PROGRAM 61440u
#define BOOT_MAX_FILE (BOOT_HEADER_BYTES + BOOT_MAX_PROGRAM)
#ifndef BOOT_STREAM_RATE
#define BOOT_STREAM_RATE 800u /* Default bytes/second for an unchanged 9600 link. */
#endif
#define BOOT_STREAM_CHUNK 32u
#define BOOT_STREAM_CHUNK_MAX 4096u

typedef struct {
    void *context;
    int (*send)(void *, const uint8_t *, size_t); /* 1=complete, 0=failed */
    int (*receive)(void *, uint8_t *, unsigned timeout_ms); /* 1=byte, 0=timeout, -1=closed */
    uint64_t (*now_us)(void *);
    void (*sleep_us)(void *, unsigned);
    uint32_t bytes_per_second; /* Per-transfer pacing; zero uses BOOT_STREAM_RATE. */
} boot_stream_io;

enum boot_stream_result {
    BOOT_STREAM_OK,
    BOOT_STREAM_INVALID,
    BOOT_STREAM_NEEDS_SD,
    BOOT_STREAM_REJECTED,
    BOOT_STREAM_NO_READY,
    BOOT_STREAM_UNKNOWN,
    BOOT_STREAM_INSTALLED, BOOT_STREAM_PROGRAM_ACCEPTED,
    BOOT_STREAM_NO_SD, BOOT_STREAM_INVALID_CARD,
    BOOT_STREAM_RELEASED /* Local handoff fence; no AVR wire result added. */
};

/* Checks target/length/CRC/dependencies before a prefix or flash can be sent.
 * Ordinary padding through the 60 KiB slot is accepted and not transmitted.
 * Assets beyond that slot require the separate complete-file SD installer.
 */
enum boot_stream_result boot_stream_validate(const uint8_t *, size_t, size_t *wire_size);
enum boot_stream_result boot_stream_send(const boot_stream_io *, const uint8_t *, size_t);
/* Decimal 1..UINT32_MAX, or NULL/empty for the default. Invalid input leaves
 * the output unchanged. This configures server pacing, not the peer's UART. */
int boot_stream_parse_rate(const char *, uint32_t *);
const char *boot_stream_result_name(enum boot_stream_result);
#endif
