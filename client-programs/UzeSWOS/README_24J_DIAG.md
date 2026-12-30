# UzeSWOS Pass 24J — memory-corruption / render probe

Pass 24I EEPROM ended at `LAST=24`: the first `SWOS_Tick30()` returned, but the first subsequent `SWOS_Draw()` did not. The AVR RAM snapshot also showed only a few hundred bytes between static storage and the live stack.

Build:

```sh
make clean && make UZESWOS_ASSET_STAGE=1
```

Let it fail and save the 2048-byte EEPROM image.

## New EEPROM data

- `0x07d0`: TeamDb state before SWOS starts. Bits: 0=packReady, 1=matchReady, 2=pitchReady. Stage 1 should be `00`.
- `0x07d1`: the same TeamDb state immediately after the first `SWOS_Tick30()`. Any nonzero value proves RAM corruption has accidentally armed a runtime TeamDb/SPI path.
- `0x07d2..0x07d3`: little-endian stack-canary gap remaining after the first tick. The canary begins at `__heap_start` and extends to SRAM address `0x1080`. A small value means the tick stack came close to/collided with static RAM; the maximum reportable value means the stack never entered the probed region.
- `0x07d4..0x07d5`: SP immediately after the tick probe.
- `0x07f1..0x07f2`: `__heap_start`.
- `0x07f3..0x07f4`: address of `pitchReady`.
- `0x07f5..0x07f6`: address of `matchReady`.
- `0x07f7..0x07f8`: address of `packReady`.

## Render breadcrumbs (`EEPROM[0x07ff]`)

- `E0`: entered `SWOS_Draw()`
- `E1`: background rows returned
- `E2`: before top goal-back
- `E3`: top goal-back returned / before bottom goal-back
- `E4`: both goal-backs returned / before sorted players
- `E5`: sorted players returned
- `E6`: injuries returned
- `E7`: referee returned
- `E8`: card indicator returned
- `E9`: ball returned
- `EA`: first goal-front returned
- `EB`: second goal-front returned / before HUD status
- `EC`: HUD status returned
- `ED`: complete render returned

The normal outer `25` marker is still written immediately after `SWOS_Draw()` returns.
