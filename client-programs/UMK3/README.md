# UMK3 for Uzebox: development build

A playable six-fighter adaptation built with **heavy reuse of
`../MortalKombat`**. Frame-accurate UMK3 gameplay is the target: movement,
attack timing, collision, reactions, cancels and combos matter. Story,
campaign and other presentation modes can be omitted. The linked UMK3 source
is the gameplay authority; the supplied MK3 disc provides artwork and audio.
The supplied disc is US PlayStation **Mortal Kombat 3**
(`SCUS_94201`). Its normal fighter artwork is decoded using the formats in the
[UMK3 PS1 source](https://github.com/RetailGameSourceCode/UltimateMortalKombat3).
The original PS1 executable is not compiled for AVR.

The current roster is **Kano, Sub-Zero, Sonya, Liu Kang, Sektor, Cyrax, Stryker and Smoke**.
The first four reuse a slot in the sibling engine; Sektor, Cyrax, Stryker and Smoke take four more. Bosses, morphing and the
UMK3-only characters are excluded from this build.

## Play

The sole deployment file is **`default/UMK3.UZE`**. Copy it to the SD card root
with that filename. All runtime assets are concatenated into its padded payload
using packrom's `dependency=UMK3.ALL` support. No runtime DAT files are needed.

The renderer requires the same **4 MiB SPI RAM** configuration as MortalKombat
and SFA2. In CUzeBox this is `SpiRamPagesMode=8`. Physical hardware has not been
tested.

The original logo screen from the supplied PS1 **MK3** disc appears at boot and
when returning to title. It uses the native title tiles, layout and palettes,
scaled to 160×128 with a separate 16-color palette. Press Start on either pad
to enter selection. The supplied disc does not contain UMK3's title artwork.

Selection uses the original PS1 portraits, stone frames, marble and bitmap font
in two rows of four: Kano/Sub-Zero/Sonya/Liu Kang above Sektor/Cyrax/Stryker/Smoke. Directions move through
the portraits; **Select switches CPU/versus** and A or Start confirms. The selected
fighters appear in their native stance on either side, with their names below.
Green marks P1 and red marks P2; nested frames keep both visible when they choose
the same fighter. A white underline marks the active player. After P1 confirms
in versus, either pad can select P2. B returns
to P1 selection. Switching to CPU during P2 selection returns to P1.

The eight original portraits come from `MKSEL.C`'s retail mug table at `0x80094998`.
`ATTRACT/MKPSEL.OVL` and `ARTPSEL.BIN` supply the portraits and stone background;
`BKGDS/FONT.BIN` supplies the original glyphs. Both font tables are checked against
the supplied executable. The eight-fighter layout rearranges the original stone
cells and marble rather than displaying unavailable characters. Fighter previews
use static native stance pictures to keep the frontend small. All artwork uses
the existing row loader and scanout, with no extra SRAM or gameplay roster changes.

The requested positional PS1 conversion is explicit in `actor_video/psx_input.h`:

| PS1 button | SNES button | Combat action |
| --- | --- | --- |
| Square (left) | Y (left) | High punch |
| Triangle (top) | X (top) | High kick |
| Circle (right) | A (right) | Low kick |
| Cross (bottom) | B (bottom) | Low punch |
| L1 / L2 | L | Run |
| R1 / R2 | R | Block |

The face-button diamonds need no rotation. The shoulder actions above are the
user's chosen resolution of the two PS1 buttons per side sharing one SNES button.
Human and CPU inputs pass through the same conversion.

| Input | Action |
| --- | --- |
| Left / Right | Walk |
| Down / Up | Crouch / jump; directional jumping is supported |
| Y / B | High / low punch |
| X / A | High / low kick |
| R | Block; Down gives crouching block |
| Forward + L | Run; the smaller bars under health show stamina |
| Down + Y / B | Uppercut / crouching punch |
| Down + kick | Crouching kick |
| Back + X / A | Roundhouse / sweep |
| Y / kick near a grounded opponent | Elbow / knee (Back + X remains roundhouse) |
| B near a grounded opponent | Throw; holding away escapes, failed attempts become Low Punch |
| Punch / kick while jumping | Air attack |
| Start | Pause, resume, selection or title |
| Select | Cycle the eleven PS1 arenas |

Matches use a timer, health, hit reactions, blood, round announcements and
first-to-two scoring. CPU and human inputs use the same inherited combat rules.

## Special moves

Commands are relative to the opponent. Physical SNES buttons follow the normal
control mapping above. R supplies block; L supplies Run.

| Fighter | Move | Command |
| --- | --- | --- |
| Kano | Knife | Down, Back + Y |
| Kano | Knife swipe | Down, Forward + Y |
| Kano | Cannonball | Hold A for more than 80 input timestamp ticks, then release |
| Sub-Zero | Ice | Down, Forward + B |
| Sub-Zero | Slide | Back + B + A + R together |
| Sonya | Energy rings | Down, Forward + B |
| Sonya | Square wave | Forward, Back + Y |
| Sonya | Bicycle kick | Back, Back, Down + X |
| Sonya | Leg grab | Down + B + R |
| Liu Kang | High fireball | Forward, Forward + Y |
| Liu Kang | Air fireball | Forward, Forward + Y while airborne |
| Liu Kang | Low fireball | Forward, Forward + B |
| Liu Kang | Flying kick | Forward, Forward + X or A |
| Liu Kang | Bicycle kick | Hold A for at least128 native input timestamp ticks, then release |
| Sektor | Rocket | Forward, Forward + B |
| Sektor | Homing rocket | Forward, Down, Back + Y |
| Sektor | Teleport punch | Forward, Forward + A |
| Cyrax | Net | Back, Back + A |
| Cyrax | Teleport | Forward, Down + R |
| Cyrax | Far bomb | Hold A, then Forward, Forward + X |
| Cyrax | Near bomb | Hold A, then Back, Back + X |
| Stryker | Low grenade | Down, Back + B |
| Stryker | High grenade | Down, Back + Y |
| Stryker | Baton trip | Forward, Back + B |
| Stryker | Baton toss | Forward, Forward + X |
| Smoke | Spear | Back, Back + B |
| Smoke | Teleport punch | Forward, Forward + A |
| Smoke | Invisibility (again to reappear) | Hold R, then Up, Up + L |

Smoke's spear follows MK3's `do_zap` for him: the chest opens, the rope flies
at 8 pixels a field from his chest, and a hit holds his victim, tugs him in and
leaves him dizzy for 64 fields while the chest closes. MK3's two-pixel shake
before the tug is not drawn. His teleport punch is Sektor's, and invisibility
hides him until he does it again, except while he reacts to a hit. Cyrax,
Sektor and Smoke spill oil, not blood. Smoke has no air throw.

Stryker's baton toss follows MK3's `prop_do_swat_zoom`: he hops through his
opponent, and the baton behind him catches. He slides on until 39 pixels past
or 77 from a stage edge, then swings the victim from behind him, over the front
and overhead; the victim flies back over him for 32 points. A block drops him
six pixels behind his opponent, and he flips away. MK3's `set_his_noedge` near
a corner and the group sound are not ported.

Sonya's bicycle kick uses native instantaneous intro root changes, negative
gravity, duck exclusion, collision immunity, paired victim pictures and the
original height cap and release reaction. A miss returns directly on wake57;
blocked and successful paths use native six-field landing recovery. The port
shares the existing flight, throw, reaction, collision and rendering controllers.
The native bicycle effect and voice start together; the mixer preserves dialogue
priority when a finishing strike triggers an announcer.

Liu's bicycle kick uses the same flight and paired-picture controllers. Its
first strike check is on wake7. Successful captures keep separate roots after
the native ground/near-air placement, run48 kicking sleeps, and release on
paired wake49. The six impact beats, native voice, blocked bounce, airborne
release, two-field suspension checks and successful stamina drain are retained.
A miss returns directly when the actual integer Y reaches the floor.

The air fireball preserves the full jump fraction, stops horizontal and
vertical velocity, and uses the original eight-field startup and forming
checks on8/12/16/20. Early hits skip unused windup, then retract for6 fields
before dropping with native velocity/gravity into shared landing recovery.
Ordinary air punches/kicks may cancel into it. The low-fireball command keeps
its native ground restriction. The unusual integer-floor air entry follows
the original grounded post-cast branch.

Sonya's leg grab shares the paired-throw and controlled-flight engines. Its
intro advances9 native pixels on each of three steps; contact is checked on
wake10. Miss/block recovery ends on wake61/69. A capture shakes the victim
for30 fields, releases on paired wake46 and returns Sonya after56 fields.
Victim matching preserves the victim's fractional coordinates. The UMK3 source
reduces deferred damage from35 to8 after the third combo hit; existing damage
protection also applies. Native deep-whoosh audio accompanies the entry.

Kano's roll also follows the UMK3 `kano_lk_open` restrictions: the opponent
must have left active sweep, and more than64 native ticks must have elapsed
since the knife's four-field follow-through. That timestamp is reset by
`round_init`. Active sweep includes its six-field hit/block hold; Sonya's leg
grab is barred during sweep retraction (`ACT_SWEEP_SD`), rather than that hold.
These guards are in UMK3 C and absent from the supplied MK3 roll callback.

Kano's knife swipe reuses the normal attack engine with source animation 65
and strike 0x12. It checks contact once on field 6, while retaining the last
startup picture for collision, and draws part two on that same field. Its
anti-air power is 4 until its own visit on field 22. Part two finishes at 22,
then holds eight fields; part three occupies fields 30–45. The terminal wake
on 46 enters JOY_ENTRY, and the first ordinary close is accepted on 47.
Hit and block keep the same owner duration. Grounded hits use the eight-field
0x4cccc stumble hold followed by the native 0x33333 stumble animation, choosing
the away direction again at that setter. Air hits use the common air reaction;
blocks use native b_hard. Damage is 26, chip 3, before native protection.
Its sound is the supplied `ST_KANO_AX`, distinct from the thrown knife.

`tools/source_stationary.py` verifies the supplied stationary callback at
0x80077368 and strike at 0x8009bf68 against source call arguments. The supplied
MK3 command record at 0x8009c624 has no predicate. The UMK3 source contains
`q_kano_swipe`, but its association with an external command table cannot be
verified from the available ASM; the port uses the known disc command record.
The native power byte reuses two obsolete boss-state bytes, with no SRAM growth.
`--native-case swipe` checks commands, animation/control fields, damage/reactions
and priority on the AVR; `--native-case swipe-pixels` checks the collision/draw
transition and exact sprite/background pixels through both buffer histories.

The `build/after-native-kano-swipe` checkpoint passes 849 AVR cases and 150
source/asset tests, including 224 swipe gameplay cases, 56 collision/draw pixel
cases, and 36 interruption/reset cases. The clean asset rebuild reproduces its
ROM. Native anti-air priority is distinct from general invulnerability: ground
strikes, knives and ice remain effective, and reaction chores clear power only
when the victim is visited. The linked ISR also decodes the new sound exactly
against the offline decoder while both effect lanes and music are active.

Kano's charge is approximately 1.45 seconds on the source's 55 Hz input clock. Ice freezes
an unblocked victim for 156 simulation fields; blocking stops the freeze. A
second ice hit wakes the victim and freezes the caster, following `r_freeze`.
A frozen fighter keeps the contacted pose and elevation. An airborne thaw
enters the native falling, landing and getup path. CPU projectile plans
now enter the same MK3 commands as a human. Projectile and rush sounds now
come from the supplied PS1 disc.

`tools/source_moves.py` reads the actual SMOVE/scom records from the supplied
executable and writes their addresses, callbacks, directions and time windows
to `build/actors/specials.json`. Kano's charge/release and Sub-Zero's slide chord
come from `MOVES.C:kano_lk_open` and `MOVES.C:slide_check`. The command windows
use the recovered 55 Hz input timestamp clock. Process sleeps, run/stamina and
animation updates use the separate 60 Hz simulation clock. This distinction is
verified against `MKSONY.C:mk_vblank_int` and executable code at `0x80025e08`.
The paused native IRQ clock attaches its low four bits to each captured sample
in spare SNES bits. The eight-entry FIFO lets simulation recover the complete
captured16-bit IRQ value and its native `floor(irq*55/60)` timestamp. This also
retains the original IRQ rollover and `get_tsl` zero-timestamp sentinel. Kano's
charge uses the original strict elapsed-time comparison at release. Direction
windows expire across the native clock jump; fresh closes then work normally.
Animation and gameplay sleeps remain separate from this clock.

Run now follows the original process order: `run_setup` assigns velocity and
retains the previous object picture; the first wake advances the Run animation
and drains stamina. Both turbo bars then recover after all fighter/projectile
visits. A 40-field raise delay reads 39 after that same field's global update.
Direction release drains once before stopping; an attack or angle jump takes
over before draining. A forward walk checks Run before angle jumping, turning
or noticing its original direction has opened. Walking and running retain their
original direction key when conflicting directions are held.

Run retains its requested velocity when walls or body repell change the actual
object velocity. Repell starts from the requests again each field; a body push
therefore stays at half the requested speed instead of repeatedly halving it.
Full native positions choose the initial direction; the original object facing
remains unchanged during Run. Its direction gate reads the previous actual
velocity, as the original `JRUN5` does.
The supplied animation commands supply the frame order and loop entry, including
Sonya's two lead-in pictures. `--native-only --native-case run` checks individual
setup/wake/release/landing fields, stamina/refill, velocity, pre-visit hurt
pictures, full energy lifetimes and native animation loop targets. `run.json`
records the native commands and footstep cursors; their audio calls remain an
explicit follow-up.

The one-on-one round clock follows `MKMAIN:master_mercy_entry`: eleven sleeps
of three gameplay fields per digit (33 fields), for human and CPU matches.
It consumes queued simulation fields and stops during pause and round results.
Timeout compares the retained native health remainder as well as the displayed
bar, so a one-native-point lead wins even when both bars look equal.
`--clock-only` verifies every field of repeated intervals, rollovers, round
entry, same-video catch-up, pause and exact-health timeout outcomes.

Entering the finish window retains the winner's current attack, jump or reaction
until its normal return restores control. A held killing button does not mask
fresh closes on other buttons. The dizzy loser has disabled buttons and the
native no-block flag. `--rounds-only --round-case finish` checks these transitions
for all four fighters and both players, including projectile KOs during casts,
rushes and jumps, recovery, held-button finishing inputs and attempted blocking.

## Native projectile casting

The four projectile casts now use their native actor pictures, release fields
and far/miss recovery programs from `MKZAP.C` and `MKANI.C`. The exporter checks
the shared call arguments against the supplied MK3 executable and records the
programs in `build/actors/casts.json`.

| Fighter | Release field | Return-to-stance wake |
| --- | --- | --- |
| Kano | 21 | 49 |
| Sub-Zero | 24 | 52 |
| Sonya | 15 | 50 |
| Liu Kang | 28 | 52 |
| Liu Kang, low | 24 | 56 |

Fields start at zero on move entry. Slave-object animation commands hold the
actor's previous picture rather than replacing it with projectile art. Kano's
slave animation controls his windup loop. His followthrough picture is now
included too. Each last recovery picture keeps its full duration. A close that
precedes the return-to-stance wake still sees disabled buttons; a fresh close
works on the following field. The projectile sound starts at windup and does
not replay at release. An incoming hit cancels an unreleased shot; a shot already
in flight survives its caster entering a reaction.

The existing special-action clock, contact loop, SPI reader and compositor run
these programs. Sub-Zero checks his growing ice on fields 9/12/15/18/21;
Liu Kang checks his forming fireball on fields 16/20/24/28. These use the
source's explicit boxes and matched native root, with offset and size scaled
separately. A hit or block skips the remaining growth and enters the original
post-release recovery without emitting a free projectile. The AVR checks all
nine probes in both facings, both player slots, and blocked/unblocked outcomes
with `--casts-only --cast-case prezaps` (54 cases).
Opposing projectiles pass through and can hit both fighters, matching MKZAP's
flight loop. Projectiles keep native 16.16 X positions and native Y roots,
independent of their cropped artwork. Collision precedes velocity integration;
only drawing projects them into the scaled viewport. The source's one-field
flight sleep retains the previous slave/windup image. Kano's first animation
wake applies his script's native (64,27) adjustment; Sub-Zero starts with his
hand offset (38,47). Flight picture rates are 1/4/3/4 fields for
Kano/Sub-Zero/Sonya/Liu; ice holds at the end of its script. Offscreen deletion
uses native multipart bounds with the original inclusive edge tests, without
an arbitrary lifetime. Knife and ring also check their original initial boxes
on release, before the first flight sleep. `--cast-case flight` checks 68
native trajectory, subpixel, first-hit, block, edge and rendered-pixel cases.
Per-picture dimensions avoid transferring the padding of larger initial images
during small flight frames. The drawing records reuse twelve bytes of inactive
filesystem scratch. Impact processes and growing/slave artwork still need work.

Low fireball reuses Liu's existing fireball art, strike and native flight
controller. Its three crouching caster poses come from supplied raw animation
65, while `lower_dragon` supplies the facing-relative 23-native-pixel X and
40-native-pixel Y offset. Its four prechecks run at fields 12/16/20/24, followed
by 24 recovery fields and two four-field reverse pictures. Close contact skips
the remaining formation and keeps the 32-field post-release recovery. The
native legal-button mask also permits holding A (Low Kick) with the B trigger.
A following Y fireball returns to the high variant. `--cast-case low` checks
the command, every body field, contact branches, pixels and crouching targets.

Forming projectiles retain their own native root and fraction before release.
Kano creates his knife on field three; his double animation advances it without
matching the caster again. Ice creates its slave on field nine and rings on
field twelve. Liu creates on field twelve and matches again only after each
missed precheck, before the next four-field sleep. This uses the existing
inactive projectile coordinates and needs no additional persistent RAM. The
checks displace the caster between these events to distinguish a saved slave
position from the caster's release-field position.

## Source normal combat data

`tools/source_combat.py` follows the GitHub source's `MKJOY.C`, `MKSTAT.C`,
`MKCOMBO.C` and `MKANI.C`, and verifies corresponding instructions in the supplied
MK3 executable. It reads the actual per-character `STRKTBL` pointers from
`0x8009a998`. The decoded values, source references and expanded timelines are
retained in `build/actors/combat.json`.

Twelve normal variants per fighter now use recovered startup, active windows,
hit/block holds and miss/hit/block retraction timings: high/low punches and
kicks, uppercut, roundhouse, both crouching kicks, crouching punch, elbow, knee
and sweep. Native retraction script parts and their `ANI_NOSLEEP` and root-X
adjustments are exported offline. For example, high kick starts striking after
six process fields, checks for six fields on a miss, holds twelve fields on
contact and retracts at three fields per picture. Each fighter's actual frame
counts determine the resulting recovery length.

Normal damage and chip come from those same strike records, using MK3's
166-point strength range with fractional conversion to the reused 100-point HUD.
A block fails when its raw chip value reaches the remaining native strength,
before protection reduces damage. Every reduced hit/chip takes at least one
native point, including ice's zero-valued strike record. If raw chip defeats a
guard, the attacker still sees the source's `f_block` result while the victim
takes the hit reaction. Close
elbow/knee substitution uses the inclusive `SCX(0x4a)` = 59 native-pixel
range, including fractional X positions, and rejects airborne victims. Down+B performs
a crouching punch. Grounded B attempts a native throw before Low Punch when
the opponent is close enough and eligible.

The original renderer, contact loop, movement, camera, HUD and SPI loader are
retained. Normal strike geometry and victim reactions now use the native data
described below. Air and special attacks now use native strike shapes, damage
and victim reactions too. Core rush motion/recovery and air-attack animation
steps now use compact source-derived data. Base jumps use the UMK3 trajectory
and landing timing described below. Native normal locks, punch interrupt windows,
landing interrupts and getup special transfers are implemented.
Standing punch interrupts use the native paths below; close elbow/knee dial-a-combos use the
recovered native graphs described below. Uppercut's victim-height
wait includes its mandatory one-field sleep and checks the native launch height
for any extended wait. Crouching low kick uses the source's six-field hold
against a human and ten-field hold against the CPU.
A few sweep retraction pictures extend below
the compositor's last actor row and are clipped there; their source frame IDs
are listed in `psx.json`. These are practical engine adaptations, not a full PS1 simulation.

## Native getup and special transfers

Getup follows `MKREACT.C:gup2`: Down at entry immediately selects the last duck
picture and its live duck vector. Later Down starts the complete duck process;
Up starts the original jump directly, retaining the getup picture just advanced
by `next_anirate`. Sweep getup only tests Down at entry. The final picture sleeps
two fields without direction checks; specials remain legal after
`back_to_normal` clears the reacting flag. Thrown recovery uses the same rules
while preserving the thrower's independent recovery. Direct direction controls
respect the fight-control gate during round results.

Special-command lookup now precedes both fighter process visits, as in the
original MOVES switch handlers. An earlier opponent hit or throw can supersede
the accepted transfer. Selection does not mutate Liu's punch subtype; normal
and low fireball commit it only when the transfer executes. Special lookup uses
native airborne state. Rush and air-attack entries retain the actual previous
object picture. Getup and ordinary return preserve the object's final facing;
stance entry turns immediately when required, including Sub-Zero's thrown
victims that rise facing away.

`--native-only --native-case getup` checks source process and picture boundaries;
`--getup-case reactions/throws/commands` isolates the three groups. Air-attack
rules share their source-verified timing fields and keep four native image
bases. Extended, combo and initial projectile strike records reside in the
embedded SPI bank; their bytes match the previously verified PGM records. They
reuse the normal-rule scratch only when a normal rule is not live. This frees
flash without adding static SRAM or runtime data files.

Walking executes `next_anirate` on its release wake before `stop_me` and the
return to stance, retaining that newly advanced image. Angle jumps entered
from walking or Run preserve the current facing at takeoff. An upright landing
keeps its facing; an angle landing faces the opponent once, using the complete
fractional positions. Crossing during a landing sleep does not reface it.
Direct getup Up follows `JOY_UP`, which faces before selecting a diagonal jump.
`--native-only --native-case motion` checks release pictures, loop boundaries,
fractional landing ties, crossover timing and controlled air-contact returns.

## Presentation work and measured latency

The reused SPI framebuffer compositor compares each actor's native bitmap,
fighter, facing, frozen shading, draw order and clipped rectangle with that
framebuffer's last drawing. It restores and blends only changed areas. Dirty
unions are prepared once in the old bounds storage; presentation then replaces
them with the new unmerged bounds. Overlapping unchanged actors, animated
scenery, projectiles, blood and banners still blend into those changed areas.
Stamina rows redraw only when their visible fill changes.

The display target is **30 new images per second**, with **60 Hz input capture
and gameplay logic**. Native 55 Hz button timestamps remain derived from each
captured 60 Hz field; move, collision, reaction and cancel clocks retain their
original process-field timing. The foreground consumes queued samples between
row jobs and while a completed image waits for its presentation deadline. It
never drops a gameplay sample to satisfy the display rate.

Each render job captures a scene: fighter images, frozen shading and priority,
projectile identity, blood, camera, timer, stamina, health, round wins and banner.
Later logic updates can change live combat state without changing that image
halfway through drawing. Completed images remain available for at least two
raster fields; a second swap cannot replace an image within the same field.
The existing two SPI framebuffers, dirty spans and scanout are retained.

`--native-only --native-case render` compares framebuffer pixels through
freeze/thaw, overlap order, hide/restore, jumps/clipping and blood cleanup. It
measures buffer-ready cadence separately from updates observed at raster entry,
checks one logic update per video field, and follows physical Run input from
capture through actual scanout. The current idle measurements show about
28.4–30.0 displayed updates/s across the four fighters, with one logic step
per video field and 3–5 fields from captured Run input to visible displacement.
This is a 30 Hz target,
not a guarantee that every heavy arena/effect combination meets its deadline.
`--native-only --native-case presentation` specifically injects a physical HP
press during an unfinished full redraw and checks that combat advances while
the captured image remains coherent. The inferred two-field PS1 input/scanout
latency comparison remains diagnostic; original hardware latency has not been
measured.

Projectile screen Y and both framebuffer histories use signed coordinates.
Shots partly above the viewport retain their visible source rows, and shots
fully above/below it cannot wrap back into the arena. The
`--native-case projectile-clipping` suite checks native roots, both facings and
both players against independent packed-pixel projection, then verifies cleanup
in both buffers. This also supports the offscreen entry needed by sky ice.

The renderer and its diagnostic picture IDs now use the native PS1 atlas
throughout; discarded MK1 picture values no longer consume per-field work.
Native action, movement and victory cursor advancement remains in the logic
controller. The build disables the kernel's unused EEPROM auto-formatting;
this port has no EEPROM save-state producer or reader.

Sub-Zero's three sky-ice variants use the shared command VM, caster,
projectile, collision, freeze, sound and signed renderer. The native commands
are Down/Forward+HP (on), Down/Back/Forward+HP (behind), and
Down/Forward/Back+HP (front), with 32/48/48 native55Hz tick windows. They are
grounded transfers and permit only HP among action buttons. The caster releases
at field21 and returns at48; its child waits eight fields, drops at native
`0x95999`, checks the distinct STRKTBL18 box before its floor clamp, and breaks
up for27 fields. Contact changes descent to `0x36666` and uses the original
hit/block sounds and UMK3 freeze timing. The child survives caster interruption.
Release targets the opponent's current integer X and side; its object facing
remains the one inherited at startup. Forward ice also observes the native
opponent hit-count guard: it is accepted below two hits and rejected at two
or more. The command VM stores six 13-byte records per fighter, sharing its existing
window, button-mask and transfer checks. Ground/air variant bytes are exported
with each record and retained at switch dispatch before fighter visits. The
three command-program tests compare every old field byte against the verified
pre-migration bank and check all named variants and record boundaries.

`tools/source_sky_ice.py` and its source tests verify the retail commands,
instructions, animation parts, sound events and arena-dependent paths.
`--native-case sky-ice`, `sky-ice-edges`, `sky-ice-pixels`, and `sky-ice-worlds`
check complete native fields, physical mapped commands, window/mask/airborne
boundaries, collision/freeze, source pixels, real arena loads, crossovers and
caster interruption. `sky-ice.json` records the implemented runtime data.
Growing/forming slave artwork remains part of the shared projectile-artwork
work; this move currently draws its native caster and independent falling and
breaking ice.

Kano's **air slam** uses a fresh **R (Block)** close near an airborne opponent.
`tools/source_air_slam.py` verifies its retail handler, thresholds and call order:
eight fields on the first paired image, two each on the next two, victim release
on field12, then ten more owner fields before falling. Both fighters retain full
native fractional roots. The victim falls, takes16 damage at its first landing,
then bounces with the continuing animation cursor and enters the shared native
back/getup reaction. The existing paired-throw and controlled-flight controllers
run these steps; there is no second scheduler or renderer. Both player visit
orders and all four victims have complete field traces. `--native-case air-slam`
checks those traces; `air-slam-edges` checks exact command boundaries. Victim
group2 speech, screen shake and the shared forced-picture interaction audit are
still outstanding. The supplied MK3 heap uses victim animation53; the UMK3 C
header's corresponding animation61 is a different table layout.

Kano's UMK3 upball remains a separate source-data gap. The supplied MK3 executable
has21 propell entries and lacks UMK3's entry28; the C checkout declares its
SMOVE command tables externally without their definitions. Its C physics is
available, but an unverified controller command is not enabled.
`kano-upball-source-gap.json` records that distinction.

`tools/source_clone.py` recovers the retail Down/Back+LP command and models
Sub-Zero's clone using UMK3 C rules. Its owner backflip, three-field landing,
ten-field clone drift, human/CPU collision lifetimes, shake/check ordering,
three-field deletion hold and two-axis collision shrink have source tests.
The model records differences from the supplied MK3 executable explicitly.
The clone is enabled with **Down, Back + B (LP)**, including airborne entry.
`clone-recovery.json` records its recovered command and owner program. The child
preserves the actual captured image, facing and full fractional roots through
owner interruptions, and coexists with an older free projectile. It shares the
existing freeze reaction without direct damage; holding Block excludes contact.
The command keeps UMK3's hit-count/frozen-victim guard and 256-tick cooldown.
Own clones exclude forward/sky ice until their three-field deletion hold ends.
`--native-case clone` checks every owner/child wake; `clone-edges` isolates
commands, collision and blocking boundaries. Freeze-blast artwork is unfinished.

The reproducible Linux build uses Microchip AVR GCC15.1.0 (package4.0.0.52).
Run `python3 tools/setup_avr_toolchain.py` to install the SHA256-pinned official
archive under `build/toolchains`; the build selects it automatically. `AVR_BIN`
can explicitly select another installation. The toolchain is a build dependency;
the distributed game remains a single UZE. Older system compilers can exceed
the flash budget for this runtime.

The C compiler uses `-fno-move-loop-invariants` and `-finline-limit=10`; body repell and the round clock stay out of the main process
function. Ordinary C calls can now use linker relaxation. `tools/fixed_asm.py`
locks handwritten absolute CALL/JMP instruction widths using `R_AVR_16_PM`
target words. Each build links both versions and checks every retained assembly
text section: lengths, internal branch bytes and every non-relocation bit must
match. Opcode/register bits remain checked for relocatable instructions. The
first protected unrelaxed image also matched its preceding ordinary image byte
for byte. `fixed-asm-checks.json` records the current guard results; mutation
tests require the guard to reject opcode, branch-target and section-size changes.

Actor row bounds store one orientation; flipped rows derive their exact bounds
from the sprite width. Both packed pixel orientations remain resident. This
removes16,402 payload bytes without adding per-pixel mirroring work. The bounds
suite checks all54,181 exported rows against both pixel orientations.

Two independent frozen-copy drawing slots now coexist with both free-projectile
slots. They retain their own native pose, facing and signed world roots, share
the native atlas and frozen blitter, and keep separate history in both buffers.
`--native-case clone-view` injects source-defined object snapshots and checks
109 cases of coexistence, clipping, pose persistence, deletion pixels and a
four-object drawing stress measurement. Clones draw behind fighters and free
projectiles, following source Z0 ordering. Their native Y sorts the two copies,
with older equal-Y copies in front. The order is captured with the scene.
Drawing preparation uses the public
`mk_shot_draw` snapshot array, rather than the old `walk_cache+128` location;
the first two records remain ordinary free projectiles. The final two are frozen
copies. Exact pose/X/Y identities retain unchanged copies independently in both
framebuffers; changed scene spans still composite every overlapping object.
The build uses 61,350 flash bytes and 3,802 static SRAM bytes, leaving 90
flash bytes and 294 bytes for stack. `build.json` records the compiler options.
The largest synthetic four-object stress case draws at about 14 FPS while
retaining every 60 Hz logic field; ordinary measured scenes remain near 30 FPS.
The separate clone suite checks gameplay; this suite isolates drawing snapshots.

Preparation now lets scanout run between individually guarded SPI reads.
Its CPU work and back-buffer bounds no longer hold the bus busy across a raster
boundary. The inherited row compositor and cycle-sensitive scanout are retained;
corner and high-airborne predicate stress checks enforce zero missed scanouts.
The pause bitmap is expanded offline from its24 unique source rows to64 stored
rows, removing the flash row-index map without changing its pixels. Contiguous
banner addresses derive from their verified1536-byte stride.

Sound-effect address/length metadata resides in the resident embedded audio
bank. Its original270 retained bytes match the previously verified PGM records; the two
unused seed bytes per record were removed. Sky ice and clone sounds append their
own address/length records in the same bank. The loader keeps only the three
fight-theme disk descriptors it actually indexes. Sound streams and the mixer
remain unchanged. `tools/build.py --reuse-assets` recompiles runtime changes
against existing exports; the default build regenerates and packages all assets.

## Native block and throw protections

Human blocking follows `MKUTIL.C:is_he_blocking`: raw R and Down, native
vertical velocity/integer Y, and `M_NOBLOCK`. Ordinary standing HP/LP can block;
kicks, close elbow/knee and specials set the no-block flag. Ordinary air
attacks retain their original flags and use the airborne check. Hit and block
reaction chores clear no-block and set `M_NOFLIP`; freeze clears throw
protection and sets no-block. Getup entry and normal return clear both flags.
Corner Ken transfers retain the original attacker flags and reaction counters.
CPU blocking follows its actual high/low block action.

Ken special eligibility distinguishes the original transfer routines.
`avoid_corner_trap` uses bare `fastxfer`, retaining the attacker's special gate;
an ordinary grounded punch juggling an airborne corner victim can still start
a special during pending entry, pushback, damping or the opponent-height wait.
`ccp3` repeated grounded punches use `takeover_him`, which adds `PM_REACTING`
and keeps specials locked. Kicks and other `init_special` actions retain their
own lock. Ordinary buttons remain disabled through Ken recovery.
Ordinary `air_strike` also retains its original special eligibility; restricted
ground commands still reject it while airborne, then can open after landing.
New hits/freezes override a retained gate, and recovery/getup/reset clear it.
The `--native-only --native-case ken` suite checks real corner juggle contacts
and both transfer types, alongside air-flight/landing and interruption cases.
The `build/after-native-ken-gates` checkpoint passes 824 AVR cases and 145
source/asset tests, including 240 focused Ken cases. It also checks that a
later corner `fastxfer` supersedes an earlier switch-selected special, while
an already started special passes its lock into next-field Ken. The default
full build regenerates identical asset bytes and packages a single padded UZE.

Block recovery now returns directly to the original standing/duck block loop.
`block_shake` performs its terminal `stop_me`; `block_exit` clears counters and
protections, retains the displayed picture/facing, and sleeps once before the
loop scans input. Ordinary buttons stay disabled while the special gate opens.
Released standing block starts the native eight-field unblock; duck-unblock
returns directly to the duck loop. A later movement setter persists through
those loops until a source stop.

The terminal `ccp3` corner callback immediately returns its victim to that block
loop, without an extra hit/block shake. Its takeover stops the attacker's
requested/actual X and queued special gravity on the current field, before Ken
classifies the stopped object. A fresh incoming reaction also cancels ordinary
closes selected earlier that field, even when the callback returns immediately.
`--native-only --native-case block-exit` isolates these return/priority checks.
The `build/after-native-block-return` checkpoint passes 1,241 AVR cases and
145 source/asset tests, including 248 block/terminal-callback cases. The full
build keeps the embedded asset payload byte-identical. Removing already-disabled
MK1 endurance machinery reclaimed space; the final ROM uses 61,096 flash bytes
and 3,641 static SRAM bytes. The normal CPU ladder remains available.

Normal attacks now keep their action, no-block flag and requested velocity
through the last drawable sleep. Retraction cleanup runs on the following
owner wake. Standing returns stop through `reaction_exit`; crouching HK/LK/LP
return directly to the duck loop or begin the native rise when Down has opened.
The duck loop retains the actual last retraction image, including Sub-Zero's
separate crouching-HK picture. `back_to_normal` clears the source counters,
protection and power flags. A queued `fastxfer` supersedes terminal normal,
punch, caster and combo returns before cleanup can change inherited state.
The obsolete MK1 hit-rendering branch and the old recovery-compensation/contact
bytes were removed; all supported action3 assignments install native reactions.

Uppercuts perform the mandatory wait sleep before checking native opponent
height for all three outcomes. Distance 69 still waits; 68 retracts on that
same wake. Frozen opponents escape the wait. A winner present before wait entry
skips it, while winner status changing inside an existing loop does not.
The supplied executable pins the sleep and comparisons at 0x800771bc–0x80077228.
These rules use the ordinary recovery setting; optional Kombat Kodes are omitted.
`--native-case normal-return`, `terminal-dispatch`, `return-guard`, and
`uppercut-wait` isolate the final-sleep, transfer, raw-guard and uppercut checks.

The `build/after-native-normal-returns` checkpoint passes 1,100 final-ROM
AVR cases and 150 source/asset tests. A full asset rebuild reproduces its ROM
and keeps the embedded payload byte-identical. It uses 61,352 flash bytes and
3,637 static SRAM bytes. Intermediate normal-return/transfer checks before
the uppercut correction are recorded separately and excluded from that total.
The next confirmed gap is integer grounding in air-hit elbow/knee followups;
`next-air-cap-grounding-audit.json` records the source call order and shared
MIPS grounding instructions. Overall gameplay parity remains in progress.

Throw eligibility now checks `M_NOFLIP`, native airborne state, actual object
facing, distance, the native landing action, wall clearance and held away.
A grounded attack startup can be thrown. A human landing becomes throwable
after its own process stops vertical velocity and `allow_moves` clears the
landing action. Close elbow/knee selection uses the same airborne predicate.
Standing punches preserve the current object facing; special initialization
and ground facing use full fractional opponent positions.

Controlled action records retain nonzero vertical-velocity state in an unused
collision-picture bit, masked before bitmap lookup. This distinguishes stopped
contact pauses from flight without adding SRAM or expanding records. The
`--native-only --native-case protection` suite exercises these rules with real
AVR inputs, projectile contacts, getup and both fighter visit orders. Direct
getup direction and command-transfer ordering follow the rules above.
Requested and actual horizontal velocities are now distinct, including direct
getup transfers. Other action-specific setters and special-cancel flags still
need source-parity work.

## Native standing punch repeats

High and Low Punch now follow `MKJOY.C:JOY_HI_PUNCH/JOY_LO_PUNCH/punch_sleep`
instead of the inherited eight-frame repeat buffer. Startup takes nine fields;
collision checks run on fields 9 through 14. The repeat/switch scan follows
each of five one-field sleeps, on fields 10 through 14. Startup button presses
remain available to the first scan. A fresh button during retraction does not
queue a new idle attack, and a held punch does not autofire.

Repeated punches alternate hands. Switching HP/LP follows the animation's
`ANI_JUMP` into the other punch's script; it does not restart the initial
animation. First-hand retraction takes four fields and second-hand retraction
takes two. The last picture retains its full duration. The second Low Punch
uses native strike #2 (the High Punch record), as verified in the executable.
Repeats skip the initial elbow/throw eligibility checks. This field's strike
resolves before a repeat, so a simultaneous incoming hit still interrupts it.

The latest button close wins, including non-punch buttons, which trigger
retraction. Simultaneous closes follow the PS1 switch-stack/process order.
Directional changes alone do not enter that queue. Repeats require the
attacker to face the opponent, comparing fractional positions as well as X.
`tools/source_punches.py` verifies the executable call arguments and exports
all ten cursor paths per fighter to `build/actors/punches.json`. Frame programs
stay in the existing SPI asset bank; the inherited contact loop and compositor
remain in use. World separation, full process dispatch and sprite priority
outside throws still need comparison work.

## Native collision and victim reactions

`tools/source_geometry.py` exports every pose's full multipart image rectangles
from the disc, following `MKANI.C`'s `highest_mpart`, `lowest_mpart`,
`leftmost_mpart` and `rightmost_mpart`. Transparent margins and pixels clipped
by the compositor remain part of the collision geometry. Normal attack boxes
come from each character's actual `STRKTBL` records. Native integer PS1 pixels
are retained through mirroring, source 80%/85% strike scaling and the attack's
three-eighths horizontal hurt-box squeeze. Edge contact is inclusive. This
replaces the inherited fixed reach and height/crouch gates for normal attacks.
Air punches/kicks, the four rushes and the four projectiles use their actual
PS1 strike records too. Upright and directional air attacks select separate
records. Projectile frame origins are retained alongside their cropped flight
pixels so native strike boxes follow the original object root. Strike offsets
use signed 16-bit fields: Liu Kang's mirrored fireball offset is -166 native
pixels and cannot fit in the normal attacks' former signed-byte field.

`tools/source_reactions.py` follows `MKREACT.C` and verifies the corresponding
MK3 executable routines and reaction tables at `0x80096b88`/`0x80096d20`.
Grounded normal hits select native high, low or duck reactions according to the
source height tests. It supplies animation rates, control lock, block-shake
cycles, pushback and high-kick damping. Uppercuts, roundhouses, sweeps and normal
hits against airborne opponents use native flight/landing/getup paths, including
the source's gravity-before-movement order. The existing fractional movement,
guard lock, launch-height variable, rounds and compositor execute these offline
streams. The compositor clips actors above the screen so high launches do not
pin a complete sprite below the HUD. Human getup supports the source's Down/Up
branches; defeated fighters stay down for the inherited round flow.

Uncropped pose bounds, native callback addresses and reaction streams are retained
in `build/actors/reactions.json`. Native stage extents and camera limits now use the signed disc modules. KO
round presentation and defensive AI remain adapted. Native corner callbacks, body repell, reaction block gates
and damage protection are implemented. `tools/source_actions.py` supplies the core move animation
and movement steps in `build/actors/actions.json`: cannonball lowering/recoil,
slide hit/block recovery, square-wave rise and flying-kick distance behavior.
Sonya's square wave now rises into an anti-air attack instead of dashing at
waist height. Air attacks extend before checking contact, briefly pause on
contact, then fall and land. These data run through the reused movement,
contact, camera and compositor rather than a PS1 scheduler. Air-hit followups
now enter the shared close attacks and combo graphs described below.

`tools/source_extended.py` recovers 24 additional strike records: upright and
directional air punch/kick, rush and projectile for all four fighters. Native
damage and chip share the same 166-point conversion and lethal-chip block rule
as normals. Slide now accepts standing block, matching the supplied strike flags.
Victim streams cover cannonball, slide, square wave, flying kick, directional air
kick knockdown and projectile stumble, plus each move's block callback. Source
callback IDs and checked executable instructions are retained in
`build/actors/extended.json`. The supplied MK3 executable sleeps 128 fields after
60 freeze-shake fields (188 total); the GitHub UMK3 source instead sleeps 96.
This build uses UMK3's 156-field total hold. Freeze adds three native integer X
pixels, sleeps three fields, subtracts three, and sleeps three, for ten cycles;
it then holds for 96 fields. The shift is independent of facing and retains
the X fraction, including the original bounds behavior at walls. Frozen poses
keep their object facing when an opponent crosses. Ground thaw clears damage
protection and hit/block counters; airborne thaw retains its no-block flag and
combo count until getup. Ice's one-point minimum never creates blood.
`--native-case damage` checks 53 damage/guard/freeze cases on the AVR, including
all freeze fields, both player slots, wall limits and native subpixels.
The four-fighter roster,
controller mapping and single-UZE deployment remain unchanged.

Collision immunity now persists on the fighter object across native takeovers.
Kano can grab Sonya during the immune bicycle ascent; `TH_SR` and both air-slam
falls retain `M_NOCOL` until `gup2` calls `back_to_normal`. Ordinary body throws
clear it during their victim initialization. The existing `native_power` bytes
store immunity in bit0 and Kano swipe power4 in bit2, so this adds no SRAM.
`source_object_flags.py` checks the retail bit writes and original C lifecycle;
`--native-case object-flags` checks all player/facing/visit-order combinations,
including actual projectile immunity and the first eligible getup contact.
The saved air-slam build fails the same takeover case. Forced-picture persistence
under interrupted paired actions remains a separate audit.

Independent free projectiles now install their victim reaction even while the
firing fighter runs a paired capture. Previously, the shot could deal damage
without starting any hit reaction. `projectile-transfer.json` verifies the retail
strike-to-fastxfer chain. `--native-case paired-projectile` checks48 combinations
of player, fighter facing, independent projectile facing and contact on fields1,
12 or22, including exact damage and victim process entry age. The separate
`paired-pictures` regression still fails: externally forced victim pictures and
subsequent holds must survive the independent reaction process. Its32 mismatched
fields are recorded in `paired-picture-observations.json`; full gameplay parity
remains incomplete.

## Native stance pictures and ground scripts

Standing animation uses each fighter's own process clock: six fields per
picture for Kano, Sub-Zero and Sonya; four for Liu Kang. Each full native
script loops, with 54/60/48/64-field periods. Entering stance retains the prior
picture until the first animation wake. Punch, combo, cast, controlled-flight,
reaction, throw, landing and run/ground-posture recovery preserve that picture.
`--native-case idle` checks complete cycles, renderer-selected images and entry
from punches, walking, crouching and running on the AVR.

`ground.json` also retains the original duck, block, reverse and turn scripts,
including turn-flip commands and their source sleep rates. Ordinary buttons use
the native standing or crouching vector that was live when the close arrived.
Duck startup, rise, block and unblock keep their original disabled intervals;
ignored closes require a fresh press after buttons reopen. Standing turns flip
on field four. Crouch turns preserve their caller's vector, including disabled
buttons when entered from duck block. Specials can transfer during ordinary
ground animations according to their separate native eligibility rules.
Normal recovery and repeated held-Up jumps retain the original entry wake.
`--native-case ground` checks 108 picture fields; `--native-case controls` checks
78 vector, turn, recovery, priority and special-transfer cases on the AVR.
Normal rules now live in the resident embedded asset bank; their 20-byte SRAM
view reuses compositor row bytes 60..79. This frees flash without persistent RAM.
`--native-case rules` checks all 48 records through the actual SPI rule loader.

## Native jumping and walking

`tools/source_movement.py` derives the gravity-before-position jump path from
`MOVES.H`, `MKJOY.C`, `MKSTAT.C` and `MKOBJ.C`. It also verifies the four
walking speeds against the supplied executable's `MKGUYS.C` table. The source
16.16 trajectory initially takes 40 physics fields, including the final
below-ground overshoot before landing. Landing preserves the source Y
fraction, so repeated jumps can land after 39 fields. Native Y is retained
for collision and scaled only for drawing. Upright landing lasts six fields; directional landing lasts three.
Fresh attacks and Block can interrupt landing; held Up repeats after its recovery.
Directional jumps cannot steer and lose attack eligibility near the ground
on descent, following `angle_jump_call`. Upright and forward/backward flips
use their native animation phases and loop entry points. Air attacks share the
jump trajectory until contact transfers them to their pause/fall program.

Walking uses each fighter's forward velocity, the shared backward velocity,
and a local five-field animation clock. Walking, running and directional jumps
retain the low position bits when converting native movement to the existing
viewport. World-edge/separation rules and reaction-height rounding still need
comparison work; this does not establish complete frame accuracy.

Air-hit recovery, Kano's ball hit/block recoil and Sonya's square-wave
hit/miss now enter that same landing controller when their source routines call
`jump_up_land_jsrp` or `angle_jump_land_jsrp`. Their `landing_control` entries
in `actions.json` record the handoff. The six/three-field landing pictures keep
their full duration, while fresh face-button or Block presses can take control.
Block held before touchdown does not interrupt the animation without a new
close. Direction and Run wait until landing recovery ends; Run does not drain
stamina during that wait. Slide and flying-kick recovery retain their source
animation locks. Launched/frozen airborne opponents are excluded from ground
separation when the attacker lands.

`allow_moves()` calls `back_to_normal()`, which clears the human landing action.
The grounded fighter is therefore throwable during this enabled landing sleep.
Airborne and busy states
still prevent throws. These rules follow UMK3 source; the supplied MK3 disc is
used for artwork and the shared move data.

## Native air-hit followups

Upright jump punches/kicks and directional jump punches use UMK3's
`combo_air_pause`. The eight-field contact pause samples the victim's airborne
state on field four. If grounded then, a fresh High Punch or High Kick selects
an elbow or knee on fields five through eight. Earlier presses after contact
are buffered; HP wins if both are queued. The original held attack and presses
before contact do not carry through. LP, LK, Block and Run do not select these
followups. Directional jump kicks retain their plain contact pause.

The conversion follows `air_combo_setup`: match the victim's animation root
and facing, flip, and offset by `SCX(0x40)` = 51 native pixels. It preserves the
fractional X position and the different fighters' native ground-root heights.
Normal animation root adjustments still apply, including Liu Kang's forward
elbow steps. The existing normal/graph engine supplies the elbow, knee,
continuations, strike geometry and damage. The shared compositor draws the
matched root. Incoming hits interrupt both the pause and the close startup.

An unblocked air hit sets the victim's native no-block flag for the conversion;
an originally blocked air attack permits another block. The unblocked close
elbow/knee reaction sets no-block again; block reactions and normal recovery
clear it. CPU attackers automatically choose elbow on field four. Ground combo
choices also wait four fields, return on easy/medium, and select the first
graph option on hard, following `MKCOMBO.C`.
`actions.json:air_combo` records this UMK3-source behavior. The supplied MK3
disc supplies shared artwork and ground combo tables, not this UMK3 branch.
Corner placement uses the actual stage walls and native camera limits. Native
corner callbacks and 16.16 reaction/throw/controlled-flight motion are implemented;
full process dispatch remains outside the verified scope.

The four-fighter CPU keeps its inherited combat policy. Unused boss AI and
MK1 finisher command sequences were removed to fit the native mechanics in
flash. During the finish window it now uses regular available combat after its
initial pause; paired fatalities remain omitted.

## Native dial-a-combos and input capture

Close High Punch (elbow) and close kicks (knee) enter the native combo graphs.
Close selection uses the inclusive 59-native-pixel range, including fractional
positions, and requires the opponent to be grounded.
Elbows enter on contact, including Block; knees enter even on a miss. The
engine waits three fields before its first scan on field four, then uses each
branch's recovered six-, nine- or twelve-field window. A timeout adds five
fields before retraction. Continuation misses hold 16+5 fields. Terminal hits
continue the native attack cursor after their hold, rather than always using
the miss retraction. The final picture keeps its complete duration.

Examples from the supplied disc, in PS1 action names:

| Fighter | Close combo |
| --- | --- |
| Kano | HP, HP, HK, LK, Back+HK |
| Sub-Zero | HP, HP, LP, LK, HK, Back+HK |
| Sonya | HP, HP, LP, Back+HP |
| Liu Kang | HP, HP, Block, LK, LK, HK, LK |

HP=Y, LP=B, HK=X, LK=A, Block=R on the SNES pad. Followups need fresh button
presses. Button edges during a continuation startup remain buffered for the
next window. The source's previous-button exception, unrelated-button
rejection, direction requirements, stamina reset on contact, native damage
protection, airborne hit branches and combo block reactions are implemented.

`tools/source_combos.py` recovers 26 graph nodes and seven distinct strike
records from the supplied MK3 executable and checks the corresponding MIPS
instructions against `MKCOMBO.C`. The published UMK3 checkout lacks the assembly
table definitions: **UMK3-only graph edits remain unverified**. Runtime graph
headers occupy program memory; picture/movement programs stay in reclaimed
SPI asset space. `build/actors/combos.json` records the exact recovered graph,
addresses, source parts, field counts and provenance. Combo screen shake,
combo HUD feedback and full process dispatch parity remain unfinished.
Ground attacks and punch re-entry claim foreground priority; directional air
kicks claim it on contact. Ordinary jump/block entry preserves it. Sub-Zero
moves behind his victim during his slam, and victory claims the foreground.
These depth-only changes invalidate both framebuffer copies. CPU choices and
native corner callbacks are implemented.

The eight-sample, two-player input queue is copied unchanged from
`../SFA2/fifo_display/input_queue.h`. A post-vsync callback captures both physical
pads. Catch-up simulation consumes those recorded samples in order instead of
applying the latest pad state repeatedly to older gameplay fields. The queue
uses 36 bytes of unused loader scratch at offset 192, guarded against loader
and frozen-sprite scratch overlap at build time. Capture is suspended during
selection/loading/pause and restarted at match entry or resume. No SPI access or
combat runs inside the callback. Test reports include dropped-sample counters.
Accepted closes require the preceding two samples to be released, following
`MKSONY`; held buttons do not repeat. `MKINIT:queue_and_jump` retains direction
closes during reactions. Simultaneous closes enter the direction history in
Up/Right/Down/Left order from `stack_switch_bits`, stack popping and `MKOS`
process insertion. A newly pressed direction is recorded even while another
direction remains held. History stores absolute switches. At the attack close,
`MOVES:stick_look_lr` selects the command table using the opponent's current
full native position; equal roots select the left table. Crossovers therefore
reinterpret the entire command, independently of sprite facing.
Attacks retain that history until it ages out. Standing High/Low Punch can
transfer directly into a legal special: unlike kicks, crouching attacks and
elbow/combo moves, their native routines do not set `PM_SPECIAL`.
`--input-timing-only` checks these rules and pause on the AVR, including queued
sample phases, 72-field/66-tick intervals, crossings, fractional root ties and
commands entered before or during standing punches.

## Native ground throws

Grounded B (Low Punch) attempts a throw within `SCX(0x40)` = 51 native
pixels. Holding away prevents the throw; Block by itself does not. Airborne
and busy victims cannot be thrown, and the thrower needs the source's
91-native-pixel clearance from the wall behind them. Frozen grounded victims
remain throwable. Failed attempts continue as Low Punch.

`tools/source_throws.py` follows `MKJOY.C:toss_check`, `MKSLAM.C`, `MKANI.C` and
`MKREACT.C`. All 16 attacker/victim pairings use native thrower and victim
images, including the victim's signed `ANI_OFFSET_XY` adjustments and facing
changes. The same reused combat loop and compositor run the paired data.
Sub-Zero moves behind the victim after his eight-field hold. Victim flight,
landing damage, back shake, getup and independent thrower recovery follow the
source paths; Sub-Zero applies 25 source strength points, the other three 24.
The 166-point conversion and existing health/round flow remain shared.

New images occupy reclaimed MK1 actor space. Build assertions preserve the
live banner/blood regions, and the combat-bank size remains unchanged. Throws
need no victim caches, SD seeks or additional runtime files. Pair programs and
source boundaries are in `build/actors/throws.json`.

Owner and victim now run on separate process visits. Release queues the victim's
flight, so a victim that already ran starts on the next field. Paired
`ANI_OFFSET_XY` commands replace integer coordinates only, preserving the
victim's own fractions; held sleeps do not keep snapping it to the owner.
Flight keeps its collision position until global physics, then applies native
gravity for drawing. Bounds and separation change the actual object velocity,
while the flight's requested velocity survives until a source setter or stop.
`--throws-only --throw-case phases` checks every pairing in both process orders
and facings, plus release interruptions, fractional direction ties and wall
stops. `--throw-case release` isolates those interaction cases. Getup control
gates and held-victim hit interactions still need a separate source audit.

Released throw flight survives an interruption of the owner. A juggle hit
detaches the victim from the paired script, retains native X/Y fractions, and
cancels its pending landing damage. Held victims are released if their owner
is interrupted before release. CPU counter-throws, native throw grunts and
screen shake remain adapted or unfinished.

## Native world space and camera

All eleven stage modules supply their signed initial/left/right camera positions;
Bell Tower therefore retains its negative left boundary. Fighter roots use native
16.16 world coordinates. Only the compositor, blood and projectile drawing
convert them to the scaled viewport. Camera movement never changes a fighter's
world position. Round starts follow `set_x_woff`: world + 76 and world + 243.

The camera follows `MKBKGD.C`'s close-pair 75-pixel dead zone, separated-pair
32-pixel grace, fastest-velocity ceiling table and fractional scrolling. Its
integer edge check permits the source's single-step overshoot. `MKOS` inserts
new processes after the current process: setup creates repell before scroller,
so scroller runs before repell. Movement now sets velocity during gameplay,
then camera, repell, `gravity_n_bounds` and object X integration run in that
order. Bounds replace only the integer coordinate and stop outward object
velocity; the requested velocity survives. A field crossing the wall is
corrected on the following field.

`MKGAME.H`'s `p1_xvel/p2_xvel` requests are separate from `obj->oxvel`.
`set_x_vel` changes only the request; `stop_me` immediately clears both.
`--native-only --native-case velocity` exercises that distinction before repell,
repeated body pushes, wall relocation, flight, high-kick damping, grounded Ken
recovery and direct getup entries in both player slots and facings. Requested
velocities survive arena/music loading despite the reused FATFS scratch space.
This supersedes the earlier Run/throw test assumptions that collision-adjusted
velocities should persist as requests; those expectations were incorrect.

The `build/after-native-velocity` checkpoint passes 1,694 AVR cases and 145
source/asset tests, including 356 focused velocity cases, all getup directions
and command gates, Run, punches, combo graphs, protections and rendering.
The linked three-lane audio decoder and single-UZE padding/payload checks pass.
This establishes the listed behaviors, not complete gameplay parity: block-loop
recovery, additional specials and display latency remain open.

`--native-world-only` checks all signed modules, round starts, fractional clamps,
every camera speed, separation with and without repell, wall crossings, and
travel beyond the old viewport wall directly in AVR SRAM. The existing visual
planes still have a central 512-native-pixel crop; complete artwork coverage
through the wider native camera range remains unfinished. Other process order
and timestamp-phase details are still being audited.

## Corner reactions, juggles and cancel gates

`MKREPELL.C` supplies the 48/51-native-pixel body thresholds, raw three-pixel
repel, half-speed pushing, P1 priority and 38-pixel vertical grace. Animation
root adjustments remain instantaneous. Throw setup disables repell for its
native `0x40` request (`TH_SR` overrides the earlier `0x30`). The repell
process decrements it after fighter visits. The native 243-pixel maximum separation applies during
no-repell intervals and vertical crossover too; it stops outward movement and
splits integer position corrections while preserving both fractions.

`MKREACT.C` supplies consecutive hit/block counters, HP/LP hold-versus-away
escape thresholds, the 83-pixel corner test, sweep block drift, and grounded or
airborne `ken_masters_xfer`. Grounded transfer preserves the pose and facing,
sleeps ten fields, then sleeps before each half-speed setter. Each setter reads
the live signed actual object velocity, shifts before taking its absolute value,
and chooses away using current full positions. It then sleeps at least once
while waiting for the opponent to fall below 68 native pixels before recovery.
High-kick recovery likewise damps the live object velocity. Airborne Ken uses
the native knockdown/getup path; its `land_on_my_back` never returns to grounded
damping. Repeated
punches away from the corner use native stumble instead. Counters, no-block
and damage protection reset on normal recovery/getup entry and terminal block
returns. CPU post-block decision policy remains adapted.

Controlled action records keep separate collision pictures/roots and drawn
pictures/roots. `MKINIT` dispatches processes before gravity and object movement:
ball, slide and flying kick move on their entry field; successful contact stops
or replaces the queued rush velocity on that same field. Gravity affects the
drawn position after collision. On a miss, the last ball/slide scan stops horizontal motion
before physics. Sonya switches to falling after her final square-wave scan.
Kano's recoil continues the existing seven-picture roll cursor, with its new
two-field rate. Its direction uses the opponent's full current position,
independently of sprite facing. Liu's distance programs cover the native 243-pixel
separation limit and the physical overshoot before the next command dispatch.
Grounding retains the actual final Y fraction. These paths use 16-byte SPI
records through the same reader and compositor as the other combat data.

Victim flight reactions also retain the preceding physics position during
contact checks, then apply gravity and movement for drawing. Landing explicitly
sets the integer Y position to ground while retaining its fractional part.
The normal strike records now share the existing SPI combat bank, freeing
program space without adding runtime files. `MKOS` visits each process in list order, and
`fastxfer` schedules a victim reaction for its next visit. The port now visits
each fighter and then its projectile, retaining the round's selected order.
Reactions, blocked transfers, reflected ice and corner escapes wait for their
process visit. If a victim already ran, its movement and picture survive the
hit field. Hurt boxes use the actual picture reached at each visit, including
the prior field's picture for an opponent that has not run yet. Animation work
precedes global physics; controlled landing state is latched separately from
the next animation tick. This uses spare shared cache bytes and no additional
static SRAM. The source chooses process order randomly; the port seeds its
order from the video counter when a round is initialized.
Audio service runs between fighter visits so catch-up simulation cannot starve
the existing 25 ms music/SFX decoder rings.
`--native-only --native-case reaction` checks the separated reaction positions
on the AVR: 64 cases span all four fighters, both victim player slots and
facings, uppercuts, roundhouses, airborne hits and thawing, including fractions
and rendered elevation. `--native-only --native-case dispatch` checks ordered
interrupts, reaction/blocked wakeups, retained velocity and pictures, projectile
insertion and reflected freeze. Full button-switch scheduling, action-specific
facing and round/master process ordering still need audit.

Reactions, controlled flights and released throws retain signed native 16.16
motion through interruptions. Collision uses native Y even when a one-pixel
lift scales to zero displayed elevation. Thrown and knocked-down opponents
use their actual multipart hurt boxes for follow-up contact. Ordinary grounded
reactions can block; elbow/flip-punch and the corresponding combo reactions
set the source no-block flag. Kick/crouch/elbow recovery remains locked against specials;
ordinary standing punches permit the native special transfer.
Landing uses `allow_moves`, and getup allows a fresh special after `gup2` calls
`back_to_normal`.

Native gameplay-table reads use the existing SFA2 audio SPI bus guard when
simulation crosses a video boundary. Renderer reads keep their existing bus
ownership. Zero-length reads are no-ops, avoiding the inherited assembly
primitive's 65536-byte wraparound. Legacy idle/walk/hit programs remain byte-for-byte
copies in SPI storage, including C's implicit zero padding between characters.

`--corner-juggle-only` checks body push, repeated-punch corner/stumble branches,
Ken recovery, fractional thrown-victim hits, released-throw interruption,
reaction block gates, all four fighters' CPU decisions, crouching low-kick
recovery and getup/normal special-cancel boundaries on the AVR ROM.

## Running and stamina

Hold Forward and press L to start running. Source `MKJOY.C:JOY_RUN` keeps a run
going if L is released while Forward stays held. Releasing Forward, moving back,
blocking, jumping or attacking cancels the run. R takes priority if both
shoulders are pressed. An empty bar falls back to walking rather than blocking.

The run reuses the existing fractional movement, facing, separation, camera and
SPI compositor. The four native PS1 run cycles are exported from animation 62
(the MK3 equivalent of UMK3's `ANIM_RUN`). The source `SCX(0x80000)` velocity,
is retained in native 16.16 precision. The shared Q4 position receives each
field’s integer movement while a 13-bit remainder preserves the fractional
part, avoiding the drift of the previous 51/16 approximation. Run animation rates are three fields per picture, or four for Liu Kang.

Stamina follows the source's 48-point maximum, one-point drain while running,
40-field recovery delay and one-point refill per eligible field. Holding
Forward+L on an empty bar postpones refill, matching `is_run_pressed`; release
Forward or L to recover. Every round resets both bars. The HUD uses smaller,
mirrored yellow bars under health. These use the source constants on the port's
simulation clock; full PS1 scheduling, movement and collision parity remains open.

## Native PS1 arenas

All eleven arena layouts on the supplied MK3 disc replace the MK1 backgrounds:
Subway, Street, Bank, Rooftop, Balcony, Bridge, Soul Chamber, Bell Tower,
Temple, Graveyard and Pit III. Select cycles through the full set and wraps
back to the first arena. The stage loader reads each arena from the embedded
UZE payload into the same reusable SPI slot; fighters and sound remain resident.

`tools/psx_backgrounds.py` reads the executable's background module table,
overlay layouts, texture pages, block palettes, flips, display-list order and
floor pixels using `MKBKGD.H/C`, `MKINIT.C` and `MKOBJ.C`. Every used tile must
fit its decoded texture page prefix. Some retail pages leave unused trailing
texels incomplete; those texels are excluded from all exported tiles. Floor
scratch pixels beyond the native 240-line display are also excluded.

`tools/export_psx_world.py` converts those compositions to the inherited
256-by-128 two-plane format and shared fighter palette. Native ground aligns
with the existing fighter baseline. Native layers collapse into two planes;
overlapping row speeds use the dominant visible plane, capped at floor speed.
Camera movement, transparent blitting, row runs, dirty-span restoration, SPI
scanout and SD loading continue to use the MortalKombat engine. The old MK1
cloud animation is removed. `build/actors/world.json` records source hashes,
module addresses, scroll rates and these adaptations.

Rooftop fire now uses its eight native pictures at five simulation fields per
picture. Temple wall torches use six pictures at four fields, with the native
mirroring and animation anchors. `tools/source_arena_effects.py` reads the
original animator tables, verifies their overlay call sites and follows
`MKANI.C:framew/ganiof` and `MKBKGD.C:create_dumb_animators`. The creator consumes
the first picture before starting its animator, so the loop enters on picture
one. Source sprite textures and palettes come from the same disc arena banks.

These animations reuse MortalKombat's SPI strips and dirty-row restoration.
A stage-local 120-field simulation clock preserves both complete cycles when
it wraps. Rendering catch-up consumes that clock; pause stops it. Animated
pixels stay behind fighters and outside the protected HUD/border rows. Other
effects, including trains, small candles, storms and the soul tornado, still
need animation work; foreground scenery currently shares the background pass.
UMK3-exclusive stages cannot be extracted from the supplied MK3 disc.
All arena graphics are bundled in the single padded `UMK3.UZE`.

## Loading and palette

The loader reuses SFA2's sector-aligned `CopyDiskBank` approach: read each SD
sector once, then write it to SPI RAM in raster-safe 128-byte chunks. The
512-byte sector uses inactive compositor bounds, adding no SRAM buffer. The
SPI guard follows the actual display window, including the one-line loading
bar. Progress thresholds are calculated once per load.

All four fighter banks remain resident between matches. Returning to selection
overwrites only the 30,832-byte frontend prefix; starting another match restores
that prefix instead of reloading the full 2.45 MB graphics bank. The current
fight theme and arena are also retained until they change. The original FAT
cluster traversal remains in use, including support for fragmented files.

Palette training now balances fighter and arena pixels and reserves neutral gray
steps as well as costume colors. This reduces the former olive/yellow cast in
arena masonry and shadows. Health bars retain pale-gold health, white borders
and mirrored depletion; lost health now shows bright red.

## What is native, reused, and unfinished

The exporter decodes **821 PS1 fighter frames and 20 projectile frames**, including idle, walking, running, crouching,
guarding, normals, air attacks, reactions, knockdowns, victory, dizzy, casts and rush attacks.
It preserves the source image origins, generates mirrored packed pixels and
per-row bounds, and stores animation descriptors in SPI memory. A shared
16-color Uzebox palette is derived from the PS1 fighters. The PS1 image data
fits in reclaimed MK1 graphics space; the combat bank size stays unchanged.
The 800 bytes of animation sequence headers also live in that SPI bank; flash
holds four directory pointers. Reads use the existing descriptor scratch, with
no extra SRAM cache.

The SPI scanout, compositor, raster-safe SD loader, three-lane ADPCM mixer,
physical control mapping, CPU policy, movement, contact processing, timer, rounds,
HUD, blood and pause code come from `../MortalKombat`. The build also reuses its
exported gameplay tables. Arena layouts and reachable roster/menu sounds and
music now use the supplied PS1 MK3 data. The sibling project is
read-only throughout this port.

**This is not a completed UMK3 port.** Ground normal timing and damage now follow
recovered MK3 data, with native normal collision and victim reactions. Core
air/rush moves use source-derived animation/movement steps. The existing AI
remains adapted; native stage bounds/camera, body repell, corner reactions,
base jumps and walking/run velocities use UMK3 data.
Fourteen specials are playable using recovered commands and native PS1 artwork,
including both bicycle kicks, Sonya's leg grab and Liu Kang's low fireball. Strike
geometry, damage, chip, paired pictures, release, launch and getup paths use
source records through the shared controllers. Remaining character moves,
defensive AI, process ordering and display latency still need work for the
frame-accurate target. UMK3-only combo graph definitions are absent from the
reference checkout. Fatalities, campaign, bosses and morphs are
optional omissions; their inherited MK1 entry paths are disabled. Network play
is a separate ROM (see Uzenet below).

## Uzenet

`make network` (`tools/build.py --network`) builds a second ROM,
**`default/UMK3NET.UZE`**, for two consoles over Uzenet. `UMK3.UZE` is built
from the same sources unchanged. The network ROM has no CPU opponent and no
pause menu. It uses the space they free for the UART v4 client and its
scanout and blanking UART service, ported from MortalKombat's Uzenet port.
The 98-byte UART state sits in alignment padding, so it adds almost no SRAM.

- **Start a match:** press Start on the title. The title stays up while the
  ESP finds a peer, and B cancels.
- **Choose fighters:** both consoles choose together from the agreed pads.
  P1 chooses first, then P2, as in versus.
- **Lockstep:** every step exchanges both pads through the ESP. There is no
  rollback. Input delay is automatic, up to four fields.
- **Same state on both consoles:** both consoles derive the input clock and
  the round-start dispatch order from the agreed step count.
- **Desync check:** two 16-bit running sums of the fight state go in a
  CHECK every 64 steps. A mismatch returns both consoles to the title.
- **After a match:** a finished match returns to selection. Start+Select
  leaves at any time.

The START record's compatibility bytes hash the sources and the asset
bank, so only identical builds are matched.

`make check-network` runs two of these ROMs in the NET_PROBE CUzeBox from
`../SFA2/build/network-stack`. They connect through the real ESP endpoint
code from `uzenet-main` (`tools/network_peer_fixture.c`).
`tools/check_network_game.py` compares the game state after every agreed
step. It also exercises these cases:

- the peer wait;
- shared selection;
- a lost reply;
- an escaped notification burst;
- a 90-field stalled peer;
- a match ending and a second selection;
- the state-sum values;
- an injected desync, after which both consoles must return to the title;
- the stack gap.

This is an in-process link, not Wi-Fi, and nothing has been tested on hardware.

## PS1 audio

The build converts **40 audio clips** from the supplied disc: three looping
fight themes, selection/title music, menu sounds, fighter names and winner
announcements, Fight/Finish/Flawless lines, and the four fighters' projectile
and rush effects. The three fight themes cycle across the eleven PS1 arenas.
Music uses 32-second looping excerpts (20 seconds for the title).
Fight excerpts start at the native `start_tune` seek of 1,100 CD sectors,
past the round/fight announcement sections, and loop within those excerpts.
Winner calls use track 31 with the per-character `winner_wait` offsets from
`MKBONUS.C`, verified against the supplied executable. Track 30 includes baked-in
flawless calls and is excluded. Flawless plays separately only for an undamaged
winner. This corrects the mistaken Sonya/Kabal call and false flawless audio.

On victory entry, the round controller cancels the winner's finishing action
and airborne/reaction state. Native victory scripts use Kano's four-field
and Sub-Zero/Liu Kang's five-field sleeps. Sonya uses five-field pictures,
a twelve-field hold, then her second animation part at four fields per picture.
The last picture remains held through the separate flawless announcement.

Finish-window expiry now uses native `collapse_on_ground`: six thud pictures
(seven for Liu Kang), each sleeping four fields, followed by the last part2
knockdown picture. Native body offsets retain fractions and bypass stage-edge
clamping; the corpse remains down through victory. Ground impacts use the four
PS1 `RSND_GND` samples. Sample variation uses the port's clock rather than the
original shared random-number stream; screen shake is still pending.

`tools/psx_audio.py` reads the WESS sample and one-shot sequence records from
`SNDDATA/MK3SND.WMD` and `MK3SND.DAT`. Each selected fighter's `.LCD` sample list
is checked byte-for-byte against the bank. `MK3SND.H` names the sound events;
`MKSOUND.H`, `MKBONUS.C` and `MKMAIN.C` supply CD tracks and seek offsets. FFmpeg decodes/resamples the
PS1 ADPCM and CD audio. `tools/export_psx_audio.py` directly reuses
MortalKombat's ADPCM encoders and the existing three-lane mixer ABI.

The result is mono at 15,180 Hz: four-bit music and two-bit sound effects.
PS1 reverb, ADSR and the original sound scheduler are not emulated. Clips for
omitted, unreachable fighters remain inherited. Conversion metadata and
reference samples are under `build/actors/audio.json` and `audio-reference/`.
All audio is inside the same padded `UMK3.UZE`; no extra SD files are needed.

## Build and verify

From this directory:

```sh
python3 tools/setup_avr_toolchain.py  # Linux x86_64, pinned compiler
make
make check
```

Requirements: Python with NumPy/Pillow, FFmpeg, the AVR toolchain, the SDK's kernel and
packrom, and the generated headers and `MK.DAT`, `AUDIO.DAT`,
`BOSSES.DAT` from `../MortalKombat/build/actors`. `AVR_BIN` can override the
toolchain directory. The disc remains under `assets/ps1-data/`. Tests additionally
use the SDK's native `tools/CUzeboxEX/cuzebox` and its local TCP debug API.

`make` regenerates the PS1 assets, compiles the AVR firmware, verifies UZE flash
CRC and payload placement at byte 61,952, and writes `default/UMK3.UZE`.
Intermediate DAT/ALL/HEX/ELF files stay under `build/`.

`make check` runs hand-encoded decoder/script tests and the actual AVR ROM in CUzeBox.
The integration fixture exposes only the UZE and emulator configuration in its
SD directory. It exercises selection, normal attacks in both directions,
jumping and pause. It verifies the requested button conversion on both pads,
run speed/animation in both directions, stamina exhaustion/recovery, independent
meter pixels, attack/block cancellation and real round reset. All twelve normal
variants are checked for each fighter, in both directions, on misses, hits and
blocks, including exact startup/recovery, damage and chip. The two clocks and
lethal-chip block behavior are checked separately, along with script root
movement, last-active-field contacts and ordered interruptions of simultaneous attacks.
Native geometry checks cover standing, crouching and elevated poses in both
directions, at near/far ranges. Victim checks verify control recovery, block
shake, pushback, native launch/landing duration and getup on every normal.
It also checks the core specials in both directions,
projectile pixels against the exported flight frames, erased flight regions,
freeze expiry/blocking and invalid commands, with audio/video deadline counters.
An additional matrix isolates all 24 air/special strike records for hits, blocks
and misses in both facings, including geometry, exact damage/chip, victim
recovery and pushback. Freeze checks cover the exact 156-field hold, retained
pose/elevation, airborne thaw, airborne hit branches, lethal special chip and
double-freeze backfire. Use
`python -u tools/check_port.py --extended-only` to run that matrix alone.
Results, source hashes, memory sizes and screenshots are retained in
`build/actors/{psx.json,combat.json,reactions.json,extended.json,actions.json,movement.json,throws.json,combos.json,punches.json,casts.json,specials.json,audio.json,build.json,checks.json}` and adjacent PNGs. These checks
cover the development behavior above; they do not establish frame-perfect accuracy.
`--world-only` checks physical Select cycling through all eleven arenas,
exact resident background bytes from the UZE, both framebuffer copies at five
camera positions, pixel-perfect restoration outside the HUD, wrap and pause.
It also checks every fire/torch frame, sleep boundaries, clock wrap, 121 real
simulation fields, actor occlusion and animated strip restoration.
Source and converted arena previews are saved alongside `world.json`.
`--palette-only` checks both life bars at five health levels on the actual ROM
and compares neutral arena color reproduction against the earlier palette.
`tools/check_loading.py` records emulated loading cycles for cold menu, cold
match, return to title and repeat match, and checks the complete resident
graphics bank before and after the cached load.
`--rounds-only` checks the original title's pixels/palette, held Start and
selection, every native victory picture duration on both player slots,
ordinary/perfect announcements, actual lethal/finishing hits and finish-window
expiration. It also checks exact bytes and decoder resets at every fight-theme
segment/loop boundary using the linked AVR producer, with no SFX triggered.
Title publication refills the audio ring before waiting for another vsync;
the frontend checks require zero music/SFX starvation both at boot and on return.
Use `--music-only` to isolate music boundaries and frontend transitions.
`--frontend-only` checks the native selection pixels, every portrait/preview/name,
both controller slots, overlapping cursors, held input, CPU/versus transitions,
real match entry, pause-to-select and title-to-select. Its SD root contains only
the padded UZE and emulator configuration, with no separate runtime assets.
`--casts-only` checks every casting field for all four fighters, both player
slots and facings, actual hurt-frame selection, entry sound, release/recovery,
input boundaries, incoming-hit cancellation and rendered native pictures.
`--air-combos-only` checks native air-hit conversions, exact scan windows,
matched roots across all fighter pairings, no-block lifetime, incoming-hit
interruptions, full combo continuations, CPU behavior and sprite pixels.
`--native-only --native-case third-age` checks oldest-of-three command timing
against the consumed native55Hz samples, including repeated Back closes,
asymmetric gaps, simultaneous direction ordering and the32/33-tick boundary.
`--native-case bike` checks every miss field and paired capture through release
for both players/facings and all four victims. `--native-case bike-edges` checks
physical Back/Back/Down+X, both native sounds, blocked bounce, late airborne
capture and fractional height branches. The paired controller shares the throw
engine; recovery and release use the native flight/reaction controllers.
`--native-case kano-rules` checks knife cooldown64/65, its timestamp wake and
miss/hit/block sweep predicates for Kano and Sonya.
`--native-case button-clock` seeds the IRQ at a completed presentation, counts FIFO
captures independently, checks80/81-tick Kano releases in every phase/both
players, the zero-timestamp sentinel, rollover and fresh post-wrap commands.
`--native-case collapse` checks every native fall picture, one-time body
adjustment, no-edge behavior and permanent floor state through victory.
`tools/check_coordinate_avr.py` checks linked AVR coordinate arithmetic against
the source math; optional `--reference <build-directory>` also compares a
previous linked build and reports native-X instruction cycles.
`tools/check_picture_abi_avr.py` compares all four bytes returned by the compact
native picture selector against the preceding linked build across 6,480 cases.
The selector retains the native picture, facing, animation and cursor values;
its smaller return interface reduces AVR code size.
`--native-case leg` checks every miss/block field, captured victim picture,
fractional root, release and getup across all four victims and both visit
orders. `--native-case leg-edges` checks button masks, damage protection,
getup eligibility and leg/body-throw KO floor pictures through victory.
`--native-case nocol-casts` keeps high/low fireball slaves matched to the
caster while the target has native bicycle collision immunity.
`--native-only --native-case combo-airborne` checks successful human/CPU
combo scans against native integer-Y and vertical-velocity transitions in both
process visit orders. `--native-case combo-flight` keeps a native jump live
through the scan and two physical fields, checking retained horizontal motion.
`--native-only --native-case height` checks source-floor crouch entry and exact
reaction-height thresholds in both player slots and facings. The exported native
ground-offset table calibrates the shared bitmap coordinate origin; global-floor
height queries differ from an object's box height or its own grounded root.
`--native-only --native-case cap-ground` checks the subsequent close-attack
grounding, copied fractional coordinates, actual hurt roots and both framebuffer
histories across fighter pairings. `--native-case cap-eligibility` checks the
field-four integer-height/vertical-velocity gate through jump, controlled-move,
reaction and throw transitions in both process visit orders. The native close
attack restores the attacker's own integer floor after matching the victim's
root; it retains the matched fractional Y.
`--landing-only` checks native six/three-field landing recovery, fresh versus
held inputs, Run stamina, throw eligibility and locked special recovery.
`--punches-only` checks all standing punch cursor paths, five-field interrupt
windows, fractional facing, contact order, native damage and sprite pixels.
`--combos-only` checks combo graphs with native-frame controller snapshots
injected at the queue consumer boundary; `--combo-case timing` isolates field
boundaries and `--combo-case graphs` covers every branch in both facings. It
also checks queued short taps, damage protection, blocking, input buffering and
a guard above static SRAM. The physical-pad suite separately verifies real
controller sampling through the vsync queue. `--throws-only` checks all 16 throw pairings in both facings, both player
slots, every paired/flight/recovery field, impact damage, eligibility, early
getup and native paired sprite pixels. `--throw-case edges` isolates eligibility
and rendering; `--throw-case smoke` checks the four mirror matchups.
`--movement-only` checks pad-driven jump/landing traces and walking velocities
on the actual AVR ROM. `--actions-only` checks move animation/motion, contact
pauses and recovery. It also checks collision roots before physics, first/last
physical steps, immediate hit-field recoil/stopping, clipped native sprite
pixels, recoil cursor continuation, fractional grounding and full-distance
travel. `--action-case core/pixels/recoil/fractions/world` isolates those checks.
`tools/check_psx_audio.py` reuses the sibling AVR instruction model to verify
actual converted sound bytes through all three linked mixer lanes, including
segment resets, ring wrapping and exact stream endings.

The latest focused delivery checks and their matching ROM hash are recorded in
`build/actors/verification.json`. `checks.json` records the last full suite run.

## Source attribution

The reference checkout is retained under `build/reference/umk3`, revision
`ad34af12e479e0643e47336024cca687f76f8314`. The decoder follows `MKSONY.C`
(raw, word RLE, byte RLE, six-bit RLE), `MKANI.C` (multipart image descriptors)
and `MKGUYS.C`/`MKGUYS.H` (animation tables and IDs). `MKJOY.C`, `MKSCORE.H`
and `MKINIT.C:update_bar_common` supply run/stamina behavior and constants. Supported script commands
are interpreted offline for their frame references; source process-side sound,
root-adjustment and timing behavior is not reproduced in full. Cast extraction
now distinguishes actor frames from slave-object frames and retrieves the
projectile palettes, including their 24- and 32-color variants.
The WESS note/sample-note pitch interpretation was cross-checked with
[PsyDoom's WESS driver](https://github.com/BodbDearg/PsyDoom/blob/master/game/Wess/psxcmd.cpp);
the bank layout is independently checked against the supplied MK3 LCD files.

The inherited MortalKombat/SFA2 runtime retains its GPL-3.0-or-later notices;
the license is included in `LICENSE`. Original retail graphics/audio remain
user-supplied inputs and are separate from that code license.
