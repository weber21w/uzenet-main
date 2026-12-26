# EX .uze size optimization pass

Target: reduce the hardware-tested 63,078-byte EX image to <= 61,440 bytes without changing the scanline mixer or its ADPCM LUT.

Changes:
- EX-only project C units (`TowerOfRubble.c`, `uzenet.c`, `spiram_adpcm.c`) compile with `-flto -mcall-prologues`.
- EX link enables `-flto` so those three units can be optimized together.
- Kernel C, Mode 3 C, bootlib/SPI assembly, and `soundMixerSpiRamAdpcm.s` are not built with the size flags.
- The known-good 2,048-byte page ADPCM LUT and 224/82 cycle mixer are unchanged.
- BASE build remains unchanged.

Rationale:
- `TowerOfRubble.o` is by far the largest object (~50 KB in the prior linker artifacts), so sharing AVR prologues and cross-unit dead/constant optimization is the lowest-risk place to recover the required 1,638 bytes.
- Do not enable global linker `--relax`: the timing-critical AVR mixer/kernel contain absolute control transfers whose cycle counts are part of the scanline timing contract.
