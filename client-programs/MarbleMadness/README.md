# Marble Madness dynamic-effects campaign preview

This development port connects six courses and campaign progression for two
local players, with the original music/effect sequencer and a four-channel
Uzebox synthesizer. It starts at Practice. The remaining spawn controllers and their capture/recovery states are connected:
marble eaters, moving slime hazards and Aerial hammers. Silly's side NPCs,
emergence/disappearance animations and player-growth particles are connected.
Silly NPCs use centered 8x8 adaptations of their native poses to fit the
39-tile budget; their original behavior and collision geometry are retained.
Aerial spring graphics follow the live spring phases and native U/V overlap
order. All actors share the original 63-cell sprite prefix; spring maps use a
private SPI display cache and do not change canonical simulation state.
Aerial's automatic ride and Ultimate's disappearing floors follow their live
phases. Black marbles keep their changing defeat CHR and moving face until
retirement. A brief 1K timer-HUD cue acknowledges a 1000-point defeat award.
Hard landings now play the native shatter counter sequence before checkpoint
recovery; fragments retain the marble's current rolling artwork. Blue and red
have independent animation and pause/resume state. Online play and physical
hardware qualification remain unfinished.

The display is 224 by 192, including seven HUD lines, with 39 composite RAM
tiles. Packed pixel pairs free SRAM for resident music and APU state. All six
application images and their graphics, terrain, actor and audio data are
embedded in one padded UZE. Course maps and sprite glyphs load into reserved
SPI RAM where needed, keeping application code below 60 KiB. Bootloader 5 changes application images between
courses; expect its programming screen during that pause. A checked SPI RAM
handoff carries scores, time, survival and native RNG state.

## Build and install

Install Python 3.10+, AVR GCC/binutils, avr-libc, a host C++ compiler and Make.
Artwork and extracted data are included. Building needs no SDK checkout,
original NES ROM, Python packages or network connection.

```
make verify
```

Copy **only `build/MarbleMadness.uze`** to the SD-card root, retaining that
filename. Packrom's `dependency=` support embeds the complete payload.
Intermediate DAT files and internal course images are build products, not
additional installation files. Requires Bootloader 5.0.06 or later, 128 KiB
SPI RAM and two controllers.
The reference compiler is AVR GCC 5.4.0; every course build enforces the
60 KiB application limit.

## Controls and sound

- Each player's D-pad rolls its marble; A boosts.
- Either player's Start pauses or resumes during a race, including audio.
- On results, release and press player one's Start to continue if someone finished.
- After Ultimate or a game over, Start begins a fresh Practice campaign.
  A timed-out player stays out until that reset.
- Player one's Start+Select starts a fresh campaign.
- For development, hold Start+Select with Left/Right/Up/Down/A/B to start
  Practice/Beginner/Intermediate/Aerial/Silly/Ultimate without carry.

The get-ready cue precedes each course. Course music, player falls, wall and
landing impacts, shattering, transport, contacts and actor sound intents feed
the original four effect queues. Blue and red retain their distinct finish
sounds. Result music waits for the finish effect; game over and the final
ending use their original tracks. Loading and restart mute the old voices.
Effect 6 is the original silent stop entry.

## Validation scope

Workspace reports distinguish instruction-level audio/APU and pixel checks,
controller-driven races, and explicitly injected transition/result fixtures.
The sequencer is compared with the original 6502 register stream; the Uzebox
waveform generator is an approximation of the NES APU at the HSYNC sample rate.
Physical audio has not been tested. This is a development preview, not a claim
that every course has been completed by a legal controller route.

Marble eaters retain their scripted paths, pursuit, jump, landing and retreat
phases. Slime contacts capture and home the player before recovery. Hammers
retain their timed approach/contact/retract phases, directional forces and
96-field flattening animation. Both seats retain independent recovery state.

Silly contacts show a brief white `+3` in that player's seven-line timer HUD,
then restore the updated time. This port cue replaces the world-space bonus
popup so dense encounters retain the 39-tile gameplay budget. Player-growth
particles use the original position math, CHR, palette, parity and draw order.
Their display phase starts from the retained recovery counter on entry; the
display pool does not change the canonical physics/RNG state. Pause holds the
particle image and repeated rendering does not advance it.

## Dynamic effects and recovery

A hard landing enters player state7. The original four-field cadence advances
each seat's counter to27, then runs the existing checkpoint drop/fade path.
The landing pose is retained during the break-apart animation; invisible late
frames remain part of that sequence. This replaces immediate shatter recovery.
The separate offscreen recovery path retains its existing five-second debit.

Floor animation updates only the derived display tile map. Black defeat bodies
use their native CHR stages and the independent28-step face. The existing
compact NPC art and +3 HUD policy are retained. Score feedback uses1K in the
existing timer pixels rather than additional world-space score sprites.

C3/C5 flash caches and C5 SPI glyph storage share identical packed rows without
changing their pixels. C1/C2/C3/C5 use reproducible link-time optimization.
Validation must use this build's exact ROM hash: the changed shatter timing
requires fresh race evidence. A complete legal six-course race and physical
hardware/audio listening remain unqualified.
