# Adaptive CCC transfers and compact history

COPROC_FB_PACK_CCC_RUNS (0x0c) is opt-in for aligned, 8bpp framebuffer reads up to 256 pixels wide with COPROC_FB_READ_DELTA set. Existing mode 0x06 remains available. A full 256-byte tile row requires at least 257 reply bytes including the row tag; use two CAP256 units.

Each four-scanline row keeps the legacy unchanged, sparse and full-row tags. Tag 254 introduces tile runs until the configured tile width is covered. High token bits select unchanged (00), repeated one tile (01), or literal tiles (10); low six bits store count minus one. 11 is reserved. Tiles are foreground, background, high mask, low mask. Runs are selected only when strictly shorter than legacy encoding.

Canonical history stores four bytes per tile instead of raw previous pixels. At 128x80 this is 2,560 bytes versus 10,240. Sixteen bytes of ESP8266 context metadata make the net RAM saving 7,664 bytes. Fields are appended, preserving existing assembly offsets. The unchanged optimized Xtensa BTC4 encoder remains the hardware primitive; portable C remains the reference.

Only complete returned rows update history. Raw recovery and interleaved mode-6 reads keep history synchronized. Reconfiguration/destruction free it. Allocation failure emits valid complete packets without history. No network shutdown, borrowed network RAM, UART baud, Wi-Fi scheduling or video timing changes are included.

Run from the repository root:

```sh
python3 custom-firmware/tools/check_ccc_history.py --upstream main
python3 custom-firmware/tools/check_ccc_history.py --upstream main --sanitize
```

Optional --reference REF compares against a raw-history mode-0x0c revision. The local two-commit development branch uses its first commit as that reference. The packet test covers widths 1–256, partial last rows, 24 frames in four mode/recovery scenarios. Independent decoding covers 64 widths and 32,000 rows, including allocation failure. The allocator/work fixture verifies tracked allocations return to zero. Under a ptraced test runner use ASAN_OPTIONS=detect_leaks=0 for ASan/UBSan; LeakSanitizer alone is disabled.

The isolated PR compares 10,240,535 packet bytes exactly against raw history, and 3,944,131 legacy-only packet bytes exactly against upstream. A 100-frame fixture drops from 127,360 to 64,000 encoder calls and saves 7,680 dynamic allocation bytes. These are work/allocation counts, not frame-rate or physical Wi-Fi measurements. Firmware objects cross-compile for Xtensa LX106; no physical hardware was flashed or tested.
