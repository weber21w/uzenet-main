# State and projectile storage assembly

Default builds now implement `StateCopy`, `FireballPut` and `LobWrite` in
`game-state.S`. Their C implementations remain in TAS builds. This pass changes
no gameplay rules, shot limits, packet formats, snapshot fields or SPI timing.

## Changes

The serializer advances a flash-table cursor directly and retains the SPI
address in the bulk transfer's preserved argument registers. A zero-length
label follows the field table in the same input section, so password/stress
fields do not require a second assembly field count. Compile/link assertions
bound the cursor and the 33-byte second-player context. The low-byte end test
is valid because the table is nonempty and shorter than 256 bytes; the fixture
also tests crossing a flash-page boundary.

The serializer saves one register instead of five. It preserves the original
field order, twelve-bit SRAM offsets, length encoding and bank-one snapshot
address. Every nonzero load argument retains its original meaning.

Projectile writes use tail calls and no stack frame. All six native fireball
records still write exactly six bytes, including zero-life records. Active lobs
remain untouched. Dead lobs clear timer then owner, with the original byte
wrapping on both addresses. `LobWrite` and its assembly SPI tail explicitly
preserve r18 for those two ordered writes.

The new object sits immediately before monsters.o so the existing short save/
load entry jumps and nearby projectile calls remain in range. The fixed raster
call guard and kernel/mixer/SPI loops are unchanged.

## Measurements

| Routine | Previous linked bytes | Assembly bytes | Cycles saved |
| --- | ---: | ---: | ---: |
| StateCopy | 92 | 66 | 809 per save or load |
| FireballPut | 56 | 48 | 12 for a native write; 9 clearing a lob; 7 for an active lob |
| LobWrite | 12 | 10 | Included in lob figures |

Cycle figures come from actual AVR/SPI calls in CUzeBox with IRQs disabled for
isolated measurement. The serializer's untouched stack guard improves from
176 to 180 bytes. Static SRAM is unchanged at 3,899 bytes, with 197 bytes gross
stack space. Flash falls from 61,438 to **61,402 / 61,440**, leaving **38 bytes**.

## Verification

- 5,888 AVR C-reference cases: all 256 serializer modes, every slot byte,
  active/dead projectile values, every lob address, all sixteen field-length
  codes and a flash-table cursor crossing a page boundary.
- Twenty real firmware/SPI cases compare round-trip field data, output regions,
  register preservation and cycle counts against published development build 2.
- Level 9: 720 cardinal and 120 diagonal two-player updates have zero partial
  and zero black frames. All gameplay-state hashes and shared full-SPI snapshot
  boundaries match development build 2.
- Protected TAS input sections remain byte-identical, including all three C
  routines converted here. The complete NES movie was not rerun.

Evidence is in `build/state-shots-asm/summary.json`. The single-file UZE remains
604,672 bytes with all nine embedded assets, including PAUSE.DAT. This build is
local; uzenet.us remains on development build 2.
