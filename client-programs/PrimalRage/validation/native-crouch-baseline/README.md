# Crouch baseline: unfixed Build 6 behavior

This audit does not change the game binary. It compares paired physical Down
inputs for all seven fighters, including short taps and sustained holds.

28 actor controls cover 1,172 fields. The actual linked Build 6 controller
differs from the native observations on 990 fields, including 206 normalized
stance-state mismatches. Native entry completes over six fields after a brief
Down tap. Stand-up takes four fields for Sauron, Talon, Armadon and Diablo, or
six fields for Vertigo, Blizzard and Chaos. Current crouch playback truncates
these transitions and freezes its final retained picture.

The provided long crouch references require 117 pictures absent from the
retained packed archive and 113 missing supplied drawing offsets. Exact
fighter, code and scale requirements are in `public-build6-baseline.json`.
No missing artwork or drawing offsets were inferred. Held animation scheduling,
interruption handling, collision metadata and live whole-match equivalence
remain open. The expected failing linked result is retained explicitly.

The existing walking comparison still passes its Sauron regression: 12 controls,
460 fields. The published UZE, full embedded payload and runtime source are
unchanged. This is passive native reference and linked AVR evidence with modeled
SPI/audio. It does not test hardware, television, full-system GPIO, world contacts
or browser launch.
