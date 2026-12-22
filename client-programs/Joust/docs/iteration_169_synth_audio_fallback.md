# Iteration 169: sample and synthesized audio in one binary

Local v1 development build 41. Public build 36 remains unchanged.

Successful SD-to-SPI loading selects the existing two-voice arcade ADPCM
backend. Any loader failure selects two synthesized voices: no BL5, no SPI
RAM, missing pack/file, SD failure or invalid data. The fallback notice reads
SYNTH SOUND / NO SAMPLE AUDIO. The single-file UZE remains the distribution;
no separate sample file, firmware update or user setting is required.

## Synthesis and fidelity

`tools/native_synth_codegen.py` reads the retained disassembly's 19 original
AUDF/AUDV/AUDC programs, including held volume/control entries and reset/change
commands, into 352 compact recipes. Recipe payload and lookup metadata total
761 flash bytes. The existing game sound cursor chooses the recipe.

This is an approximation using original pitch/volume contours, not TIA or
arcade sound emulation. Square waves model tonal controls; a clocked 255-state
Galois LFSR approximates noise controls. Some divider classes are approximated
and high pitches are capped below Nyquist. The existing game-owned lifetimes
and cursor cadence remain authoritative; original per-note delay overrides,
continuous hardware polynomial modes and indefinite ROM loops are not fully
reproduced. This avoids changing multiplayer state based on available hardware.
Arcade samples remain the preferred backend and their data is unchanged.

Each channel contributes a centered sample with amplitude 0..45. Averaging
the two voices stays within 83..173, leaving DAC headroom. There is no music.
Hardware playback and subjective quality/listening comparisons remain untested.

## RAM and synchronization

The existing 16-byte voice array serves either backend. Synth fields reuse
phase/increment/LFSR, cached sound/cursor, amplitude and waveform flag bytes.
Foreground changes parameters; the ISR alone advances phase and noise state.
Repeated Play/Stop calls invalidate the cache, so identical one-note effects
can restart immediately. Synthesis reads the game sound state without writing
it. No alternate sound timer or random state is added to deterministic RAM.

The standalone assembly oscillator paths balance phase carry, LFSR feedback,
waveform and sign branches. Both backends retain the existing 242-cycle normal
mixer call and sync rise at cycle 129. Equalization remains 82 cycles with
rise at 62; serration remains 139 cycles without a rise. Synth makes no SPI
transactions. UART RX, TX and idle servicing remain fixed in every backend.
All 47 kernel source files are byte-for-byte unchanged; the game-specific mixer
source and generated private integration provide the added path.

Program: 55,974 / 61,440 bytes, 1,280 more than build 40, with 5,466 free.
Fixed SRAM: 2,284 bytes. RAM tiles: 49. Stack allocation: 244 bytes, with the
240-byte reserve unchanged. No additional permanent RAM or tile is claimed.
UZE: 185,756 bytes; the 123,804-byte audio image still begins at offset 61,952.

## Verification

- Mixer instruction execution checks 5,184 combinations across both backends
  and disabled audio, UART paths, sync phases, sample boundaries and voice
  states. Synth phase/noise/output and all timing edges match the oracle.
- Foreground AVR tests check every recipe on each channel: 704 cursor cases
  and 1,408 Play/Stop replays. Phase/LFSR remain ISR-owned and all 1,213 game
  bytes remain unchanged. Known-note/held-volume and noise-period tests pass.
- Actual-ROM audio tests check sample playback, exact SD-to-SPI data, missing
  BL5, disabled SPI RAM and corrupted data. All 19 fallback effects produce
  output on both voices, stop to DAC midpoint and permit gameplay to start.
- All 13 rendering scenes are tested separately with SPI and synthesized audio:
  source pixels, sync, cadence, retained-image stability, compositor deadline,
  admission and the 48-byte stack guard remain enforced.
- Paired networking uses SPI samples on the host and synthesis without BL5
  on the guest. Late join, preserved host progress, solo restart, both-seat
  re-entry, quit and full-state agreement are checked on the same ROM.

Exact results, hashes and stack measurements are in
`default/native/iteration169-verification.json`; the tested ROM/ELF/HEX are
archived in `default/native/iteration169-build41`. This build is unpublished.
