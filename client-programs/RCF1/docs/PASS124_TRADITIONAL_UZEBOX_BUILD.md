# Pass124 — traditional Uzebox build layout

Pass123 had a correct timing/audit tree but was not packaged as a normal Uzebox
demo.  Pass124 makes `RcProAm/` directly copyable to `uzebox-master/demos/`.

The normal build entry is now:

```
RcProAm/default/Makefile
```

It uses the stock kernel at `../../../kernel` and Uzebox's documented custom
video mode mechanism:

```
VIDEO_MODE=0
VIDEO_MODE_PATH=videoModeRcProAm
```

The project-local `videoMode.def.h` supplies the assembly source, mode function,
240x224 geometry, and the custom mixer's 224/62 cycle constants.

The initial ROM is deliberately a hardware smoke test.  It writes a 64x64 map
to SPI RAM and renders it at X=3/Y=5 fine scroll.  Gameplay integration remains
the next development stage.

A `rcproam_vm_ready` gate was added so the stock kernel continues one scanline
at a time until `main()` has initialized SPI RAM.  This prevents the custom
224-line renderer from opening SPI reads against uninitialized state.

`audio/adpcm4_runtime_stub.c` is silent.  It only provides the exact state ABI
required by `soundMixerSpiRamAdpcm4Vram.s`; the scanline mixer itself is the
pass-240-derived ADPCM4 implementation used by pass123.

Validation after repackaging:

- custom mixer, renderer and kernel glue assemble as real ATmega644 AVR objects;
- the audit link succeeds as `elf32-avr`;
- direct fine-X stub geometry remains valid;
- steady-state scanline contract remains exactly 1820 cycles.
