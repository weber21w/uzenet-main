# UzeSWOS Pass 24L — SWOS_Init first-write trap

Pass 24K trapped at checkpoint `0x60`, proving that the TeamDb readiness bytes are already corrupted when `SWOS_Init()` returns. 24L moves the same trap into every existing `SWOS_Init()` / `SWOS_ResetKickoff()` breadcrumb so the first initialization operation that changes those bytes is captured.

Build:

    make clean && make UZESWOS_ASSET_STAGE=1

Let it freeze and dump EEPROM.

## Trap record

- `0x07c0`: first checkpoint at which TeamDb readiness corruption is observed
- `0x07c1`: raw `packReady`
- `0x07c2`: raw `matchReady`
- `0x07c3`: raw `pitchReady`
- `0x07c4..0x07c5`: stack pointer
- `0x07c6..0x07c7`: SRAM base address of the 32-byte neighborhood dump
- `0x07c8..0x07c9`: `displayBuffer` address
- `0x07ca..0x07cb`: `hudVram` address
- `0x07cc..0x07cd`: `swosInput` address
- `0x07a0..0x07bf`: 32 bytes of SRAM beginning 16 bytes below the lowest readiness-byte address
- `0x07ff`: same checkpoint

The existing init codes bracket the exact operations. In particular, `0x30..0x39`, `0x50..0x56`, `0xA0..0xD5`, and kickoff `0x40..0x46` / per-player `0x60..0x75` are now active first-write checks, not merely breadcrumbs.
