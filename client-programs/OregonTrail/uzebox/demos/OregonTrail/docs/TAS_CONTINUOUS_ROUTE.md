# Continuous observed TAS route (Pass 67)

The native production-C simulation and actual Uzebox release now follow the
observed route from the original departure checkpoint to Oregon. There is no
later party or RNG injection. The result is July 9, 1848, five survivors,
524 food, $853.20 and 1,798 points. The final primary RNG is `8025aadc99`.

This extends the previous South Pass comparison through both later river
crossings, the Shoshoni guide, the Blue Mountains shortcut, Barlow payment and
the final travel leg. It is semantic checkpoint comparison with normal port
menu inputs, rather than frame-synchronous Apple II movie playback. Startup and
purchases are checked in a separate actual new-game run. Q8 arithmetic and the
existing unobserved-branch, timing, renderer, minigame and hardware limitations
remain; the entire game is not certified equivalent.

| Checkpoint | Date in 1848 | Food | Primary RNG |
| --- | --- | ---: | --- |
| Green River arrival | May 17 | 1,299 | `8077baa1bf` |
| Green River crossed | May 18 | 1,284 | `80548cb292` |
| Fort Hall | May 25 | 1,179 | `7d763e6d95` |
| Soda Springs | May 28 | 1,134 | `7f040b3509` |
| Snake River arrival | June 13 | 894 | `803b8513f5` |
| Guided Snake River crossed | June 14 | 879 | `80535e3eae` |
| Fort Boise | June 19 | 804 | `802de012f2` |
| Blue Mountains | June 27 | 704 | `7f6b7ccb65` |
| The Dalles | July 4 | 599 | `7e344ba652` |
| Oregon arrival | July 9 | 524 | `8025aadc99` |

Dates, inventory, cash, survivor count, names, conditions/durations and primary
RNG match at the checkpoints. Health and water use Q8 comparisons with a 0.008
bound. Arrival health is 70.59375 versus original 70.5899533331; the largest
later landmark health difference is about 0.00591. Cumulative source miles have
floating residues below 0.00001 miles at these arrivals. No random draws are
added merely to align the stream.

## Decisions and events

The South Pass branch selects Green River; the Blue Mountains branch selects
The Dalles. All four original floats are now covered in the same live party.
Snake River's original line-50130 offer draws `7d7e3a0425` and requests two sets
of clothing. Accepting reduces clothing from six to four and uses the source
IX=5 guided float. The native test verifies all 114 animation strokes per
crossing; the independent river oracle still checks 456 strokes / 912 draws.

The extended live run acknowledges the observed blocking illness,
impassable-trail, injury, fruit and fog notices. Native checks cover the full
event list, including bad/little water and no-grass effects. Hazard overlays
currently do not pause and are not certified by the live dialog checks; their
persistence/presentation remains an A020 gap. The eight-day
impassable delay and one-day fog delays advance food/calendar through the
resident daily engine. Barlow costs $9 for eight oxen; the real endgame program
returns the same party once to the journey, followed by the final 100-mile leg.
The production scoring function receives that continuously played party, and
the real score page displays 1,798. Arrival detection requires the child
ARRIVED phase and enabled renderer, so stale SRAM during the ROM swap cannot
masquerade as a loaded page. The score capture must be nonblack. Separate seeded ending/transfer checks remain
as regressions; they are no longer the only evidence for the final score.

Twelve landmark scenes, from Fort Kearney through The Dalles on this route,
compare all 6,400 original art bytes above each caption. Music must play and stop
on exit. Keyboard Y opens and joypad Start closes each picture; viewing must
preserve every party byte. This checks decoded keyboard handling, not physical
keyboard serial transport.

## Resident execution and packaging

The continuous run arms breakpoints at Bootloader5 programming entry `$F030`
and every resident SPM opcode after startup. Through The Dalles they have zero
hits, and all 65,536 FLASH bytes and 2,048 EEPROM bytes remain unchanged. This
covers the observed journey, menus, trade, delays and all four river crossings.
Separate repeated-hunting and Back/Escape guards remain valid for the identical
release hash. Only the infrequent Barlow/endgame transitions disable these guards.

No production code or party ABI changes are needed for this pass. Rebuilding
produces the same 325,632-byte `default/OREGON85.UZE` as Pass 66, SHA-256
`57ebaf72f7634343541e8afab221fa16ec9093cde362ef4cdf4a7cb0e0da9b6e`.
Journey/hunting uses 60,778 of 61,440 flash bytes, leaving 662. Every runtime
asset and embedded program remains appended through packrom `dependency=`.
Deploy only that UZE; captures and fixtures are development files.

## Reproduction and evidence

```sh
python3 tools/build_trade_vectors.py
python3 tools/build_river_vectors.py
python3 tools/verify_trade_game.py
python3 tools/verify_river_game.py
python3 tools/compare_tas_gameplay.py --emulator /path/to/cuzebox
```

Fixture generators verify the original capture hashes. The expanded fixture
records each source frame, including the guide offer RNG. Name checks use stable
snapshots: Big Blue frame 8510 and Green River frame 18449 retain the same final
crossing RNG and gameplay state, with complete captured names. Nearby snapshots
during the original program transitions contain incomplete string references;
the fixture does not replace or invent those names.

Evidence is in `tests/results/trade_game_native.json`,
`river_game_native.json`, `tas_accuracy/port_comparison.json` and
`pass67_release.json`. Screenshots include `port_snake_guide_offer.png`,
`port_green_river_crossed.png`, `port_snake_river_crossed.png`,
`port_continuous_arrival.png` and `port_continuous_score.png`.
Pass 66 reports are archived under `tests/results/pass66/`.
