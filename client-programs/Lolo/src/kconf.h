#ifndef LOLO_KCONF_H
#define LOLO_KCONF_H

/* Kernel configuration: Stock ATmega644 Uzebox, Video Mode 74, Custom Dual-Mode Inline Mixer
 *   Mode 0: Authentic 4-ch 2A03 inline simulator (bipolar Pulse 1/2 + 16-step Tri + 15-bit Noise + 5.2 kHz LPF)
 *   Mode 1: UzeNet ESP Coprocessor 31.468 kHz Native BRR4-8 streaming (9B/16-sample Q6 SPC700 + HSYNC UART TX/RX)
 * 24x26 tiles = 192x208 px (54 VBlank scanlines -> ~58,000+ free cycles/frame!)
 */
#define VIDEO_MODE              74
#define INTRO_LOGO              0
#define CONTROLLERS_VSYNC_READ  0
#define SOUND_MIXER             3
#define CUSTOM_SOUND_MIXER      1
#define AUDIO_OUT_HSYNC_CYCLES  212
#define LOLO_AUDIO_HSYNC_CYCLES 254
#define AUDIO_OUT_VSYNC_CYCLES  66
#define TILE_WIDTH              8
#define TILE_HEIGHT             8
#define VRAM_TILES_H            24
#define VRAM_TILES_V            26
#define SCREEN_TILES_H          24
#define SCREEN_TILES_V          26
#define FIRST_RENDER_LINE       28
#define FRAME_LINES             208

/* Mode 74 SRAM Map (0x0100..0x10FF = 4096 B):
 *   0x0100..~0x04A8 : .data + .bss (kernel + 2A03/Coproc/Net state + BGM stream buf + Lolo state)
 *   0x04B0.. 0x071F : M74_VRAM_OFF          (24 x 26 = 624 B)
 *   0x0720.. 0x0797 : M74_RTLIST_OFF        (40 x 3  = 120 B fast sprite restore list)
 *   0x07B0.. 0x07CF : NET_SHARED_32B_OFF    (32 B dual-use: CoprocVoiceShadow[3] (12B) OR UzeNet request[26])
 *   0x07D0.. 0x07DF : M74_PAL_OFF           (16 B RAM palette)
 *   0x07E0.. 0x07EF : M74_RAMTD_OFF         (16 B RAM tile descriptors: 3 x 5 B)
 *   0x07F0.. 0x07FF : M74_VIDEO_STACK       (16 B video scanline stack)
 *   0x0800.. 0x0CFF : M74_RAMTILES_OFF      (40 RAM tiles x 32 B = 1280 B; 0x0C00..0x0CFF AUDIO_SD_BUF)
 *   0x0D00.. 0x0EFF : Dual-use 512 B (mutually exclusive: BRR4 mode vs Online UzeNet+Voice):
 *       BRR4 Mode:   0x0D00..0x0D3F COPROC_TX_RING (64 B),
 *                    0x0D40..0x0EEF COPROC_ADPCM_RING (48 x 9 B = 432 B = 24.4 ms block-atomic!)
 *       Online Mode: 0x0E00..0x0E3F NET_RX_RING (64 B), 0x0E40..0x0E7F NET_TX_RING (64 B),
 *                    0x0E80..0x0EBF VOICE_PCM_RING (64 B), 0x0EC0..0x0EE9 UnMinimal (42 B),
 *                    0x0EEA..0x0EFF CHAT_TX_BUF (22 B)
 *   0x0F00.. 0x0FFF : M74_PALBUF            (256 B internal scanline palette LUT)
 *   0x1000.. 0x10FF : Main C stack          (256 B growing down from RAMEND = 0x10FF)
 */
#define M74_VRAM_OFF            0x04B0
#define M74_VRAM_W              24
#define M74_VRAM_H              26
#define M74_VRAM_P              24
#define M74_RTLIST_OFF          0x0720
#define NET_SHARED_32B_OFF      0x07B0
#define M74_PAL_OFF             0x07D0
#define M74_RAMTD_OFF           0x07E0
#define M74_VIDEO_STACK         0x07F0
#define M74_RAMTILES_OFF        0x0800
#define M74_MAX_RAMTILES        40
#define COPROC_TX_RING_OFF      0x0D00
#define COPROC_ADPCM_RING_OFF   0x0D40
#define COPROC_BRR_BLOCKS       48
#define COPROC_ADPCM_RING_SIZE  (COPROC_BRR_BLOCKS * 9)
#define NET_RX_RING_OFF         0x0E00
#define NET_TX_RING_OFF         0x0E40
#define VOICE_PCM_RING_OFF      0x0E80
#define NET_SERIAL_OFF          0x0EC0
#define CHAT_TX_BUF_OFF         0x0EEA
#define M74_PALBUF              0x0F00

/* Dedicated fast 4bpp Lolo sprite compositor instead of generic M74_BlitSprite */
#define M74_SPR_ENABLE          0
#define M74_MSK_ENABLE          0
#define M74_RECTB_OFF           0
#define M74_M2_ENABLE           0
#define M74_M3_ENABLE           0
#define M74_SD_ENABLE           0
#define M74_RESET_ENABLE        0
#define M74_ROWS_PTRE           1
#define M74_PAL_PTRE            0
#define M74_RTLIST_PTRE         0

#endif

/* Trim unused canonical un_minimal_avr.S paths to stay comfortably under 60 KB */
#define UN_MINIMAL_BAUD_SWITCH 0
#define UN_MINIMAL_SNAPSHOT_RX 0
