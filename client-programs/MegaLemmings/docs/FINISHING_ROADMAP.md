# MegaLemmings finishing roadmap after Pass 72

MegaLemmings now has 591 solo levels plus hidden link play, persistent completion
and player settings, all 14 supported Lix skills, resident scrolling worlds,
water/fire hazards, triggered Munchers, Catapults and Steam, source-color terrain,
music/SFX, mouse and joypad, WATCH solutions, pause/restart/rate/4x controls,
result screens, and cable/UzeNet link support.

Pass 72 leaves the fast 608x200 resident-world model, 10-byte lemming record,
591-level dependency and all physics untouched. It completes the selector
completion/navigation polish and replaces generic/silent data-load failures with
specific recoverable error screens. Completion lookup is cached in the unused
selector SPI tail, so browsing does not add EEPROM traffic or gameplay cost.

## Release-critical / high-value polish

1. **Real-hardware regression and final size.** Verify cold boot and EEPROM
   persistence, BOTH/SFX/OFF, controls help, L/R paging, NUKE, Muncher contacts,
   Catapult/Steam launches and cooldown, mouse in both ports, repeated loads,
   long 4x sessions, and authoritative `avr-size` Program/Data numbers in the
   real Uzebox tree.
2. **Final packaging.** Produce the release `.uze`, exact `MEGALEMM.DAT`, concise
   controls/readme, hashes, and a clean source/dependency bundle.
3. **Link-mode burn-in.** Exercise cable/UzeNet disconnects, quits, rematches,
   scoring and error paths over long two-console sessions.
4. **Triggered-gadget visual polish.** Muncher/Catapult/Steam gameplay is
   implemented, but triggered gadget artwork remains on resident/static frames.
   Full activation animation is optional visual polish and must not compromise
   the resident-world performance model.

## Optional content expansion

The supplied Lix tree contains 874 solo candidates. Pass 71 accepts 591 and
rejects 283. Rejection reasons overlap:

- **226** exceed the resident 608x200 world; **194 are size-only**.
- **89** exceed the 60-lemming population model; **56 are population-only**.
- **1** (`Downpour`) exceeds the current 256-byte v3 gadget trailer as well as
  the population limit, so gadget space alone excludes no additional level.

There is no remaining Catapult/Steam-only exclusion in this source corpus.

### Population above 60

This is now the strongest compatibility target that can plausibly preserve the
resident world. Measure peak *simultaneously active* lemmings for the 89 source
levels before enlarging the 60 x 10-byte resident lemming store. Levels with more
than 60 total entrants may still fit if spawning can wait for a free slot. The
selector currently has room for 18 more solo entries, so a large population
expansion would also need a smaller selector-cache representation or paged cache.

### Worlds larger than 608x200

Keep this last unless measurements justify it. The fully resident world is a
major reason the Uzebox port remains fast. Any large-world scheme should preserve
the current zero-gameplay-SD path for ordinary levels rather than slowing all 591
levels for source completeness.

## Proof work

The existing 41 WATCH proofs remain sufficient as regression coverage. New
proofs should be diagnostics for engine changes, not a reason to slow normal
Uzebox gameplay or require source-exact timing.
