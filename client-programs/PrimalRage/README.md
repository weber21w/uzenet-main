Primal Rage - Development build 4

Continuous 15,734.264 Hz scanline audio, including VSYNC. Converted existing music, effects and all 98 seekable finisher audio banks to preserve duration. Includes six distinct close Power Kicks and the walking body-position fix.

Copy only PRAGE.UZE to SD. All assets are embedded using PackRom dependency=. Requires 4 MiB SPI RAM. Flash 61,408 bytes; SRAM 3,841 bytes; highest SPI address 4,192,965.

Emulator: 14,720 complete fields with 262 samples each, including nine VSYNC samples; exact sync in gameplay, finisher and paired UART tests. Forced pause/resume/cancel/disconnect pass. Portable C/AVR mixer comparison covers 2,592 paths. Independent source rebuild is byte-identical.

Full arcade gameplay parity remains unfinished. Guard recovery/poses, idle/RNG and other adaptations remain open. Hardware/television and physical online peers are untested.

Build the retained runtime source with AVR GCC 7.3.0 on a POSIX host:

```sh
python3 build.py --avr-bin /path/to/avr/bin
python3 tools/check_primalrage_scanline_mixer.py --build build
```

The build reuses the complete asset payload embedded in default/PRAGE.UZE and verifies the rebuilt firmware hash. No arcade ROM, extraction tools, historical build cache, or separate runtime data file is required. Copy only the generated PRAGE.UZE to SD.
