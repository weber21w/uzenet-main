# Native ESP8266 profile

SD deployment uses only NHL94.UZE. The ESP8266 must already have the matching compiled gameplay profile installed. Older generic coprocessor firmware cannot execute this cartridge. Firmware preparation is separate from SD assets; no firmware is flashed by these tools.

The tested source combination is ESP-AT 795c42d8f3ddb90544ade142433cec788711270c with ESP8266_RTOS_SDK c965e03d2b7418b085c394dc98c6a0d3371c2abd and the UART-v4 Uzenet overlay from uzenet-main-quickfixes 452451c7. Use an isolated checkout. Hardware requirements include a 4 MiB-or-larger ESP8266 flash part for the managed cache above 2 MiB, and 128 KiB Uzebox SPI RAM. The normal two-slot 2 MiB firmware layout remains below that cache.

Build the cartridge and the namespaced Xtensa gameplay archive together:

```sh
python3 tools/build.py --out build
python3 tools/build_native_profile.py --build build --compiler-prefix /path/to/xtensa-lx106-elf-
```

The archive compiles `firmware/nhl94_native.c`, which includes the same `src/native/game.c` checked against the reference. The exported callback is `nhl94_native_step`; the other symbols are prefixed to avoid collisions with SDK code. Compile flags include `-Os -fwrapv -fno-common -mlongcalls -mtext-section-literals`. Small lookup constants are placed in DRAM, executable code in mapped flash. Archive headers use deterministic mode.

After installing the compatible Uzenet overlay in the isolated firmware checkout, install this game's small command dispatcher and callback:

```sh
python3 tools/install_native_profile.py --checkout /path/to/isolated/esp-at --build build
```

The installer copies the supplied portable header/core, creates `components/nhl94_native`, links its archive and registers the callback. It preserves SDK code and TLS/network configuration. Select a 4 MiB flash size (`CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y`) while retaining the existing partition table below 2 MiB; a 2 MiB configured size disables the upper-flash cache even on a physically larger chip. Enable `CONFIG_UN_ENABLE`, `CONFIG_UN_RELAY` and `CONFIG_UN_COPROC` through the checkout's usual configuration workflow. The linked candidate used the existing reduced AT service selection: MQTT, mDNS, WPS and SmartConfig AT command families disabled. The original module's TLS options and assertions remain selected. Its existing Uzenet heap/UART probes and feature-policy hooks are required by the surrounding overlay; these are independent of the gameplay profile.

Build with the checkout's normal CMake/SDK environment. The isolated validation build produced an 893088-byte application, leaving 24416 bytes in the existing 917504-byte application slot. Source/configuration checks and a successful link establish fit; they do not establish hardware timing or boot success. No factory image, example private keys or device credentials are included in the game source distribution.

The callback uses the existing arena and returns snapshots through NATIVE_MODEL. It accepts output capacity 120 for compact live snapshots or at least 280 for full snapshots; the internal model always computes the complete snapshot. Cartridge and firmware must share the versioned compatibility checksum. A zero-input request with 12 output bytes returns three little-endian words: compatibility checksum, last call cycles and maximum call cycles. The actual Xtensa cycle counter supplies timing; host tests return zero. At 160 MHz, divide cycles by 160000 for milliseconds. Verify physical stack/heap, initialization time, worst gameplay-call time, and four-player Wi-Fi behavior when hardware becomes available.

`tools/firmware-extensions.patch` records the portable core changes against the included baseline: native callback/flash reads plus backward-compatible VM reference extensions. `make_native_core.py` generates the smaller game-specific dispatcher, whose capability flags omit removed engines. Other coprocessor games may require the full core again.
