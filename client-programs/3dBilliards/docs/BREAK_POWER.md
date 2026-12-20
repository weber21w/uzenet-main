# Stronger break: power-r1

The top of the power meter was too weak to open the rack convincingly.
Launch speed retains the original curve through power 208. Above that,
`(power - 208)^2 / 5` table units/second is added before aim projection.
At the UI maximum of 250 this increases cue speed from 215.670 to 568.448
units/second (2.636 times). These are internal simulation units, not a
calibration to real-world metres/second. CPU potting powers through 205 retain
their established launch speed.

Both games carry identical gameplay changes and a coordinated compatibility
revision, `0x9f9e1acd`. Old published cartridges retain `0x0a3f1f64` and must
be updated together to play this revision. The room name and wire format
remain unchanged. Do not publish either new cartridge alone as a compatible
update to the old simulation.

Fast contact handling can select up to eight substeps near balls and rails.
The masse normalizer uses the existing overflow-safe velocity normalization.
Texture rotation is bounded for visual stability at high angular speeds;
physical angular velocity is preserved. The collision broad phase is inlined
before solver calls. Sparse dirty spans, per-span ball filtering, and cached
clean table rows reduce drawing work when the stronger break scatters balls
across the full table. Rendering changes do not alter ball or match state.

Regression checks cover the unchanged soft/medium range, monotonic power,
98 phased fast head-on contacts, four fast rails, eight high-speed masse
directions, 20,000 broad-phase equivalence cases, and six complete rack
simulations with energy and settling checks. Across six break placements,
the first two seconds' mean peak object-ball displacement improves 3.233 times;
object balls reaching rails increase from 43 to 70 in aggregate. A stronger
break does not guarantee a pot or prevent a scratch.

The native AVR benchmark at full power completes 204 ticks in 553 video
fields: 9.224 simulated seconds in 9.217 video seconds. The observed peak
transient backlog is 15 fields for 2D and 21 fields for 3D, so average timing
is real-time but the busiest part of a break still has some uneven frame
pacing. This is emulator evidence, not a physical-console qualification.

Distribute only the padded `.uze`, including its appended packrom dependency
payload. Both candidates are 61,992 bytes and require no runtime sidecar files.

Final AVR validation: a controller-driven six-shot race-to-one match between
2D and 3D passed with identical ball and match state after every shot, a
maximum-power opening, verified private TLS, a 64-byte static guard and a
16-byte main-stack margin watch. Title and both mouse-port suites passed.
See `docs/validation/power-r1.json` and `power-r1-crossplay.json` for cartridge
hashes and receipts. The coordinated release is Uze8Ball build 8 with 3dBilliards build 2.
The validation above identifies the tested cartridges before publication.
