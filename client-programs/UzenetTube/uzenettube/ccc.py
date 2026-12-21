"""4x4 Color Cell Compression (CCC) + temporal delta encoder & bit-exact AVR decoder."""

from __future__ import annotations

import struct
from dataclasses import dataclass
import numpy as np

from uzenettube.protocol import (
    BLOCKS_X,
    BLOCKS_Y,
    BLOCK_SIZE,
    KEYFRAME_BYTES,
    MASK_BYTES,
    NUM_BLOCKS,
    ROW_BYTES,
    UZEBOX_PALETTE,
    UZEBOX_PALETTE_F32,
    VIDEO_H,
    VIDEO_W,
    VTYPE_DELTA_LIST,
    VTYPE_DELTA_MASK,
    VTYPE_KEYFRAME,
    VTYPE_SKIP,
    rgb24_to_rgb332,
)

# 4x4 normalized Bayer matrix in [-0.5, +0.5)
_BAYER_4X4 = (
    np.array(
        [
            [0, 8, 2, 10],
            [12, 4, 14, 6],
            [3, 11, 1, 9],
            [15, 7, 13, 5],
        ],
        dtype=np.float32,
    )
    / 16.0
    - 0.5
)

# Channel quantization steps for Uzebox RGB332: R=255/7, G=255/7, B=255/3
_QUANT_STEPS = np.array([255.0 / 7.0, 255.0 / 7.0, 255.0 / 3.0], dtype=np.float32)

# Perceptual weights (2*R + 4*G + 1*B)
_WEIGHTS = np.array([2.0, 4.0, 1.0], dtype=np.float32)

# Bit weights for packing 4 pixels per row into nibbles:
#   even rows (0, 2): MSB = leftmost pixel (shifted via `lsl` on AVR)
#   odd  rows (1, 3): LSB = leftmost pixel (shifted via `lsr` on AVR, eliminating `swap`!)
_ROW_BIT_WEIGHTS_EVEN = np.array([8, 4, 2, 1], dtype=np.uint8)
_ROW_BIT_WEIGHTS_ODD  = np.array([1, 2, 4, 8], dtype=np.uint8)


@dataclass
class EncodeFrameStats:
    vtype: int
    dirty_blocks: int
    video_bytes: int
    psnr_db: float
    bucket_bytes: float


def _blocks_from_frame(frame_rgb24: np.ndarray) -> np.ndarray:
    """Reshape (72, 128, 3) frame into (576, 16, 3) float32 blocks."""
    # (18, 4, 32, 4, 3) -> (18, 32, 4, 4, 3) -> (576, 16, 3)
    return (
        frame_rgb24.reshape(BLOCKS_Y, BLOCK_SIZE, BLOCKS_X, BLOCK_SIZE, 3)
        .transpose(0, 2, 1, 3, 4)
        .reshape(NUM_BLOCKS, 16, 3)
        .astype(np.float32)
    )


def _frame_from_blocks(blocks_rgb: np.ndarray) -> np.ndarray:
    """Reshape (576, 16, 3) uint8 blocks back to (72, 128, 3) RGB24 image."""
    return (
        blocks_rgb.reshape(BLOCKS_Y, BLOCKS_X, BLOCK_SIZE, BLOCK_SIZE, 3)
        .transpose(0, 2, 1, 3, 4)
        .reshape(VIDEO_H, VIDEO_W, 3)
    )


def quantize_ccc_frame(
    frame_rgb24: np.ndarray,
    dither_strength: float = 0.65,
) -> tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray, np.ndarray]:
    """Quantize a (72, 128, 3) RGB24 frame into striped 4x4 CCC arrays.

    Returns (fg[576], bg[576], pat_hi[576], pat_lo[576], recon_blocks[576, 16, 3]).
    """
    src_blocks = _blocks_from_frame(frame_rgb24)  # (576, 16, 3)

    if dither_strength > 0.0:
        bayer_flat = _BAYER_4X4.reshape(1, 16, 1) * (_QUANT_STEPS.reshape(1, 1, 3) * dither_strength)
        work_blocks = np.clip(src_blocks + bayer_flat, 0.0, 255.0)
    else:
        work_blocks = src_blocks

    # Step 1: initial split by weighted luma mean
    luma = (
        work_blocks[..., 0] * 0.299
        + work_blocks[..., 1] * 0.587
        + work_blocks[..., 2] * 0.114
    )  # (576, 16)
    luma_mean = luma.mean(axis=1, keepdims=True)
    mask = luma >= luma_mean  # (576, 16) bool

    # Step 2: 2-means refinement (handles isoluminant color edges cleanly)
    for _ in range(2):
        cnt_fg = mask.sum(axis=1, keepdims=True)  # (576, 1)
        cnt_bg = 16 - cnt_fg

        sum_fg = (work_blocks * mask[..., None]).sum(axis=1)  # (576, 3)
        sum_bg = (work_blocks * (~mask)[..., None]).sum(axis=1)  # (576, 3)

        block_mean = work_blocks.mean(axis=1)
        c_fg = np.where(cnt_fg > 0, sum_fg / np.maximum(cnt_fg, 1), block_mean)
        c_bg = np.where(cnt_bg > 0, sum_bg / np.maximum(cnt_bg, 1), block_mean)

        d_fg = ((work_blocks - c_fg[:, None, :]) ** 2 * _WEIGHTS).sum(axis=2)
        d_bg = ((work_blocks - c_bg[:, None, :]) ** 2 * _WEIGHTS).sum(axis=2)
        mask = d_fg <= d_bg

    # Final cluster means -> quantize to Uzebox RGB332
    cnt_fg = mask.sum(axis=1, keepdims=True)
    cnt_bg = 16 - cnt_fg
    block_mean = work_blocks.mean(axis=1)
    sum_fg = (work_blocks * mask[..., None]).sum(axis=1)
    sum_bg = (work_blocks * (~mask)[..., None]).sum(axis=1)
    c_fg = np.where(cnt_fg > 0, sum_fg / np.maximum(cnt_fg, 1), block_mean)
    c_bg = np.where(cnt_bg > 0, sum_bg / np.maximum(cnt_bg, 1), block_mean)

    fg_332 = rgb24_to_rgb332(c_fg)  # (576,) uint8
    bg_332 = rgb24_to_rgb332(c_bg)  # (576,) uint8

    # Re-assign each pixel using the EXACT quantized Uzebox DAC colors
    fg_rgb = UZEBOX_PALETTE_F32[fg_332]  # (576, 3)
    bg_rgb = UZEBOX_PALETTE_F32[bg_332]  # (576, 3)

    d_fg = ((work_blocks - fg_rgb[:, None, :]) ** 2 * _WEIGHTS).sum(axis=2)
    d_bg = ((work_blocks - bg_rgb[:, None, :]) ** 2 * _WEIGHTS).sum(axis=2)
    final_mask = (d_fg <= d_bg).astype(np.uint8)  # (576, 16)

    # Canonicalize flat blocks (where fg == bg) so delta comparisons are deterministic
    same = fg_332 == bg_332
    if np.any(same):
        final_mask[same] = 0

    # Pack 16 bits into pat_hi (row 0 MSB-first, row 1 LSB-first) and pat_lo (row 2 MSB, row 3 LSB)
    rows = final_mask.reshape(NUM_BLOCKS, 4, 4)
    nib_r0 = (rows[:, 0, :] * _ROW_BIT_WEIGHTS_EVEN[None, :]).sum(axis=1).astype(np.uint8)
    nib_r1 = (rows[:, 1, :] * _ROW_BIT_WEIGHTS_ODD[None, :]).sum(axis=1).astype(np.uint8)
    nib_r2 = (rows[:, 2, :] * _ROW_BIT_WEIGHTS_EVEN[None, :]).sum(axis=1).astype(np.uint8)
    nib_r3 = (rows[:, 3, :] * _ROW_BIT_WEIGHTS_ODD[None, :]).sum(axis=1).astype(np.uint8)
    pat_hi = ((nib_r0 << 4) | nib_r1).astype(np.uint8)
    pat_lo = ((nib_r2 << 4) | nib_r3).astype(np.uint8)

    # Exact reconstructed RGB24 blocks for remote framebuffer tracking
    recon_blocks = np.where(
        final_mask[..., None].astype(bool),
        UZEBOX_PALETTE[fg_332][:, None, :],
        UZEBOX_PALETTE[bg_332][:, None, :],
    )

    # Wire byte 0 is pre-XORed diff = fg ^ bg so AVR scanline kernel skips `eor`
    diff_332 = np.bitwise_xor(fg_332, bg_332)
    return diff_332, bg_332, pat_hi, pat_lo, recon_blocks


def _pack_keyframe_rows(fg: np.ndarray, bg: np.ndarray, pat_hi: np.ndarray, pat_lo: np.ndarray) -> bytes:
    """Pack 22 block-rows x 160 B: [fg0,bg0,...,fg39,bg39, pat_hi[0..39], pat_lo[0..39]]."""
    out = bytearray(KEYFRAME_BYTES)
    fg2 = fg.reshape(BLOCKS_Y, BLOCKS_X)
    bg2 = bg.reshape(BLOCKS_Y, BLOCKS_X)
    hi2 = pat_hi.reshape(BLOCKS_Y, BLOCKS_X)
    lo2 = pat_lo.reshape(BLOCKS_Y, BLOCKS_X)
    for by in range(BLOCKS_Y):
        off = by * ROW_BYTES
        fg_bg = np.empty(BLOCKS_X * 2, dtype=np.uint8)
        fg_bg[0::2] = fg2[by]
        fg_bg[1::2] = bg2[by]
        out[off : off + BLOCKS_X * 2] = fg_bg.tobytes()
        out[off + BLOCKS_X * 2 : off + BLOCKS_X * 3] = hi2[by].tobytes()
        out[off + BLOCKS_X * 3 : off + BLOCKS_X * 4] = lo2[by].tobytes()
    return bytes(out)


def _unpack_keyframe_rows(payload: bytes) -> tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray]:
    arr = np.frombuffer(payload, dtype=np.uint8).reshape(BLOCKS_Y, ROW_BYTES)
    fg = arr[:, 0 : BLOCKS_X * 2 : 2].reshape(NUM_BLOCKS).copy()
    bg = arr[:, 1 : BLOCKS_X * 2 : 2].reshape(NUM_BLOCKS).copy()
    hi = arr[:, BLOCKS_X * 2 : BLOCKS_X * 3].reshape(NUM_BLOCKS).copy()
    lo = arr[:, BLOCKS_X * 3 : BLOCKS_X * 4].reshape(NUM_BLOCKS).copy()
    return fg, bg, hi, lo


class CccDeltaEncoder:
    """Stateful 4x4 CCC + dirty-block delta encoder with leaky-bucket VBR rate control."""

    def __init__(
        self,
        target_video_bytes_per_tick: float = 880.0,
        dither_strength: float = 0.65,
        hysteresis_threshold: float = 1800.0,
        keyframe_interval: int = 0,
        bucket_capacity: float = 32_768.0,
    ) -> None:
        self.target_vbytes = float(target_video_bytes_per_tick)
        self.dither_strength = float(dither_strength)
        self.hysteresis_threshold = float(hysteresis_threshold)
        self.keyframe_interval = int(keyframe_interval)
        self.bucket_capacity = float(bucket_capacity)

        # Leaky-bucket VBR credit (starts half full so initial scene cut is crisp)
        self.bucket: float = self.bucket_capacity * 0.5
        self.frame_idx: int = 0

        # Remote Uzebox framebuffer state
        self.has_reference: bool = False
        self.remote_fg = np.zeros(NUM_BLOCKS, dtype=np.uint8)
        self.remote_bg = np.zeros(NUM_BLOCKS, dtype=np.uint8)
        self.remote_hi = np.zeros(NUM_BLOCKS, dtype=np.uint8)
        self.remote_lo = np.zeros(NUM_BLOCKS, dtype=np.uint8)
        self.remote_rgb = np.zeros((NUM_BLOCKS, 16, 3), dtype=np.float32)

    def reset(self) -> None:
        self.has_reference = False
        self.frame_idx = 0
        self.bucket = self.bucket_capacity * 0.5

    def set_target_video_bytes_per_tick(self, target_vbytes: float) -> None:
        self.target_vbytes = float(target_vbytes)

    def encode_frame(
        self,
        frame_rgb24: np.ndarray,
        force_keyframe: bool = False,
    ) -> tuple[int, bytes, EncodeFrameStats]:
        """Encode one (72, 128, 3) RGB24 frame -> (vtype, video_bytes, stats)."""
        src_blocks = _blocks_from_frame(frame_rgb24)
        fg, bg, pat_hi, pat_lo, recon_u8 = quantize_ccc_frame(
            frame_rgb24, dither_strength=self.dither_strength
        )
        recon_f32 = recon_u8.astype(np.float32)

        # Replenish VBR bucket with this tick's average video budget
        self.bucket = min(self.bucket_capacity, self.bucket + self.target_vbytes)

        is_kf = (
            force_keyframe
            or not self.has_reference
            or (self.keyframe_interval > 0 and self.frame_idx % self.keyframe_interval == 0)
        )

        if is_kf:
            payload = _pack_keyframe_rows(fg, bg, pat_hi, pat_lo)
            self.remote_fg[:] = fg
            self.remote_bg[:] = bg
            self.remote_hi[:] = pat_hi
            self.remote_lo[:] = pat_lo
            self.remote_rgb[:] = recon_f32
            self.has_reference = True
            self.bucket = max(-self.bucket_capacity * 0.5, self.bucket - len(payload))
            psnr = self._calc_psnr(src_blocks, self.remote_rgb)
            self.frame_idx += 1
            return VTYPE_KEYFRAME, payload, EncodeFrameStats(
                vtype=VTYPE_KEYFRAME,
                dirty_blocks=NUM_BLOCKS,
                video_bytes=len(payload),
                psnr_db=psnr,
                bucket_bytes=self.bucket,
            )

        # Compute perceptual improvement per block if updated vs kept
        err_keep = ((src_blocks - self.remote_rgb) ** 2 * _WEIGHTS).sum(axis=(1, 2))
        err_new = ((src_blocks - recon_f32) ** 2 * _WEIGHTS).sum(axis=(1, 2))
        gain = err_keep - err_new

        # Don't bother sending blocks whose bytes didn't actually change
        changed_bytes = (
            (fg != self.remote_fg)
            | (bg != self.remote_bg)
            | (pat_hi != self.remote_hi)
            | (pat_lo != self.remote_lo)
        )

        # Adaptive threshold based on VBR bucket fullness
        bucket_ratio = self.bucket / self.bucket_capacity
        if bucket_ratio < 0.25:
            # Running low on budget: be pickier about small gains
            thresh = self.hysteresis_threshold * (1.0 + (0.25 - bucket_ratio) * 6.0)
        elif bucket_ratio > 0.75:
            # Plenty of budget: allow finer cleanup updates
            thresh = self.hysteresis_threshold * 0.6
        else:
            thresh = self.hysteresis_threshold

        candidates = np.flatnonzero(changed_bytes & (gain > thresh))

        # Determine max bytes allowed this tick from VBR bucket
        if self.bucket > 6400.0:
            max_bytes = KEYFRAME_BYTES  # Allow full scene-cut update!
        elif self.bucket > 0.0:
            max_bytes = int(min(float(KEYFRAME_BYTES), self.target_vbytes + self.bucket * 0.5))
        else:
            # Over budget: throttle smoothly until bucket recovers
            max_bytes = int(max(120.0, self.target_vbytes * 0.45))

        # Convert byte budget into max dirty blocks
        if max_bytes >= KEYFRAME_BYTES:
            max_blocks = NUM_BLOCKS
        elif max_bytes > MASK_BYTES:
            max_blocks = min(NUM_BLOCKS, (max_bytes - MASK_BYTES) // 4)
        else:
            max_blocks = max(0, (max_bytes - 2) // 6)

        if len(candidates) > max_blocks:
            # Pick top-K blocks by perceptual gain
            top_order = np.argpartition(gain[candidates], -max_blocks)[-max_blocks:]
            dirty_idx = np.sort(candidates[top_order])
        else:
            dirty_idx = candidates

        k = len(dirty_idx)
        if k == 0:
            vtype = VTYPE_SKIP
            payload = b""
        elif k > (NUM_BLOCKS - 50):
            vtype = VTYPE_KEYFRAME
            payload = _pack_keyframe_rows(fg, bg, pat_hi, pat_lo)
            dirty_idx = np.arange(NUM_BLOCKS, dtype=np.int64)
            k = NUM_BLOCKS
        elif (2 + 6 * k) < (MASK_BYTES + 4 * k):
            # V_DELTA_LIST: uint16 count + k * (uint16 idx, fg, bg, pat_hi, pat_lo)
            vtype = VTYPE_DELTA_LIST
            buf = bytearray(2 + 6 * k)
            struct.pack_into("<H", buf, 0, k)
            off = 2
            for idx in dirty_idx.tolist():
                struct.pack_into(
                    "<HBBBB",
                    buf,
                    off,
                    idx,
                    int(fg[idx]),
                    int(bg[idx]),
                    int(pat_hi[idx]),
                    int(pat_lo[idx]),
                )
                off += 6
            payload = bytes(buf)
        else:
            # V_DELTA_MASK: 72-byte bitmask (LSB first per byte) + k * (fg, bg, pat_hi, pat_lo)
            vtype = VTYPE_DELTA_MASK
            mask_bits = np.zeros(NUM_BLOCKS, dtype=np.uint8)
            mask_bits[dirty_idx] = 1
            mask_bytes = np.packbits(mask_bits, bitorder="little").tobytes()
            blocks_packed = np.stack(
                [fg[dirty_idx], bg[dirty_idx], pat_hi[dirty_idx], pat_lo[dirty_idx]],
                axis=1,
            ).tobytes()
            payload = mask_bytes + blocks_packed

        if k > 0:
            self.remote_fg[dirty_idx] = fg[dirty_idx]
            self.remote_bg[dirty_idx] = bg[dirty_idx]
            self.remote_hi[dirty_idx] = pat_hi[dirty_idx]
            self.remote_lo[dirty_idx] = pat_lo[dirty_idx]
            self.remote_rgb[dirty_idx] = recon_f32[dirty_idx]

        self.bucket = max(-self.bucket_capacity * 0.5, self.bucket - len(payload))
        psnr = self._calc_psnr(src_blocks, self.remote_rgb)
        self.frame_idx += 1

        return vtype, payload, EncodeFrameStats(
            vtype=vtype,
            dirty_blocks=k,
            video_bytes=len(payload),
            psnr_db=psnr,
            bucket_bytes=self.bucket,
        )

    @staticmethod
    def _calc_psnr(src_blocks: np.ndarray, recon_blocks: np.ndarray) -> float:
        mse = float(np.mean((src_blocks - recon_blocks) ** 2))
        if mse <= 1e-9:
            return 99.0
        return float(10.0 * np.log10((255.0 * 255.0) / mse))


class CccDeltaDecoder:
    """Bit-exact ATmega644-equivalent 4x4 CCC framebuffer + delta decoder."""

    def __init__(self) -> None:
        self.fg = np.zeros(NUM_BLOCKS, dtype=np.uint8)
        self.bg = np.zeros(NUM_BLOCKS, dtype=np.uint8)
        self.pat_hi = np.zeros(NUM_BLOCKS, dtype=np.uint8)
        self.pat_lo = np.zeros(NUM_BLOCKS, dtype=np.uint8)

    def apply(self, vtype: int, payload: bytes) -> int:
        """Apply a video payload to internal SRAM arrays; returns updated block count."""
        if vtype == VTYPE_SKIP:
            return 0
        if vtype == VTYPE_KEYFRAME:
            if len(payload) != KEYFRAME_BYTES:
                raise ValueError(f"Bad keyframe size {len(payload)}")
            self.fg[:], self.bg[:], self.pat_hi[:], self.pat_lo[:] = _unpack_keyframe_rows(payload)
            return NUM_BLOCKS
        if vtype == VTYPE_DELTA_LIST:
            (count,) = struct.unpack_from("<H", payload, 0)
            off = 2
            for _ in range(count):
                idx, fg_b, bg_b, hi_b, lo_b = struct.unpack_from("<HBBBB", payload, off)
                self.fg[idx] = fg_b
                self.bg[idx] = bg_b
                self.pat_hi[idx] = hi_b
                self.pat_lo[idx] = lo_b
                off += 6
            return count
        if vtype == VTYPE_DELTA_MASK:
            mask_arr = np.frombuffer(payload[:MASK_BYTES], dtype=np.uint8)
            bits = np.unpackbits(mask_arr, bitorder="little")[:NUM_BLOCKS]
            dirty_idx = np.flatnonzero(bits)
            k = len(dirty_idx)
            vals = np.frombuffer(payload[MASK_BYTES:], dtype=np.uint8).reshape(k, 4)
            self.fg[dirty_idx] = vals[:, 0]
            self.bg[dirty_idx] = vals[:, 1]
            self.pat_hi[dirty_idx] = vals[:, 2]
            self.pat_lo[dirty_idx] = vals[:, 3]
            return k
        raise ValueError(f"Unknown vtype {vtype}")

    def render_rgb24(self) -> np.ndarray:
        """Render current CCC framebuffer to (VIDEO_H, VIDEO_W, 3) uint8 RGB24 image."""
        # Unpack pat_hi (row 0 MSB-first, row 1 LSB-first) and pat_lo (row 2 MSB, row 3 LSB)
        bits_hi = np.unpackbits(self.pat_hi[:, None], axis=1, bitorder="big")
        bits_lo = np.unpackbits(self.pat_lo[:, None], axis=1, bitorder="big")
        r0 = bits_hi[:, 0:4]
        r1 = bits_hi[:, 7:3:-1]
        r2 = bits_lo[:, 0:4]
        r3 = bits_lo[:, 7:3:-1]
        bits = np.concatenate([r0, r1, r2, r3], axis=1).astype(bool)

        fg_332 = np.bitwise_xor(self.fg, self.bg)  # self.fg stores pre-XORed diff
        fg_rgb = UZEBOX_PALETTE[fg_332][:, None, :]
        bg_rgb = UZEBOX_PALETTE[self.bg][:, None, :]
        blocks = np.where(bits[..., None], fg_rgb, bg_rgb)
        return _frame_from_blocks(blocks)
