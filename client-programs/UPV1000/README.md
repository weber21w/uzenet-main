# UPV1000 — Casio PV-1000 (1983) Emulator for Uzebox + UzeNet Coprocessor

Full-speed **Casio PV-1000** home console emulator running 100% on generic UzeNet Coprocessor primitives (**zero firmware or WASM changes**):

- **CPU**: Zilog Z80A @ 3.579545 MHz (`COPROC_CPU_Z80`, 59,659 cycles/frame @ 60 Hz, IM1 VBLANK IRQ at `$0038`)
- **Video**: NEC D65010G031 8-color RGB111 tile VDP (`pv_io_vm.c`, 32-byte 3-bitplane tiles, 28×24 visible tilemap at `$B800`, 32 live PCG RAM tiles `$E0–$FF` at `$BC00`, ROM tile banking `$FF`, clean `224→160` × `192` 1:1 vertical display)
- **Audio**: 3-channel square-wave PSG (`$F8–$FA`, `f = 3579545 / (1024 * (63 - reg))`) streamed via 15,734 Hz FAST16 4-bit ADPCM
- **Cartridges**: 8 KiB & 16 KiB `.PV1` (and validated PV-1000 `.BIN`) cartridges directly in arena (`~25 KiB` total arena — zero flash writes!)
- **Multiplayer & Browser**: 3-tab `[SD]` / `[PUBLIC]` / `[NET2P]` browser on `uzenet-emunet` (`"pv1000"` platform) with Host→Client ROM transfer and 2-Player simultaneous joystick-matrix (`$FD`) lockstep netplay

## Bundled Games (`default/`)
- `PVPOOYN.PV1` — *Casio Balloon*: Pooyan-style 8-color arcade balloon shooter
- `PVPANIC.PV1` — *Space Panic PV*: 1983 ladder-and-pit platformer
- `PVDUEL.PV1` — *Casio Arena 2P*: 2-Player simultaneous mech duel over UzeNet (with Solo AI fallback)

## Controls
- **D-Pad**: PV-1000 Joystick (`Up` / `Down` / `Left` / `Right`)
- **A / Y**: Fire 1 (`$FD` bit 0) | **B**: Fire 2 (`$FD` bit 1)
- **START / SELECT**: PV-1000 Start / Select
- **X**: Open 3-tab Browser / Host 2P Room
- **L / R**: Switch Browser Tabs (`[SD]` / `[PUBLIC]` / `[NET2P]`)
