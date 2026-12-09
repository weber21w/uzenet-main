/* GPL-3.0-or-later. No socket/TLS setup or per-sector acknowledgments here. */
#include "boot_stream.h"
#include "uzenet_compact_protocol.h"
#include <string.h>
#include <stdlib.h>

int boot_stream_parse_rate(const char *text, uint32_t *out)
{
    uint32_t rate = 0;
    if(!text || !*text){ *out = BOOT_STREAM_RATE; return 1; }
    for(; *text; ++text){
        if(*text < '0' || *text > '9') return 0;
        unsigned digit = (unsigned)(*text - '0');
        if(rate > (UINT32_MAX - digit) / 10u) return 0;
        rate = rate * 10u + digit;
    }
    if(!rate) return 0;
    *out = rate;
    return 1;
}

static uint16_t le16(const uint8_t *p)
{
    return (uint16_t)p[0] | (uint16_t)p[1] << 8;
}

/* Same nonreflected CRC16 as BL5's SD helper: init zero, no final XOR. */
static uint16_t crc16(const uint8_t *p, size_t n)
{
    uint16_t crc = 0;
    while(n--){
        crc ^= (uint16_t)*p++ << 8;
        for(unsigned bit = 0; bit < 8; ++bit)
            crc = (uint16_t)((crc << 1) ^ ((crc & 0x8000u) ? 0x1021u : 0u));
    }
    return crc;
}

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint32_t crc32(const uint8_t *p, size_t n)
{
    uint32_t crc = UINT32_MAX;
    while(n--){
        crc ^= *p++;
        for(unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1u) ? UINT32_C(0xedb88320) : 0u);
    }
    return ~crc;
}

enum boot_stream_result boot_stream_validate(const uint8_t *data, size_t size,
                                             size_t *wire_size)
{
    if(!data || size < BOOT_HEADER_BYTES || memcmp(data, "UZEBOX", 6) || data[7])
        return BOOT_STREAM_INVALID;
    uint32_t length = le32(data + 8);
    if(!length || length > BOOT_MAX_PROGRAM || size < BOOT_HEADER_BYTES + length)
        return BOOT_STREAM_INVALID;
    if(le32(data + 0x195) || size > BOOT_MAX_FILE)
        return BOOT_STREAM_NEEDS_SD;
    if(crc32(data + BOOT_HEADER_BYTES, length) != le32(data + 0x14e))
        return BOOT_STREAM_INVALID;
    if(wire_size) *wire_size = BOOT_HEADER_BYTES + length;
    return BOOT_STREAM_OK;
}

static int boot_read_byte(const boot_stream_io *io, uint8_t *byte, unsigned timeout);

static enum boot_stream_result wait_ready(const boot_stream_io *io)
{
    uint64_t deadline = io->now_us(io->context) + UINT64_C(20000000);
    for(;;){
        uint64_t now = io->now_us(io->context);
        if(now >= deadline) return BOOT_STREAM_NO_READY;
        uint8_t byte;
        unsigned ms = (unsigned)((deadline - now + 999u) / 1000u);
        if(io->receive(io->context, &byte, ms) != 1) return BOOT_STREAM_NO_READY;
        if(byte == 6) return BOOT_STREAM_OK;
        if(byte == 0x15) return BOOT_STREAM_REJECTED;
        if(byte == UN_CMD_LINK_PING){
            /* Existing LINK_PING is an ordered release fence when the ESP
             * has already handed the AVR to a game. No greeting was accepted,
             * so cancel this claimed job before sending any write command. */
            const uint8_t pong=UN_EVT_LINK_PONG;
            return io->send(io->context,&pong,1)?BOOT_STREAM_RELEASED:BOOT_STREAM_NO_READY;
        }
        if(byte == '?'){
            /* A query begun before the takeover must finish before its ACK. */
            for(unsigned i=0; i<5; ++i){
                now = io->now_us(io->context);
                if(now >= deadline) return BOOT_STREAM_NO_READY;
                ms = (unsigned)((deadline - now + 999u) / 1000u);
                if(!boot_read_byte(io, &byte, ms)) return BOOT_STREAM_NO_READY;
            }
        }else if(byte != 'L') return BOOT_STREAM_NO_READY;
    }
}

/* The receiver quotes '+' to keep the modem in transparent mode. */
static int boot_read_byte(const boot_stream_io *io, uint8_t *byte, unsigned timeout)
{
    if(io->receive(io->context, byte, timeout) != 1) return 0;
    if(*byte == '+'){
        uint8_t padding;
        if(io->receive(io->context, &padding, timeout) != 1 || padding) return 0;
    }
    return 1;
}

static enum boot_stream_result boot_stream_start(const boot_stream_io *io, uint8_t *flags)
{
    /* Explicit raw-mode entry for the custom ESP bridge. Existing AVR
     * receivers ignore UNFS and enter on ESC; no frame/version changes. */
    if(!io->send(io->context, (const uint8_t *)"UNFS\x1b", 5)) return BOOT_STREAM_NO_READY;
    enum boot_stream_result result = wait_ready(io);
    if(result != BOOT_STREAM_OK) return result;
    uint8_t reply[3];
    for(unsigned i = 0; i < sizeof(reply); ++i)
        if(!boot_read_byte(io, reply + i, 20000)) return BOOT_STREAM_NO_READY;
    if(crc16(reply, 1) != le16(reply + 1)) return BOOT_STREAM_NO_READY;
    *flags = reply[0];
    return BOOT_STREAM_OK;
}

static enum boot_stream_result boot_stream_write(const boot_stream_io *io,
                                                 const uint8_t *data, size_t size)
{
    uint32_t rate = io->bytes_per_second ? io->bytes_per_second : BOOT_STREAM_RATE;
    /* About 4 ms per fast write avoids microsecond sleeps/TLS records at
     * 1 MB/s. Slow links keep their small bursts; faster links must provide
     * bounded downstream backpressure. This is not a UART baud request. */
    size_t chunk = rate / 250u;
    if(chunk < BOOT_STREAM_CHUNK) chunk = BOOT_STREAM_CHUNK;
    if(chunk > BOOT_STREAM_CHUNK_MAX) chunk = BOOT_STREAM_CHUNK_MAX;
    for(size_t offset = 0; offset < size;){
        uint8_t byte;
        int incoming = io->receive(io->context, &byte, 0);
        if(incoming < 0) return BOOT_STREAM_UNKNOWN;
        if(incoming > 0)
            return byte == 0x15 ? BOOT_STREAM_REJECTED : BOOT_STREAM_UNKNOWN;
        size_t n = size - offset;
        if(n > chunk) n = chunk;
        /* Keep the final six bytes in one write: W's last CRC byte and its
         * optional five-byte progress frame. Otherwise a fast receiver can
         * ACK W before the last progress fragment, and the next abort poll
         * would consume that valid completion as an unexpected response. */
        if(size - offset > n && size - offset - n < 6)
            n = size - offset - 6;
        uint64_t started = io->now_us(io->context);
        if(!io->send(io->context, data + offset, n)) return BOOT_STREAM_UNKNOWN;
        offset += n;
        uint64_t until = started + (n * UINT64_C(1000000) + rate - 1u) / rate;
        uint64_t now = io->now_us(io->context);
        if(now < until) io->sleep_us(io->context, (unsigned)(until - now));
    }
    return BOOT_STREAM_OK;
}

enum boot_stream_result boot_stream_send(const boot_stream_io *io,
                                         const uint8_t *data, size_t size)
{
    size_t length;
    enum boot_stream_result result = boot_stream_validate(data, size, &length);
    if(result != BOOT_STREAM_OK) return result;
    length -= BOOT_HEADER_BYTES; /* Header was validated on the server. */
    size_t padded = (length + 511u) & ~(size_t)511u;
    uint8_t *frame = malloc(padded + 5);
    if(!frame) return BOOT_STREAM_INVALID;
    frame[0] = padded; frame[1] = padded >> 8; frame[2] = 'F';
    memcpy(frame + 3, data + BOOT_HEADER_BYTES, length);
    memset(frame + 3 + length, 0xff, padded - length);
    uint16_t checksum = crc16(frame, padded + 3);
    for(unsigned i = 0; i < 2; ++i) frame[padded + 3 + i] = checksum >> (8*i);
    uint8_t flags;
    result = boot_stream_start(io, &flags);
    if(result == BOOT_STREAM_OK) result = boot_stream_write(io, frame, padded + 5);
    free(frame);
    if(result != BOOT_STREAM_OK) return result;
    uint8_t reply[3];
    if(!boot_read_byte(io, reply, 20000)) return BOOT_STREAM_UNKNOWN;
    if(reply[0] == 0x15) return BOOT_STREAM_REJECTED;
    for(unsigned i = 1; i < sizeof(reply); ++i)
        if(!boot_read_byte(io, reply + i, 20000)) return BOOT_STREAM_UNKNOWN;
    return reply[0] == 6 && le16(reply + 1) == checksum ? BOOT_STREAM_OK : BOOT_STREAM_UNKNOWN;
}

const char *boot_stream_result_name(enum boot_stream_result result)
{
    switch(result){
    case BOOT_STREAM_OK: return "programmed";
    case BOOT_STREAM_INVALID: return "invalid-rom";
    case BOOT_STREAM_NEEDS_SD: return "requires-sd-install";
    case BOOT_STREAM_REJECTED: return "rejected";
    case BOOT_STREAM_RELEASED: return "released";
    case BOOT_STREAM_NO_READY: return "not-started";
    case BOOT_STREAM_INSTALLED: return "installed";
    case BOOT_STREAM_PROGRAM_ACCEPTED: return "installed-program-accepted";
    case BOOT_STREAM_NO_SD: return "no-sd";
    case BOOT_STREAM_INVALID_CARD: return "invalid-card";
    default: return "unknown-do-not-retry-automatically";
    }
}
