# Local post-fight movement, throne art and featured effects

Victory states 64/65 now hold the rendered horizontal position instead of
finishing a pending forward ease after decapitation. Automatic retreat resumes
normal smoothing. Canonical positions and rules are unchanged. The source's KO
victory states 66/67 deliberately adjust distance briefly before the victory
kick; this original positioning step remains.

The throne's seated figure is about ten percent smaller and three display
pixels left, with the bottom of the existing placement fixed. Both editable
PNGs are updated. `tools/resize_throne_woman.py` uses the existing source-art
mask and restores exposed stairs from the immutable original. Other background
pixels stay outside that mask. `tools/stage_details.py` records the new source
placement for future imports. Before images and placement metadata are saved
under `build/throne-woman-smaller`.

The bell and prepare targets now aim for -13 dBFS RMS with a 24 dB boost ceiling
and the existing bounded peak processing. Seventeen actual ADPCM2 candidates
per clip are graded against their new targets; unfiltered targets win both.
Decoded bell increases 6.53 dB and prepare 4.71 dB. Decoded peaks are 97 and 103
PCM8 units from midpoint, with no full-scale samples. All other effect bytes,
sample lengths, bank offsets, mixer gains and saturating arithmetic are unchanged.
`tools/master_sfx.py` retains the per-clip overrides for normal regeneration.
Listening files and the report are in `build/featured-sfx`.

The original `mortKO.ogg` and `mortdecap.ogg` recordings last 12.720 and 12.864
seconds. They include repeated decaying chimes through the corpse cleanup,
with envelope peaks about 1.4 seconds apart after the opening death sound.
Unchanged copies are retained under `reference/audio/amiga-death-tracks`.
The port's death clips last only about 1.2 and 0.13 seconds, so they did not
retain that long tail.

The bell asset previously had no production death trigger. An actual KO or
decapitation now starts a repeating bell on its own logical channel after the
death effect; misses do not trigger it. Its priority protects it from low
priority head/gnome sounds. Existing round/menu SFX halts stop it. The supplied
Amiga source calls its long death audio once and leaves it running during
cleanup; the repeated bells are within that recording, rather than a separate
loop call. The compact bell loop added here approximates the continuation;
its 1.118-second cycle is not a sample-exact recreation of the long soundtrack.

The [C64 mode audit](c64-reference.md) confirms that music mode keeps the normal
tune rolling and suppresses effects-mode cues. The port's combined music/SFX
and separate boss/ending selections are retained. Full game/emulator regression
tests were not rerun, following the user's preference. This is a local revision;
public build 20 remains unchanged.
