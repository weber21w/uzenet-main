"""4-bit IMA-ADPCM encoder and bit-exact AVR-style decoder (15.734 kHz -> 8-bit PWM)."""

from __future__ import annotations

import struct
import numpy as np

INDEX_TABLE = (
    -1, -1, -1, -1, 2, 4, 6, 8,
    -1, -1, -1, -1, 2, 4, 6, 8,
)

STEP_TABLE = (
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17,
    19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
    130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
    337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
    5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
)


class ImaAdpcmEncoder:
    """Stateful 4-bit IMA-ADPCM encoder (low nibble = first sample, high nibble = second)."""

    def __init__(self) -> None:
        self.predictor: int = 0
        self.index: int = 0

    def reset(self, predictor: int = 0, index: int = 0) -> None:
        self.predictor = int(predictor)
        self.index = max(0, min(88, int(index)))

    def encode_chunk(self, samples_i16: np.ndarray, include_sync: bool = False) -> bytes:
        """Encode an even-length int16 array into packed 4-bit IMA-ADPCM bytes."""
        n = len(samples_i16)
        if n & 1:
            samples_i16 = np.append(samples_i16, samples_i16[-1])
            n += 1

        pred = self.predictor
        idx = self.index
        step_tbl = STEP_TABLE
        idx_tbl = INDEX_TABLE

        out = bytearray()
        if include_sync:
            out += struct.pack("<hB", pred, idx)

        raw = samples_i16.tolist()
        for i in range(0, n, 2):
            # Sample 0 -> low nibble
            step = step_tbl[idx]
            diff = raw[i] - pred
            nibble0 = 0
            if diff < 0:
                nibble0 = 8
                diff = -diff
            vpdiff = step >> 3
            if diff >= step:
                nibble0 |= 4
                diff -= step
                vpdiff += step
            step_h = step >> 1
            if diff >= step_h:
                nibble0 |= 2
                diff -= step_h
                vpdiff += step_h
            step_q = step >> 2
            if diff >= step_q:
                nibble0 |= 1
                vpdiff += step_q
            if nibble0 & 8:
                pred -= vpdiff
                if pred < -32768:
                    pred = -32768
            else:
                pred += vpdiff
                if pred > 32767:
                    pred = 32767
            idx += idx_tbl[nibble0]
            if idx < 0:
                idx = 0
            elif idx > 88:
                idx = 88

            # Sample 1 -> high nibble
            step = step_tbl[idx]
            diff = raw[i + 1] - pred
            nibble1 = 0
            if diff < 0:
                nibble1 = 8
                diff = -diff
            vpdiff = step >> 3
            if diff >= step:
                nibble1 |= 4
                diff -= step
                vpdiff += step
            step_h = step >> 1
            if diff >= step_h:
                nibble1 |= 2
                diff -= step_h
                vpdiff += step_h
            step_q = step >> 2
            if diff >= step_q:
                nibble1 |= 1
                vpdiff += step_q
            if nibble1 & 8:
                pred -= vpdiff
                if pred < -32768:
                    pred = -32768
            else:
                pred += vpdiff
                if pred > 32767:
                    pred = 32767
            idx += idx_tbl[nibble1]
            if idx < 0:
                idx = 0
            elif idx > 88:
                idx = 88

            out.append(nibble0 | (nibble1 << 4))

        self.predictor = pred
        self.index = idx
        return bytes(out)


class ImaAdpcmDecoder:
    """Bit-exact AVR-equivalent 4-bit IMA-ADPCM decoder."""

    def __init__(self) -> None:
        self.predictor: int = 0
        self.index: int = 0

    def reset(self, predictor: int = 0, index: int = 0) -> None:
        self.predictor = int(predictor)
        self.index = max(0, min(88, int(index)))

    def decode_chunk(self, data: bytes, has_sync: bool = False) -> np.ndarray:
        """Decode packed ADPCM bytes to int16 samples."""
        offset = 0
        if has_sync:
            pred, idx = struct.unpack_from("<hB", data, 0)
            self.predictor = pred
            self.index = min(88, idx)
            offset = 3

        pred = self.predictor
        idx = self.index
        step_tbl = STEP_TABLE
        idx_tbl = INDEX_TABLE
        payload = data[offset:]
        out = np.empty(len(payload) * 2, dtype=np.int16)
        pos = 0

        for byte in payload:
            for nibble in (byte & 0x0F, (byte >> 4) & 0x0F):
                step = step_tbl[idx]
                vpdiff = step >> 3
                if nibble & 4:
                    vpdiff += step
                if nibble & 2:
                    vpdiff += step >> 1
                if nibble & 1:
                    vpdiff += step >> 2
                if nibble & 8:
                    pred -= vpdiff
                    if pred < -32768:
                        pred = -32768
                else:
                    pred += vpdiff
                    if pred > 32767:
                        pred = 32767
                idx += idx_tbl[nibble]
                if idx < 0:
                    idx = 0
                elif idx > 88:
                    idx = 88
                out[pos] = pred
                pos += 1

        self.predictor = pred
        self.index = idx
        return out

    def decode_to_uzebox_pwm_u8(self, data: bytes, has_sync: bool = False) -> np.ndarray:
        """Decode and quantize to Uzebox's 8-bit unsigned PWM DAC output."""
        s16 = self.decode_chunk(data, has_sync=has_sync)
        # Exact AVR shift: ((int16 >> 8) + 128) & 0xFF
        return ((s16.astype(np.int32) >> 8) + 128).clip(0, 255).astype(np.uint8)
