Dig Dug local Mode 13 packed-pair compositor
==========================================
renderer.s and the assembly blitters are adapted from the existing local
PopeyeFull Mode 13 work. blitter.s is the standard-4bpp reference;
blitter_turbo.s is the active, pair-encoded fast implementation.
Both write 32-byte extended-palette RAM tiles. They do not expand RAM
tiles to 64-byte pixel buffers. Palette indices 0..14 remain visible;
source nibble 15 is transparent.

DigDug/kernel is the game's private copy of the shared Uzebox kernel.
Both default/ and arcade/{default,game-default}/ compile and link against it.
tools/build_local_kernel.py also reads that copy to generate the Mode 13
wrappers in each build's generated_kernel directory. Edit kernel/ for kernel
changes and kernel_local/ for the packed renderer/compositor adaptations;
generated_kernel files are overwritten by the build.

The full kernel was copied on 2026-11-02, before any game-specific trimming.
kernel_local/kernel-baseline.json records the original SHA256 of all 319
copied files. Keep the copyright/license notices with the source. The copy
is independent of the shared ../../kernel; trimming it does not affect other
games. The build still uses shared ../../bin tools, including packrom.

Iteration 73: kernel/videoMode13/videoMode13core.s now reserves its aligned
video region as NOBITS and clears it in .init3. kernel/uzebox_linkscript.x
places it in NOLOAD .uze_ram and puts initialized C data in .dd_data after
it. AVR GCC forces a section named .data to SRAM 0x100, so the different name
is required. CRT initialization still uses the standard __data_* symbols.
Do not move .dd_data back over video RAM or remove the startup clear.
Use __bss_end - 0x800100 to count static SRAM; .uze_ram is part of that total.
The initial addresses and all 54 drawable tiles remain unchanged.

Only the no-scrolling scanline loop and extended sprite-blit function are
replaced during generation. The allocation guards from iteration 44 remain
required. ROM and RAM pages are independent, fixing the stock renderer's
assumption that the active ROM bank can also address RAM tiles.

Fast source format: 0..224 opaque extended pair, 225..239 low pixel only,
240..254 high pixel only, 255 transparent pair. tools/blit_codec.py performs
the lossless transform. Existing tile indices and frame maps are unchanged.
The graphics validator decodes this representation before pixel comparison.

The compositor also uses BlitFreshAligned for newly allocated aligned cells.
It fuses ROM background fetches and sprite composition, with generated,
unrolled pair rows. Regenerate it with tools/build_fresh_blitter.py; edit the
fresh_header.inc/fresh_pair.inc templates rather than blitter_fresh.s.
Both palette conversion tables must be 256-byte aligned, enforced at link
verification because the assembly uses page-indexed lookups.

Fresh pairs now derive the background address from advancing X plus a fixed
ROM-minus-RAM delta. restore.s supplies the measured 9+11N-cycle background
index restoration path, adapted from the local Popeye implementation.
Sprite bank 1 contains 44 bonus-vegetable cells, encoded identically to bank 0.

Build under WSL Ubuntu-22.04 in default/: make -B -j2
Regression/cycles from project root: python3 tools/run_checks.py
Arcade game: make -C arcade/game-default -B -j2
Release integrity: python3 arcade/tools/verify_release.py --game
The first private-kernel build reproduced the iteration-72 UZE SHA256:
7f63a4db2494260753363d7c8020b6bc72b7c6715aacd52deacd576278d55f05
Windows emulator smoke: powershell -File tools/smoke_emulator.ps1
The smoke launches its own headless process on port 7459 and closes it.
