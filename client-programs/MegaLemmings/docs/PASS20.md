# Pass 20 - input polish and terminal blocker accounting

Pass 20 deliberately leaves the proven 96x64 video renderer, streamed music,
and UZLP/UZMU dependency data unchanged.

## Selected skill

The separate right-side arrow has been removed. The active skill icon alone
blinks between selected and normal artwork at about 2 Hz. Its remaining-count
tile never blinks.

## Pause menu

The pause menu is now pointer-driven. Mouse and joypad share one cursor, so the
cursor's Y coordinate is the only source of `menuChoice`. A D-pad edge no longer
changes `menuChoice` directly in addition to moving the cursor. Crossing into a
new menu row produces the normal move SFX; A/LMB activates it. Start, B, or RMB
resumes immediately.

## All accounted for

The current classic skill subset has no way to release a Blocker back into a
Walker. Once all lemmings have spawned, a plain Blocker is therefore treated as
a terminal/accounted lemming for level-end detection. Saved, dead, and terminal
blocker counts together must account for the initial population before success
or failure is declared. A Blocker with an armed Bomber fuse is excluded because
its state can still change.

This fixes the tutorial `Blockers`, where the rescue requirement can be met
while one or more intentionally placed blockers remain permanently in the
world.

## Link-cable groundwork

`LINK_2P_CANDIDATES.md` records four conservative Lix two-player maps that fit
MegaLemmings's currently implemented classic mechanics. The two smallest are the
recommended first direct-link test maps. No link transport is enabled in Pass
20; keeping transport work separate makes it easier to verify these gameplay
fixes against the stable Pass 19 hardware baseline.
