Primal Rage - Development build 5

Fresh arcade standing-jump trajectories and landing timelines for all seven fighters. Corrected jump picture/body origins and interruptible guard handoff. Preserves continuous 15,734.264 Hz audio, full supplied sprite scale, scrolling stages, finishers and embedded assets. Compact rollback covers the same 503 simulation bytes; UART ring ownership and interrupt timing are retained.

Copy only PRAGE.UZE to SD. PackRom dependency= embeds all required data. Requires 4 MiB SPI RAM. Flash 61,422 / 61,440 bytes; static SRAM 3,841 bytes; highest SPI allocation ends at 4,192,965 / 4,194,304.

Emulator: 84 linked standing-jump controls match fresh native observations across 5,088 checked fields. Actual GPIO traces cover 15,201 endgame fields, 12,056 finisher fields, and two UART peers (7,911 and 8,406 fields). PWM trace checks 3,158,410 mixer samples across 12,055 complete fields: 262 samples each, including nine over VSYNC. Exact HSYNC period 1,820 AVR clocks and low pulse 136 clocks; standard VSYNC half-lines retained. Forced pause/resume/cancel/disconnect, rollback and C/AVR mixer checks pass. Independent source compilation reproduces the firmware and payload exactly.

Experimental/WIP: full arcade gameplay parity remains unfinished. Crouch-origin jump selection is still under development, alongside the remaining post-guard movement, artwork and other fidelity gaps. Hardware/television and physical online-peer tests have not been performed.

[Download](https://uzenet.us/api/roms/139/download) | [Play in the web emulator](https://uzenet.us/try/?rom=PRAGE001&channel=experimental&category=games)

Build the retained runtime source with AVR GCC 7.3.0 on a POSIX host:

```sh
python3 build.py --avr-bin /path/to/avr/bin
python3 tools/check_primalrage_scanline_mixer.py --build build
```

The build reuses the complete asset payload embedded in default/PRAGE.UZE and verifies the rebuilt firmware hash. No arcade ROM, extraction tools, historical build cache, or separate runtime data file is required. Copy only the generated PRAGE.UZE to SD.
