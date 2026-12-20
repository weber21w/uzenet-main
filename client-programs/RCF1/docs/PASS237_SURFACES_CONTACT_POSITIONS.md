# Pass 237: grass and sand speed caps, softer contact, race positions

## Surfaces (`car_physics.c`, `surf_param`)

Off-road surfaces now mostly cap the car's top speed. The *cut* lowers the
target speed for each wheel side that is off the road. The *drag* only acts
while the car is above that target, so it is not an extra slowdown below the
cap.

| Surface | Cut per side (/256) | Drag | Top speed, one side off | Top speed, both sides off |
|---|---|---|---|---|
| Grass | 28 → **48** | 14 (unchanged) | about 81% | about **62%** |
| Sand | 72 → **96** | 48 → **28** | about 62% | about **25%** |

Sand is now exactly double grass: double the cut and double the drag. On a
full-grass run the car settles at about 62% of road speed. It only loses
speed faster than that when it arrives above the cap.

**AI lap times** (host simulator) are unchanged: Easy 31.9 s, Normal 30.2 s,
Hard 29.1 s. The AI stays on the racing line, so the harsher grass and sand
mostly punish mistakes.

## Car-to-car contact (`rcp_contact.c`)

* **Restitution** e = 1/2 → **1/4**. The impulse is now (1+e)/2 = 5/8 of the
  closing speed instead of 3/4.
* **Sideways shove** is 1.5× the lateral velocity change instead of 2×, and is
  capped at about 13 px instead of about 17 px.
* **Size:** `resolve()` builds the unit normal once (2 divides instead of 7)
  and `find_contact()` projects with one divide instead of two. The results
  are the same to within 1/16 px, and this saves about 200 bytes of flash.

## Laps and positions

* **Laps:** `race_prog[]` already counted laps (0 until the first crossing of
  the start line).
* **Positions:** `race_order[]` now ranks the cars by lap and racing-line
  point, compared as one word, lap×256 + point. There are 237 points per lap.
* **Updates:** one bubble pass per frame, only after GO. Cars swap places only
  when the car behind is at least **2 line points** (about 20 px) ahead, so
  side-by-side cars do not flicker between places.
* **Race start:** the grid order is set without badges.

## Position-change badges

When a car gains or loses a place, a badge with its **new position** (1–4)
flashes over the car for 64 frames, shown every other frame:

* **Look:** a black 8×8 plate with a green digit for a gained place, red for a
  lost one.
* **Slots:** badges use sprite slots 4–7, one per car. They are drawn after
  the cars, so they appear on top, and before the particles.
* **Cost:** each badge sits inside its car's cells, so it normally needs no
  extra RAM tiles.
* **Art:** four new 8×8 particle frames. The blitter takes an ink colour for
  palette index 7, and palette index 8 is the black plate.

The flash follows game frames. On the occasional dropped frame (about 3% of
race frames, mostly when the cars are bunched together, the same as in
Pass 236) the badge stays on or off for an extra frame.

## Flash

The new features cost about 550 bytes. These savings pay for them:

* **Banner layouts moved to the GUI bank.** The 3 × 7 × 28 band-map rows now
  live in the SPI GUI bank: 588 bytes at `RCP_GUI_LAYOUT_SPI`, and the bank
  grows to 9 sectors. `RcpBannerSetState()` copies them SPI → SPI, so the
  row-RLE table and its decoder are gone (about 250 bytes). The generator no
  longer writes `assets/banner_layout_rle.h`, and nothing includes it, so the
  old copy in your folder can be deleted.
* **Contact math:** about 200 bytes, as described above.

## Status

The emulator builds use avr-gcc 7.3. Your WSL avr-gcc 5.4 built Pass 236
414 bytes larger, so for this pass expect about 61,260 bytes there (limit
61,440).

| Check | Result |
|---|---|
| Application flash (gcc 7.3) | 60,844 bytes |
| Static stack bytes | 365 |
| Lowest SP seen | 0x1045 |
| Sync errors / late prepares, 4,000 frames through the menu and race | 0 / 0 |
| Position swaps in a 4,000-frame player-AI race | 6, with no back-and-forth pairs (the 1-point rule had 9, including two quick back-and-forth runs) |

**Validation:** `validate_pass237_race_positions.py`. The Pass 234, 235 and
225 validators were updated for the GUI-bank layouts, the badge frames and
the new restitution.
