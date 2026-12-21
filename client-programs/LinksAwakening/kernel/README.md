# Game-local Uzebox kernel

Core, header, storage, keyboard, data and wave files were copied from the parent
Uzebox kernel. `upstream.json` records their original hashes. Copyright and
license headers are retained. The game's existing `../videoMode14/` supplies
its video implementation; unrelated upstream video modes are not duplicated.
`default/Makefile` uses this directory by default. The parent kernel is untouched.

Combat and boss builds select `LA_PAD8=1`: the assembly reader in `controllers.s`
latches both pads and samples exactly eight serial bits from each in parallel.
It retains 12-cycle settling delays, preserves unrelated PORTA bits, and keeps
the existing four-button soft reset. Raw `ReadJoypad()` returns bits 0..7 with a
zero upper byte. Extended SNES/mouse identification and connection detection are
not provided by this shortened protocol. Uzebus keyboard support is separate.

The SPI game uses neither the empty video-mode Vsync hook nor the legacy
`process_music` stub; the existing
post-Vsync callback continues servicing the custom DMG music mixer. Other
profiles retain the ordinary 16-bit reader and hooks.

Combat and boss also select `LA_FIXED_VSYNC=1`. They call `MusicVsync` directly
instead of checking unused pre/post callback pointers. A single byte arms the
callback in `main`, preserving the original startup ordering. Other profiles
keep the generic callback API. The SPI video mode puts unused legacy tile and
sprite state in a collectible section and skips its initialization; its live
byte map remains; the game's scratch capacity is shared in `../cache.h`.

Combat/boss C sources use `-fno-common` so unused diagnostic globals can be
collected individually. Diagnostic builds still retain the state they use.
The game's `FlushRows` writer loads its tile multiplier once per row during
the address transfer, retaining a 17-clock minimum SPI gap while eliminating
the reload for subsequent tiles.

`../controls.h` translates the physical byte into existing game commands, so
network state and gameplay button semantics stay consistent. The default uses
SNES's first eight bits: Y confirms/attacks and B shields/cancels. Build with
`CONTROLLER_NES=1` for NES A/B labels and wiring order. See the main README for
the combinations replacing later SNES buttons.
