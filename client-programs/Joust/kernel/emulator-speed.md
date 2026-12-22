# Emulator loading-speed commands

The normal kernel header exposes two optional commands:

```c
#include <uzebox.h>

void LoadLevel(void)
{
    EmulatorHint(EMU_HINT_SPEED, 1);
    /* Load assets and update the progress bar. */
    EmulatorHint(EMU_HINT_SPEED, 0);
}
```

Call `EmulatorHint(EMU_HINT_SPEED, 0)` on error and cancellation paths too. Requests are
absolute, not a nesting counter. Normal removes the game's acceleration request;
it preserves an explicitly unlimited user setting. No `IsRunningInEmulator()`
check is needed. Including the header without calling either function adds no
code or RAM usage.

Each inline call takes ten flash bytes and executes a two-cycle RJMP on AVR,
skipping four marker words. It changes no registers, flags, RAM or peripherals.
Older emulators simply execute the jump. The kernel targets AVR; host tests
can stub `EmulatorHint`. These commands do not use the debug whisper ports.

The CUzeboxEX marker words are `C004 4355 4558 0001 FFFE` for fast and
`C004 4355 4558 0000 FFFF` for normal, stored little-endian. CUzeboxEX recognizes
them only when executing the jump. These are the same markers as its standalone
`cuzebox_hex_hints.h` helper; games using this kernel do not need that extra header.

Supporting CUzeboxEX builds apply the request at frame boundaries, discard fast
loading audio, and suppress the boost while paused, frame stepping, recording
video, using rollback netplay, or using an external serial/TCP UART route.
Reset and savestate restoration clear the boost. Use this for loading only,
not gameplay or waits on real network peers. Emulated device timing is unchanged.
The marker-recognizing emulator build is required; the kernel command cannot
add support to an older installed emulator.

Run `python3 tools/test_emulator_speed.py` with avr-gcc and avr-objcopy installed
to verify the kernel API and exact marker bytes at both -O0 and -Os, and to check
that unused helpers add no code.

## Configuration hints

The emulator helpers are defined directly beside the debug whisper port
declarations in `uzebox.h`. No separate header, linked kernel function or
Makefile entry is required.

```c
EmulatorHint(EMU_HINT_AREA_WEIGHTED, 1);
EmulatorHint(EMU_HINT_INTERLACE, 1);
EmulatorHint(EMU_HINT_WEAVE, 0);
EmulatorHint(EMU_HINT_SPI_RAM, 2); /* 128 KiB, before SPI initialization */
EmulatorHint(EMU_HINT_SD_TIMING, 3); /* fast card, before SD initialization */
EmulatorHint(EMU_HINT_ESP8266, 1); /* before UART/ESP initialization */
```

Display, ESP8266, UzeLink and SoftAP values are 0/1. The ESP8266 hint requests
the ESP UART route; zero clears that request. `EMU_HINT_UZELINK` requests the
configured TCP serial link. `EMU_HINT_ESP8266_AP` requests SoftAP support and
the ESP UART route. Conflicting ESP/AP and UzeLink requests resolve to disconnected;
clear the previous requests before switching. User UART and SoftAP overrides win.
`EMU_HINT_SD_TIMING` uses 0=default (normal), 1=slow, 2=normal, 3=fast and
preserves explicit user timing selections. Set it before SD initialization.
SPI RAM uses power-of-two 64 KiB banks from 1 to 128, or zero for disabled.
Arguments must be constants. Each call occupies ten
bytes and executes a two-cycle jump; unused helpers occupy no flash or SRAM.
`EMU_HINT_SPEED` uses the existing speed markers in both HEX and UZE programs.
CUzeboxEX applies the other configuration hints only to HEX programs, respects explicit
user settings, and clears them on reset. UZE programs should use header hints
and omit these calls. The debug whisper ports are unaffected.
