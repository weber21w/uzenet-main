"""ctypes bindings to uzenettube/libuzenettube.so (fast C99 Dual-Mode CCC + IMA-ADPCM encoder)."""

from __future__ import annotations

import ctypes
import os
import numpy as np

from uzenettube.ccc import EncodeFrameStats
from uzenettube.protocol import KEYFRAME_BYTES, VIDEO_SRC_H, VIDEO_SRC_W

_LIB_PATH = os.path.join(os.path.dirname(__file__), "libuzenettube.so")


class _CccFrameResult(ctypes.Structure):
    _fields_ = [
        ("vtype", ctypes.c_int),
        ("dirty_blocks", ctypes.c_int),
        ("video_bytes", ctypes.c_int),
        ("psnr_db", ctypes.c_float),
        ("bucket_bytes", ctypes.c_float),
        ("mode_hires", ctypes.c_int),
    ]


def _load_lib() -> ctypes.CDLL | None:
    if not os.path.exists(_LIB_PATH):
        return None
    lib = ctypes.CDLL(_LIB_PATH)

    lib.ccc_create.argtypes = [
        ctypes.c_float,
        ctypes.c_float,
        ctypes.c_float,
        ctypes.c_int,
        ctypes.c_float,
    ]
    lib.ccc_create.restype = ctypes.c_void_p

    lib.ccc_destroy.argtypes = [ctypes.c_void_p]
    lib.ccc_destroy.restype = None

    lib.ccc_reset.argtypes = [ctypes.c_void_p]
    lib.ccc_reset.restype = None

    if hasattr(lib, "ccc_set_target_vbytes"):
        lib.ccc_set_target_vbytes.argtypes = [ctypes.c_void_p, ctypes.c_float]
        lib.ccc_set_target_vbytes.restype = None

    if hasattr(lib, "ccc_add_bonus_vbytes"):
        lib.ccc_add_bonus_vbytes.argtypes = [ctypes.c_void_p, ctypes.c_float]
        lib.ccc_add_bonus_vbytes.restype = None

    if hasattr(lib, "ccc_set_mode_override"):
        lib.ccc_set_mode_override.argtypes = [ctypes.c_void_p, ctypes.c_int]
        lib.ccc_set_mode_override.restype = None

    lib.ccc_encode_frame.argtypes = [
        ctypes.c_void_p,
        ctypes.c_void_p,
        ctypes.c_int,
        ctypes.c_void_p,
        ctypes.POINTER(_CccFrameResult),
    ]
    lib.ccc_encode_frame.restype = ctypes.c_int

    lib.adpcm_create.argtypes = []
    lib.adpcm_create.restype = ctypes.c_void_p

    lib.adpcm_destroy.argtypes = [ctypes.c_void_p]
    lib.adpcm_destroy.restype = None

    lib.adpcm_reset.argtypes = [ctypes.c_void_p, ctypes.c_int32, ctypes.c_int32]
    lib.adpcm_reset.restype = None

    lib.adpcm_encode_chunk.argtypes = [
        ctypes.c_void_p,
        ctypes.c_void_p,
        ctypes.c_int,
        ctypes.c_int,
        ctypes.c_void_p,
    ]
    lib.adpcm_encode_chunk.restype = ctypes.c_int

    return lib


_LIB = _load_lib()
HAS_C_CORE = _LIB is not None


class FastCccDeltaEncoder:
    """Drop-in C99 dual-mode CCC encoder accepting (144, 224, 3) RGB24 frames."""

    def __init__(
        self,
        target_video_bytes_per_tick: float = 880.0,
        dither_strength: float = 0.65,
        hysteresis_threshold: float = 1800.0,
        keyframe_interval: int = 0,
        bucket_capacity: float = 32_768.0,
        force_mode: int = -1,
    ) -> None:
        if _LIB is None:
            raise RuntimeError("libuzenettube.so not built; run `make` first.")
        self._lib = _LIB
        self._ptr = self._lib.ccc_create(
            float(target_video_bytes_per_tick),
            float(dither_strength),
            float(hysteresis_threshold),
            int(keyframe_interval),
            float(bucket_capacity),
        )
        if not self._ptr:
            raise MemoryError("ccc_create failed")
        if force_mode != -1 and hasattr(self._lib, "ccc_set_mode_override"):
            self._lib.ccc_set_mode_override(self._ptr, int(force_mode))
        self._out_buf = (ctypes.c_uint8 * (KEYFRAME_BYTES + 256))()
        self._res = _CccFrameResult()
        self.bucket = 6600.0

    def __del__(self) -> None:
        ptr = getattr(self, "_ptr", None)
        if ptr:
            self._lib.ccc_destroy(ptr)
            self._ptr = None

    def reset(self) -> None:
        self._lib.ccc_reset(self._ptr)

    def set_target_video_bytes_per_tick(self, target_vbytes: float) -> None:
        if hasattr(self._lib, "ccc_set_target_vbytes"):
            self._lib.ccc_set_target_vbytes(self._ptr, float(target_vbytes))

    def add_bonus_video_bytes(self, bonus_bytes: float) -> None:
        if hasattr(self._lib, "ccc_add_bonus_vbytes"):
            self._lib.ccc_add_bonus_vbytes(self._ptr, float(bonus_bytes))

    def set_mode_override(self, mode: int) -> None:
        if hasattr(self._lib, "ccc_set_mode_override"):
            self._lib.ccc_set_mode_override(self._ptr, int(mode))

    def encode_frame(
        self,
        frame_rgb24: np.ndarray,
        force_keyframe: bool = False,
    ) -> tuple[int, bytes, EncodeFrameStats]:
        arr = np.ascontiguousarray(frame_rgb24, dtype=np.uint8)
        if arr.shape != (VIDEO_SRC_H, VIDEO_SRC_W, 3):
            raise ValueError(f"Expected ({VIDEO_SRC_H}, {VIDEO_SRC_W}, 3), got {arr.shape}")
        nbytes = self._lib.ccc_encode_frame(
            self._ptr,
            arr.ctypes.data,
            1 if force_keyframe else 0,
            self._out_buf,
            ctypes.byref(self._res),
        )
        self.bucket = float(self._res.bucket_bytes)
        payload = bytes(self._out_buf[:nbytes])
        stats = EncodeFrameStats(
            vtype=int(self._res.vtype),
            dirty_blocks=int(self._res.dirty_blocks),
            video_bytes=int(self._res.video_bytes),
            psnr_db=float(self._res.psnr_db),
            bucket_bytes=float(self._res.bucket_bytes),
            mode_hires=int(self._res.mode_hires),
        )
        return stats.vtype, payload, stats


class FastImaAdpcmEncoder:
    """Drop-in C99 replacement for ImaAdpcmEncoder."""

    def __init__(self) -> None:
        if _LIB is None:
            raise RuntimeError("libuzenettube.so not built; run `make` first.")
        self._lib = _LIB
        self._ptr = self._lib.adpcm_create()
        if not self._ptr:
            raise MemoryError("adpcm_create failed")
        self._out_buf = (ctypes.c_uint8 * 4096)()

    def __del__(self) -> None:
        ptr = getattr(self, "_ptr", None)
        if ptr:
            self._lib.adpcm_destroy(ptr)
            self._ptr = None

    def reset(self, predictor: int = 0, index: int = 0) -> None:
        self._lib.adpcm_reset(self._ptr, int(predictor), int(index))

    def encode_chunk(self, samples_i16: np.ndarray, include_sync: bool = False) -> bytes:
        arr = np.ascontiguousarray(samples_i16, dtype="<i2")
        need = (len(arr) + 1) // 2 + (3 if include_sync else 0)
        if need > len(self._out_buf):
            self._out_buf = (ctypes.c_uint8 * need)()
        nbytes = self._lib.adpcm_encode_chunk(
            self._ptr,
            arr.ctypes.data,
            len(arr),
            1 if include_sync else 0,
            self._out_buf,
        )
        return bytes(self._out_buf[:nbytes])
