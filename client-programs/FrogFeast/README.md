# Frog Feast

Catch flies, chain catches, and stomp your opponent in 90-second rounds.
For Uzebox, by Lee Weber (D3thAdd3r). Supports computer, local two-player,
and UzeNet opponents.

**[Download the latest FRGFEAST.uze](https://github.com/weber21w/uzebox-frog-feast/releases/latest/download/FRGFEAST.uze)**
· [uzenet.us](https://uzenet.us/api/roms/19/download)

The verified cartridge is included at [default/FRGFEAST.uze](default/FRGFEAST.uze).

Copy only `FRGFEAST.uze` to your SD card or load it in an emulator. Graphics,
music, sounds, and the appended data payload are included in this single padded
cartridge; no separate runtime data files are needed.

## Controls

- Left/right: move. Up, A, or Y: jump; press again in the air to double jump.
- B, X, L, or R: lick. Down: stomp. Start: confirm or pause local play.
- Mouse: horizontal movement, left click to lick, right click to jump/confirm;
  vertical movement selects menu entries.
- Online: select **UZENET**; B cancels matchmaking, A retries, and
  Start + Select quits a match. Scores and local name entry precede Continue/Quit.

Online play requires **128 KB SPI RAM**, the custom **UzeNet UART v4 ESP
firmware**, and saved Wi-Fi/Room provisioning. Both consoles must use the same
ROM. In an emulator, enable the equivalent ESP and 128 KB SPI RAM hardware.
Local play needs neither network hardware nor SPI RAM.

## Build

Build dependencies are included under `vendor/`, except the compiler. Use
**AVR-GCC 16.1.0** ([Linux and Windows downloads](https://github.com/ZakKemble/avr-gcc-build/releases/tag/v16.1.0-1))
and put its `bin` directory first in `PATH`. The game nearly fills the ROM:
16.1.0 leaves 18 bytes free, while the older versions tried (5.4, 7.3, 14.1 and
15.1) exceed the 61,440-byte limit, including the one Debian and Ubuntu install.
The Linux download needs glibc 2.36 or later, such as Debian 12 or Ubuntu 24.04.

From this `client-programs/FrogFeast` directory:

```sh
sudo apt-get install make g++ python3
export PATH="/path/to/avr-gcc-16.1.0-x64-linux/bin:$PATH"
make -C default -j2
```

The output is `default/FRGFEAST.uze`. Use `make -C default WITH_UZENET=0` for a
local-only build; run `make -C default` to restore the default online build.
`make -C default clean` removes generated files.

This client mirrors the clean [standalone Frog Feast repository](https://github.com/weber21w/uzebox-frog-feast)
at commit `b759bf92f60f96e864f35944458d46536e5056b0`. GitHub Actions in that
repository rebuilds and publishes the latest cartridge linked above.

## License

[GPL-3.0](LICENSE). Vendored sources retain their copyright notices and licenses;
see [vendor/README.md](vendor/README.md).
