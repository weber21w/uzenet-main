/*
 * UzeNet Coprocessor & UMX1 Wire Protocol Definitions
 * Exact byte-for-byte match to weber21w/uzenet-main:
 *   custom-firmware/include/uzenet_coproc.h
 *   custom-firmware/include/un_mux_core.h
 */
#ifndef IRC_COPROC_DEFS_H
#define IRC_COPROC_DEFS_H

#include <stdint.h>

#define COPROC_PACKED __attribute__((packed))

#define COPROC_SYNC_MAGIC       0xA5u
#define COPROC_SYNC_SHORT       0xA6u
#define COPROC_HDR_SIZE         6u
#define COPROC_SHORT_HDR_SIZE   3u
#define COPROC_FTR_SIZE         1u

#define COPROC_FLAG_NO_ACK      (1u << 0)
#define COPROC_FLAG_CHAIN_CONT  (1u << 1)
#define COPROC_FLAG_NO_CRC      (1u << 2)

/* Capability bits returned in coproc_rsp_pong_t.capabilities */
#define COPROC_CAP_FLASH_CACHE  (1UL << 14)
#define COPROC_CAP_HASH_TRNG    (1UL << 16)
#define COPROC_CAP_UMX_BRIDGE   (1UL << 31)

/* Request Opcodes */
enum {
    COPROC_CMD_PING          = 0x01,
    COPROC_CMD_STATE_HASH    = 0x0D,
    COPROC_CMD_SET_BAUD      = 0x14,
    COPROC_CMD_FLASH_INFO    = 0x50,
    COPROC_CMD_FLASH_WRITE   = 0x51,
    COPROC_CMD_FLASH_LOAD    = 0x52,
    COPROC_CMD_UMX_IO        = 0x60,
    COPROC_CMD_EXIT          = 0xFF
};

/* Response Opcodes */
enum {
    COPROC_RSP_PONG          = 0x81,
    COPROC_RSP_ACK           = 0x82,
    COPROC_RSP_HASH_TRNG     = 0x8A,
    COPROC_RSP_DATA_BLOB     = 0x8B,
    COPROC_RSP_FLASH_INFO    = 0xD0,
    COPROC_RSP_UMX_IO        = 0xE0,
    COPROC_RSP_ERROR         = 0xFE
};

typedef struct COPROC_PACKED {
    uint8_t  magic;
    uint8_t  opcode;
    uint8_t  seq;
    uint8_t  flags;
    uint16_t length;
} coproc_hdr_t;

typedef struct COPROC_PACKED {
    uint8_t  proto_version;
    uint8_t  xport_mode;
    uint8_t  active_flags;
    uint8_t  reserved;
    uint32_t capabilities;
    uint32_t arena_cap;
    uint32_t arena_used;
    uint16_t max_payload;
    uint16_t max_fb_pixels;
} coproc_rsp_pong_t;

typedef struct COPROC_PACKED {
    uint32_t baud;
    uint8_t  flags;
    uint8_t  reserved[3];
} coproc_cmd_set_baud_t;

typedef struct COPROC_PACKED {
    uint8_t  slot_id;    /* 0xFF => skip hash, return hw_trng only */
    uint8_t  reserved;   /* bit 0: CRC32 instead of FNV-1a */
    uint16_t byte_offset;
    uint16_t byte_len;
} coproc_cmd_state_hash_t;

typedef struct COPROC_PACKED {
    uint32_t fnv1a_hash;
    uint32_t hw_trng;
} coproc_rsp_hash_trng_t;

typedef struct COPROC_PACKED {
    uint32_t total_bytes;
    uint32_t page_size;
    uint8_t  writable;
    uint8_t  reserved[3];
} coproc_rsp_flash_info_t;

typedef struct COPROC_PACKED {
    uint32_t flash_offset;
    uint16_t byte_len;
    uint16_t reserved;
    /* Followed by data bytes */
} coproc_cmd_flash_write_t;

typedef struct COPROC_PACKED {
    uint32_t flash_offset;
    uint16_t byte_len;
    uint8_t  dst_slot;   /* 0xFF => return directly as COPROC_RSP_DATA_BLOB */
    uint8_t  buf_type;
} coproc_cmd_flash_load_t;

/* UMX1 Bridge via COPROC_CMD_UMX_IO (0x60 -> 0xE0) */
enum {
    COPROC_UMX_OP_POLL   = 0,
    COPROC_UMX_OP_OPEN   = 1,
    COPROC_UMX_OP_CLOSE  = 2,
    COPROC_UMX_OP_RESET  = 3,
    COPROC_UMX_OP_SEND   = 4,
    COPROC_UMX_OP_START  = 5,
    COPROC_UMX_OP_STOP   = 6
};

typedef struct COPROC_PACKED {
    uint32_t session_id; /* LE */
    uint16_t port;       /* LE (19991 for UzeNet UMX1 hub) */
    uint8_t  ip[4];      /* 0.0.0.0 => UNTool configured server or 127.0.0.1 */
    uint8_t  key[32];    /* 32-byte HMAC-SHA256 shared key */
} coproc_umx_start_t;

typedef struct COPROC_PACKED {
    uint8_t  op;
    uint8_t  stream_id;
    uint8_t  arg0;
    uint8_t  reserved;
} coproc_cmd_umx_io_t;

typedef struct COPROC_PACKED {
    uint8_t  status;     /* 0 = OK, 0xFF = error / UMX inactive */
    uint8_t  ev_type;    /* 0 = none, else UMX_* packet type */
    uint8_t  stream_id;
    uint8_t  ext;        /* credit grant or error code */
    uint8_t  connected;  /* 1 when UMX1 session is connected */
    uint8_t  pending;    /* queued events remaining after this reply */
    /* Followed by payload bytes */
} coproc_rsp_umx_io_t;

/* UMX1 packet types & flags (un_mux_core.h) */
#define UMX_TYPE_DATA       0x03u
#define UMX_TYPE_CLOSE      0x05u
#define UMX_TYPE_RST        0x06u
#define UMX_TYPE_HELLO_OK   0x81u
#define UMX_TYPE_OPEN_OK    0x82u

#define UMX_FLAG_UNRELIABLE 0x01u
#define UMX_FLAG_ACK_REQ    0x02u

/* UzeNet Hub UMX1 Service IDs (matches unos_radio_server.py & umx_helper.py) */
#define UMX_SVC_TCP         0x01u
#define UMX_SVC_CHAT        0x06u
#define UMX_SVC_TELNET      0x08u

#define IRC_CHAT_STREAM_ID  2u
#define IRC_TCP_STREAM_ID   4u

#endif /* IRC_COPROC_DEFS_H */
