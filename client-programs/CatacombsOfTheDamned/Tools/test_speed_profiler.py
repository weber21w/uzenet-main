#!/usr/bin/env python3
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def compress_clock(frame: int, raw_offset: int) -> int:
    frame_half_lines = 524
    scan_start = 18 + ((52 + 1) * 2)
    scan_span = (128 + 1) * 2
    scan_end = scan_start + scan_span
    if raw_offset <= scan_start:
        cpu_offset = raw_offset
    elif raw_offset < scan_end:
        cpu_offset = scan_start
    else:
        cpu_offset = raw_offset - scan_span
    return frame * (frame_half_lines - scan_span) + cpu_offset


def main():
    game = (ROOT / "Game.c").read_text()
    game_h = (ROOT / "Game.h").read_text()
    draw = (ROOT / "Draw.c").read_text()
    profiler = (ROOT / "SpeedProfiler.c").read_text()
    profiler_h = (ROOT / "SpeedProfiler.h").read_text()
    makefile = (ROOT / "default" / "Makefile").read_text()

    assert "STALL_DIAGNOSTICS" not in game
    assert "Game_stallFrames" not in game
    assert "SpeedProfiler.h" in game_h
    assert "SPEED_PROFILER ?= 0" in makefile
    assert "ifeq ($(SPEED_PROFILER),1)" in makefile
    assert "GAME_OBJECTS += SpeedProfiler.o" in makefile
    assert "profile:" in makefile
    assert "profile-reference:" not in makefile
    assert "SPEED_PROFILE_STAGE_BEGIN(0x10)" in game
    assert "SPEED_PROFILE_STAGE_BEGIN(0x20)" in draw
    assert "SPEED_PROFILE_STAGE_END()" in game
    assert "SPEED_PROFILE_STAGE_END()" in draw
    assert "SpeedProfiler_BeginFrame();" in game
    assert "SpeedProfiler_EndFrame();" in game
    assert "SpeedProfiler_CancelFrame();" in game
    assert "SPEED_PROFILE_FRAME_HALF_LINES" in profiler
    assert "SPEED_PROFILE_SCANOUT_EXTRA_LINES" in profiler
    assert "cpuFrameHalfLines = SPEED_PROFILE_FRAME_HALF_LINES - scanSpan" in profiler
    assert "ATOMIC_BLOCK(ATOMIC_RESTORESTATE)" in profiler
    assert "SPEED_PROFILE_AVERAGE_SHIFT" in profiler
    assert "SpeedProfiler_data.minimum" not in profiler
    assert "sampleCount" not in profiler
    assert "averageValid" in profiler
    assert "SPEED_METRIC_BACKGROUND + (code - 0x20)" in profiler
    assert "0xffffU - value" not in profiler
    assert "SPEED_COUNTER_CELLS_TESTED" in profiler_h
    assert "SPEED_COUNTER_WALL_FILL_TIME" not in profiler_h
    assert "SPEED_COUNTER_WALL_TEXTURE_TIME" not in profiler_h
    assert "SPEED_PROFILER_VIEW_COMPACT" in profiler
    assert "SPEED_PROFILER_VIEW_FULL" in profiler
    assert "SPEED_PROFILER_VIEW_HIDDEN" in profiler
    assert "SpeedProfiler_HandleInput(pressedJoy);" in game
    assert "pressedButtons & BTN_X" in profiler
    assert "memset(Screen_GetBuffer(), 0, DISPLAY_WIDTH);" in profiler
    assert "DISPLAY_WIDTH * 6U" in profiler
    assert "SpeedProfiler_PrintValue('Q', 0, 64" in profiler
    assert "SpeedProfiler_PrintPair('B', 'F', 6" not in profiler
    assert "SpeedProfiler_PrintPair('T', 'X', 6" not in profiler
    assert "SpeedProfiler_PrintPair('O', 'V', 6" not in profiler
    assert "SpeedProfiler_data.sample[SPEED_METRIC_FRAME] =" in profiler
    assert "SpeedProfiler_data.sample[SPEED_METRIC_GAME] += halfLines" in profiler
    assert "SpeedProfiler_data.sample[SPEED_METRIC_RENDER] += halfLines" in profiler
    assert "SpeedProfiler_PrintTotals('A'" in profiler
    assert "SpeedProfiler_PrintTotals('L'" in profiler
    assert "#if SPEED_PROFILER" in profiler_h
    assert "#define SpeedProfiler_BeginFrame() do{}while(0)" in profiler_h
    assert "#define SPEED_PROFILE_STAGE_BEGIN(code) do{}while(0)" in profiler_h

    assert compress_clock(0, 124) == 124
    assert compress_clock(0, 382) == 124
    assert compress_clock(0, 523) == 265
    assert compress_clock(1, 0) == 266
    assert compress_clock(0, 400) - compress_clock(0, 100) == 42
    print("coherent scanout-excluding speed profiler OK")


if __name__ == "__main__":
    main()
