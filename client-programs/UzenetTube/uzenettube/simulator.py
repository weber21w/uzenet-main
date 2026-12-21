"""Cycle-accurate 128 KiB SPI RAM ring buffer + 60 Hz UART burst simulator."""

from __future__ import annotations

from dataclasses import dataclass, field
from uzenettube.protocol import (
    AvTick,
    NTSC_FIELD_RATE,
    SPIRAM_HIGH_WATERMARK,
    SPIRAM_LOW_WATERMARK,
    SPIRAM_PREBUFFER_READY,
    SPIRAM_SIZE,
    TICK_FIELDS,
)


@dataclass
class SimReport:
    burst_bytes_per_field: int
    prebuffer_burst_bytes: int
    total_ticks: int
    prebuffer_seconds: float
    underrun_count: int
    rebuffer_fields: int
    min_buffer_bytes: int
    avg_buffer_bytes: float
    max_buffer_bytes: int
    avg_stream_kbps: float
    peak_tick_bytes: int
    buffer_level_per_tick: list[int] = field(default_factory=list)
    tick_bytes_history: list[int] = field(default_factory=list)


def simulate_spiram_playback(
    ticks: list[AvTick],
    burst_bytes_per_field: int = 640,
    prebuffer_burst_bytes: int = 1536,
    prebuffer_ready: int = SPIRAM_PREBUFFER_READY,
    high_watermark: int = SPIRAM_HIGH_WATERMARK,
    low_watermark: int = SPIRAM_LOW_WATERMARK,
    network_kbps_cap: float | None = None,
) -> SimReport:
    """Simulate ATmega644 128 KiB SPI RAM ring buffer receiving AVR-paced VBLANK bursts.

    Models:
    - Fast pre-buffer bursts (prebuffer_burst_bytes/field) until prebuffer_ready (96 KiB)
    - Steady playback consuming 1 AvTick every 2 NTSC fields (30.027 Hz)
    - Hysteresis hold above high_watermark (112 KiB), resume below 96 KiB
    - Emergency re-buffer if buffer drains below low_watermark (4 KiB) before EOS
    """
    packed_sizes = [len(t.pack()) for t in ticks if not t.is_eos]
    total_stream_bytes = sum(packed_sizes)
    if not packed_sizes:
        return SimReport(
            burst_bytes_per_field=burst_bytes_per_field,
            prebuffer_burst_bytes=prebuffer_burst_bytes,
            total_ticks=0,
            prebuffer_seconds=0.0,
            underrun_count=0,
            rebuffer_fields=0,
            min_buffer_bytes=0,
            avg_buffer_bytes=0.0,
            max_buffer_bytes=0,
            avg_stream_kbps=0.0,
            peak_tick_bytes=0,
        )

    # Cap initial prebuffer threshold for very short clips
    effective_prebuffer = min(prebuffer_ready, total_stream_bytes)

    bytes_sent = 0
    buffered = 0
    holding = False
    buffering = True
    initial_prebuffer_done = False
    prebuffer_fields = 0
    rebuffer_fields = 0
    underrun_count = 0

    tick_idx = 0
    field_in_tick = 0
    buffer_per_tick: list[int] = []
    min_buf = SPIRAM_SIZE
    max_buf = 0
    buf_sum = 0
    playing_ticks = 0

    net_bytes_per_field = (
        (network_kbps_cap * 1000.0 / NTSC_FIELD_RATE) if network_kbps_cap else float("inf")
    )
    esp_staging = 0.0

    max_sim_fields = len(packed_sizes) * TICK_FIELDS + 20_000
    for _ in range(max_sim_fields):
        # 1. ESP8266 receives decrypted TLS bytes up to its 4 KiB staging buffer
        remaining_server = total_stream_bytes - bytes_sent
        if remaining_server > 0:
            can_ingest = min(remaining_server, max(0.0, 4096.0 - esp_staging), net_bytes_per_field)
            esp_staging += can_ingest
            bytes_sent += int(can_ingest)

        # 2. AVR VBLANK burst: UART -> SPI RAM
        if buffered >= high_watermark:
            holding = True
        elif buffered <= prebuffer_ready:
            holding = False

        if not holding and esp_staging >= 1.0:
            req = prebuffer_burst_bytes if buffering else burst_bytes_per_field
            free_space = SPIRAM_SIZE - buffered
            xfer = min(req, int(esp_staging), free_space)
            buffered += xfer
            esp_staging -= xfer

        # 3. Playback state machine
        all_arrived = (bytes_sent >= total_stream_bytes) and (esp_staging < 1.0)
        if buffering:
            if not initial_prebuffer_done:
                prebuffer_fields += 1
            else:
                rebuffer_fields += 1
            target = effective_prebuffer if not initial_prebuffer_done else min(64 * 1024, total_stream_bytes)
            if buffered >= target or all_arrived:
                buffering = False
                initial_prebuffer_done = True
            continue

        # Playing: consume 1 tick every TICK_FIELDS (2 fields = 30.027 Hz)
        if field_in_tick == 0:
            need = packed_sizes[tick_idx]
            if buffered < need:
                if all_arrived:
                    break
                underrun_count += 1
                buffering = True
                continue

            buffered -= need
            buffer_per_tick.append(buffered)
            if not all_arrived:
                min_buf = min(min_buf, buffered)
            max_buf = max(max_buf, buffered)
            buf_sum += buffered
            playing_ticks += 1
            tick_idx += 1

            if tick_idx >= len(packed_sizes):
                break

            if not all_arrived and buffered < low_watermark:
                underrun_count += 1
                buffering = True
                field_in_tick = 0
                continue

        field_in_tick = (field_in_tick + 1) % TICK_FIELDS

    duration_s = len(packed_sizes) / (NTSC_FIELD_RATE / TICK_FIELDS)
    avg_kbps = (total_stream_bytes / duration_s) / 1000.0 if duration_s > 0 else 0.0
    if min_buf == SPIRAM_SIZE:
        min_buf = min(buffer_per_tick) if buffer_per_tick else 0

    return SimReport(
        burst_bytes_per_field=burst_bytes_per_field,
        prebuffer_burst_bytes=prebuffer_burst_bytes,
        total_ticks=len(packed_sizes),
        prebuffer_seconds=prebuffer_fields / NTSC_FIELD_RATE,
        underrun_count=underrun_count,
        rebuffer_fields=rebuffer_fields,
        min_buffer_bytes=min_buf,
        avg_buffer_bytes=(buf_sum / playing_ticks) if playing_ticks else 0.0,
        max_buffer_bytes=max_buf,
        avg_stream_kbps=avg_kbps,
        peak_tick_bytes=max(packed_sizes),
        buffer_level_per_tick=buffer_per_tick,
        tick_bytes_history=packed_sizes,
    )
