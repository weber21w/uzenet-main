# Landmark scenes and both input devices (Pass 64)

Landmark pictures and their music are implemented. On arrival, the journey asks
whether to look around. Y, Return, joypad A or Start opens the scene; N, Escape
or joypad B skips it. Space, Return, A or Start leaves the picture. The arrival
stage displays Oregon's destination scene separately.

The game keeps **joypad port 1** and the **Uzebus keyboard on port 2** active
together. There is no exclusive input-mode selection. Startup, journey, hunting
and raft code sample both paths. Menus can be navigated with the pad while names
and numeric choices can be typed. This requires the Uzebox keyboard interface;
physical hardware verification remains open.

## Graphics and music

The original L0–L17 artwork and MS0–MS17 music are included in the release's
packrom `dependency=` payload. Journey pictures cold-stream their compressed
PCK bytes from the same OREGON85.UZE into SPI RAM and decompress into the HGR
framebuffer. All SD/SPI transfers are made with active rendering blanked.
Resident music and fonts use the existing cache. No loose runtime data files
are needed.

Pictures retain the source art above row 160. A caption, date and continue
prompt occupy the lower 32 rows. Pass 64 fixes their overlap: the date ends at
row 181, a two-row blank gap separates it from the prompt at rows 184–191.
The title, date and prompt now fit without clipping one another.

## What the live check exercises

`tools/compare_tas_gameplay.py` opens **Fort Kearney, Chimney Rock and Fort
Laramie** with keyboard Y, then closes each with joypad Start. It checks:

- All 6,400 art bytes above row 160 against the decoded original PCK asset.
- Separation of the date and footer, with a visible continue prompt.
- Audible square-wave output during the landmark tune, inactive playback and
  silence after leaving. The retained pitch value is not a playback flag.
- Every party-record byte, including date, inventory and RNG, unchanged by
  looking around and by switching between the input devices.

The check injects decoded keys at the keyboard driver's buffered boundary and
uses the actual port-1 joypad input path. It tests game input handling, not the
keyboard's physical serial interface. Existing preflight also verifies the
stock keyboard polling integration and keyboard-supported release metadata.

Source assets are verified for all landmarks; twelve scenes on the observed route now have the
additional live framebuffer/music/input checks. Exact Apple-II artifact colors,
font/overlay geometry, analog audio and field cadence retain their established
A001/A003/A005/A013 exceptions.

Pass 65 also keeps Back/Escape in the main trail menu resident; these buttons
no longer reflash the title ROM. Picture skip/close controls above are unchanged.
Hunting is resident too. See `RESIDENT_HUNTING.md`.

## Journey continuation

The same emulated party continues from the original departure through Fort
Kearney, Chimney Rock on April 26, and Fort Laramie on April 29, 1848. At Fort
Laramie it matches **1,569 food, 640 miles and RNG 7f67182d7d**, plus inventory,
conditions and durations. The original comparison frame is 13200, after the
original disk-change sequence and landmark talk draw. No later party/RNG state
is injected into the port. Looking around does not alter that sequence.

Pass 67 extends live picture/music/mixed-input checks to twelve stops, through
The Dalles, while the same party continues through Oregon and scores 1,798.
See `TAS_CONTINUOUS_ROUTE.md` for the complete route and guarded resident scope.

The native regression also continues the same party through those five legs,
including the intervening injury and illness expiry. Full-journey equivalence
remains open, as do the previously documented numeric, event, minigame, control,
rendering and physical-hardware exceptions.

Evidence is in `tests/results/tas_accuracy/port_comparison.json`,
`tests/results/trade_game_native.json`, and screenshots
`port_fort_kearney_landmark.png`, `port_chimney_rock_landmark.png` and
`port_fort_laramie_landmark.png`. Run the live check with:

```sh
python3 tools/compare_tas_gameplay.py --emulator /path/to/cuzebox
```

Deploy only `default/OREGON85.UZE`. Build images, reference disks, movie,
firmware and screenshots are development artifacts.
