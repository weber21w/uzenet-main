"""Wire format definitions, Uzebox RGB332 palette, and framing helpers."""

from __future__ import annotations

import struct
from dataclasses import dataclass
import numpy as np

# Dual-mode video geometry (exact 1,344 active AVR cycles = 46.93 us in BOTH modes!)
#   Mode 0 (Color 4x4 CCC):   192x144 (48x36 = 1,728 blocks @ 7 cyc/px, 192 B/row, 6,912 B FB)
#   Mode 1 (Hi-Res 8x4 CCC):  224x144 (28x36 = 1,008 blocks @ 6 cyc/px, 168 B/row, 6,048 B FB)
VIDEO_SRC_W = 224
VIDEO_SRC_H = 144

VIDEO_W = 192
VIDEO_H = 144
BLOCK_SIZE = 4
BLOCKS_X = VIDEO_W // BLOCK_SIZE  # 48
BLOCKS_Y = VIDEO_H // BLOCK_SIZE  # 36
NUM_BLOCKS = BLOCKS_X * BLOCKS_Y  # 1728
MASK_BYTES = NUM_BLOCKS // 8      # 216
KEYFRAME_BYTES = NUM_BLOCKS * 4   # 6912
ROW_BYTES = BLOCKS_X * 4          # 192 (96B fg/bg interleaved + 48B pat_hi + 48B pat_lo)

HIRES_W = 224
HIRES_BLOCKS_X = HIRES_W // 8            # 28
HIRES_NUM_BLOCKS = HIRES_BLOCKS_X * BLOCKS_Y  # 1008
HIRES_MASK_BYTES = HIRES_NUM_BLOCKS // 8      # 126
HIRES_ROW_BYTES = HIRES_BLOCKS_X * 6          # 168 (56B fg/bg + 4x28B pat_r0..3)
HIRES_KEYFRAME_BYTES = HIRES_NUM_BLOCKS * 6   # 6048

# NTSC timing (ATmega644 @ 28.636363 MHz, 1820 cycles/line, 262 lines/field)
NTSC_LINE_RATE = 28_636_363.0 / 1820.0   # 15734.265 Hz
NTSC_FIELD_RATE = NTSC_LINE_RATE / 262.0 # 60.0544 Hz
TICK_FIELDS = 2                          # 2 NTSC fields per A/V tick
TICK_FPS = NTSC_FIELD_RATE / TICK_FIELDS # 30.0272 Hz
AUDIO_SAMPLE_RATE = int(round(NTSC_LINE_RATE))  # 15734 Hz
AUDIO_SAMPLES_PER_TICK = 262 * TICK_FIELDS      # 524 samples / tick
AUDIO_ADPCM_BYTES_PER_TICK = AUDIO_SAMPLES_PER_TICK // 2  # 262 bytes

# SPI RAM ring buffer constants (23LC1024 = 128 KiB)
SPIRAM_SIZE = 128 * 1024
SPIRAM_PREBUFFER_READY = 96 * 1024
SPIRAM_HIGH_WATERMARK = 112 * 1024
SPIRAM_LOW_WATERMARK = 4 * 1024

# Stream file / tick constants
UZV_FILE_MAGIC = b"UZV1"
TICK_MAGIC = 0x55
TICK_HEADER_FMT = "<BBHH"  # magic(1), flags(1), audio_len(2), video_len(2)
TICK_HEADER_SIZE = struct.calcsize(TICK_HEADER_FMT)

# Tick flags bitfield
VTYPE_MASK = 0x03
VTYPE_SKIP = 0x00
VTYPE_KEYFRAME = 0x01
VTYPE_DELTA_COMPACT = 0x02
VTYPE_DELTA_MASK = 0x02
VTYPE_DELTA_LIST = 0x03

ATYPE_SHIFT = 2
ATYPE_MASK = 0x0C
ATYPE_PCM8_7867 = 0x00
ATYPE_ADPCM4_7867 = 0x01
ATYPE_ADPCM4_15734 = 0x02
ATYPE_SILENCE = 0x03

FLAG_ADPCM_SYNC = 0x10  # Audio payload starts with 3-byte [int16_le pred, uint8 idx]
FLAG_MODE_HIRES = 0x20  # Legacy whole-frame mode bit (0=192x144, 1=224x144)
FLAG_ROW_MODES  = 0x40  # Per-row 5-byte mode bitmask present (Mode 0/1 mixing!)
FLAG_EOS = 0x80         # End of stream

# UART burst protocol constants (AVR <-> ESP8266)
BURST_MAGIC = 0xA5
CMD_HOLD = 0x00
CMD_BURST_512 = 0x01
CMD_BURST_640 = 0x02
CMD_BURST_1536 = 0x03
CMD_RETRY = 0x04
CMD_PAUSE = 0x10
CMD_RESUME = 0x11
CMD_SEEK_FWD = 0x12
CMD_SEEK_BACK = 0x13
CMD_STOP = 0xFF

# TLS multiplexed binary control & stream opcodes (ESP8266 <-> Server Helper)
TLS_MAX_WRITE = 1536  # Safely <= 2048 B BearSSL RX buffer
TLS_HDR_FMT = "<BH"
TLS_HDR_SIZE = struct.calcsize(TLS_HDR_FMT)
TLS_MAX_PAYLOAD = TLS_MAX_WRITE - TLS_HDR_SIZE  # 1533 B
PROTO_VERSION = 1

# Client -> Server opcodes (0x01..0x0F)
MSG_PING       = 0x01
MSG_SEARCH     = 0x02
MSG_THUMB      = 0x03
MSG_PLAY       = 0x04
MSG_SEEK       = 0x05
MSG_STOP       = 0x06
MSG_QUIT       = 0x07

# Server -> Client opcodes (0x81..0x8F, 0xFF)
MSG_PONG       = 0x81
MSG_SEARCH_RES = 0x82
MSG_THUMB_DATA = 0x83
MSG_PLAY_ACK   = 0x84
MSG_STREAM     = 0x85
MSG_EOS        = 0x86
MSG_ERR        = 0xFF

SEARCH_ENTRY_FMT = "<12s32sHH"  # id[12], title[32], duration_sec, reserved = 48 B
SEARCH_ENTRY_SIZE = struct.calcsize(SEARCH_ENTRY_FMT)


def pack_play_req(
    source: str,
    target_kbps: int = 34,
    dither: float = 0.65,
    start_sec: int = 0,
) -> bytes:
    src_b = source.encode("utf-8")[:255]
    dither_u8 = max(0, min(255, int(round(dither * 255.0))))
    return struct.pack("<BBHB", int(target_kbps), dither_u8, int(start_sec), len(src_b)) + src_b


def unpack_play_req(payload: bytes) -> tuple[int, float, int, str]:
    target_kbps, dither_u8, start_sec, slen = struct.unpack_from("<BBHB", payload, 0)
    source = payload[5 : 5 + slen].decode("utf-8", "replace")
    return target_kbps, dither_u8 / 255.0, start_sec, source


def pack_search_entry(video_id: str, title: str, duration_sec: int) -> bytes:
    id_b = video_id.encode("ascii", "ignore")[:11].ljust(12, b"\x00")
    clean_title = "".join(c if 32 <= ord(c) < 127 else " " for c in title)
    title_b = clean_title.encode("ascii")[:31].ljust(32, b"\x00")
    return struct.pack(SEARCH_ENTRY_FMT, id_b, title_b, min(65535, max(0, int(duration_sec))), 0)


def build_uzebox_palette() -> np.ndarray:
    """Return (256, 3) uint8 RGB24 LUT for Uzebox PORTC BBGGGRRR format."""
    lut = np.zeros((256, 3), dtype=np.uint8)
    for idx in range(256):
        r3 = idx & 0x07
        g3 = (idx >> 3) & 0x07
        b2 = (idx >> 6) & 0x03
        lut[idx, 0] = int(round(r3 * 255.0 / 7.0))
        lut[idx, 1] = int(round(g3 * 255.0 / 7.0))
        lut[idx, 2] = int(round(b2 * 255.0 / 3.0))
    return lut


UZEBOX_PALETTE = build_uzebox_palette()
UZEBOX_PALETTE_F32 = UZEBOX_PALETTE.astype(np.float32)


def rgb24_to_rgb332(rgb: np.ndarray) -> np.ndarray:
    """Vectorized quantization of (..., 3) float/uint8 RGB24 to uint8 BBGGGRRR."""
    r = np.clip(np.rint(rgb[..., 0] * (7.0 / 255.0)), 0, 7).astype(np.uint8)
    g = np.clip(np.rint(rgb[..., 1] * (7.0 / 255.0)), 0, 7).astype(np.uint8)
    b = np.clip(np.rint(rgb[..., 2] * (3.0 / 255.0)), 0, 3).astype(np.uint8)
    return (b << 6) | (g << 3) | r


def crc16_ccitt(data: bytes, init: int = 0xFFFF) -> int:
    """CRC-16/CCITT-FALSE matching fast AVR implementation."""
    crc = init
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


@dataclass
class AvTick:
    flags: int
    audio: bytes
    video: bytes

    @property
    def vtype(self) -> int:
        return self.flags & VTYPE_MASK

    @property
    def atype(self) -> int:
        return (self.flags & ATYPE_MASK) >> ATYPE_SHIFT

    @property
    def has_adpcm_sync(self) -> bool:
        return bool(self.flags & FLAG_ADPCM_SYNC)

    @property
    def is_hires(self) -> bool:
        return bool(self.flags & FLAG_MODE_HIRES)

    @property
    def is_eos(self) -> bool:
        return bool(self.flags & FLAG_EOS)

    def pack(self) -> bytes:
        hdr = struct.pack(
            TICK_HEADER_FMT,
            TICK_MAGIC,
            self.flags,
            len(self.audio),
            len(self.video),
        )
        return hdr + self.audio + self.video


def unpack_ticks(stream_bytes: bytes) -> list[AvTick]:
    """Unpack all AvTick packets from a raw stream (or .uzv file body)."""
    offset = 0
    if stream_bytes.startswith(UZV_FILE_MAGIC):
        offset = 16
    ticks: list[AvTick] = []
    n = len(stream_bytes)
    while offset + TICK_HEADER_SIZE <= n:
        magic, flags, alen, vlen = struct.unpack_from(TICK_HEADER_FMT, stream_bytes, offset)
        if magic != TICK_MAGIC:
            raise ValueError(f"Bad tick magic 0x{magic:02X} at offset {offset}")
        offset += TICK_HEADER_SIZE
        end = offset + alen + vlen
        if end > n:
            raise ValueError(f"Truncated tick at offset {offset}: need {end}, have {n}")
        audio = stream_bytes[offset : offset + alen]
        video = stream_bytes[offset + alen : end]
        offset = end
        ticks.append(AvTick(flags=flags, audio=audio, video=video))
    return ticks


def pack_uzv_header(
    width: int = VIDEO_W,
    height: int = VIDEO_H,
    fps_x100: int = 3003,
    sample_rate: int = AUDIO_SAMPLE_RATE,
) -> bytes:
    """16-byte container header for offline .uzv files."""
    return struct.pack("<4sHHHH4x", UZV_FILE_MAGIC, width, height, fps_x100, sample_rate)
