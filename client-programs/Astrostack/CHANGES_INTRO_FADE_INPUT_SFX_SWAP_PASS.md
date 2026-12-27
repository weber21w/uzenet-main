# Astro Stack - intro load blanking, UzeNet edge consume, menu SFX swap

## EX load blanking

`AstroExAudioInit()` and long-track swaps use `ram_tiles` as the 512-byte SD
sector buffer. In Mode 3 those bytes are also displayable RAM-tile graphics.

- Cold-boot EX audio initialization is now bracketed by `FadeOut(0,1)`.
- The logo remains electrically black until frame 0 has been drawn, then fades
  in normally.
- The post-logo intro->title stream swap is also bracketed by `FadeOut(0,1)`.
- The title screen fades in only after its graphics and audio stream are ready.

This prevents SD sector contents from briefly appearing as scrambled RAM tiles.

## UzeNet back input

`UzenetMenu()` can return on the same frame that START is pressed. Previously the
title screen saw that unchanged START edge before the next VSYNC and immediately
selected SINGLE.

The caller now rebases `oldPadState` to the current `padState` for both pads as
soon as the UzeNet submenu returns. This consumes only the already-used edge and
does not add a release-delay loop.

## TOR menu SFX swap

For the EX build:

- menu move/navigation -> `menu-click.raw`
- select/confirm -> `menu-blip.raw`

The BASE patch/MIDI build is unchanged.
