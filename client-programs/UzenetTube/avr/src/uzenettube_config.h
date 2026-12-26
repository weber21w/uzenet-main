/*
 * uzenettube_config.h - ATmega644 hardware pinout, baud presets, and wire constants
 *                       for UzenetTube (Uzebox + 128 KiB SPI RAM + ESP8266).
 */
#ifndef UZENETTUBE_CONFIG_H
#define UZENETTUBE_CONFIG_H

#include <stdint.h>

#ifndef F_CPU
#define F_CPU 28636363UL
#endif

/* ==================== Standard Uzebox Pinout ==================== */
/* Video RGB332 DAC: PORTC (BBGGGRRR) */
#define VIDEO_PORT      PORTC
#define VIDEO_DDR       DDRC

/* Composite sync: PB0 */
#define SYNC_PORT       PORTB
#define SYNC_DDR        DDRB
#define SYNC_PIN_BIT    0

/* Audio 8-bit PWM: PD7 (OC2A) */
#define AUDIO_PWM_REG   OCR2A
#define AUDIO_DDR       DDRD
#define AUDIO_PIN_BIT   7

/* 23LC1024 128 KiB SPI RAM Chip Select: PA4 (active low) */
#define SPIRAM_CS_PORT  PORTA
#define SPIRAM_CS_DDR   DDRA
#define SPIRAM_CS_BIT   4

/* SD Card Chip Select: PD6 (kept HIGH / deselected) */
#define SD_CS_PORT      PORTD
#define SD_CS_DDR       DDRD
#define SD_CS_BIT       6

/* ==================== Clock-Matched UART0 Presets ==================== */
/* U2X0 = 0 (16x RX oversampling): F_CPU / (16 * (UBRR0 + 1)) */
#define UBRR_9600_1X    185 /* 9,622 baud (+0.23% err) - real ESP8266 boot default */
#define UBRR_597K_1X    2   /* 596,591 baud (+0.07% err, 16x sampling, 1.68 us eye) */
#define UBRR_895K_1X    1   /* 894,886 baud (+0.45% err, 16x sampling, 1.12 us eye) */
#define UBRR_1790K_1X   0   /* 1,789,773 baud (-0.67% err, 16x sampling, 559 ns eye) */

/* U2X0 = 1 (8x RX oversampling): F_CPU / (8 * (UBRR0 + 1)) */
#define UBRR_115200     30  /* 115,469 baud (+0.23% err) - boot/control default */
#define UBRR_447K       7   /* 447,443 baud (-0.11% err vs ESP 80M/179) */
#define UBRR_895K       3   /* 894,886 baud (+0.45% err vs ESP 80M/89)  */
#define UBRR_1193K      2   /* 1,193,182 baud (+0.07% err vs ESP 80M/67) */
#define UBRR_1790K      1   /* 1,789,773 baud (-0.67% err vs ESP 80M/45) */
#define UBRR_3580K      0   /* 3,579,545 baud (+1.59% err vs ESP 80M/22) [TURBO] */

#define UZENETTUBE_DEFAULT_UBRR UBRR_1790K
#define UZENETTUBE_DEFAULT_BAUD 1789772UL
#define UZENETTUBE_SAFE_BAUD    894886UL
#define UZENETTUBE_MID_BAUD     596591UL
#define UZENETTUBE_TURBO_UBRR   UBRR_3580K
#define UZENETTUBE_TURBO_BAUD   3579545UL

/* ==================== Dual-Mode Video Geometry (1:1 Native, 1,344 active cyc) ==================== */
/* Mode 0 (Color 4x4 CCC):   192x144 (48x36 = 1,728 blocks @ 7 cyc/px, 192 B/row, 6,912 B FB)
 * Mode 1 (Hi-Res 8x4 CCC):  224x144 (28x36 = 1,008 blocks @ 6 cyc/px, 168 B/row, 6,048 B FB) */
#define VIDEO_W         192
#define VIDEO_H         144
#define BLOCKS_X        48
#define BLOCKS_Y        36
#define NUM_BLOCKS      1728
#define MASK_BYTES      216
#define ROW_BYTES       192  /* Mode 0: 96B fg/bg + 48B pat_hi + 48B pat_lo */
#define KEYFRAME_BYTES  6912

#define HIRES_W              224
#define HIRES_BLOCKS_X       28
#define HIRES_NUM_BLOCKS     1008
#define HIRES_MASK_BYTES     126
#define HIRES_ROW_BYTES      168  /* Mode 1: 56B fg/bg + 4x28B pat_r0..3 */
#define HIRES_KEYFRAME_BYTES 6048

/* ==================== 128 KiB SPI RAM Split (120 KiB Ring + 8 KiB FB) ==================== */
#define SPIRAM_TOTAL_SIZE       131072UL
#define SPIRAM_SIZE             122880UL     /* 120 KiB stream ring: 0x00000 .. 0x1DFFF */
#define SPIRAM_FB_BASE          0x0001E000UL /* 8 KiB CCC FB region: 0x1E000 .. 0x1FAFF (<=6,912 B) */
#define SPIRAM_FB_ADDR16        0xE000u
#define SPIRAM_PREBUFFER_READY  (56UL * 1024UL)
#define SPIRAM_HIGH_WATERMARK   (112UL * 1024UL)
#define SPIRAM_RESUME_WATERMARK (100UL * 1024UL)
#define SPIRAM_LOW_WATERMARK    (4UL * 1024UL)
#define SPIRAM_REBUFFER_L1      (80UL * 1024UL)
#define SPIRAM_REBUFFER_L2      (96UL * 1024UL)
#define SPIRAM_REBUFFER_L3      (108UL * 1024UL)
#define SPIRAM_REBUFFER_TARGET  SPIRAM_REBUFFER_L1

/* ==================== Audio PCM Ring Buffer (Internal SRAM) ==================== */
/* Power of 2 for single-instruction index wrap; 1024 B = ~65 ms (4 full fields cushion!) */
#define AUDIO_RING_SIZE         1024
#define AUDIO_RING_MASK         (AUDIO_RING_SIZE - 1)
#define AUDIO_SAMPLES_PER_TICK  524

/* ==================== Wire Protocol Constants ==================== */
#define TICK_MAGIC              0x55
#define VTYPE_MASK              0x03
#define VTYPE_SKIP              0x00
#define VTYPE_KEYFRAME          0x01
#define VTYPE_DELTA_COMPACT     0x02
#define VTYPE_DELTA_MASK        0x02  /* legacy alias */
#define VTYPE_DELTA_LIST        0x03

#define ATYPE_SHIFT             2
#define ATYPE_MASK              0x0C
#define ATYPE_PCM8_7867         0x00
#define ATYPE_ADPCM4_7867       0x01
#define ATYPE_ADPCM4_15734      0x02
#define ATYPE_SILENCE           0x03

#define FLAG_ADPCM_SYNC         0x10
#define FLAG_MODE_HIRES         0x20  /* Legacy whole-frame mode bit (0=192x144, 1=224x144) */
#define FLAG_ROW_MODES          0x40  /* Per-row 5-byte mode bitmask present (Mode 0/1 mixing!) */
#define FLAG_EOS                0x80

#define ROW_MODE_MASK_BYTES     5     /* 36 rows -> 5 bytes (bit by = 1 for Mode 1 224x144) */
#define DELTA_FLAG_PAN          0x80  /* Compact delta has 1-byte packed (dy:4, dx:4) pan */
#define DELTA_FLAG_ROW_MODES    0x40  /* Compact delta has 5-byte row_mode_mask update */

/* AVR <-> ESP8266 VBLANK Burst Protocol */
#define BURST_MAGIC             0xA5
#define CMD_HOLD                0x00
#define CMD_BURST_512           0x01
#define CMD_BURST_640           0x02
#define CMD_BURST_1536          0x03
#define CMD_RETRY               0x04
#define CMD_PAUSE               0x10
#define CMD_RESUME              0x11
#define CMD_SEEK_FWD            0x12
#define CMD_SEEK_BACK           0x13
#define CMD_STOP                0xFF

/* ==================== Binary Control Protocol (AVR <-> ESP8266 <-> Server) ==================== */
/* Outer frame: [uint8 msg_type, uint16_le len, payload...] (3 + len <= 1536 B) — NO JSON! */
#define MSG_PING                0x01
#define MSG_SEARCH              0x02
#define MSG_THUMB               0x03
#define MSG_PLAY                0x04
#define MSG_SEEK                0x05
#define MSG_STOP                0x06
#define MSG_QUIT                0x07

#define MSG_PONG                0x81
#define MSG_SEARCH_RES          0x82
#define MSG_THUMB_DATA          0x83
#define MSG_PLAY_ACK            0x84
#define MSG_STREAM              0x85
#define MSG_EOS                 0x86
#define MSG_ERR                 0xFF

/* Fixed 48-byte search entry (zero parsing on ATmega644) */
typedef struct {
    char     video_id[12];  /* NUL-terminated 11-char YouTube ID */
    char     title[32];     /* NUL-terminated printable ASCII title */
    uint16_t duration_sec;
    uint16_t reserved;
} UzenetTubeSearchEntry;

/* ==================== Native cuzebox-ex UzeNet Coprocessor + UMX1 ==================== */
/* Matches cuzebox-ex/third_party/uzenet/include/uzenet_coproc.h & un_mux_core.h */
#define UCP_SYNC_MAGIC          0xA5
#define UCP_SYNC_SHORT          0xA6
#define UCP_FLAG_NO_ACK         0x01
#define UCP_FLAG_NO_CRC         0x04
#define UCP_CMD_PING            0x01
#define UCP_CMD_SET_BAUD        0x14
#define UCP_CMD_UMX_IO          0x60
#define UCP_CMD_EXIT            0xFF
#define UCP_RSP_PONG            0x81
#define UCP_RSP_ACK             0x82
#define UCP_RSP_UMX_IO          0xE0
#define UCP_EXT_CAP_UMX_V2      0x80

#define UCP_UMX_OP_POLL         0
#define UCP_UMX_OP_OPEN         1
#define UCP_UMX_OP_CLOSE        2
#define UCP_UMX_OP_RESET        3
#define UCP_UMX_OP_SEND         4
#define UCP_UMX_OP_START        5
#define UCP_UMX_OP_STOP         6
#define UCP_UMX_OP_DRAIN        7
#define UCP_UMX_OP_S1_CFG       8
#define UCP_UMX_S1_RING         0x01
#define UCP_UMX_S1_LZ4          0x02

#define UCP_UMX_SVC_RPC         4
#define UCP_UMX_SVC_AUDIO       5

#define UCP_UMX_TYPE_DATA       0x03
#define UCP_UMX_FLAG_UNRELIABLE 0x01
#define UCP_UMX_CTRL_CREDIT     0x20
#define UCP_UMX_CTRL_S0_PULL    0x21
#define UCP_UMX_CTRL_RATE       0x22
#define UCP_UMX_CTRL_S0_MTU     0x23

/* Official UzeNet ROM Identity (UZROMID1 + 8-byte ASCII ID + uint32_le build) */
#define UZENETTUBE_ROM_ID       "UZTUBE01"
#define UZENETTUBE_BUILD_NUM    27UL

/* Default UMX1 server endpoint (binary PA7 COPROC_UMX_OP_START + /try/ fallback) */
#ifndef UZENETTUBE_UMX_HOST
#define UZENETTUBE_UMX_HOST     "54.91.103.195"
#endif
#ifndef UZENETTUBE_UMX_IP0
#define UZENETTUBE_UMX_IP0      54u
#define UZENETTUBE_UMX_IP1      91u
#define UZENETTUBE_UMX_IP2      103u
#define UZENETTUBE_UMX_IP3      195u
#endif
#ifndef UZENETTUBE_UMX_PORT_U16
#define UZENETTUBE_UMX_PORT_U16 8444u
#endif
#ifndef UZENETTUBE_UMX_SID_U32
#define UZENETTUBE_UMX_SID_U32  0x555A5442UL
#endif
#ifndef UZENETTUBE_UMX_PORT
#define UZENETTUBE_UMX_PORT     "8444"
#endif
#ifndef UZENETTUBE_UMX_SID
#define UZENETTUBE_UMX_SID      "555a5442"
#endif
#ifndef UZENETTUBE_UMX_KEY
#define UZENETTUBE_UMX_KEY      "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff"
#endif

#endif /* UZENETTUBE_CONFIG_H */
