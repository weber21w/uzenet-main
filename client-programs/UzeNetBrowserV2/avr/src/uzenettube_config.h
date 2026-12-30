/*
 * uzenettube_config.h - Hardware pinout, baud presets, dual-mode CCC geometry,
 *                       and UzeNetBrowser v2 wire constants (ATmega644 + 128K SPI RAM + ESP8266).
 *
 * Kept named uzenettube_config.h so the shared cycle-exact UzenetTube video/audio/ring
 * modules compile untouched alongside the UzeNetBrowser v2 client.
 */
#ifndef UZENETTUBE_CONFIG_H
#define UZENETTUBE_CONFIG_H

#include <stdint.h>

#ifndef F_CPU
#define F_CPU 28636363UL
#endif

/* ==================== Standard Uzebox Pinout ==================== */
#define VIDEO_PORT      PORTC
#define VIDEO_DDR       DDRC

#define SYNC_PORT       PORTB
#define SYNC_DDR        DDRB
#define SYNC_PIN_BIT    0

#define AUDIO_PWM_REG   OCR2A
#define AUDIO_DDR       DDRD
#define AUDIO_PIN_BIT   7

#define SPIRAM_CS_PORT  PORTA
#define SPIRAM_CS_DDR   DDRA
#define SPIRAM_CS_BIT   4

#define SD_CS_PORT      PORTD
#define SD_CS_DDR       DDRD
#define SD_CS_BIT       6

/* ==================== Clock-Matched UART0 Presets (U2X0 = 1) ==================== */
#define UBRR_115200     30  /* 115,469 baud (+0.23% err) */
#define UBRR_1790K      1   /* 1,789,773 baud (-0.67% err) [FALLBACK] */
#define UBRR_3580K      0   /* 3,579,545 baud (+1.59% err) [TURBO] */

#define UZENETTUBE_DEFAULT_UBRR UBRR_1790K
#define UZENETTUBE_DEFAULT_BAUD 1789772UL
#define UZENETTUBE_TURBO_UBRR   UBRR_3580K
#define UZENETTUBE_TURBO_BAUD   3579545UL

/* ==================== Dual-Mode Video Geometry (1:1 Native, 1,344 active cyc) ==================== */
/* Mode 0 (Visual 4x4 CCC):  192x144 (48x36 blocks @ 7 cyc/px, 192 B/row, 6,912 B FB)
 * Mode 1 (Reader 8x4 CCC):  224x144 (28x36 blocks @ 6 cyc/px, 168 B/row, 6,048 B FB) */
#define VIDEO_W              192
#define VIDEO_H              144
#define BLOCKS_X             48
#define BLOCKS_Y             36
#define NUM_BLOCKS           1728
#define MASK_BYTES           216
#define ROW_BYTES            192
#define KEYFRAME_BYTES       6912

#define HIRES_W              224
#define HIRES_BLOCKS_X       28
#define HIRES_NUM_BLOCKS     1008
#define HIRES_MASK_BYTES     126
#define HIRES_ROW_BYTES      168
#define HIRES_KEYFRAME_BYTES 6048

/* Browser viewport spans block rows 2..33 (32 block rows = 128 px tall) */
#define VP_START_ROW         2
#define VP_ROWS              32
#define M0_VP_OFFSET         (VP_START_ROW * ROW_BYTES)        /* 384 B */
#define M0_VP_BYTES          (VP_ROWS * ROW_BYTES)             /* 6,144 B */
#define M1_VP_OFFSET         (VP_START_ROW * HIRES_ROW_BYTES)  /* 336 B */
#define M1_VP_BYTES          (VP_ROWS * HIRES_ROW_BYTES)       /* 5,376 B */

/* ==================== 128 KiB SPI RAM Split (120 KiB Ring + 8 KiB FB) ==================== */
#define SPIRAM_TOTAL_SIZE       131072UL
#define SPIRAM_SIZE             122880UL
#define SPIRAM_FB_BASE          0x0001E000UL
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
#define AUDIO_RING_SIZE         1024
#define AUDIO_RING_MASK         (AUDIO_RING_SIZE - 1)
#define AUDIO_SAMPLES_PER_TICK  524

/* ==================== Embedded Video Stream Constants (UzenetTube AvTick) ==================== */
#define TICK_MAGIC              0x55
#define VTYPE_MASK              0x03
#define VTYPE_SKIP              0x00
#define VTYPE_KEYFRAME          0x01
#define VTYPE_DELTA_MASK        0x02
#define VTYPE_DELTA_LIST        0x03

#define ATYPE_SHIFT             2
#define ATYPE_MASK              0x0C
#define ATYPE_PCM8_7867         0x00
#define ATYPE_ADPCM4_7867       0x01
#define ATYPE_ADPCM4_15734      0x02
#define ATYPE_SILENCE           0x03

#define FLAG_ADPCM_SYNC         0x10
#define FLAG_MODE_HIRES         0x20
#define FLAG_EOS                0x80

/* VBLANK burst commands */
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

/* ==================== UzeNetBrowser v2 Binary Control Opcodes (Stream 0) ==================== */
/* Outer frame: [uint8 msg_type, uint16_le len, payload...] */
#define BMSG_PING               0x01
#define BMSG_NAV                0x10  /* [mode_u8, url_utf8...] */
#define BMSG_CLICK              0x11  /* [vx_u8, vy_u8, btn_u8] */
#define BMSG_SCROLL             0x12  /* [dy_i16_le] */
#define BMSG_ACTION             0x13  /* [act_u8] */
#define BMSG_TYPE_TEXT          0x14  /* [submit_u8, text_utf8...] */
#define BMSG_VIDEO_CMD          0x15  /* [sub_u8 (0=stop,1=seek), arg_i16_le] */

#define BMSG_PONG               0x81  /* [ver_u8, caps_u8] */
#define BMSG_PAGE_INFO          0x90  /* [vmode, fbm, flags, pct, lidx, lcnt, tlen, title, ulen, url, slen, status] */
#define BMSG_FRAME_SLICE        0x91  /* [fb_mode, flags(b0=delta,b1=last), off_u16_le, data...] */
#define BMSG_VIDEO_START        0x92  /* [flags_u8, dur_u16_le] */
#define BMSG_FORM_PROMPT        0x93  /* [current_value_utf8...] */
#define BMSG_ERR                0xFF  /* [code_u8, msg_ascii...] */

/* BMSG_ACTION codes */
#define ACT_BACK                0
#define ACT_FORWARD             1
#define ACT_RELOAD              2
#define ACT_TOGGLE_VR           3
#define ACT_NEXT_LINK           4
#define ACT_PREV_LINK           5
#define ACT_OPEN_LINK           6
#define ACT_HOME                7

/* ==================== Native UzeNet Coprocessor + UMX1 Constants ==================== */
#define UCP_SYNC_MAGIC          0xA5
#define UCP_SYNC_SHORT          0xA6
#define UCP_CMD_SET_BAUD        0x14
#define UCP_CMD_UMX_IO          0x60
#define UCP_CMD_EXIT            0xFF
#define UCP_RSP_ACK             0x82
#define UCP_RSP_UMX_IO          0xE0

#define UCP_UMX_OP_POLL         0
#define UCP_UMX_OP_OPEN         1
#define UCP_UMX_OP_CLOSE        2
#define UCP_UMX_OP_RESET        3
#define UCP_UMX_OP_SEND         4

#define UCP_UMX_TYPE_DATA       0x03
#define UCP_UMX_FLAG_UNRELIABLE 0x01
#define UCP_UMX_CTRL_CREDIT     0x20
#define UCP_UMX_CTRL_S0_PULL    0x21
#define UCP_UMX_CTRL_RATE       0x22

/* Official UzeNet ROM Identity (UZROMID1 + 8-byte ASCII ID + uint32_le build) */
#define UZWEB2_ROM_ID           "UZWEB201"
#define UZWEB2_BUILD_NUM        3UL

/* Default UMX1 server endpoint (override via CFLAGS for local E2E testing) */
#ifndef UZWEB2_UMX_HOST
#define UZWEB2_UMX_HOST         "uzenet.us"
#endif
#ifndef UZWEB2_UMX_PORT
#define UZWEB2_UMX_PORT         "8452"
#endif
#ifndef UZWEB2_UMX_SID
#define UZWEB2_UMX_SID          "55574542"
#endif
#ifndef UZWEB2_UMX_KEY
#define UZWEB2_UMX_KEY          "557a654e657454756265554d58315f323032365f4b65795f3031323334353637"
#endif

#endif /* UZENETTUBE_CONFIG_H */
