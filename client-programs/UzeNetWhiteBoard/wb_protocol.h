/*
 * UzeNetWhiteBoard — Shared Wire Protocol (ATmega644 Client <-> Central Python Server)
 *
 * Transport: Single authenticated UMX1 UDP tunnel via COPROC_CMD_UMX_IO
 *   - Stream 1 (UMX_SVC_WB    = 0x0A): Rooms, authoritative 160x176 4bpp drawing ops,
 *                                      live multi-user cursors, undo, RLE snapshot sync
 *   - Stream 2 (UMX_SVC_AUDIO = 0x05): Unreliable full-duplex 4-bit IMA-ADPCM voice chat
 *                                      with server-side N-minus-1 mixing (no 4/8 player cap!)
 */
#ifndef WB_PROTOCOL_H
#define WB_PROTOCOL_H

#include <stdint.h>

#define WB_PROTO_VER          1u

/* UMX1 tunnel defaults (public central server; switchable to 127.0.0.1 in UI) */
#define WB_UMX_SID            0x555A5742ul /* "UZWB" */
#define WB_UMX_KEY_BYTE(i)    ((uint8_t)((0x57u + (uint16_t)(i) * 11u) & 0xFFu))

#ifndef WB_PUBLIC_IP_0
#define WB_PUBLIC_IP_0        54u
#define WB_PUBLIC_IP_1        91u
#define WB_PUBLIC_IP_2        103u
#define WB_PUBLIC_IP_3        195u
#endif
#ifndef WB_DEFAULT_PORT
#define WB_DEFAULT_PORT       8449u
#endif

/* Logical UMX1 streams */
#define WB_STREAM_DRAW        1u
#define WB_STREAM_VOICE       2u
#define WB_UMX_SVC_AUDIO      0x05u
#define WB_UMX_SVC_WB         0x0Au
#define WB_UMX_FLAG_UNREL     0x01u

/* Stream 1 (Whiteboard) — Client -> Server */
#define WB_C_HELLO            0x01u /* [0x01][ver:u8][nick_len:u8][nick...] */
#define WB_C_LIST_ROOMS       0x10u /* [0x10] */
#define WB_C_CREATE_ROOM      0x11u /* [0x11][name_len:u8][name...] */
#define WB_C_JOIN_ROOM        0x12u /* [0x12][room_id:u8] */
#define WB_C_LEAVE_ROOM       0x13u /* [0x13] */
#define WB_C_REQ_SYNC         0x14u /* [0x14][start_row:u8] */
#define WB_C_DRAW_OP          0x20u /* [0x20][op:u8][color:u8][arg:u8][x0:u8][y0:u8][x1:u8][y1:u8][text...] */
#define WB_C_CURSOR           0x21u /* [0x21][x:u8][y:u8][color:u8][tool:u8][flags:u8] */

/* Stream 1 (Whiteboard) — Server -> Client */
#define WB_S_HELLO_OK         0x81u /* [0x81][uid:u16le][max_users:u8][room_cnt:u8] */
#define WB_S_ROOM_LIST        0x90u /* [0x90][cnt:u8] + cnt*([rid:u8][users:u8][flags:u8][name:10B]) */
#define WB_S_ROOM_JOINED      0x91u /* [0x91][status:u8][rid:u8][uid:u16le][users:u8][name:10B] */
#define WB_S_ROOM_USERS       0x92u /* [0x92][rid:u8][users:u8][talkers:u8] */
#define WB_S_DRAW_OP          0xA0u /* [0xA0][uid:u16le][op:u8][color:u8][arg:u8][x0:u8][y0:u8][x1:u8][y1:u8][text...] */
#define WB_S_CURSOR           0xA1u /* [0xA1][uid:u16le][x:u8][y:u8][color:u8][tool:u8][flags:u8] */
#define WB_S_SNAP_ROWS        0xA2u /* [0xA2][start_row:u8][row_cnt:u8][flags:u8][rle_data...] */
#define WB_S_PEER_LEFT        0xA3u /* [0xA3][uid:u16le][users:u8] */

/* Drawing op types (carried in WB_C_DRAW_OP / WB_S_DRAW_OP) */
#define WB_OP_PEN             1u    /* Segment (x0,y0)->(x1,y1), arg=radius (0..2) */
#define WB_OP_LINE            2u    /* Straight line (x0,y0)->(x1,y1), arg=radius (0..2) */
#define WB_OP_RECT            3u    /* Rect (x0,y0)..(x1,y1), arg: 0=outline, 1=filled */
#define WB_OP_CIRCLE          4u    /* Circle center (x0,y0), x1=radius, arg: 0=outline, 1=filled */
#define WB_OP_FILL            5u    /* Flood fill at (x0,y0) with color */
#define WB_OP_TEXT            6u    /* 5x7 ASCII text at (x0,y0), arg=len (1..24), trailing ASCII */
#define WB_OP_CLEAR           7u    /* Clear canvas to color */
#define WB_OP_UNDO            8u    /* Pop server undo history (triggers dirty row sync) */

/* Cursor flags */
#define WB_CUR_DRAWING        (1u << 0)
#define WB_CUR_TALKING        (1u << 1)

/* Snapshot row flags */
#define WB_SNAP_COMPLETE      (1u << 0)

/* Stream 2 (Voice) — Client -> Server & Server -> Client */
#define WB_C_VOICE_TX         0x30u /* [0x30][flags:u8][seq:u8][adpcm_bytes:0..66B] */
#define WB_S_VOICE_RX         0xB0u /* [0xB0][status_vu:u8][talkers:u8][top_uid:u16le][pred_lo][pred_hi][step_idx][adpcm:33B] */

/* Voice TX flags */
#define WB_VTX_RESET          (1u << 0) /* Reset server ADPCM decoder for this client */
#define WB_VTX_RATE_7867      (1u << 1) /* 0=3933 Hz (33 B/frame), 1=7867 Hz (66 B/frame) */
#define WB_VTX_PTT            (1u << 2) /* Push-to-talk active */
#define WB_VTX_VAD            (1u << 3) /* Mic VAD active */
#define WB_VTX_TEST_TONE      (1u << 4) /* Server injects clean 440 Hz test tone for mic-less clients */

/* Voice RX status_vu byte */
#define WB_VRX_VU_MASK        0x07u     /* Bits 0..2: 3-bit mixed RX VU level (0..7) */
#define WB_VRX_ACTIVE         (1u << 3) /* At least one remote user is speaking */
#define WB_VRX_RATE_7867      (1u << 4) /* 0=3933 Hz (33 B = 66 samples) */
#define WB_VRX_SELF_ACK       (1u << 5) /* Server heard our own uplink recently */

/* Voice packet sizing */
#define WB_VOICE_FRAME_BYTES  33u       /* 66 samples @ 3,933 Hz = 4-bit IMA-ADPCM */
#define WB_VOICE_RX_HDR_SIZE  8u        /* [0xB0][status_vu][talkers][uid_lo][uid_hi][pred_lo][pred_hi][step] */

#endif /* WB_PROTOCOL_H */
