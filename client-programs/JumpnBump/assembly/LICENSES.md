# Assembly baseline provenance and notices

These five files contain native AVR assembly emitted by AVR GCC 7.3.0 from
the existing game, mode, audio, private kernel, networking and boot filesystem
sources. The original sources remain in this project as references, with their
copyright and license notices intact. This import does not change their licenses.

- `game.s`: `JumpnBump.c` and its included game/data definitions.
- `mode.s`: `rcproam_spivram_mode.c`.
- `video.s`: `videoModeRcProAm/videoMode.c`.
- `audio.s`: `audio/JnbAudio.c` and its included audio/data definitions.
- `support.s`: the original link-time optimized combination of
  `kernel/uzeboxCore.c`, `JnbUzeNet.c`, `audio/jnb_bootfs.c` and
  `audio/jnb_diskio.c`. The Uzebox kernel is Copyright (C) Alec Bourque,
  licensed under the GNU General Public License, version 3 or later; see the
  complete notice in `kernel/uzeboxCore.c` and the kernel license files.

The assembly-only build continues to use the existing AVR assembly startup and
toolchain arithmetic/memory support libraries. Their existing toolchain licenses
and runtime exceptions apply. It does not embed compiler intermediate bytecode
or invoke a C compiler frontend during the production build.

`BASELINE.json` records emission/source hashes and the supported production
profile. Imported code preserves the compiler's optimization choices; importing
it is not itself a speed improvement. Later hand changes must be documented and
tested separately. Do not rerun the import over maintained assembly sources.
