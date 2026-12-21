# Samurai Shodown IV on Uzebox

The port supports Slash matches with Haohmaru, Genjuro, Kazuki, Jubei, Sogetsu,
Kyoshiro, Ukyo, Shizumaru, Charlotte, Gaira, Hanzo, Amakusa, and Zankuro.
SINGLE loads seven arcade backdrops in route order and shows the captured English
speech bubbles with the live fighters on the stage. The original ending scenes
play after the final fight on routes with captured endings. The fight camera
follows both fighters across a 320-pixel panorama through a 160-pixel viewport.
Each panorama joins three arcade views spanning the original camera travel.
High launches also move the view vertically to keep the airborne fighter visible;
the camera settles back onto the stage as they land. The HUD stays fixed.
Amakusa has his own arcade SINGLE route and ending, including the duel with his
evil half. Zankuro uses Haohmaru's opponent order, skips his own match, and goes
straight into each fight. Both still appear as CPU bosses on other routes.
It boots to the arcade title with SINGLE, VERSUS, and UZENET. Build it with `make -C default`. Copy only `default/SAMSHO4.UZE` to the root of the SD card
and keep that filename. PackRom appends the asset bank after the padded
60 KiB application area. The game uses 64 SPI RAM banks (4 MiB).

The asset loader reads through the next 512-byte sector boundary in one
filesystem call, then writes SPI RAM in chunks of at most 128 bytes. It borrows the inactive sprite-bounds
buffer, so static SRAM stays at 3,855 bytes. The two loading passes reuse the
open filesystem and cached matchup plan. Interrupts remain enabled.
Native CUzeBox measurements reduced startup from 10.5 to 7.0 seconds,
Haohmaru versus Sogetsu from 26.2 to 10.2 seconds, and Haohmaru versus
Kyoshiro from 29.0 to 11.0 seconds. Real SD-card timings depend on the card.

| SNES controller | Action |
| --- | --- |
| D-pad | Walk, crouch, jump, hold away to guard |
| Y / X / A | Light / medium / strong slash |
| B | Kick |
| Forward + B | Arcade forward kick |
| Down-back / down-forward + B | Arcade directional low kicks |
| X + A | Universal hopping overhead (arcade B+C) |
| Forward / back + A up close | Push / pull guard break (arcade forward/back+C) |
| Forward twice, hold | Run |
| Y / X / A / B during a run | Arcade dash slash or dash kick |
| Back twice | Back-hop |
| Up while down | Quick rise when the recovery window opens |
| Left / right while down | Roll in that screen direction when recovery is allowed |
| Hold Down and tap Y / X / A / B while down | Heal one HP per new button press |
| Down-forward, then Y / X / A near a prone opponent | Grounded down attack |
| Up + Y / X / A over a prone opponent | Leaping pursuit; also accepted at the start of an ascending jump |
| Down, Down, Up, Forward, Forward + A | No Contest after an eligible final-round slash; see setups below |
| Y + X | Dodge |
| Y + X up close | Step behind the opponent |
| Forward, down, down-forward + Y / X / A | Rising specials for Haohmaru, Genjuro, Kyoshiro, Shizumaru, Charlotte, Gaira, and Zankuro |
| Down, down-forward, forward + B as Zankuro | Fists of the Lawless |
| Back, down, down-back + Y / X / A as Haohmaru | Resshinzan |
| Down, down-back, back + Y / X / A as Sogetsu | Tsukigakure: far in front / near in front / behind the opponent |
| Back, down, down-back + Y as Kazuki | Light Enmetsu |
| D-pad at the title | Highlight SINGLE, VERSUS, or UZENET |
| A or Start at the title | Open the selected mode |
| D-pad in character select | Move that controller's cursor through the fighter grid |
| A or Start in character select | Confirm a fighter. SINGLE starts after player one confirms. VERSUS and UZENET wait for both players |
| B in character select | Undo your confirmation, or return to the title when neither player is confirmed |
| Start during a match | Restart with the current fighters |
| Select during a match | Return to character select |

Haohmaruâ€™s Kogetsuzan and Resshinzan accept a slash on the diagonal or
within 13 gameplay frames afterward. You can roll through to forward or
back, or briefly return to neutral before pressing slash. Directions are
relative to the opponent. For Haohmaruâ€™s Senpu Retsuzan, press Down,
Down-Forward, then Forward + Y, X, or A.

The build executes the local Neo Geo ROM set in `assets/arcade-rom` with MAME.
Its combat trace isolates each move by seeding the actors' positions, health,
and round timer. MAME executes the controller input and collision logic.
The title logo and selection portraits are also captured from the arcade ROM.
The exporter pairs the arcade actor's script pointer with its sprite strips,
reads its six-byte collision records from the banked program ROM, and measures
damage from the defender's 252-point health counter. It covers 16 move slots
per fighter across standing near and far, crouching, and neutral jump.
Genjuro's close and crouching strong slashes have two damage windows, and his
standing kick has three. The trace also
covers forward and backward walk, guard and sword recoil, aerial hit recovery,
and a KO through ground impact. The build writes the move evidence to
`build/samsho4/combat-reference.json` and the per-fighter
`combat-reference-*.json` files in the same directory.

The AVR build retains the assembly scanout and row/span compositor, SPI bus,
bounded input queue, and ADPCM effects. It caches the current combat record
for each actor. Combat headers share identical collision lists in SPI RAM;
the loader restores the original cached records before collision checks.
Identical packed sprite rows share storage when that saves space. Flat frames
keep their direct reads; shared rows add a three-byte pointer lookup before
the existing assembly blit. Both facing directions remain precomputed. Sprite
pixels and deduplicated row bounds are verified byte for byte. Camera redraws use bounded assembly batches with audio refills
between them; scanout interrupts stay enabled. Fighter sprites use a fixed scale, with pose origins from
the arcade scripts. The fixed sprite scale and simplified guard and round rules are port adaptations.
Neutral, forward, and backward jumps use separate arcade motion traces. Normal attacks use
the arcade's fixed-point damage calculation for each fighter at Medium
Grade, including low health, Rage and counter hits. Taking damage
fills the Rage gauge. At full gauge, Rage boosts damage for 480 eligible
gameplay ticks for Haohmaru, 660 for Genjuro, 390 for Kazuki, 420 for Jubei,
600 for Sogetsu, and 480 for Kyoshiro. The timer pauses during attacks and
hit reactions. Counter
hits use the arcade hurtbox types and Neo Geo BIOS random table, with the
random index stepped by the Uzebox gameplay clock. The build records the
arcade's intermediate and final damage in `build/samsho4/damage-modifiers.json`
and the per-fighter `damage-modifiers-*.json` files.

With a full Rage gauge ten specials play the arcade's other version: Haohmaru's,
Genjuro's and Shizumaru's rising slashes gain a phase on contact, and Jubei's
Nikkakuratou, Kazuki's Daibakusatsu, Kyoshiro's Kaenkyokubu, Charlotte's Tri-Slash,
Hanzo's Bakuenryu, Amakusa's Shireijin and Zankuro's Break Down Slash change for
every button. They were found by pressing each motion with A, B, C and A+B in and
out of Rage in MAME, and are captured with the gauge full. A+B on a special
motion plays the C version, except Sogetsu's 214 and Gaira's 421, which take B.
Amakusa's Tenshohouohjin orb holds the opponent, lifts it and drops it, as in the
arcade, instead of striking at once. Shots that strike several times do so at
the arcade's intervals. The move audit behind these is `tools/samsho4_move_audit.md`.

Mixed matches select reactions from the defender's captured mirror-match
animations. A special move that knocks a different fighter down uses that
victim's own fall whose recovery and travel are closest to the mirror match,
since in the arcade a knockdown's timing and distance follow the attack: the
captured rising slashes free all 13 defenders within 5 fields of each other. Captured hit states drive knockdown and recovery. Fighters play
separate captured arcade animations for first and final round victories. The
complete accompanying sample timelines play, including later voice cues. Final
defeat sprites continue through their ground impact as the winner celebrates.
All eleven regular fighters can perform their captured No Contest finishes
against the eleven regular defenders. After an eligible final-round slash leaves
the opponent finish-ready, enter Down, Down, Up, Forward, Forward + strong slash
(SNES A). Forward is relative to the opponent. The captured setups are:

| Fighter | Finishing slash |
| --- | --- |
| Haohmaru, Kazuki, Shizumaru | Far strong |
| Genjuro, Sogetsu, Gaira | Near strong |
| Kyoshiro, Ukyo, Charlotte | Far light |
| Jubei | Far strong; far light against Kazuki, Jubei or Hanzo; far medium against Shizumaru |
| Hanzo | Far strong; far light against Kazuki, Jubei, Shizumaru or Hanzo |

Each pairing uses its own captured attacker and defender animation, palette
changes, effects and complete sound timeline. These include cutting, burning
and water finishes. Amakusa and Zankuro are excluded from No Contest.
The listed Slash
specials use arcade animation and damage traces. Haohmaru's Kogetsuzan and
Genjuro's Kouyokujin include the arcade's final launch, knockdown, and get-up
sequence. Each of these rising slashes uses per-hit reactions captured for
the actual defender and slash strength, including launch height, motion,
pose durations, knockdown, and get-up. All 13 defenders are covered.
Shizumaru's Baiu Ensatsujin, Charlotte's Power Gradation and Gaira's
Kachiage also use Forward, Down, Down-Forward + any slash. The first two
retain distinct strengths, including their five- and six-hit strong versions.
The ROM executes the same Kachiage with all three buttons; those commands
share one record. These additions use captured animation, collision, damage,
mirror reactions and sound timelines. Mixed defenders use the existing generic
hit/knockdown reactions; dedicated per-defender traces remain future work.
Zankuro's Break Down Slash uses Forward, Down, Down-Forward + any slash.
All three buttons execute the ROM's same two-hit attack, with captured
collision, damage, sound cues and mirror-match knockdown/recovery.
Zankuro's Fists of the Lawless uses Down, Down-Forward, Forward + kick
(SNES B). Its rushing punch retains the captured movement, single hit, sound
cues and complete mirror-match launch, ground impact and recovery. The
launch begins one arcade field before health changes. CPU Zankuro can enter
the same kick command through the controller motion recognizer. Mixed
defenders retain the existing generic knockdown reactions. Gale Slash,
Immovable Force and Infinity Cannon remain pending.
Sogetsu's Tsukigakure uses Down, Down-Back, Back + any slash. Its three
buttons use the original far-front, near-front and behind-opponent destinations,
with the captured disappearance and turning timeline. Direction and destination
follow the arcade's live-target rules, including opponents crossing over.
The CPU can enter supported rising, reverse-DP and teleport specials through
the same motion recognizer as the controllers. Its decision model remains an
arcade-informed port model.

The universal hopping overhead and three directional kicks use captured
animation, collision, damage, per-hit reactions and sound timelines for all
13 fighters. The four actions retain the ROM's stand/crouch guard results for
each fighter, including forward kicks that hit low and Jubei's two-hit sweep.
Follow-up contacts for these actions use their actual hitboxes. Mixed
defenders retain the existing generic reactions.

Push and pull guard breaks use paired arcade animations for every fighter,
the executed ROM's 169 matchup ranges, and each actor's own sound timeline.
They deal no damage. Direction remains live during startup; an opponent can
escape before contact. The victim follows the captured hold offsets, released
velocity, stagger and landing turn. The attacker recovers first, preserving
the opening for a follow-up attack. A failed grab plays its complete recovery.
The paired player and extra sound descriptors add no static SRAM.

Quick rise and forward/back rolls use the arcade's animations and intrinsic
movement for both downed orientations across all 13 fighters. The original
input windows retain one-field taps queued for the next actor update. Charlotte's
face-down recovery starts two fields later. Recovery follows the fighter's
facing independently of the incoming strike; crossing rolls turn toward the
live opponent when their landing sequence starts. Turns are selected from the
live positions when a recovery ends, and can be cancelled by normal inputs.
Their original hurtboxes allow melee and projectile contact; protected recovery
frames retain their arcade masks instead of a blanket state-wide rule.

While down, hold Down and tap a single slash or kick to heal one HP per new
button press. Holding the button does not repeat. The ROM's limited healing
window, release delay, roll lock, HP cap, slower get-up and green LIFE UP effect
are retained for both downed orientations across all 13 fighters. No healing
sound is invented: none was observed in these arcade captures.

Grounded down attacks use the original command, animations, hitboxes and raw
nine-point damage for all 13 fighters, scaled by the arcade offense, defense,
HP and Rage tables. Press Down-forward first, then any slash within 21 gameplay
fields; the directions can be released before the slash. Pressing the direction
and slash together gives an ordinary attack. The command requires a vulnerable
prone opponent within 114 arcade world units; the actual strike must still
reach their hurtbox. Each victim uses its own face-up or face-down hurt sequence
and original voice/impact samples. Hits pause the existing get-up timer instead
of restarting it, and preserve any healing point already accepted on contact.
Gaira's ground thud plays only when the strike misses.

Leaping pursuits use Up with any slash, or a slash during the early ascent
of a jump while the arcade Y coordinate is at most 36. The target must be
prone and vulnerable. The hop latches the target's position, clamping the aim
to 84 arcade world units; moving afterward does not retarget it. Ascending,
descending, landing and recovery poses come from executed ROM scripts. A miss
retains the extra 21-field wait. Haohmaru and Genjuro retain their higher raw
damage. Air and landing samples use separate actor-owned timelines. The
ballistic curves share preloaded combat banks and the existing checksummed
AirMotion storage, adding no SRAM. Whole-unit starting Y positions use the
captured fractional seed, consistent with the port's fixed-scale jump points;
the arcade's random subpixel variation is not simulated.

SINGLE CPU recovery now uses the ROM's fighter-specific wait, quick-rise,
forward/back roll and healing choices. Its two personality seeds and the
clock/relative-HP/own-HP mood tables are retained; healing pulses a slash every
eight fields and restores four HP over the available window. This uses the
normal MVS initial-rank profile. Adaptive rank, Rage/unarmed mood flags,
opponent-action overrides and the broader arcade AI remain pending. The port
keeps its deterministic RNG. VERSUS and UZENET continue to use their pads.
The CPU reuses dormant SFA2 fields, adding no static SRAM. Original recovery
selectors are recorded in `tools/samsho4_cpu_recovery.py`; verification compares
raw P-ROM tables and 208 executed SINGLE cases before AVR testing.
Resshinzan's third-hit reaction now includes its complete face-down landing
and get-up. Genjuro's forward kick and Zankuro's Break Down Slash retain the
corresponding face-down metadata. Each move keeps its own landing motion;
only an accepted recovery input switches to a quick-rise or roll stream.

The animation clip directories are preloaded with each fighter's SPI combat
bank, freeing flash for further specials. The loader borrows obsolete collision
bytes for the three-byte directory read; no persistent SRAM is added and
interrupts remain enabled. The exported directory and every decoded combat
frame are checked against the expanded source.
Jump paths are also preloaded in those banks, with the current two-byte
point cached in inherited velocity storage. Sprite bounds use lossless
run encoding and are decoded when a pose changes. Both costumes retain
their original pixels and preflipped directions, with independent row
locations. Indexed body rows also omit transparent margins already excluded
by the compositor's bounds. Effect rows retain their complete pixels. The
pointer format and assembly blitter are unchanged. Ordinary body poses use
that fighter's own stable costume banks, including mixed recovery captures.
New action sound timelines use preloaded descriptors and reuse
two cast and two impact slots; finisher descriptors are restored before
No Contest. These changes add no static SRAM or interrupt masking.
The saved SPI space accommodates the established longer battle and select
music cuts. Builds now fail if those cuts exceed capacity instead of silently
shortening their loops.
Menus now reuse fighter-art RAM and are restored when leaving combat. Each
matchup's overflow sound bank follows its actual art, avoiding separate
worst-case reservations. The unused SFA2 dark-stage duplicate is retained in
the archive without reserving a second live bitmap. Scanout, audio and the
sector loader keep their existing optimized paths.

The remaining Slash specials are tracked per fighter by
`python3 tools/audit_samsho4_slash.py`. Its missing-command entries are a
community-checklist inventory, explicitly separate from executed ROM evidence.
Bust styles and the intentionally removed fighters remain outside the scope.
Remaining gameplay parity work is tracked in `gameplay-parity.json`.

Normal swings and kicks, attack grunts, hits, guards, jumps, landings, and the
KO call use samples extracted from the arcade ROM. First and final defeat
voices use separate samples. Each matchup loads the common cues and the two
selected fighters' complete sound banks. The samples are encoded
for the existing two-channel Uzebox effects mixer and embedded in SAMSHO4.UZE.
Air attacks use the corresponding near guard sound. The exporter records
the sampled ROM addresses in `build/samsho4/sound-reference.json`.

The arcade opening cue plays once on the title screen. Character select
loops its arcade theme, and matches use the opponent's stage theme. Battle
tracks use looped excerpts sized for SPI RAM. Jubei and Kyoshiro share the
stage track observed in the arcade combat capture. Music and effects are
embedded in the same padded ROM.

SINGLE uses player one's controller and follows the supported matchups in
arcade order. Each matchup preloads the two fighters' sprites, row bounds, combat banks, and
their specific No Contest sequences into SPI RAM. The graphics banks sit next
to each other at a matchup-specific offset; all data is ready before fighting.
Shared prefixes keep the embedded archive from duplicating the common poses. The port uses an arcade-informed CPU model based on first-match
MVS captures at three starting distances, with and without repeated heavy
slashes. The capture script is `tools/capture_samsho4_cpu.lua`. UZENET uses the inherited two-console lockstep transport and
each console's first controller. Both consoles need the same SAMSHO4.UZE and
the configured UzeNet ESP8266 firmware. Press Select during matchmaking to
cancel. In a connected session, return to fighter select with Select and
press B when neither fighter is confirmed to end the session.

Retained complete MAME captures can be reused with
`python3 tools/build_samsho4.py --captures build/arcade-captures --output build/samsho4-slash`.
The separate output directory keeps a candidate isolated until runtime checks
pass. It still produces one padded UZE with its embedded dependency payload.
Run `python3 tools/check_samsho4_slash.py --output build/samsho4-slash` for
both controller slots, both facings, all new strengths, whiffs and guards.

Build dependencies include MAME, NumPy, Pillow, the AVR toolchain, PackRom,
and the UzeNet firmware client sources. Set `UZENET_FIRMWARE` if the firmware
checkout is outside the default sibling workspace location. The build reuses the SFA2 exports under `build/audio-fifo`. To
rebuild those exports use `make -C default assets`. To build the inherited
SFA2 target use `make -C default sfa2`. The original SFA2 development notes
follow below.

Run `python3 tools/check_samsho4.py` with a native CUzeBox executable to
exercise the packaged ROM, title and character select, both controller ports,
damage, Rage gain and expiry,
counter hits, whiff timing, guard, knockdown, and restart.
Run `python3 tools/check_samsho4_camera_knockdown.py` to check all three
rising-slash strengths in mirror and mixed matches, vertical camera recovery,
and cycle-exact HSYNC during those attacks. Run
`python3 tools/check_samsho4_rising_reactions.py` to compare all 78
attacker/defender/strength combinations against their arcade records.
Set `CUZEBOX` if the executable is installed outside the workspace. Run
`SAMSHO4_NET_TEST=1 python3 tools/check_network_game.py` with the probe-enabled
CUzeBox build to exercise two synchronized consoles through the firmware fixture.

---

Linux migration / agent handoff: see DEVELOPMENT_HANDOFF.txt.
The latest unexported Custom Combo damage/physics pass has a portable staging
check: python3 tools/check_custom_impacts_staging.py (183 contacts, 7,771
physics calls, six secondary launches, 4,224 damage-table entries). Preserve
build/custom-combo/damage-main-{ryu,ken} and damage-edges-ryu until exported.
Build 18 remains the installed playable ROM; Custom Combos are not enabled.

Custom Combo special/cancel reference recovery (Build 18 still installed):
18 Ryu/Ken ground-special profiles cover all strengths: 705 actor updates.
958 ordinary control frames match retained poses/lift/flags/hitboxes and
base attack records. 1,629 executed cancel-gate checks and two post-expiry
cancels pass: the current move keeps its custom flag after the timer ends,
but its next move starts normally. assets/custom-combo-moves.json and .bin
retain the data; python tools/recover_custom_moves.py --check needs no
captures. The 4,284-byte animation/collision pack reuses existing shapes,
base impacts and sprites. It fits the current pre-music SPI gap with
2,710 bytes left, excluding other Custom Combo data. No runtime feature
is enabled: damage/victim physics, other fighters, general root motion,
flash/state budgeting and rollback integration remain open.

Custom Combo reference recovery (no new playable build): 153 original-ROM
controller cases, 112,610 matched timer routine calls and 9,391 recognizer
calls. Activation needs level 1 and simultaneous fresh PPK/KKP; duration
is current meter + 30 eligible updates, including contact pause. Reference
also covers idle forward drift, hit interruption and separate Ryu special
timelines. assets/custom-combos.json retains compact vectors; run
python tools/recover_custom_combos.py --check without capture data.
Per-fighter custom timelines/cancels/damage/victim physics and rollback
integration remain open. Build 18 remains installed (136 flash bytes free).

Build 18 separates physical human controls from the CPU command interface.
SELECT+attack no longer bypasses motion inputs or suppresses normal attacks;
SELECT alone still requests the existing taunt voice. The CPU now uses the
reserved internal G_CPU_COMMAND bit. GameTickPair rejects it on both human/
network streams. Raw SELECT history is retained: releasing an attack while
SELECT is held does not create a false taunt edge. SELECT no longer mutes
music. The command marker uses an existing word bit, with no new protocol
bytes or persistent state. Historical standalone SFX-test controls are not
production controls; use tools/check_production_controls_avr.py instead.
648 native control cases cover all fighters/slots/buttons and reserved-bit
injection. Genuine level-1/2/3 motions work. 129,600 complete canonical CPU
simulation ticks over all 18 identities / three difficulties match Build 17,
normalizing only the private marker's former SELECT representation. Actual
AVR checks exercise all six physical attacks in both slots, normal moves,
meter and audible music. Intro/Gen/Guy voice playback, 43,200 presentation
pose samples, native gameplay, ABI, paired rollback/repair/quit/desync,
pixel/scanline and title checks pass. Sample dual-SFX scenes remain Ryu 59.80,
Dhalsim 59.55, Gen 59.55 FPS at 160x118. Minimum tested combat stack margin is
58 bytes (was 55); presentation margin is 99. Physical hardware is untested.
Flash is 61,304 bytes (136 free), saving 70. Static SRAM is 3,838 bytes, saving
3. Snapshot size remains 314; UART buffers are retained. The dependency
archive is byte-identical to Build 17, with no asset rebuild. Both local ROM
copies updated; no server upload. A comment-only header edit initially
changed the four-byte source compatibility tag; reverting that edit restored
an exact code/ROM match to the tested candidate before installation.
assets/gameplay-parity.json and build/gameplay-audit/index.html retain a
checked gap register for 19 areas / all 18 roster entries, not complete move
parity. Custom Combos, Gen second style/status integration, command/proximity
normals, Ken roll, Guy follow-ups/chains, Bison warp and ordinary air throws
remain missing or incomplete. Defense/input timing, asymmetric hitstop,
projectile exceptions, round edge cases and port AI remain audit work.

Build 17 adds Sakura and Adon's missing intro calls, confirmed in completed
SNES intros against both Ryu and Ken. Sakura reuses the verified throw voice
PL0D.PAC_00005.wav; Adon uses PL05.PAC_00006.wav. Cues follow matching retained
intro poses at ticks 21/62. Presentation records now include one voice byte;
source holds split at cue boundaries without changing any pose duration.
Intro/victory voice events are data-driven and require no persistent state.
Native gameplay/cue checks pass; 43,200 packed presentation poses/holds match
Build 16. Actual AVR tests swap Sakura/Adon between both player slots and
verify the selected clips play once at the intended pose, with no underruns.
The first native fixture used Rose's index for Sakura; that test index was
corrected before passing the complete suite. Presentation stack gap is 96;
expanded combat minimum remains 55. Flash is 61,374 bytes (66 free), saving
2 bytes; static SRAM stays 3,841. Added metadata/audio costs 2,212 resident SPI
bytes, leaving 6,994 before music. Gen/Guy cue replay, semantic mixer, paired
rollback/repair/quit/desync, ABI, pixel/scanline and title checks pass. Sample
dual-SFX scenes remain Ryu 59.80, Dhalsim 59.55, Gen 59.55 FPS at 160x118.
The Gen countdown contract now matches 20,460 original routine entry/exit
pairs, 27 pulses and three forced reactions: remaining count 10, period 60
eligible actor updates, final reaction 24 eligible updates into the last
count. Pause/state gates explain why elapsed video fields differ. This
reference remains in assets/gen-countdown.json; gameplay integration and
unresolved voice identities remain pending. Optional capture instrumentation
preserves legacy default logs byte-for-byte. No capture is needed to build.
Both local ROM copies updated; no server upload or physical hardware test.
Audio evidence: build/voice-states/review/roster-intros.html.

Further sound audit (Build 16 unchanged): six 1,800-field Shitenshu
controls recover the complete countdown at all three levels. Close hit cases
produce nine pulses spaced 60-61 captured video fields apart, removing 1/2/3
life per pulse. Final life is 113/91/79 from 122/109/106 before the pulses.
A forced reaction follows, then original action 18 (dizzy). Block/chip cases
never request the late voice or countdown. assets/gen-countdown.json retains
these observations, limits and source hashes; it is not integrated gameplay.
Do not treat observed video-field counts as universal simulation ages. In
particular Gen's startup field varies between hit/far captures (151..155),
so earlier wording stating one fixed field pattern for both was corrected.
Four intros now have menu inputs stopped before actor primary state 14 and
are checked through completion. Guy requests 0x19 / BRR 0x97B86, exactly the
same source as his spin kick/super finisher. Dan requests 0x1C / 0x127412;
hurricane2 remains only a weak candidate. Gen and Sagat have no P1 voice
queue calls in these fixtures; alternate intros/ports are not ruled out.
Supplementary filter fitting on held-out audio blocks does not resolve the
ambiguous PS1 clips. No voice slots were reassigned on that basis.
The new optional capture controls preserve default behavior: commands,
events, actor steps and DSP logs match the retained pre-change Gen capture
byte-for-byte. All 290 voice mappings / 291 payloads and both installed ROM
hashes remain unchanged; voice lookup/evidence checks pass. No flash/SRAM/SPI
cost or server upload. Review: build/voice-states/review/intro-countdown.html.
Captures are research only; the standard build has no new capture dependency.

Sound audit after Build 16 (ROM unchanged): 27 additional original-ROM
fixtures exercise Gen's crouch-block controls and Guy's supers/follow-ups.
Together with six retained Gen hit/far controls, 33 cases establish that
Gen's later Shitenshu call and countdown occur on a successful hit; neither
occurs on block/chip or far miss. PL11.PAC_00014.wav matches the recurring
countdown sample (BRR 0x95A4D, command 0x1F) at fine waveform 0.86428 and
full-source comparison 0.87608. It is cataloged without allocating a runtime
event/audio slot until the countdown mechanic has a hook. Gen's late 0x18
voice remains unresolved. Guy's punch/kick supers request distinct startup
commands 0x15/0x16, with later 0x18 grunts. special2/special3 are spectral
candidates for kick startup/combo grunt; weak waveform matches do not justify
runtime reassignment. Dan hurricane2 is still unresolved.
Audition cards now expose assignment evidence and confirmed original uses,
separately from game event mappings. All 290 clip mappings and 291 encoded
audio payloads compare unchanged; packed voice lookup/evidence checks pass.
Both installed Build 16 ROM hashes remain unchanged; no flash, SRAM or SPI
cost and no upload. New comparison: build/voice-states/review/followup-voices.html.
Compact evidence: assets/sfx/voice_evidence.json; validation:
build/voice-followup-audit/audition-checks.json. Captures remain optional
research and are not build dependencies.

Build 16 continues the sound assignment audit with 36 accepted original-ROM
controller cases: Gen's second super, Guy's four ground specials, and Dan's
hurricane kicks, at three levels/strengths and two starting distances.
Gen Shitenshu profiles 45..47 use the verified normal-throw grunt at animation
ages 15/19/19 instead of Zanei's call. Scheduled throw grunts replace an active
charge tail; normal throws also interrupt their previous lane clip promptly.
Guy's elbow profiles 36..38 now use PL07.PAC_00005.wav at pose 77, age 18,
through the existing uppercut voice slot. The original command/sample match
is verified at every strength and both distances. Gen's later contact-only
grunts/countdown sounds, Guy special1/2/3 and Dan hurricane2 remain pending;
weak waveform matches are not used as assignments.
Flash is 61,376 bytes (64 free), up 6; static SRAM remains 3,841. Added cue
metadata and Guy's sample use 1,360 resident SPI bytes, leaving 9,206 before
music. The expanded Gen/Guy AVR fixture measures 55 bytes minimum stack gap
in a Gen block scene; earlier narrower measurements were 70 overall / 83 Gen.
This fixture disables only the emulator's unused host keyboard peripheral;
see build/gen-cue-pad-emulator/fixture.json. Physical hardware is untested.
Native checks cover both Gen super families across slots/facings and contact
setups plus 12 Guy elbows: 84 cases with 4,954,240 identical public game/pose
bytes versus the retained build-14 object. Actual AVR audio order/timing,
paired rollback/quit/desync, ABI, pixel/scanline and title checks pass, with
no measured audio underruns. Sample dual-SFX scenes: Ryu 59.80, Dhalsim 59.55,
Gen 59.55, Guy 60.06 FPS at 160x118. Both local ROM copies updated; no upload.
Compact evidence: assets/sfx/voice_evidence.json. Comparison/audition page:
build/voice-states/review/remaining-moves.html. Optional captures are research
only; the standard build continues to use retained resources and FLAC/WAV.

Build 15 schedules Gen Zanei's two voice calls from animation age: startup
at 19 and the later grunt at 92/89/88 for levels 1/2/3. Nine executed SNES
hit/block/far controls positively match the later sample. Earlier wording
calling it contact-dependent was wrong: it also plays on block and whiff.
Two optional {age,event} pairs follow the 98 action rows in Gen's SPI bank;
level bit 4 gates their read and is excluded from the actual attack level.
Only flagged moves read cues. The existing foreground scratch holds four
bytes; no timer, persistent RAM, audio payload or interrupt mask is added.
A scheduled super voice can replace the charge during the flash, so the
initial phrase completes before the later grunt. Round resets clear cached
action metadata, preventing Gen's cue flag leaking into Ryu/Ken supers.
Native checks cover 36 hit/block/miss cases across slots/facings/levels,
plus a Gen-to-Ken reset. Public gameplay/pose traces match the saved build-14
native object byte-for-byte. AVR emulation checks actual voice order and
animation phase, charge interruption, block chip and whiff, with no audio
underruns. Gen scenes retain 83 stack-gap bytes; the overall measured minimum
is 70. The pad fixture disables only host keyboard emulation to avoid the
retained emulator's legacy P2 keyboard autodetection; AVR/video/audio sources
are unchanged. Source/provenance: build/gen-cue-pad-emulator/fixture.json.
Flash is 61,370 bytes (70 free), SRAM 3,841. Cue metadata adds 392 SPI bytes,
leaving 10,566 before resident music. Paired rollback/quit/desync, native
gameplay, ABI, pixel/scanline and title tests pass. Measured 160x118 dual-SFX
scenes remain Ryu 59.80, Dhalsim 59.55 and Gen 59.55 FPS. Both local ROM copies
are updated; no server upload or physical hardware test. Building uses the
explicit resources and source WAV/FLAC/ROM, not research captures. See
build/voice-states/review/gen-super.html and assets/sfx/voice_evidence.json.

Build 14 adds Zangief's verified alternate winning voice to the existing
second-win event, and retains the complete two-part victory speech added
in build 13. The original can choose different speech for the same pose;
both variants were confirmed with Ryu as the distinct defeated opponent.
The two-part speech is composed at build time from the preserved PS1 WAVs,
with a 45-tick spacing on the port's 60 Hz timeline. It needs no runtime
voice sequencer, extra AVR code, SRAM, or new audio buffer. Contact-dependent
Gen follow-up cues remain separate and are not implemented by concatenating
a voice onto startup. tools/sfx_sequences.py builds fixed phrases only.
Unused Ryu/Ken audition payloads are omitted from the game, while all source
WAVs, stable audition identities, and full previews remain available.
Resident assets use 2,610,482 bytes, leaving 10,958 before music. Flash is
61,182 (258 free), static SRAM 3,841, measured stack gap 70. Actual AVR
emulation verifies first/second-win voice selection, announcer ordering,
continued playback into the second phrase, and completion without underruns.
Native gameplay, paired rollback/quit/desync, ABI, scanline, pixel, title
and performance checks pass. Measured dual-SFX scenes remain 59.80/59.55 FPS
at 160x118. Both local ROM copies are updated; no server upload or physical
hardware test. See build/voice-states/review/zangief-victory.html and the
complete build/sfx/audition.html. Capture data is not needed to rebuild.

Build 12 corrects the Gen voice-order inference from build 10. Original
CPU command 0x17 at field 155 starts super.wav; command 0x16 at field 230
uses PL11.PAC_00004.wav during follow-up hits. The latter remains his throw
grunt, not his startup call. Later per-move follow-up cues remain pending.
The new capture path watches all eight DSP voices and BRR content changes,
and traces CPU sound queues. Diagnostics cover 96 successful normal-hit
cases, 16 KOs and 16 throw-escape controls (135 vs 125 HP); these fixtures
do not positively identify additional actor damage/KO/escape WAVs.
The obsolete synthetic meter cue is no longer packed; the supplied
Misc/super_level.wav remains active. Actual AVR audio tests verify Gen
super/throw and meter playback with no underruns. Flash is 61,182 bytes
(258 free), SRAM 3,841; tested stack gap 70. Resident assets leave 744
bytes before music. Paired rollback, quit/desync, native gameplay, ABI,
pixel, title and performance checks pass. The 160x118 raster and measured
Ryu 59.80 / Dhalsim 59.55 FPS are unchanged. Installed locally only.
See assets/sfx/voice_evidence.json, build/voice-states/command-audit.json
and build/voice-states/review/gen-super.html. Research captures are not
required for building. Physical hardware remains untested.

Build 11 extends the voice audit with event-time SPC snapshots (SRCN slots
are reused by announcements), measured KO/win states, and different-victim
throw controls. Eighteen added state checks cover throw/win assignments;
Chun-Li hit1.wav is a win/taunt call, and Bison super.wav is a winning call.
Their unverified damage/super aliases are removed. Several numbered clips
now provide missing throw and victory voices. Alternate clips without direct
proof remain provisional. See assets/sfx/voice_evidence.json and
build/voice-states/review/index.html for evidence and A/B audio.
Identical encoded payloads share 3,640 bytes; disabled Rose/Sodom/Rolento
voices stay in source/audition exports but not the default runtime bank.
This leaves 2,190 bytes before the resident music slot without changing
sample rate, codec, SRAM or the 160x118 raster. Tests pass, including a
deterministic desync injection after SETTLE at the checksum boundary; a
between-tick corruption can legitimately be overwritten by rollback.

Build 10 corrects Gen super startup, M Bison taunt reuse, Rolento Patriot
Circle and Zangief Banishing Flat voices using executed SNES DSP samples and
content-hashed PS1 WAV matches. Ryu also emits the later Hadouken call when
its super projectile is released. Source WAV filenames are not renamed.
assets/sfx/voice_evidence.json retains ROM BRR hashes/offsets and the remaining
unknowns. Catalog records may override an event or alias one clip to several
events; original numeric/content identities remain stable. See
tools/check_voice_assignments.py and build/voice-reference/index.html.
This is a first verified correction set, not a complete attribution of every
damage/KO/throw/intro/victory clip; ambiguous assignments remain unchanged.

The general SPI wrappers now use fifo_display/bus.S. A private raster guard
preserves transfer arguments directly, removing seven saved-register bytes
from AudioRead/AudioWrite. SFA2_ASM_BUS=0 selects the original C wrappers.
The signed exclusion bounds, byte-sized margin wrap, busy flag and one wait
counter increment are retained; SPI instructions and interrupt masks do not
change. tools/check_bus_avr.py covers all 65,536 counts plus boundary/ABI
cases (71,258 total). Mocked read/write wrapper bookkeeping uses about 45%
fewer cycles; this excludes SPI transfer time. Four-second dual-SFX scenes
remain Ryu 59.80 FPS and Dhalsim 59.55 FPS, at 160x118, so no displayed FPS
gain is claimed for these scenes. The measured overall stack gap is still
70 bytes despite the smaller SPI call frames. Physical hardware is untested.

Network reply validation, rollback snapshot copying and the per-tick network
wrapper use foreground AVR assembly. The snapshot walker now combines range
iteration and 32-byte SPI chunks in one register frame, saving six bytes on
that call path (four saved registers and one nested return address).
SFA2_ASM_NETWORK=0 retains the prior portable wrappers and range walker.
AudioRead/AudioWrite arbitration and AudioRefill ordering are unchanged;
no interrupt masks or persistent buffers are added.
The linked comparison covers 93,200 reply cases, 1,024 tick wrappers and
768 whole-snapshot cases (all slot values, save, and nonzero restore flags),
including caller-clobbered registers. See tools/check_network_core_avr.py.
Snapshot bookkeeping takes about 49% fewer cycles than local build 6; this
excludes SPI/audio callees and is not a whole-frame speedup.

The foreground NetworkPoll loop also uses assembly, with the same 32-byte
receive limit, borrowed-reply ownership and 250 ms retry policy. The linked
C/assembly poll comparison covers 16,996 cases, including 16-bit clock wrap,
retry boundaries, changing service states and producer-replenished RX rings.
Poll bookkeeping uses about 12% fewer cycles in that fixture; service bodies
are mocked, so this is not a whole-frame performance measurement. See
tools/check_network_poll_avr.py. The installer requires its matching report.

SFA2 now consumes UART-v4 replay bursts (service opcodes 36/37). It requests
up to four corrected ticks with a 16-byte input budget, restores once, saves
each corrected snapshot, then acknowledges the offered exclusive end. The
decoded reply is borrowed throughout replay. This requires matching module,
native and browser firmware with replay BURST support; older endpoints and
ROMs do not provide a fallback for this build.

Player names use DISPLAY_NAME with a 20-character limit and are drawn directly
from the reply. UART storage remains 98 bytes, including the 32-byte RX ring;
neither bursts nor names allocate another persistent buffer. The current
build uses 61,180 application flash bytes (260 free) and 3,841 static SRAM bytes, including
the newer one-byte warm-session flag. Eight 512-byte snapshot slots remain in
SPI RAM bank 63. The rollback window remains four ticks.

The rollback build uses AVR GCC 7.3 with loop-invariant motion disabled for
size. Three input bit permutations use stack-free assembly leaf routines.
tools/check_input_bits_avr.py compares all 262,144 input/facing cases with the
C expressions. tools/check_network_game.py exercises burst and acknowledgement
loss, checksums, names, barriers, audio and stack use against the firmware
endpoint. SFA2_NET_TEST_END=1 checks quitting. Physical hardware and live
Internet match performance require separate validation.

Network failures show NO REPLY, DESYNC, or NETWORK ERROR for three seconds before returning to the title. Local SELECT cancellation skips this message. Both online players must use the same ROM build.

## Victim haptics

Blocks pulse the small motor for 3 video frames. Light and medium hits pulse
the large motor for 4 and 7 frames; heavy hits use both for 10. Knockdown
floor contacts, including KO bounces, pulse the large motor for 4 frames.
New contacts restart the pulse. Expiry continues through hit-stop, pause and
network waits; asset transitions stop both motors before loading.

Solo play excludes CPU feedback. Local versus uses UzeBus IDs 0 and 1;
configure each controller to accept only its corresponding ID. Online play
routes only the local seat to ID 0. Feedback is excluded from lockstep hashes;
both peers need the same rebuilt ROM.

`tools/check_haptics.py` checks durations, expiry, retriggering and routing.
`tools/check_haptics_avr.py` checks event delivery and expiry in the AVR ROM.
Disabling IPA scalar replacement keeps the build within the application limit:
61,430 flash bytes and 3,838 static SRAM bytes.

## Menu sound retriggering (2026-10-20)

Accepted menu movements and confirmations cancel the current UI effects lane
before scheduling the new clip. Rapid title/character-select navigation restarts
`gui_move` immediately instead of waiting for the previous clip to finish.
The build uses 61,392 flash bytes and 3,835 static SRAM bytes.

## Mirrored sweep recovery fix (2026-10-20)

Sprite deduplication now preserves contiguous normal/mirrored image pairs, as
required by the AVR graphics descriptors. Deduplicating the two images
individually could make left-facing Ryu/Ken sweep recovery read another pose's
pixels. This is an asset-export fix; the emulator and combat logic are unchanged.
Rebuild exported assets with `tools/build_fifo.py`; relinking old assets alone
will not fix an existing ROM. Both network players need the rebuilt ROM.

`tools/check_frame_descriptors.py` validates every roster pose's adjacency and
mirrored pixels in both color banks. `tools/check_sweep_rendering.py` compares
200 actual AVR rendering scenes covering Ryu/Ken, both facings, sweep animation,
recovery and crouching against fresh pixel composition.

## Menu sound effects (2026-10-20)

The supplied `assets/sfx/misc/gui_move.wav` and `gui_select.wav` now play for
accepted cursor/difficulty changes and menu confirmations. This includes both
character-selection owners and pause-menu actions; held or ignored inputs stay
silent. UzeNet setup completion queues the confirmation after its asset load.
Confirmation requests survive scene loading. The effects bank is preloaded so
skipping the intro still leaves title-menu sounds available.

Both clips use the existing ADPCM2 effects lane. The SPI audio directory moved
from `0x3cd200` to `0x3cf000`, making space for the expanded permanent effects bank
without overlap. The build uses 61,384 flash bytes and 3,835 static SRAM bytes,
leaving 56 flash bytes and 261 bytes for stack. Archive layout and native menu,
audio scheduling, and emulator playback checks pass. `tools/check_gui_audio.py`
checks both resident clip payloads and the title-to-selection confirmation using
the candidate build and `default/cuzebox.exe`.

## Emulator loading acceleration (2026-10-20)

Startup preloading and asset loading bars now call the kernel's
`EmulatorHint(EMU_HINT_SPEED, 1)` / `EmulatorHint(EMU_HINT_SPEED, 0)` helpers. Normal pacing is restored
before the streaming intro, gameplay/audio restart, and UzeNet load barriers;
load errors also clear the request. Streaming work during the intro stays at
normal speed. Hardware executes harmless two-cycle jumps.

This build uses 61,284 flash bytes (+44) and 3,834 static SRAM bytes (unchanged),
leaving 156 application flash bytes free. `default/cuzebox.exe` includes marker
support. Older emulators run the ROM normally without loading acceleration.
Both online players must use the same rebuilt SFA2 ROM: the existing network
compatibility fingerprint changes when the source changes.

## SFA2 network load barriers and session exit (2026-10-20)

UZENET waits for both consoles after scene loads before starting simulation.
The ESP assigns barrier generations and checks that the labels and completed
simulation boundaries match. Pause-menu QUIT uses agreed session termination;
no new game steps are granted after a terminal decision. Video and audio refill
remain serviced while waiting, with no extra bytes on ordinary input exchanges.
A missing loader times out after 120 seconds; termination acknowledgement has
a 10-second limit. Completed results stay available even if the AVR reads late.

The game uses 61,240 flash bytes (+178), 3,834 static SRAM bytes (unchanged),
with 200 flash bytes free. The RX ring stays 32 bytes and the combat raster
stays 118 lines. The ESP image is 847,408 bytes (+1,568) with 70,096 bytes
free in its application slot; the extension adds 48 static ESP RAM bytes.

Validation: two AVR emulators matched 1,200 steps with a 90-field loading
imbalance and deliberate desync detection. A separate 909-step run returned
both players to the title through pause-menu QUIT. All 36 combat stack cases
passed (204-byte observed peak, 58-byte minimum gap), with no audio/UART
underruns/overruns. Six live local TLS/UDP scenarios passed for two/four consoles,
direct/relay paths and explicit/deferred replies. Reports are in
`build/network-client/results.json` and the firmware's
`build/services-validation.json`. These are emulator/host results; no physical
ESP was flashed or tested. Rollback and continuing after player departure are
not implemented. The current PackRom image is copied to `default/SFA2.uze`.

## SFA2 network services integrated (2026-10-20)

UZENET now negotiates the initial input delay on the ESP (maximum four frames),
reads ESP-saved player names, and checks agreed simulation state every 64 steps.
Names appear on a short card before character select. The inactive input queue
holds each name temporarily; no permanent AVR name buffer or combat HUD work is
added. The small font displays uppercase ASCII letters and digits. Setup software
can use PROFILE_SET/GET before START to save local-controller names on the ESP;
unset profiles default to PLAYER 1/2 according to assigned seats.

Checks use CRC-32 over 300 explicit simulation bytes. The ESP infers the completed
lockstep frame from its current grant, saving an AVR frame counter and four UART
bytes per check. A mismatch displays DESYNC and returns both games to the title.
The notice remains rendered through the reset wait so VSYNC cannot stall.

The current PackRom ROM is **61,062 flash / 3,834 static SRAM bytes**, leaving
**378 flash bytes** and 262 bytes for stack. These features cost **452 flash bytes
and no additional static SRAM** over the previous network build. The RX ring is
still 32 bytes; the transport/rings allocation is still 98 bytes. All 36 combat
stack scenarios passed with an observed peak of **204 bytes / 58 bytes clear**.

Two actual AVR emulator instances completed 1,200 matching game steps, negotiated
three-frame delay in the test path, read a full 24-byte saved name, recovered a
lost reply and checksum backpressure, and detected an injected mismatch on both
sides before returning to title. Raster/compositor checks and 33 native gameplay
suites pass. The three sampled offline scenes retain 59.81/60.06/55.05 rendered
FPS at 118 lines. These are emulator observations, not Internet or hardware FPS.

The matching ESP application is 845,840 bytes, with 71,664 bytes free in its OTA
slot. Saved profiles and checksum fixes add 704 flash bytes and no static ESP
extension RAM. Stock AT configuration and partitions are unchanged. Firmware is
built, not flashed. Physical Wi-Fi/PA7 validation and SFA2 rollback remain pending.

Reports: build/network-client/results.json and
C:/uzenet-master/custom-firmware/build/services-validation.json.
The validated ROM, including the appended WALK.DAT, is default/SFA2.uze.

## Optional Uzenet session services (2026-10-20)

The shared firmware now offers player names, connection/per-player status,
automatic initial delay agreement, and comparison of game-supplied state hashes.
NAME_SET writes any locally owned player seat; NAME_GET separately queries a
specific global seat. Names are session-scoped UTF-8, at most 24 bytes, with
chunked uploads and stable read snapshots. A separate reliable metadata queue
prevents unread chat from blocking these services. The existing 32-byte AVR
RX ring and 98-byte transport allocation are unchanged.

SFA2 still uses fixed two-frame lockstep and does not yet display network names
or submit hashes. The shared wrapper's automatic-delay option adds just two
flash bytes: the current ROM is **60,610 flash / 3,834 static SRAM bytes**, with
**830 flash bytes free**. PackRom concatenates WALK.DAT into default/SFA2.uze.
Both the full 15-fighter/36-scenario stack suite and 1,200 matching two-console
game steps retain the **204-byte observed peak / 58-byte free stack gap**.

The ESP application is **845,136 bytes**, with **72,368 bytes free** in its slot.
The new services add 4,512 flash bytes and 1,224 static ESP RAM bytes. AT settings
and partitions are unchanged. Native/sanitizer tests cover loss, duplicates,
reordering, direct-to-relay fallback, four players on three consoles, unread chat,
name ownership/UTF-8/snapshot reads, and deliberate checksum mismatch. Six local
TLS/UDP scenarios ran 600 steps per console; two also exercised delay negotiation,
names and state hashes. These are host/emulator checks; nothing was flashed.

Protocol: C:/uzenet-master/custom-firmware/PROTOCOL_V4.md.
Evidence: build/network-client/results.json and
C:/uzenet-master/custom-firmware/build/services-validation.json.
The earlier integration milestone follows below.

## Uzenet client integration (2026-10-20)

The title's **UZENET** entry now joins a two-console match using the custom
ESP8266 firmware in `C:/uzenet-master/custom-firmware`. Configure both modules
outside the game with the matching firmware, saved Wi-Fi/Room mutual-TLS
connection and **115200 baud, 8N1**. Each console uses its first controller.
The ESP assigns player seats; player one selects first, then player two.
SELECT cancels matchmaking; START+SELECT disconnects. Disconnect resets the
ESP through PD3 after releasing PA7, returning it to its saved AT/TCP mode.
Game rules/assets carry a compatibility hash so differing builds cannot match.

This first integration uses **lockstep**, two frames of input delay and
redundant UDP inputs. The ESP handles matching, direct UDP hole punching,
per-peer relay fallback, resend/history, input latching and pacing. Shared
audio-hold bits ensure different local announcer completion times cannot
advance READY/FIGHT or round transitions differently. The AVR still owns
gameplay and rendering. Rollback snapshots/resimulation and serverless LAN
discovery are not implemented.

There is one UART v4 protocol, with two client choices:

- `un_pad.c`: a three-byte policy wrapper that waits inside the ESP and
  delivers useful replies, with automatic UART retries.
- `um_*`: explicit control over WAIT polling, chat, prediction and replay.
  The same framing/transport serves both; up to four seats and multiple local
  controllers are supported by the shared client, while SFA2 uses two consoles.

The 98-byte transport allocation is retained: 32-byte RX ring, eight-byte TX
ring, 12-byte request workspace, four indices and 42-byte transport state.
SFA2 adds the three-byte policy and one shared-hold byte, for **102 bytes**
total. START borrows 25 bytes from the inactive input queue rather than
putting them on the stack. UART service runs during active scanlines and
blanking, with no USART interrupt. PA7 reserves a 13-byte ESP tail plus two
hardware bytes at this baud.

| Measurement | Previous offline ROM | Integrated client |
| --- | ---: | ---: |
| Flash | 60,038 | 60,608 |
| Application flash free | 1,402 | 832 |
| Static SRAM | 3,732 | 3,834 |
| Stack capacity | 364 | 262 |
| Observed peak combat stack | 191 | 204 |
| Free SRAM at observed peak | 173 | 58 |

A compact pixel loop saves **2,464 flash bytes** while retaining the same
nine clocks per pixel and SPI schedule. This pays for most of the client and
UART/game glue: the net flash increase is 570 bytes, not a claim that the
entire networking implementation is only 570 bytes. Screen height remains
118 lines. Offline render scenes with music and two SFX lanes measured
Ryu 59.55 FPS, Guy 59.55 and Zangief 54.80, with no audio underruns or SPI
deadline failures; this is not a claim of 60-Hz online hardware performance.

Validation includes:

- Two actual AVR emulator instances with the real ESP endpoint and an
  in-process peer transport: 1,200 matching game steps through selection,
  loading, versus and combat, lost-reply recovery, a fully escaped UART
  notification, the full modeled PA7 tail and disconnect.
- All 15 enabled fighters / 36 offline combat scenario groups, plus 33
  native gameplay suites. Both online and offline observed a 204-byte peak.
- 5,123 UART/raster cases with identical pixel times/colors, the compositor
  comparisons and 28 fixed-width assembly sections.
- Separate local TLS/UDP socket tests with two relayed and four direct peers,
  both explicit WAIT and deferred replies, at least 600 steps per peer.

These are emulation and host checks. The 58-byte stack margin is observed
in exercised paths, not a proof of every path. Physical UART/PA7 timing,
real Wi-Fi/NAT behavior and online responsiveness still need hardware tests.

`build/network-client/results.json` collects the evidence. The tested ROM is
published as `default/SFA2.uze`, with WALK.DAT appended by PackRom. The matching
application-only ESP image is
`C:/uzenet-master/custom-firmware/build/dist/uzebox-pa7/esp-at-un.bin`.
No ESP module or server has been flashed or deployed.

The build enables `SFA2_NET=1` by default and uses the sibling custom-firmware
checkout; `UZENET_FIRMWARE` can override its path. `SFA2_NET=0` builds without
the client. See that checkout's `client/MINIMAL.md` and `PROTOCOL_V4.md` for
the API and lifetime rules. The sections below document earlier milestones.


## Additional stack headroom before networking (2026-10-19)

This pass saves another **26 bytes of observed peak stack** and **90 bytes of
flash**, without adding static SRAM. `ThrowAt` now returns its eight-byte
record directly from AVR assembly, reusing the existing sequence scratch at
`walk_cache[176..191)`. Profile/count/frame layout assertions and AVR boundary
vectors cover the lookup. Normal and special impact records load directly
into melee scratch. Audio event processing and asset transitions keep their
temporary storage out of the main loop's permanent frame.

| Measurement | Previous build | Current game | Client retained, uncalled |
| --- | ---: | ---: | ---: |
| Flash | 60,128 | 60,038 | 61,076 |
| Application flash free | 1,312 | 1,402 | 364 |
| Static SRAM | 3,732 | 3,732 | 3,830 |
| Observed combat stack peak | 217 | 191 | 191 |
| Free SRAM at that peak | 147 | 173 | 75 |

The main loop's own frame fell from 31 to 9 bytes, melee resolution from
59 to 33, and the throw lookup from 35 to 2 (locals plus saved registers,
excluding return addresses and callees). These local savings do not add
directly to the whole-game peak: different paths now set the maximum.
Initial combat loading peaked at 181 bytes. The unchanged 98-byte client
reservation includes its 32-byte RX buffer; actual UART service, networking
callbacks and rollback remain unimplemented and must fit within the margin.

Both links passed the 15 enabled fighters / 36 combat scenario groups with
music and dual SFX. All 33 native suites passed, along with 134,068 AVR helper
comparisons and identical 324-matchup x 1,800-tick simulation traces against
the preceding build and poisoned scratch. The compositor and all 27 timed
assembly sections passed their checks. These are emulator observations,
not a proof of every reachable path or hardware validation.

The same four-second scenes at 118 rendered lines measured Ryu 59.80 FPS,
Guy 59.55, and Zangief 55.30 (221 presentations versus 222 previously).
There were no audio underruns or SPI deadline failures in those scenes.
Evidence is in `build/stack-headroom/results.json` and
`build/network-stack/headroom-{game,compact}-stack.json`. The tested offline
ROM is published to `default/SFA2.uze` with WALK.DAT appended by PackRom.
The following section records the preceding optimization pass.

## Combat stack optimization / Uzenet reservation (2026-10-19, previous pass)

The offline game now uses **105 fewer bytes of observed peak combat stack**
and **236 fewer bytes of flash**, with static SRAM unchanged. Sequence
read/profile/frame helpers and direct reaction initialization use AVR assembly.
Simulation phases release their temporaries before deeper calls; collision,
projectile, command-grab and input records reuse existing foreground scratch.
Throw profiles, damage calculation and air-motion setup avoid struct copies.
`fifo_display/combat_scratch.h` documents the layout and C size checks enforce
its boundaries. Scanout/audio interrupts do not use that workspace.

| Measurement | Before | Current game | Client retained, uncalled |
| --- | ---: | ---: | ---: |
| Flash | 60,364 | 60,128 | 61,168 |
| Application flash free | 1,076 | 1,312 | 272 |
| Static SRAM | 3,732 | 3,732 | 3,830 |
| Space available for stack | 364 | 364 | 266 |
| Observed combat stack peak | 322 | 217 | 217 |
| Free SRAM at that peak | 42 | 147 | 49 |

The 98-byte adapter still keeps 32-byte RX: 42 transport state + 32 RX +
8 TX + 4 indices + 12 request. START borrows 25 exclusive setup bytes until
its reply and any partially transmitted retry finish; they are not part of
the combat stack. The latest retention-only link adds 1,040 flash bytes,
including its synthetic all-opcode caller. Actual UART service, gameplay
networking and rollback are not integrated. The remaining 49 SRAM / 272 flash
bytes are measured margin before that integration, not its completed budget.

Both final links passed all 15 enabled fighters / 36 combat scenario groups,
including music, two SFX lanes, CPU/input motions, KO/HUD work and six command
throws. The private emulator samples committed SP after each AVR instruction,
including video/audio interrupts; a known-depth fixture rejects transient
SPH/SPL values. The initial combat load peaked at 204 bytes. These are observed
peaks, not an all-path proof or a hardware measurement. The original client
reservation overflowed; that failing trial remains historical evidence.

Validation also includes 133,936 AVR lookup/reaction comparisons, the native
regression suites, and identical 324-matchup x 1,800-tick simulation traces
against the preserved original source and poisoned shared scratch. The
compositor passed 24,576 bus-guard cases, 1,200 spans / 106,646 pixels,
5,000 row cases and 2,049 batch cases. All 27 timed assembly sections retain
their required instruction widths. The compositor test reference was updated
to account for the existing viewport clipping and old-camera banner erasure.

At the unchanged 118 rendered lines, matching four-second dual-SFX scenes
measured Ryu 59.80 -> 59.80 FPS, Guy 59.55 -> 59.55 and Zangief 55.30 -> 55.55.
No audio underruns or SPI deadline failures occurred in those scenes.

Reproduce in WSL with `tools/check_combat_helpers.py`,
`tools/check_native_gameplay.py`, `tools/build_stack_probe_emulator.py`, the
firmware repository's `tools/check_compact_avr.py --sfa2
/mnt/c/uzebox-master/demos/SFA2`, then `tools/check_network_stack.py --profile
baseline` or `--profile compact`. Native checks use retained vectors;
`--refresh-vectors` explicitly requests optional research-capture re-export.
Final evidence is in `build/stack-optimization/results.json` and
`build/network-stack/final-{game,compact}-stack.json`. The verified offline
ROM is published to `default/SFA2.uze`, with WALK.DAT appended by PackRom.

## Builds without raw captures (2026-10-18)

The game build no longer reads emulator capture folders. Its inputs are the
project/kernel sources, the original SNES ROM, mono FLAC music, WAV sound
effects, and the curated artwork/combat data in `assets/resources` (21.5 MiB).
That resource set contains lossless PNGs, stable pose IDs, recovered combat
tables, and the title announcement. `manifest.json` records its checksums and
original ROM/capture provenance. A complete ROM-only extractor is not yet
available; these recovered resources are part of the project source assets.

Run `cd default && make` for the usual firmware rebuild. It reuses existing
exports for speed, and automatically regenerates them if they are missing.
`make assets` explicitly regenerates the graphics/audio banks and intro movie.
Asset generation requires Python with NumPy/Pillow, ffmpeg, and host GCC;
firmware compilation also requires AVR GCC and PackRom. Windows can run
`tools/build_assets.py` and `tools/build_default.py` with its Python interpreter.
Keep the entire `assets` directory and the source/tool directories.

Raw SNES snapshots and traces under `build/reference-timing`, `build/ryu`,
`build/ken`, and the obsolete capture folders were removed. Development
capture/recovery tools remain available to obtain new evidence from the ROM;
their scratch output is not needed by either build target. Historical source
snapshots, reports, emulator settings/saves, and recordings were preserved.

All 103 GENH music copies were removed after verifying each retained FLAC's
decoded PCM against its original mono downmix and prior conversion checksum.
All 103 mono FLACs and all 357 WAV sound effects remain. Separate stereo masters
are no longer retained. Obsolete release ROMs, backup binaries, and GENH-derived
audio caches were also removed.

Validation: 3,331 resource checksums; capture-folder reads forbidden during
asset regeneration; 370 live-bank/metadata comparisons; successful AVR/PackRom
build from regenerated assets; normal firmware rebuild byte-identical to the
current `default/SFA2.uze`. Fresh full exports update an unused legacy title
bank/storyboard and relocate disk offsets, but all live banks and the streaming
movie match. Both builds use 60,364 bytes of flash and 3,732 bytes of static RAM.
Detailed cleanup and verification records are in `build/storage-audit`.

## Projectiles visible every frame (2026-10-18)

Active on-screen projectiles are now included in every rendered frame. The
presentation-parity visibility gate has been removed; the two-frame artwork
animation, clipping, collision and clash rules are unchanged. The AVR pixel
regression now requires 36/36 visible scenes in each player/stage case rather
than alternating visibility.

## Building from WSL with make (2026-10-18)

Run `cd default && make` to compile the firmware with native AVR GCC, pack
WALK.DAT with PackRom, verify the packed payload and write default/SFA2.uze.
This reuses build/audio-fifo for speed. Missing exports are now regenerated
from explicit resources; raw emulator captures are not required.
The WSL build was verified byte-for-byte against the existing release ROM.

`make clean` removes only default/SFA2.uze and default/build.json, preserving
emulator settings, saves and rebuild inputs. Optional overrides are PYTHON,
AVR_BIN (toolchain bin directory) and PACKROM (packer executable). Windows
can run tools/build_default.py with its Python interpreter directly. The
existing Windows toolchain paths remain the Windows defaults.

## Human jumping punches and kicks (2026-10-18)

The sequence engine previously rejected human attack presses after takeoff;
its CPU could select complete captured jumping attacks, masking the gap.
All sequence fighters now accept the six punch/kick buttons during neutral,
forward and backward jumps. The recovered attack poses and collision records
start at the captured button press (after the twelve-update jump prefix),
while height, travel and landing retain the running jump timeline. A fighter
gets one normal per jump; landing cancels any remaining attack animation.
Ryu and Ken retain their existing air-normal engine.

Native coverage includes 1,728 direction/button/timing/player combinations,
unchanged jump positions and landing poses, and real damage for each of the
six neutral-jump attacks across the sequence roster. AVR checks exercise the
physical buttons for Sagat, Charlie and Dhalsim on both pads.

Disabling GCC tree forward propagation for game.c alone reduces the AVR code
size enough to include the fix: 60,390 bytes flash (1,050 free), 3,732 bytes
static SRAM. No new buffer or static RAM was added; renderer and mixer compiler
settings are unchanged. Original attack durations and hitboxes are retained,
but jump-attack timing adaptation remains a port implementation rather than a
complete reconstruction of the original airborne state machine.

## Compact selection grid and row controls (2026-10-18)

The default 15-fighter selector now uses three complete rows of five, with no
gaps for omitted fighters. The cursor maps Sakura's stable archive ID 15 to
cell 14. Up/Down move one row, retain the column and wrap vertically, on both
players' controllers. Left/Right keep their sequential wraparound behavior.
The optional all-18 build retains three rows of six.

Ryu's mini portrait previously cropped Dhalsim's cell. Corrected Ryu, Dhalsim
and Zangief to their original SNES grid cells. Selection-only exports now
preserve the existing versus-palette metadata. Flash is 61,420 bytes (20 free);
static SRAM remains 3,732 bytes. Native tests cover every cell and vertical
direction on both pads in both roster profiles; AVR tests check all 15 cursor
positions and row wrapping.

## Two-frame stage performance experiment (2026-10-18)

Run tools/check_stage_animation.py to compare a static Ken stage with two
original captured background frames, using the existing AVR compositor.
The debugger installs source pointers and damage flags at scene boundaries;
it never patches framebuffer pixels. Controller and SD-loading costs are not
included. All cases retain the 118-line display and run the same 240-field
input schedule with CPU combat and two initial SFX requests.

Bank 63 is available: 0x3F0000..0x3FC800 holds the additional 25,600-byte
normal frame and its dark version, within 4 MB, without moving other assets.
Actual source-page integrity and over 40,000 unobscured rendered pixels per
frame were verified. Report and screenshots are in build/stage-animation/.

Static: 59.92 rendered FPS, zero repeated rasters. Two frames changing every
8 fields (~7.5 changes/s): 17.80 FPS, 168/240 repeated rasters, longest streak
5. Every 16 fields (~3.75 changes/s): 30.59 FPS, 117/240 repeats, longest
streak 4. Audio underruns and SPI deadline errors remained zero. Whole-stage
refreshes cost roughly 83-96 ms, so this experiment is not enabled in the
default ROM. Only 1,023 of 44,800 stage pixels differ: a future changed-region
repaint path could retain complete source frames without these full redraws.

## Buffered intro and title handoff (2026-10-18)

The final movie frame includes the red SINGLE MED bar and SINGLE/VERSUS/UZENET
text, copied from the runtime banner. The first interactive title matches all
18,880 pixels and all 16 palette entries. The backing page remains blank below
the logo so later menu choices can replace the default selection.

Startup silently loads the title page, UI atlas and full title announcement.
Start jumps to the final frame and plays the resident announcement; it does not
show a loading bar. Any outstanding resident assets load on entering character
select instead. Natural playback normally loads those assets in the background.

Playback starts with eight buffered frames (about 0.53 seconds). If the lead
falls below four frames, resident-sector loading stops for the rest of this
intro. Those sectors are sought past, preserving a contiguous deferred asset
tail. Traffic drops from 25 to 20 sectors per movie frame: 192,000 to 153,600
bytes/second at 15 fps, before FAT and SD command overhead. The 32-slot movie
queue can hold roughly two seconds, but the audio producer still needs regular
service (its SRAM ring covers about 25 ms). Real SD latency needs hardware
measurement; desktop card speed ratings alone do not establish SPI performance.

Flash is 61,434 bytes; static SRAM is 3,732 bytes (four more than before), with
364 bytes left before stack. Error messages and boot-copy code were compacted
to fit. Buffer-pressure validation injects a queue-depletion condition and
checks recovery and deferred assets; it is not a slow-card hardware benchmark.

## Complete title announcement and seamless artwork (2026-10-17)

The current game now includes the announcement through source frame 3960
(previously cut at 3840). The streamed intro is 855 frames / 57 seconds.
Natural playback and Start-to-skip both retain the full title call. Tests check
soundtrack EOF before handoff and exact equality of the upper 86 displayed
rows and all palette entries between the final movie frame and the title menu.
The menu choices sit below the unchanged logo; the original PRESS START and
copyright text are omitted from the movie's title portion to leave that space.
Flash remains 61,434 bytes and SRAM 3,728 bytes. Updated stream placement also
reduces measured startup to 1.53 seconds in the emulator.

## Integrated streaming intro (2026-10-17)

The current `default/SFA2.uze` now plays the streaming intro inside the game.
It presents 825 original-source frames at 160x118 and 15 fps (55 seconds), with
per-frame 16-color palettes, Saturn S150 opening music and the original title
announcement. Start jumps to the announcement; holding it does not enter select.
The title menu remains silent. PackRom includes all dependencies in the UZE.

Five resident-data sectors follow each twenty-sector movie packet. Sequential
reading avoids repeated FAT seeks and loads 1,942,314 resident bytes during the
intro: shared combat tables, announcer/misc audio, menu idles, UI, title artwork,
and select/versus music. The separate 30,312-byte title-call track loads before
playback so an immediate skip can play it. Natural playback finishes all resident
loading before the title appears; an early skip finishes only the outstanding
bytes behind the one-line progress bar. Fighters/stages still load on demand.

The intro borrows the inactive combat bounds scratch and scanline-address table;
its 32-packet SPI ring ends below the resident title. Four packets buffer before
playback. Combined disk demand is 192,000 bytes/second. The emulator measured
2.10 seconds to first display, all 825 presentations, zero dropped frames,
zero audio underruns and zero SPI collisions. Actual SD-card latency still needs
hardware testing. Immediate and late held-Start skips and all resident bytes
were checked. Selection loads in 4.33 seconds and the sampled first fight in
9.19 seconds. These times include the emulator's storage model.

Flash is 61,434/61,440 bytes (6 free), up 34 bytes from the storyboard build.
Static SRAM is 3,728 bytes, down 2, leaving 368 bytes before stack. Flash savings
come from link-time optimization, shorter ordinary calls, a project-local root
file opener for SFA2.UZE, and a smaller load-error text renderer. The kernel,
mixer and SPI timing instructions retain their widths; the audit covers 27
assembly sections. The foreground RowCore call alone relaxes by two bytes.
The load error still explicitly reports that 4 MB SPI RAM is required.

Validation tools: `tools/check_intro.py`, `tools/check_fixed_assembly.py`,
`tools/check_combat_release_emulators.py`, `tools/check_loader.py`, and the
existing native gameplay suites. Detailed release checks and measurements are
recorded in `build/audio-fifo/published.json`. Rose, Sodom and Rolento remain
omitted by the default code profile; no additional fighters were removed.

Streaming FMV experiment (2026-10-17)
======================================
Run RunFmvDemo.cmd, or load default/FMV.uze. This is a separate playback
trial; default/SFA2.uze remains the validated playable game. The trial
plays once and holds the last title image. It does not yet implement the
game's Start-to-skip transition or load the combat assets in the background.

Results in CUzeBox: all 825 frames at nominal 15 fps, 160x118, with the same
118-line raster and three-channel mixer used by the game. There were no
video starvation events, skipped pictures, missed SPI deadlines or music
underruns. Startup from reset to playback was 0.617 seconds with four frames
preloaded. The reader reaches roughly 20 frame packets/second before its
queue fills, building about four seconds of read-ahead. A deliberate
120-field pause of SD production after buffering caused no interruption.
An isolated build with 100 us added SD response latency per sector also
completed without drops or underruns. These are emulator measurements;
real SD cards and hardware remain to be tested.

Each sector-aligned frame packet is 10,240 bytes: 32-byte header including
16 DAC palette entries, 506 bytes of mono ADPCM4, six padding bytes, 9,440
bytes of packed visible pixels, and 256 padding bytes. At 15 fps the entire
stream requires 153,600 bytes/second. There is no video compression in this
baseline. The 825 records plus directory occupy 8,448,512 bytes on SD, not
in RAM. 64 reusable packet slots occupy 655,360 SPI bytes; streamed music
is accumulated in the existing stage-music address range.

The display reads queued packed pixels directly, without Row()/Span(),
fighter updates or background composition. A second scanline-pointer table
allows publishing a complete picture; the current picture stays intact
while subsequent packets load. Audio arrives interleaved with the movie
and feeds the existing SRAM-backed ADPCM decoder. The title call is part
of this stream, so the entire soundtrack no longer needs preloading.

Whole-sector reads eliminate the old 128-byte partial-sector rereads. The
local trial build generates a scheduled diskio.c from the existing driver;
shared kernel files are not edited. Each transaction starts only with enough
blanking time available, token polling stops before the raster deadline,
and failed reads are deselected and retried. The per-byte receiver is
inlined to avoid repeated call overhead. FAT chain traversal remains in
Petit FatFs. Interrupts stay enabled during SD and RAM transfers.

The standalone binary is 14,196 flash bytes and 2,543 static SRAM bytes;
these are total trial sizes, not the incremental cost of adding it to the
game. Integration still needs flash savings and reuse of inactive combat
scratch buffers. The game currently has only 40 application flash bytes
free. Original intro imagery is sampled and scaled to the Saturn opening
track duration; each output frame has its own 16-color palette.

Reproduce: tools/capture_fmv.py (after capture_intro.py), export_fmv.py,
build_fmv.py, check_fmv.py, then FMV_STALL=1 check_fmv.py. The isolated SD
latency variant uses FMV_OUT=build/fmv-delay and FMV_SD_DELAY_US=100 with
build_fmv.py; use the same FMV_OUT with check_fmv.py. publish_fmv.py checks
normal/stall reports and the PackRom attachment before copying FMV.uze.

SPI intro and reusable story scenes (2026-10-17)
================================================
Boot now plays a simplified original intro: 36 montage keyframes followed
by three title logo states. S150.flac is the one-shot Saturn OPENING track,
not title-menu music. A recovered SNES title call says Street Fighter,
Alpha, 2. Start skips the montage to that call. Holding Start cannot also
enter selection; a fresh press at the silent title does that.

The regular title page remains resident during the intro, avoiding a load
between the call and menu. The 40 page slots (39 shots plus the title)
occupy 1,024,000 bytes in the two inactive fighter graphics banks. The
160-byte script follows at sprite_offset + 40*25600. Opening music uses
the stage music slot (387,152 bytes); the title call uses 30,312 bytes of
permanent frontend music space. Select and versus music remain resident.
Selection and combat overwrite the intro pages; no combat graphics are
removed to make room. Boot loading is longer by the intro asset preload.
The emulator SD model measures 37.46 seconds for the 3,385,224-byte boot
load, 5.43 seconds for selection and 12.04 seconds for the first fight.
These are emulator loading measurements, not hardware SD benchmarks.

scenes.h reads four-byte little-endian records from SPI:
  uint16 duration_ticks; uint8 page; uint8 music;
Music 254 keeps the current track, 255 selects silence. Duration zero
returns to title. SceneStart(first_record, skip_record) can run another
script using the same banks, which provides a path for character endings.
This is a timed-image player: captions can be part of an image. Ending
assets, scrolling text and additional victory variants are not included.

tools/capture_intro.py recovers unattended original boot frames and audio.
tools/export_intro.py quantizes each shot independently and writes the
script. Source order is retained, but montage durations are stretched to
fit the Saturn track (3060 ticks); the title call lasts 240 ticks. This is
not a frame-for-frame recreation of the continuous original animation.

Boot copy triples (disk offset, SPI address, size) now live alongside the
resident audio directory. This saves flash without changing the scanout
or mixer. RecoveryInput and FighterEnabled also share emitted code.
Build: 61,400 / 61,440 flash bytes (40 free), 3,730 static SRAM bytes
(366 before stack), unchanged 118-line raster. This is 36 flash bytes less
and 3 SRAM bytes more than the previous release. Scene records share four
bytes with loader progress state because those phases never overlap. The peak address stays
within 4 MB. All images, music and scene records remain outside flash.

Super-KO flash and scrolling banner cleanup (2026-10-17)
=======================================================
Super-caused KO backdrop duration is 150 simulation ticks, up from 60
(2.5 times longer). The existing palette-only flash now cycles white,
pink and red; no additional background image or SPI storage is needed.

READY/FIGHT/KO damage tracking now includes camera changes while a banner
is present. Each affected row restores the union of the old and new world
viewports. Banner compositing is clipped to the current viewport so sliding
stripes cannot leave offscreen pixels behind. The decision is cached once
per scene, shared by the C and assembly renderers, using one SRAM byte.
check_banner_scroll.py compares all 400 pixels across the 24-row band in
53 scenes, both buffers, both scroll directions, camera extremes, entering,
stationary, departing and cleared banners, with fighters hidden to expose
all stale pixels. Gameplay and the normal/dual-audio release checks also run.

Build: 61,436 / 61,440 flash bytes (4 free), 3,727 static SRAM bytes (369
before stack). The raster remains 118 lines. No assets were repacked beyond
PackRom appending the unchanged archive to the updated firmware.

Victory audit: every fighter has one imported win sequence; alternate
victory variants were not captured. Current sequences reach their loop
within 9-121 ticks, inside the 180-tick celebration. Some intentionally hold
a final pose (Ken, Chun-Li, Guy, Zangief and others), while others loop.
See build/audio-fifo/victory-coverage.json for the per-fighter coverage.
Additional variants and a reported fighter staying idle need separate
source/behavior checks; no substitute poses were fabricated in this pass.

Title music is awaiting the user's track identification; no title.flac is
present. Select/versus music assignments are unchanged. A title track too
large for the remaining resident frontend music space can use the existing
stage-music slot while the title runs, with character-select music remaining
resident. Its duration must be known before choosing that layout.

Endings: a small scene interpreter can extend the existing presentation
script approach with load-background, play-music, show-pose/text, wait and
next-scene commands. Scripts/art can stay in the appended archive, reusing
fighter graphics RAM outside combat and the existing loading/audio paths.
Prefer replacing hard-coded frontend sequencing to adding another general
VM. Flash cost and ending asset coverage are not yet measured; no endings
or new scene VM are included in this build.

Alpha Counters and Z transition (2026-10-17)
==========================================
While grounded in blockstun, enter back, down-back, down + punch or kick.
The counter spends one super level (48 units); any strength selects that
character's punch or kick counter. Both human controllers support it.
Original controller-driven SNES traces supply the timelines, pose origins,
hurt/attack boxes, impact records and movement for all 18 fighters. The
15-character default roster still omits Rose, Sodom and Rolento.

Counter profiles 96/97 use the existing sequenced combat path. Ryu and Ken
have small additional SPI banks for those profiles; existing moves retain
their engine. Sequence directories now contain 98 profiles (392 bytes).
Dhalsim's embedded projectile pointers are relocated when banks grow.
Counter inputs currently use press edges and a fixed 17-tick step window;
original randomized parser windows, negative-edge inputs and CPU counter
choices remain follow-up work. No extra effects or voices were fabricated.

Before VS, three original BG3 Z artwork keyframes appear over black for
16 ticks each (48 total). This simplifies the continuous SNES wipe. The
existing 423-tick VS period and non-looping versus music follow it. The Z
pages use their own palette and 76,800 SPI bytes, loaded before the title.

Shared button/direction decoding and background-address selection keep
flash at 61,366 / 61,440 bytes (74 free), only 98 above the prior release.
Static SRAM remains 3,726 bytes (370 before stack), with no new buffer.
Identical normal/alternate sprite pairs share storage within fighter banks.
The resident common region ends at 2,608,448, below music at 0x280000.
Menu idle cache remains at 0x390000; UI is at 0x3ace00, permanent announcer
and KO artwork at 0x3b2000, audio directories at 0x3cd200. Framebuffers stay
at 0x3d0000/0x3e0000. Archive and loader checks verify these boundaries.
The optional all-18 code is 62,726 bytes and remains too large to publish.

Validation: check_alpha_counters.py covers both counter types/facings,
all strengths, standing/crouching guard, insufficient meter, airborne and
hitstop rejection, full recovered timelines and real strike damage.
check_alpha_counters_avr.py checks physical-pad inputs and rendered Ryu/Ken
counter sprites. check_frontend.py checks all three Z framebuffers and their
palette before VS. Existing native and AVR release checks remain required.
The default UZE is published only after those checks and PackRom validation.

Super inputs and palette pass (2026-10-17)
=========================================
Default still omits Rose, Sodom and Rolento. The published build fixes the
original five-direction endpoints for Ryu's super Tatsumaki and Adon's double
quarter-circle supers. Ryu's Shinkuu Hadouken still requires final forward,
as confirmed with controller-driven SNES captures. All seven punch chords,
three meter caps and both facings are covered by test_super_input_rules.c.

Super levels follow the original: one matching attack button gives level 1,
two together give level 2, three together give level 3, capped by available
meter. A lone heavy button does NOT select level 3. Physical punch buttons
are Y/X/L; kick buttons are B/A/R. The source also chooses level 1 when the
second/third buttons arrive after the first. No staggered-chord leniency was
added. SuperLevel now shares the repeated population-count/meter clamp.

The combat palette now samples all enabled fighters (normal and alternate
costumes) and their stages. Native RGB332 optimization reduces weighted RGB
squared error by 40.45% versus the prior one-stage/Ryu/Ken sampling. This is
a quality proxy, not a claim that every scene improves by that amount.
Title, select and VS have separate palettes, with black/red/white kept at
stable indices. The select idle cache is re-encoded from original artwork.
Palette headers occupy 16 existing bytes in each page's invisible margin;
Present reads a header at a background-identity change during blanking.
There is no extra SRAM buffer or per-pixel runtime conversion. The final
title-menu exporter preserves its palette header too.

Default flash is 61,268 / 61,440 bytes (172 free), 38 fewer than the preceding
release. Static SRAM remains 3,726 bytes (370 bytes before stack). Resident
SPI and archive sizes are unchanged; render height remains 118 lines.
The optional full roster is 62,638 bytes and still exceeds the flash limit.

Validated with 36 native reports and nine emulator checks, including actual
palette transitions. Sampled combat remains about 59.81 rendered fps at 118
lines; this is not an all-scene performance guarantee. PackRom concatenated
the data archive, and the checked ROM is published at default/SFA2.uze.
SHA-256: 00aa5e6e56f34b39ea0b513d3ae7a6581d623f45446db50623f2068b8edfe4b2

Follow-up remains: general Alpha Counters and the animated Z transition
are NOT integrated into gameplay. Successful Ryu punch/kick counter captures
confirm back, down-back, down + attack while blocking, costing 48 meter.
Their original actor/descriptor/attack records are saved in
build/recovered-combat/alpha-counter-source.json. The original BG3 Z artwork
is isolated in build/recovered-combat/z-transition; the complete wipe
choreography is not yet reproduced. Rose/Sodom unfinished branches remain
as documented below. Do not interpret these recovered assets as shipped
counter or transition behavior.

Recovered Adon endings and Sodom counter (2026-10-17)
====================================================
The default remains the 15-fighter build, omitting Rose, Sodom and Rolento.
Adon's level-three Varied Assault now accepts the original rapid punch/kick
follow-ups. Each button has its own six-edge counter and 15/12/9-update
strength timeout; the selected ending waits on the source animation gate
with a 24-update latch. Both endings use captured frames, hitboxes and impact
records in SPI RAM, keep their super classification, and charge no extra meter.
Levels one and two cannot branch. Both facing directions are tested.

The optional Sodom path now acquires Shiraha counters using the original
hurtbox/contact rules and front-facing checks. All three strengths use the
captured attacker/victim sequence, damage and release velocity, with the
12-update counter pause. Descent is checked from port jump timelines, not
unused air-special velocity state. Identical command-throw frame blocks are
shared in SPI RAM; the command bank remains within its 16-bit address range.

Default: 61,306 flash bytes / 61,440 (134 free), 3,726 static SRAM bytes
(370 before stack), unchanged 118-line renderer and audio buffers. Optional
all-18 code: 62,670 bytes, 1,230 OVER the application limit. SFA2_FULL_ROSTER=1
is currently a development/native-test configuration, not a flashable release.
Do not use the earlier full-roster size below as the current size.

Still unfinished: Rose's Soul Reflect and Soul Illusion gameplay, Sodom's
special ground-recovery branches, and his failed-counter damage multiplier.
No complete original-game parity is claimed. tools/recover_remaining_move_rules.py
records recovered ROM addresses and tables, including Rose's separate FD-bank
illusion handler, 64-record history ring and three delayed copies. Charging
objects are distinguished from the delayed fighters. The evidence lives in
build/recovered-combat/remaining-move-rules.json and build/reference-timing/.

Validation: 32 general native suites, expanded-special and final-roster suites,
and both roster configurations including Adon's endings. The final-roster
suite exercises 748 timelines, 32,190 source updates and 42 mirrored command
acquisitions/playbacks. The publication manifest records emulator checks for
the exact packed default ROM. Optional Sodom code is tested natively only.

Earlier entries describe prior builds.

Optional roster and recovered continuations (2026-10-17)
======================================================
The default firmware selects 15 fighters: Rose, Sodom and Rolento are omitted
from human selection and the single-player ladder. Stable archive IDs and
asset banks are retained for development; disk assets are not pruned. Their
dedicated command/trajectory paths are compiled out. Their grid cells are
blank and both human players skip them in either direction.

Run tools/build_fifo.py for the default build. Set SFA2_FULL_ROSTER=1 and run
that script for the full roster. Profile changes require a full asset export,
not tools/relink_fifo.py, because selection artwork also changes. Native
recovery fixtures default to all fighters; check_optional_roster.py tests both.

Implemented: Rolento's buffered second and third Patriot Circles, from the
original +01FC latch and +1F bit-4 animation gates (C1A630..C1A6D8). Sakura's
Hadouken now accepts matching punch presses for two charge extensions, from
C191BF..C19245; releases and other strengths do not count. Original continuation
frames, hitboxes and charged projectile records stay in SPI RAM.

Measured default flash: 60,866 bytes (574 free). Full-roster code: 61,430 bytes
(10 free). Static SRAM: 3,726 bytes in both. The full code size was measured by
relinking; only default-profile artwork is the current release candidate.

The requested remaining-move pass is NOT complete. Rose's Reflect and Illusion,
Sodom's counter/recovery branches, and Adon's alternate Varied Assault endings
still need implementation and validation. Source probes are retained under
build/reference-timing/*-branch-details, sakura-charge-details,
rolento-patriot-chain, and rose-objects-*.

Earlier entries describe prior builds.

Final five fighters — first playable integration (2026-10-17)
============================================================
Adon, Rose, Sakura, Sodom and Rolento expand selection and the opponent ladder
to 18 fighters. Each has original extracted portraits, stage, normal/reaction
frames, intros, victories, throws and captured special/super timelines. Mirror
matches use separate costume colors. The archive includes all 324 VS pairings;
VS indices and presentation cursors now use 16 bits where needed.

The new command-throw bank includes Rose's Soul Throw/Aura Soul Throw, Sodom's
Butsumetsu/Daikyou/Tenchuu, and Rolento's Take No Prisoner. Victim animation,
damage and release motion come from successful original captures. Rolento's
wire stores its changing reach per update. Original helper geometry and
captured windows are retained, while full conditional hit/whiff branching is
not claimed exact. Stinger and the three Delta follow-ups accept their extra
button input; knives and mines have separate captured graphics.

This is an initial playable integration, not complete move parity. Rose's
Soul Reflect projectile response and Soul Illusion duplicate-hit behavior
are still missing (their animation timelines are present). Adon's alternate
Varied Assault endings, Sakura's Hadouken charge taps, Rolento's repeated
Patriot Circle commands, and Sodom's counter/recovery branches need further
recovery. New numbered voice clips remain in the audition catalog, unassigned
until identified. Shared impact sounds and announcer calls still work.

Music now builds exclusively from FLAC. Named character intro/loop files take
precedence; unidentified tracks retain the provisional music-map assignments.
All 103 former GENH sources have verified mono FLAC equivalents recorded in
assets/music/flac-source-map.json. WAV files remain the SFX sources.

The renderer keeps 118 visible lines and the three-channel ADPCM mixer. The
common combat HUD no longer uses matchup numbers as menu discriminators;
this fixes corrupted life bars with the larger roster. Human player two now
uses human jump selection for sequence-based fighters. Music loading metadata
moved into resident SPI RAM; normal throws and command throws use separate
16-bit offset banks within the shared data archive.

Validated build: 60,924 / 61,440 flash bytes (516 free); 3,726 static SRAM
bytes (370 before stack use). These five fighters add 1,184 flash bytes and
two SRAM bytes relative to the previous 13-fighter release. Graphics remain
outside flash. WALK.DAT is 32,430,187 bytes and is appended by PackRom to the
UZE; only the required banks reside in the assumed 4 MB SPI RAM.

Validation: 34 native suites, 900 combat pixel scenes, 36 new mirrored AVR
grab acquisitions, and exact linked compositor/raster/three-channel audio
checks. New-fighter mirror scenes measure about 60 FPS except Rose: 57.4 FPS,
or 56.9 with both SFX channels active. No audio underruns or SPI deadlines
were missed. The tightest observed stack guard is 40 bytes in a Sodom grab;
these measurements are not a universal worst-case hardware guarantee.

The packaged ROM is default/SFA2.uze. Validation reports and its publication
hash are in build/audio-fifo.
Earlier entries below are historical and may describe smaller rosters.

Flash audit and shared combat/mixer code (2026-10-17)
===================================================
Published ROM: default/SFA2.uze, with unchanged WALK.DAT appended by PackRom.
Application flash: 59,740 / 61,440 bytes (1,700 free), down from 61,420.
Saved 1,680 bytes without removing fighters, moves, assets, or screen rows.
Static SRAM remains 3,724 bytes, leaving 372 bytes before stack use.

Measured 147 helper-sharing candidates across combat, frontend/render/loading,
and foreground audio, plus compiler options and simulation phase splits.
Kept shared projectile/reaction phases, pose-base calculation, six selected
helpers, and removal of the unreachable null-impact fallback in Strike.
The mixer decodes once before phase dispatch and shares its return path;
its final lookup plane omits 152 unreachable padding bytes. HSync remains
240 cycles with the same sync edge; all three decoder streams are unchanged.
Broad compiler options, LTO, and other phase splits were not adopted.

Validation: 35 native gameplay suites; 304,200 matching before/after packed
state ticks across all 169 pairings; exact linked mixer, stream, raster, and
compositor checks; emulator loading, menus, announcements, projectile pixels,
feedback, and 62 command-grab acquisition cases. Representative Ryu/Ken and
Dhalsim scenes measured 59.81 FPS; forced dual-SFX scenes measured 59.80 and
59.55 FPS. All retained 118 lines, with no audio underruns or SPI misses.
Observed untouched stack guards: frontend 90, menus 106, combat 70, dual-SFX
47, command grabs 82 bytes. The 372-byte static remainder is not spare RAM;
these tests do not establish a worst-case stack or hardware guarantee.

Audit/publication evidence: build/audio-fifo/flash-audit-checks.json and
published.json. Pre-audit sources are preserved in build/flash-audit-baseline
for tools/check_flash_equivalence.py. Previous packaged release is preserved
under build/releases/. Networking has not been added; 1,700 free bytes is
not yet a proven budget for rollback and transport.

Historical work follows; older memory figures describe earlier builds.

Combat feedback and independent fighter SFX (2026-10-17)
=======================================================
Current packaged ROM: default/SFA2.uze. PackRom appends WALK.DAT; no separate
SD data file is required. Earlier entries below are historical snapshots.

Life starts white. Damage fills red left-to-right for P1 and right-to-left
for P2.
Super level thresholds start a 32-tick white/red flash. The flash is sampled
only on that player's existing one-in-four HUD phase, including the existing
bounded HUD deferral; it does not add a HUD update pass. Level gain queues
assets/sfx/misc/super_level.wav on the fighter's own sound channel.

The scanline mixer now decodes music (4-bit ADPCM) plus two independent
2-bit SFX channels. Each fighter owns one channel for voices and effects.
Hits/blocks interrupt the defender's previous clip, using light/medium/heavy
sounds; the two heavy hit variants alternate. Dizzy starts dizzy.wav once.
A super starts super_charge.wav on the caster's channel; the character voice
takes over when the super pause exits, avoiding the supplied charge sample's
2.14-second tail delaying the move call. This ordering is a port decision;
exact original sound scheduling has not been recovered. Announcements borrow
P1's channel and retain their protected queue, with P2 independently audible.
The supplied versus.flac remains a resident one-shot before each fight.

A super-caused KO starts super_ko.wav on the attacker channel and restores
the earlier authored stationary radial backdrop for 60 logical ticks. Two
palette phases alternate every four fields without redrawing the background.
The palette is committed with the displayed buffer, and the normal stage is
restored afterward. This is the previous port effect, not recovered SNES KO
art/timing. Metered sequence actions carry an explicit super bit: ordinary
normals/specials also using G_SUPER cannot accidentally trigger this effect.
Projectiles retain the super classification after their caster recovers.

Projectile clashes subtract the smaller remaining hit count from both shots:
a normal removes one hit from a super, equal counts cancel, and the stronger
remaining shot continues. Existing clash distances/cooldowns are provisional.
Ryu/Ken Hadouken and Charlie Sonic Boom speeds were checked against captured
SNES object word +0x32: 512/640/768, or 2/2.5/3 original pixels per update.
After the established 25/32 horizontal scale these are 1.5625/1.953125/2.34375
display pixels per update. Speeds were not reduced. The narrower viewport
makes their screen-crossing time shorter. Global hitstop and source variable
scheduler behavior still differ from the original.

Both Hadouken animation frames and the alternate-presentation visibility are
verified in both slots on Ken's and Ryu's stages (144 pixel-checked scenes).
There was no missing Ken image or systematic missing draw; its pale edge has
less contrast against Ken's background. A one-pixel dark outline now fits
inside the same 24x16 sprite. SPI footprint and draw frequency are unchanged.

Memory and timing
-----------------
Application flash: 61,420 / 61,440 bytes (20 free).
Static SRAM: 3,724 / 4,096 bytes; 372 bytes before stack use.
Representative four-second Ryu/Ken and Dhalsim scenes: 59.81 FPS normally,
59.55 FPS with both SFX channels forced active. Both retained 118 lines,
with zero audio underruns and zero SPI deadline misses. These are short
emulator measurements, not a guarantee for every matchup or hardware.
Compressed rings: 192 bytes music plus 96 bytes per SFX, 384 bytes total.
The exact original ADPCM codecs are retained with transposed lookup tables.
The normal HSync mixer body takes 240 cycles (previously 224), with the same
sync edge and 62-cycle vertical-sync ABI. Video waits compensate for the
extra 16 cycles in both combat and the separate loading/error raster.
The full 118-line display remains, at 1,820 cycles/line and nine cycles/pixel.
The ISR never accesses SPI; foreground producers refill the three rings.

The permanent bank at SPI 0x250000 is 111,736 bytes: the complete 203-entry
sound directory, ten announcer clips, eleven misc clips, and the 25,600-byte
KO backdrop. It loads before the title and stays resident across fights.
All new art/samples reside in SPI RAM. The bank ends below music at 0x280000.
Sample encodes are source-hash/codec checked and normalized with headroom.
The 2-bit format is lossy, particularly for the high-pitched level chime;
announcer-manifest.json and announcer-checks.json retain quality metrics.

Validation and reproduction
---------------------------
- 35 native gameplay suites, including all existing mechanics and the new
  hit-count, super-ownership, contact/dizzy/meter event and velocity cases.
- Production audio queues with both fighter lanes, contact preemption,
  protected announcements and super-pause voice handoff.
- 864 linked mixer timing cases; complete exact decoded streams through
  ring wrap, independent starts, segment reset and end-of-sample silence.
- Pixel/timing checks for active/idle/empty/pending audio, full gameplay,
  one-line loading, fatal errors, and the assembly row/span compositor.
- AVR framebuffer checks for HUD damage fill, unchanged flash cadence,
  simultaneous SFX, both KO palette phases and normal-stage restoration.
- Frontend/results/menus/residency, original versus one-shot, stack guard,
  and representative combat benchmarks with and without forced dual SFX.

Rebuild existing exports with tools/relink_fifo.py. Full tools/build_fifo.py
also regenerates decoder LUTs, outlined projectile art and the permanent
sound/KO bank. Run tools/check_combat_release_emulators.py serially; do not
relink while emulator tests are running. tools/publish_combat_feedback.py
requires matching ROM hashes and source provenance, backs up the previous
release, then atomically replaces default/SFA2.uze. Detailed results and
measured FPS are in build/audio-fifo/published.json. These representative
emulator checks are not a full-roster or physical-hardware 60 FPS guarantee.

Resident announcers and balanced loading (2026-10-17)
====================================================
Current ROM: default/SFA2.uze, with WALK.DAT appended by PackRom.

The replacement files in assets/sfx/Announcer are now used directly.
Round calls queue round.wav followed by 1.wav, 2.wav or 3.wav. FIGHT holds
its existing banner/input lock until fight.wav finishes. KO gives the
fighter's defeat voice a short head start. Timeout plays time_over.wav;
human victories play you_win.wav (either player in local versus), ties
play draw_game.wav, and losing the single-player match plays game_over.wav.
Result calls wait for the shared voice channel. The last result tick waits
for queued announcements/current audio to finish before a round or load
transition, preventing a busy channel from cutting off the result.

Ten calls and the complete 192-entry sound directory occupy 41,798 bytes
at SPI 0x250000. They load once before the title and stay resident. Sources
are resampled to mono 15,180 Hz, adjusted individually to -18 dBFS RMS with
peak headroom, then encoded as 2-bit ADPCM. The quieter SNES FIGHT capture
gets its own boost; the louder replacements are not given the old blanket
11 dB boost. Source hashes, gain and unused files are recorded in
build/audio-fifo/announcer-manifest.json. Alternate ROUND, FINAL ROUND,
unused numerals and the unidentified PAC clip remain unassigned. The old
combined round-1/2/3 captures are no longer referenced. User WAV files are
not modified. Do not run the historical export_announcer.py over them.

Boot also loads all shared fighter tables/voices, cached select idle frames,
menu/announcement panels and both select/versus music tracks. These stay
resident across fights. Selection pages share space with fighter graphics,
so their load still happens on entering select; browsing itself loads nothing.
Fight entry loads only the selected fighter banks, stage, stage music and
versus page. The next opponent retains the player's existing fighter bank.

Measured emulator loading phases (console time; SD hardware may differ):
  Before title:    1,614,948 bytes, 17.847 seconds
  Enter select:     332,800 bytes,  4.196 seconds
  First Ryu/Ken:  1,145,038 bytes, 11.989 seconds
  Next Sagat:     1,074,786 bytes, 11.273 seconds
The first-fight load loses 1,345,873 bytes of shared data/versus music, down
from 2,490,911 bytes. The one-line progress bar and silent loading remain.
All permanent bank contents are checked before title and after each phase.

Flash: 61,438 / 61,440 bytes (2 free); static SRAM: 3,733 / 4,096.
The highest SPI address remains 4,088,832 exclusive, within the 4 MB device.
Combat remains 118 lines and select 110. Representative combat checks stay
at 59.80 FPS Ryu/Ken and 60.05 FPS Dhalsim mirror; these short emulator runs
are not a full-roster/hardware guarantee. No mixer or scanout changes.

For further announcer replacements: tools/export_announcer_bank.py, then
tools/relink_fifo.py. The incremental exporter appends/replaces only the
permanent announcer bank and retains existing archive offsets; fresh builds
omit the old five-call bank. Exporting menu panels preserves the new tail.
Validation: build/audio-fifo/announcer-checks.json, announcer-event-checks.json,
result-audio-checks.json, staged-loading-checks.json and announcer-release-checks.json.
The prior title/versus/pause work below remains included.

Title modes, two-player input and pause menu (2026-10-17)
======================================================
Current ROM: default/SFA2.uze, with WALK.DAT appended by PackRom.

Title: Up/Down selects SINGLE, VERSUS or UZENET. Left/Right on SINGLE
cycles EASY/MED/HARD; Start (or light punch/kick) confirms. MED keeps the
previous AI scheduling. EASY considers attacks every 32 ticks, MED every
16 and HARD every 8, with existing bounded overtime deferral. These are
port AI settings, not recovered SNES difficulty tables. UZENET deliberately
does nothing when confirmed.

VERSUS uses both physical pads. P1 chooses first, then P2 chooses using
the second controller. The P1/P2 tag identifies the current selector.
Both pads use the existing six-button mapping. A completed versus match
returns to character select; SINGLE retains the full opponent ladder.

Start during a fight opens BACK / QUIT and freezes simulation, including
round timer, hitstop, super startup and trajectories. The controller that
opened the menu owns Up/Down and Start/light punch/light kick confirmation.
BACK resumes, QUIT reloads the title page; music continues during pause.
Held Start cannot immediately reopen the menu. Inputs for both controllers
are captured together once per video tick, including render catch-up.

The original KO lettering is extracted from round-end-ryu/002520 BG3, made
solid red, and uses the existing alternating-row entry/exit effect during
the KO slowdown. Announcement/audio timing otherwise remains unchanged.
All 18 announcement/menu panels occupy 20,736 bytes at SPI address 0x3b0000,
loaded once on boot. Changing title choices or the P1/P2 selector needs no
SD reload. Title artwork is shortened to leave room for the three choices.
Combat stays at 118 lines; selection remains 110. No new image pixels in
flash. Superseded prototype attack-box and unreachable pose branches were
removed; recovered normal/special data and rules remain in use.

Flash: 61,302 / 61,440 bytes (138 free); static SRAM: 3,735 / 4,096.
Validation reports: build/audio-fifo/menus-checks.json, menus-native-checks.json,
menu-assets-checks.json and menus-release-checks.json.

## 2026-10-17: Throw origins, held movement at camera edges, and VS names

Upside-down throw victims were missing the original renderer's -128-source-
pixel origin bias. The old placement put Zangief's victim at y=126 (fully
floor-clipped), or y=162 before signed-byte wrapping. Applying the scaled
-91-pixel bias puts those poses at y=35 and y=71. Fourteen original SNES OAM
captures of Ryu, Ken, Guy and Zangief throws agree within one scaled pixel.
The AVR pixel test covers 1,233 throw/dizzy/KO scenes, including both of those
Zangief poses in both directions, with no audio underruns or SPI collisions.
Floor clipping remains in place for artwork that actually extends below it.

A launched opponent can extend separation to 128 pixels. The walking guard
formerly rejected *any* resulting position outside the ordinary 112-pixel
limit, including an inward step from 128 to 126. It now constrains only the
outward side of movement. Holding toward the opponent moves immediately;
holding away still respects the edge. Fifty-two native cases cover every
fighter, both slots and both directions without a new button edge.

Every VS name now uses the large italic SNES BG3 glyphs used by RYU, including
the names that previously fell back to the tiny HUD font. Names scale uniformly
to fit a 64 by 14 pixel box, inside the screen edges, and use the existing red
palette entry. VS uses the existing white entry. All 169 match pages have
verified text colors and bounds. This is an offline graphics change with no
new runtime font drawing or extra archive space.

The gameplay/renderer fixes add 46 flash bytes: 61,326 used, 114 application
bytes free. Static SRAM remains 3,713 bytes. The packed current ROM and its
embedded WALK.DAT are published together by `tools/publish_throw_camera.py`;
the preceding release is retained under `build/releases/`.

## 2026-10-17: Repeat the old front at a late publication; crop selection

Present() previously marked the renderer busy before copying back-buffer
history and rebuilding the single shared scanout descriptor table. Forcing
publication to arrive just before video reproduced five skipped video entries,
even though the old SPI framebuffer was intact. The kernel retries video
inside its active window, so these are skipped entries, not five lost fields.

History is now prepared while the old front remains available. A separate
blanking guard precedes the shared descriptor/front-pointer commit. If it is
late, the ISR draws the complete old front while foreground publication waits.
The injected-delay check now verifies all 118 old-front raster lines, unchanged
front descriptors/pixels, zero skipped video entries, and the eventual swap to
the already-completed back buffer. This proves the forced boundary case, not
the frequency or sole cause of black flashes on hardware. Across 242 linked
camera/menu cases the guarded commit takes at most 4,072 foreground cycles;
eight whole lines are reserved, with interrupts left enabled.

Selection draws 110 lines instead of 118: source rows 17 through 126. The first
rendered line moves from 73 to 80, preserving the artwork's physical position.
All 13 backgrounds, 602 resident idle frames and both cursor colors fit this
window. Every SPI/row deadline guard now follows the actual rendering start
and height. Title, versus and combat return to the full 118-line layout.

Rows() already yields between rows, and each SPI transaction has its own guard.
An unfinished back buffer remains unpublished and resumes later. Publishing a
truncated sprite would require tracking partial histories to prevent stale
pixels. No such artifact-producing fallback was added. The SPI framebuffer
and source graphics share one bus: streaming writes cannot simultaneously
fetch source pixels. Sprite blending already overlaps source-read transfers;
a different final-blend/write pipeline would need prefetched source storage.

The candidate uses 61,280 flash bytes (212 more; 160 free), with static SRAM
unchanged at 3,713 bytes. The standard short throughput protocol measures
59.80 FPS for both Ryu/Ken and Dhalsim mirror (previously 59.80/60.05). Separate
240-field traces for each still show zero repeats. The small throughput
variation is not a full-roster or hardware 60 FPS guarantee. Boundary, menu,
cycle, pixel, audio and package evidence is collected by
`tools/publish_publication_window.py` in `build/audio-fifo/published.json`.

## 2026-10-17: Row batches and a third audio-channel budget

The foreground compositor now calls Rows(), which saves the C caller's
registers once across a run of RowCore calls. It returns at the exact existing
TimeForRow boundary or at scene completion. Every SPI transfer still has its
own GraphicsBusWait guard; presentation, HUD and simulation scheduling remain
outside the batch. The single-row Row wrapper remains for asset loading.

Six identical frozen slow scenes use 2.60-3.94% fewer foreground cycles than
the bounded-deferral release. Every framebuffer hash matches. Replays start
at the public C-ABI Row/Rows entry, include audio refills, and exclude ISR,
field-wait and SPI guard time. The standard throughput protocol improves
Ryu/Ken from 59.55 to 59.80 FPS and Dhalsim mirror from 59.80 to 60.05 FPS.
Separate 240-field traces each improve from one repeated field to zero.
Their longest scenes fall from 25.66/26.13 ms to 18.19/19.30 ms, including
interrupts and waits. Live snapshot histories can differ with scheduling;
these runs do not establish a full-roster or hardware 60 FPS guarantee.
All 118 visible lines, graphics, audio and gameplay remain present.

The SRAM-ring mixer still had three inlined copies of its seek-phase decoder.
They now call the existing shared body: 67 cycles including RCALL/RET plus
seven padding cycles replaces 60 decode plus 14 padding cycles. This saves
300 flash bytes with unchanged samples and scanline timing. Together with
the 122-byte row-batch addition, flash falls by 178 bytes to 61,068, leaving
372 application bytes. Static SRAM stays at 3,713 bytes; all 128 combat
stack-guard bytes remain intact.

The second 2-bit SFX/voice channel is a feasibility design, not enabled yet.
The existing 4-bit music channel would remain. A proposed 16-line scheduler
would spread prefetch, boundary handling and decoding across more lines,
with an extra 128-byte compressed ring and eight PCM lookahead samples.
The estimated total extra SRAM is 144-160 bytes before linker alignment.
The existing 512-byte 2-bit lookup table can serve both auxiliary decoders.
At the assets' nominal 15,180 Hz, the new channel needs 3,795 compressed
bytes/second. Its 126 usable ring bytes cover 33.20 ms. A 64-byte ring has
only 62 usable bytes, or 16.34 ms, shorter than one video field with the
current refill cadence. A larger buffer helps service gaps but does not
remove the decoder's cost: at least 32 cycles/sample when packed data lives
in SRAM, plus mixing, staging and state work. Legacy seek/read bookkeeping
and disabled UART padding are candidates for the redesigned scheduler.
Every path must retain the current HSync edge and 224-cycle routine body;
the caller CALL adds four cycles. Flash fit, mixer clipping/headroom and
actual stack margin still need validation in a three-channel prototype.

Validation: 18,432 SPI-guard cases, 1,200 Span cases, 5,000 Row cases, 1,537
batch-boundary cases, six identical renderer replays, 2,048 linked mixer
sample/timing cases, 360 live combat/HUD reference comparisons, 36 projectile
scenes, frontend, announcements, one-line loading, raster/audio deadlines,
and the repeated-backlog scheduling fixture. The 33 native gameplay suites
retain current source hashes. PackRom appends WALK.DAT to default/SFA2.uze;
the prior release is preserved under build/releases/.

Implementation: fifo_display/compositor.s, main.c, mixer/stock.s.
Rebuild: tools/relink_fifo.py. Replays: SFA2_PERF_IDS=0,12 and
SFA2_REPLAY=batch with tools/check_expanded_performance.py. Deadline traces:
SFA2_TRACE=batch. Leave replay/trace unset for standard throughput.
Report and guarded publication: tools/report_row_batch.py and
tools/publish_row_batch.py. Report: build/audio-fifo/row-batch-report.html.


## 2026-10-17: Bounded CPU and HUD deferral after late rendering

Advance treats more than one queued input tick as a catch-up batch. Optional
CPU decision work and HUD snapshots may be deferred for two simulation ticks,
then a compulsory refresh runs even if another late batch arrives. A mandatory
CPU refresh anywhere in a batch also permits its HUD refresh, preventing long
batches from starving the bars. Menus, prefight, round delays and asset loads
bypass or reset the policy. Renderer height remains 118 lines.

Every queued human input still reaches GameTick/GameStep, audio events and the
normal combat simulation. The CPU holds its previous buttons during deferral;
due attack and cancel checks remain pending, then recheck current distance and
legality. The HUD retains both its cached values and four-phase polling index
while deferred, and later draws current values. Two ticks bounds the added
scheduling deferral, not wall-clock rendering latency or the existing polling
period. CPU reactions may consequently occur two ticks later.

Standard throughput is unchanged: Ryu/Ken 59.55 FPS, Dhalsim mirror 59.80 FPS.
Each separate 240-field trace still has one isolated repeated field, with no
back-to-back repeats in either the baseline or candidate. The live traces
defer two and three HUD snapshots respectively. This is bounded catch-up
relief, with no measured throughput improvement in these samples.

An injected-backlog AVR fixture verifies two deferred ticks followed by a
mandatory refresh, repeated overload without starvation, index rollover,
unchanged HUD pixels during deferral followed by an update, a tick-16 CPU
decision executed on tick 18, and prefight exemption. Its first CPU decision
prefixes cost 184, 207, 506 and 176 cycles (defer, defer, execute, defer).
These are GameTick-to-GameStep prefixes, not total combat-tick costs or a
controlled measurement of recovery from a natural renderer stall.

Flash is 61,246 bytes (+212), leaving 194 application bytes. Static SRAM is
3,713 bytes (+4), with all 128 combat stack-guard bytes retained. Validation
includes 33 native suites, 65,536 lateness patterns, 1..8-tick batches, linked
AVR scheduler/compositor tests, 360 live combat pixel/HUD comparisons, and
frontend, projectiles, announcements, one-line loading and raster/audio checks.
There are no measured input overruns, SPI collisions or audio underruns.

Implementation: fifo_display/frame_budget.h, main.c and game.c. Rebuild with
tools/relink_fifo.py. SFA2_BUDGET_PROBE=1 with SFA2_PERF_IDS=0 selects the
injected-backlog fixture in tools/check_expanded_performance.py; use
SFA2_TRACE=deferral with SFA2_PERF_IDS=0,12 for live deadline traces. Leave
both variables unset for standard throughput. Report generation and guarded
publication use tools/report_frame_budget.py and tools/publish_frame_budget.py.
The report is build/audio-fifo/frame-budget-report.html. default/SFA2.uze is
PackRom-packed with WALK.DAT appended; the prior ROM is in build/releases/.


## 2026-10-17: Shared registers and overlapped background reads

Row now preserves the C caller's registers once, then calls SpanCore with an
internal convention that retains the line and scroll offset in registers.
Only a second disjoint interval needs saving across the first span. The public
C-ABI Span wrapper remains buildable for the C Row fallback; the linker omits
it from production. The fallback build also fits, with 6 flash bytes free.

Background reads of at least nine bytes prepare the first actor during the
first eight byte transfers. Fixed calculation blocks use the SPI wait periods
for row tests, bounds lookup, clipping, vertical-flip handling and the 24-bit
graphics address. Empty actors safely drain the remaining read. Short spans
retain the ordinary path. The guard still applies to every transaction, all
interrupts remain enabled, and no additional SRAM or background bytes are used.
Framebuffer writes retain their existing implementation in this pass.

Six identical frozen scenes: shared registers save 3.4-3.9% of foreground work;
SPI overlap adds another 1.5-3.1%, for 5.2-6.4% total against the previous
assembly release. All pixel hashes match. Foreground counts include audio
refills, which can vary with entry phase/duration; ISR, field-wait and SPI
guard costs are excluded. The new read helper mixes calculation and transfer
work, so individual old/new function buckets are not directly comparable.

Standard throughput: Ryu/Ken 58.05 -> 59.55 FPS, Dhalsim mirror 59.30 -> 59.80.
Separate 240-field traces: repeated fields 3 -> 1 and 2 -> 1; p95 scene times
18.16 -> 17.45 ms and 18.21 -> 17.49 ms; maximum scene times 25.74 -> 25.66 ms
and 27.03 -> 26.13 ms. All 118 visible lines and the exact 476,840-cycle field
period remain. Live poses can differ with snapshot batching. These samples do
not prove a full-roster 60 FPS bound; hardware confirmation remains necessary.

Flash: 61,034 bytes, a net increase of 282, leaving 406 free. Static SRAM is
unchanged at 3,709 bytes. The combat probe retained all 128 stack-guard bytes.
Validation covers 18,432 linked guard cases, 1,200 linked composition cases
(including 300 around the transfer-size threshold), 5,000 linked dirty-row
cases, exact background transaction lengths, six scene replays at each stage,
360 live reference-composed combat scenes, 36 projectile scenes, frontend,
announcements, one-line loading, raster cadence and audio/SPI deadlines.
The existing 32 native gameplay suites retain current source hashes.

Implementation: fifo_display/compositor.s. Set SFA2_PIPELINED_BG=0 to retain
the shared-register renderer without transfer overlap. For the full C reference,
set SFA2_ASM_ROW=0 and SFA2_ASM_SPAN=0. Rebuild with tools/relink_fifo.py.
Replays use SFA2_PERF_IDS=0,12 and SFA2_REPLAY=pipeline; deadline tracing uses
SFA2_TRACE=pipeline. Leave replay and trace unset for standard throughput.
Report: build/audio-fifo/pipeline-report.html and pipeline-optimization-checks.json.
The published default/SFA2.uze includes WALK.DAT appended by PackRom; the prior
release is preserved under build/releases/.


## 2026-10-17: AVR assembly compositor

Row and Span now use handwritten AVR assembly. Dirty intervals, clipping and
three-byte SPI addresses stay in registers; graphics-only Read/Write/Blit
wrappers remove generic C stack frames. Every transfer retains the raster
exclusion guard. Interrupts stay enabled. All 118 visible lines, gameplay,
ADPCM mixing and graphics assets are retained.

Compared with the preceding packed-byte C release, six identical captured late
scenes use 13.9-15.8% fewer foreground cycles and produce identical framebuffer
hashes. Foreground includes phase-dependent audio refills; it excludes raster,
audio/sync ISRs, field waits and both versions of the SPI boundary guard.

Standard combat throughput: Ryu/Ken 52.80 -> 58.05 FPS; Dhalsim mirror
57.15 -> 59.30 FPS. Separate 240-field deadline traces: repeated fields
15 -> 3 and 10 -> 2, p95 scene times 26.98 -> 18.16 ms and 20.77 -> 18.21 ms,
maximum scene times 30.04 -> 25.74 ms and 29.52 -> 27.03 ms. Scene times
include interrupts and waits. Live snapshot/pose paths can change with improved
cadence; these measurements are not a full-roster worst-case bound or a locked
60 FPS claim. Idle READY/FIGHT throughput measures 60.05 FPS.

Flash: 60,752 bytes, saving 642 and leaving 688 free. Static SRAM remains
3,709 bytes; the combat probe retained all 128 tested stack-guard bytes.
Raw SPI transfers remain the largest foreground cost; the byte loops and
transparent-nibble blitter were already assembly.

Validation: 18,432 linked guard cases, 900 linked Span pixel/ABI/SPI-timing
cases, 5,000 linked Row interval/ABI cases, six frozen renderer replays,
360 live reference-composed combat scenes, 36 projectile scenes, frontend,
announcements, one-line loading and exact 476,840-cycle full-height raster.
No observed audio underruns or SPI conflicts. The 32 native gameplay suites
retain current source hashes. Real-hardware performance remains to be checked.

Implementation: fifo_display/compositor.s. The C reference implementations
remain buildable with SFA2_ASM_ROW=0 and SFA2_ASM_SPAN=0; default builds enable
both for the 128-row playable layout. Rebuild using tools/relink_fifo.py.
Reproduce the measurements with SFA2_PERF_IDS=0,12 and SFA2_REPLAY=asm or
SFA2_TRACE=asm using tools/check_expanded_performance.py; leave both unset
for standard throughput. Run emulator tests serially on memory-limited hosts.

Report: build/audio-fifo/asm-compositor-report.html; machine-readable evidence
and hashes: asm-optimization-checks.json. The packed ROM is default/SFA2.uze,
with WALK.DAT appended by PackRom and the prior release preserved.


## 2026-10-17: Worst-scene packed-byte compositor

Row and Span now clip and accumulate horizontal damage in packed-byte units
(0..200 for the 400-pixel world). Actor origins, physics, camera and sprite
metadata remain in pixels. Span alone uses O2; other compiler settings stay
unchanged. A per-row actor cache and a Span-only coordinate conversion were
measured and rejected before selecting this implementation.

Replaying six frozen late-scene snapshots produces identical framebuffer hashes,
with 4.0-6.6% less measured foreground work and 11.4-13.1% less exclusive
Row+Span work. Foreground counts exclude video/audio/sync ISRs, field waiting
and SPI boundary checks/waits. Replays restore named renderer globals and clear
the destination, so the compared pixels/poses/dirty regions are identical.
Elapsed replay time is not comparable because raster entry phases differ.

Live 240-field traces: Ryu/Ken repeated fields 18 -> 15, p95 scene elapsed
28.26 -> 26.98 ms, maximum 30.47 -> 30.04 ms. Dhalsim mirror repeats remain
10, p95 21.00 -> 20.77 ms, maximum 31.38 -> 29.52 ms. This retains all 118
visible lines. Live pose paths can differ as snapshot cadence improves;
these samples do not establish an exhaustive worst case across the roster.

Flash: 61,394 bytes, 46 bytes free. Static SRAM remains 3,709 bytes. The combat
stack-guard probe retained 107 bytes. Gameplay/audio source and timing are
unchanged. SPI work remains the largest cost in the replayed scenes.

See build/audio-fifo/tail-optimization-report.html and tail-optimization-checks.json.
Captured snapshots: scene-deadlines-{0,12}-tail-baseline.json. Reproduce replays
with SFA2_PERF_IDS=0,12 and SFA2_REPLAY=packed-o2 using
 tools/check_expanded_performance.py. Set SFA2_TRACE=tail instead for live
per-scene deadlines; leave both unset for standard throughput measurement.
The current packed ROM is default/SFA2.uze, with the previous release preserved.

## 2026-10-17: Row/Span optimization and scene deadlines

Current build retains all 118 visible lines. Row/Span now cache the scene
background, reuse unsigned sprite-row offsets and horizontal origins, use a
byte framebuffer bank, and merge dirty spans with gaps up to eight pixels.
The merge trades up to four extra background bytes for fewer transaction setups;
it is not a general reduction in total SPI byte volume.

CUzeBox profiles show roughly 7-8% lower exclusive cycles per Row/Span call.
The separate scene trace observed Ryu/Ken repeated fields dropping from 20 to
18 out of 240, with maximum elapsed scene time 30.938 -> 30.469 ms. Dhalsim
mirror stayed at 10 repeats, maximum 31.600 -> 31.384 ms. These times include
raster interrupts and waits. All observed misses were in composition. The
standard throughput runs improved 50.54 -> 50.80 and 56.30 -> 56.80 FPS.
Input boundaries differ between tracing and standard throughput, so compare
before/after within each protocol only. These samples are not a full-roster
worst-case bound. Prioritize replaying the slow scenes, large overlapping poses,
projectiles and super transitions; average FPS alone is not the target.

Report: build/audio-fifo/row-optimization-report.html; raw scene/pose/deadline
records: scene-deadlines-{0,12}-{baseline,rows}.json in that directory.
Reproduce with SFA2_PERF_IDS=0,12 and SFA2_TRACE=rows using
 tools/check_expanded_performance.py (PowerShell environment variables).
Trace labels add no ROM instructions. The debugger must clear the current
persistent breakpoint before stepping, wait for the step, then restore it.

Flash 61,262 bytes (178 free); static SRAM 3,709 bytes (387 gross stack headroom).
Validation: 360 reference-composed combat scenes, 128-byte intact stack guard,
240 exact 476,840-cycle full-height raster periods, frontend/announcements,
loading raster, zero audio underruns/SPI collisions, packed ROM CRC/dependency.
Gameplay source is unchanged; publisher verifies the existing 32 native-suite
source hashes. Published packed ROM is always default/SFA2.uze.

## Exact-cycle combat profiling (2026-10-17)

The current production ROM was profiled without firmware instrumentation using
CUzeBox PROFILE/READ_PROFILE counters. See build/audio-fifo/combat-profile-report.html
and the two combat-profile-*-baseline.json files for every executed PC, source
line totals, exclusive function costs, and disjoint cycle categories. Counts
sum to measured elapsed emulated cycles. The baseline ELF/symbol listing is
preserved beside the reports. Main renderer experiments were reverted and the
rebuilt UZE hash matches default/SFA2.uze exactly.

Reproduce in PowerShell:
  $env:SFA2_PERF_IDS='0,12'
  $env:SFA2_PROFILE='baseline'
  $env:SFA2_PERF_REPORT='profile-baseline-checks.json'
  python tools/check_expanded_performance.py
Case ordering matters: this run measured 50.54 FPS for Ryu vs Ken and 56.30 FPS
for the later Dhalsim mirror, rather than the separate fresh-process Dhalsim
measurement. Each uses right for 120 fields then down for 120 fields.

Drawing/scheduling and foreground SPI account for about 70% of non-wait
foreground work. Gameplay/other is only 2-3% of total cycles. Row and Span
are the largest C compositor hotspots. Audio and video ISR costs must remain
separate from useful foreground work; GetVsyncFlag belongs with WaitVsync.
Debug line attribution for included assembly is misleading, so categorize by
symbols. These averages do not establish worst-case per-scene latency.
The next optimization should target row/span address and bound calculations,
transfer volume, and scene deadlines rather than throttling AI or shortening
the screen. O2 hot-function experiments exceeded the flash budget and were
reverted; no performance improvement is claimed for this profiling pass.

## Striped announcements and CPU eligibility checks (2026-10-17)

READY/round and FIGHT lettering enters on alternating individual scanlines
from opposite horizontal edges. Each composed scene moves the stripes 16
pixels toward their centered position (128 pixels over eight steps). Once
the FIGHT voice/countdown lock ends, those rows move outward again. The exit
does not postpone control release. Menu changes immediately clear the effect.
This uses existing banner graphics and adds no image assets or SPI allocation.

The 160x24 announcement band is repaired only when its banner or stripe offset
changes, with separate histories for both framebuffers. Signed source clipping
handles offscreen rows. An experimental tighter damage rectangle performed
worse because its per-row arithmetic outweighed the transfer savings; the
simpler fixed band is retained. Full 118-line scanout remains enabled.

CPU hit-confirm checks now test their four-tick cadence and contact flag before
reading the SPI cancel table. Sequence-specific command adjustment only reads
fighter metadata when a special/super command exists. Decisions and simulation
are not deferred across ticks: the existing AI is small, and current range,
state and cancel eligibility must still be checked when executing a command.
More elaborate planning can be staged later without changing simulation rate.
Standalone sound-audition autoplay/cursor bookkeeping is compiled out of the
playable firmware; gameplay voices, effects, manual debug requests and music
mute remain available. Flash: 61,342 bytes; static SRAM: 3,705 bytes.

Validation includes shifted banner pixels, erased stripe backgrounds outside
fighter bounds, outward exit offsets through 128, menu/round transitions,
32 gameplay suites, raster/audio timing, and pixel-compared combat scenes.
Publish with tools/publish_striped_banners.py after current reports pass.
Measured final throughput: 58.82 presentations/sec across animated READY/FIGHT
(previous static banners: 59.74), and 56.55/sec in the Dhalsim combat workload.

## Full-height announcement performance (2026-10-17)

The adaptive crop is disabled: combat again always displays all 118 lines.
READY/FIGHT changes now damage only their 96x24 rectangle, merged with normal
fighter/effect damage, instead of repainting both complete 400x112 stages.
That reduces banner-only pixel area by about 95 percent. Background changes
still repaint the full stage, and both buffer histories track banner removal.

Framebuffer publication no longer masks interrupts: walk_busy already prevents
scanout observing partial publication, and the foreground deadline guard keeps
this operation outside active video. The previous interrupt-safe SFX startup
is retained. Loading/audio shutdown and callback changes still have their
separate synchronization requirements; this does not remove every atomic
operation in the program.

CPU decisions are skipped throughout prefight. The frozen game.tick could
otherwise repeatedly satisfy the every-16-ticks AI attack condition and generate
commands that GameStep discarded. Idle poses, announcements, and the countdown
continue updating. Combat simulation, collision, motion recognition, and AI
combat cadence are unchanged. The native frontend test verifies that the AI
random state remains unchanged throughout the prefight lock.

Measured idle READY/FIGHT throughput: 59.74 presentations/sec at full height.
The heavier Dhalsim workload remains approximately 56.55/sec. A 240-field trace
kept 118 lines throughout with exact 476,840-cycle field intervals. Flash is
61,370 bytes; static SRAM is 3,705 bytes. Reproduce with
check_announcement_performance.py, check_frontend.py, check_adaptive_video.py
(now enforcing full height), check_roster_gameplay.py, and
check_expanded_performance.py. publish_announcement_performance.py checks
current validation hashes, preserves the old ROM, and publishes the PackRom
image with its appended data to default/SFA2.uze.

## Adaptive combat raster and announcement sync (2026-10-16)

Combat defaults to 104 visible lines while foreground composition runs: six
HUD lines plus source rows 16 through the normal floor at 113 inclusive.
A completed presentation restores the normal 118-line height before waiting.
An unfinished scene leaves the shorter height for the next field. Title,
selection, and versus artwork stays full height; loading still draws one line.
Both scanout and SPI scheduling now use the requested height. Restoration waits
past the full-height tail when necessary, preventing a second raster in one
field. Composition still maintains the complete framebuffer.

A shortened field returns 14 * 1820 = 25,480 cycles (0.890 ms) to foreground
work. The matched Dhalsim workload increased from 56.55 to 56.81 presentations
per second. A separate 240-field Ryu/Ken trace used 228 full and 12 short fields,
with constant 476,840-cycle field spacing and no SPI misses/audio underruns.
This is additional catch-up capacity, not a claim of 60 rendered scenes/sec.
Pixels below the nominal floor can be clipped on shortened fields.

Sound startup previously masked interrupts across descriptor publication,
exceeding the kernel's five-cycle interrupt latency compensation. It now
prepares the inactive channel with interrupts enabled and publishes pending
last with one byte store. Only AVR-GCC's three-cycle stack-pointer updates
remain masked in AudioEffect. This removes a plausible cause of the reported
announcement blackout; confirmation on the user's display is still needed.
Audition-only played-ID bitmasks are omitted in playable builds to recover
flash; normal sound requests, IDs, selection and playback remain available.

Validation: check_adaptive_video.py; check_fifo_raster.py at 118 and 104 lines
with active/idle/empty/starting audio; check_loading_raster.py;
check_frontend.py; check_roster_gameplay.py (270 scenes);
check_expanded_performance.py. Packaging uses PackRom with WALK.DAT appended.
Flash: 61,384 / 61,440 bytes. Static SRAM: 3,705 bytes.

## Dhalsim targeting, projectile phases and victory markers (2026-10-16)

Yoga Teleport now latches the opponent position at move entry, applies the
original four target offsets (+74, -74, +160, -149 source pixels), travels
while invisible, and faces the opponent on reappearance. The original routine
uses a sixteenth of the destination displacement per travel update and performs
15 movement updates. Coordinates are scaled to the port arena and its wall/
separation limits; an invisible teleport no longer pushes or drags its target.
Evidence: C1:B0D7-B0DE, B111-B143, B266-B29D, the BF:D58D offset table,
and eight near/far executed velocity checks.

Yoga Fire now uses its captured changing hitbox, impact/damage attributes,
late speed halving, spawn offset, height, and active lifetime. Yoga Flame and
Yoga Blast use their distinct evolving boxes and heights, follow the caster,
and disappear if he is interrupted. A connected Yoga Flame switches to its
original 14-update post-contact recovery instead of completing the whiff hold.
The nine projectile timelines and 24 distinct records live in SPI RAM; reads
remain short, scanline-sized transactions. check_dhalsim_source.py compares
473 executed projectile records. check_dhalsim.py covers mirrored targeting,
moving targets, interruption, recovery, and all three Inferno hit sequences.

Yoga Inferno's original damage comes from caster hitboxes, not a traveling
projectile. Near-target source and port fixtures produce 3/8/13 hits at levels
1/2/3. These counts depend on spacing. Effect art remains simplified; the full
Inferno visual object, Yoga Strike anti-air grab, and exact projectile-clash
priorities are still separate work. Shared hitstop and arena scaling remain
port adaptations. The earlier nineteen-profile import should not be read as
a claim that every special behavior was already exact.

Win counts still update immediately for round logic, but HUD markers use a
separate display count awarded at entry to the victory animation. Timeout
winners use the same presentation path; the display count resets on a new match.

The music and fighter/stage disk directories now occupy 691 bytes at SPI
0x3C0000, loaded once at startup. Music boundary preparation runs in foreground;
the interrupt mixer accesses SRAM only. This avoids interrupting a compositor
SPI transaction. The small hardware-error font is transposed into columns,
preserving its pixels while reducing flash.

The linked floor-scroll function costs 33-38 cycles plus CALL overhead. With
the current floor starting below source line 108, there are at most 59 calls
per steady composed scene: 2,478 cycles, or 0.0866 ms. This excludes caller
setup/branching and changes in dirty-span overlap. Scanout still reads the same
80 bytes per displayed row at the same 9 cycles per pixel. See
build/audio-fifo/scroll-cost-checks.json and the matched performance reports;
the flat-scroll ROM is only a measurement fixture, never the published build.

Reproduction: capture_dhalsim_behavior.py, export_next_specials.py --dhalsim,
export_dhalsim_behavior.py, build_fifo.py, then the source/native/AVR checks.
relink_fifo.py is only for firmware edits with unchanged exported assets.

## Dhalsim, selection cursor and one-line loading (2026-10-16)

The roster now has 13 playable fighters and campaign opponents. Dhalsim uses
88 original poses, original captured normal timelines/hitboxes, reactions,
intro/victory and normal throw. Nineteen additional profiles cover three
strengths of Yoga Fire, Yoga Flame, Yoga Blast, three levels of Yoga Inferno
and Yoga Strike, and four Yoga Teleports. The sequence bank has 3,544 update
records and 97 collision records. Inputs use QCF+punch, HCB+punch/kick,
double-QCF+punch/kick, and forward/back DP with a punch/kick chord respectively.
His graphics bank is 211,242 bytes per costume. His stage is extracted from
the ROM; music uses provisional track S100/S101, pending listening confirmation.
No Dhalsim voice files were supplied, so his voice events are silent.

This remains the port's simplified effect system: Flame/Blast/Inferno share
the compact Yoga Fire artwork; the fire has two captured animation images.
Original move timelines and collision records do not imply exact original
teleport targeting, every projectile phase, or all close-normal variants.
The native invisible teleport pose 123 is retained as transparent art.

Both Zangief portrait mappings were actually Dhalsim. Zangief's large portrait
was recaptured from the menu, and his thumbnail now uses the correct source
rectangle. Dhalsim has a distinct slot. Selection names are white, the top and
bottom instruction labels are removed, and the selected thumbnail border
alternates red/white every 16 logical ticks. A tiny transparent cursor uses the
second actor slot and normal dirty-region composition; blinking does not
reload or repaint the whole background. Thirteen thumbnails fit in three rows.
All selection pages, idle frames and cursor frames remain resident while browsing.
Yellow is not reserved by this UI; the shared palette retains the prior build's
artwork slot in place of yellow.

Loading now renders a single 160-pixel row: red completed pixels on white
remaining pixels. A size-only pass plans the required banks without transferring
or changing cache identities, then progress advances from bytes actually copied.
The bar borrows 20 inactive pose-bounds bytes and makes no SPI reads in scanout.
Failures still switch to the full readable error display; 128 KB, absent RAM,
2 MB and missing-file cases pass. Loading remains silent. Emulator measurements:
title 2.278 s, selection 5.345 s, first fight 24.411 s, next opponent 11.240 s;
SD transfer time still dominates. Browsing causes zero loads, and the next-fight
loader preserves the player's bank.

Dizzy fighters now clear their prior combo/juggle/contact counts on entering
and remaining in dizzy, rather than retaining airborne hit restrictions until
idle. Sequence fighters use vulnerable idle collision shapes during dizzy
instead of a stale knockdown reaction shape. Tests cover striking a fighter
after a genuine dizzy knockdown and melee/projectile vulnerability for all
13 fighters in both slots.

All 32 native gameplay suites pass, including 38 mirrored Dhalsim command and
animation cases and 52 roster dizzy vulnerability cases. Emulator checks cover
270 combat scenes, 120 pixel-compared selection scenes, red/white blink,
monotonic loading progress, frontend audio, raster and blit timing. The Dhalsim
mirror benchmark renders 57.05 fps at 118 lines, with no audio underruns or
missed SPI deadlines. This is a short scenario measurement, not a guaranteed
frame rate. Flash: 61,306 bytes (134 free); static SRAM: 3,699 bytes. Replacing
the quadratic flash VS-offset table with an archive-base/stride calculation
makes room for the new logic. The packed dependency is 22,214,022 bytes on SD;
the highest resident SPI address remains below 4 MB.

---

## Compact HUD and throw clipping (2026-10-16)

Scanout is now **118 visible lines**, comprising a six-row HUD and all 112
fighting-area rows. Life bars are three pixels high, red on white, with no
names. The two-row super meters remain red on white, separated from life by
one black row; the 3x5 round timer sits between the bars. Four-phase widget
updates and dirty-half writes are retained. Gameplay HUD rows now start from
a local black fill instead of fetching the name template from SPI RAM.

Six fewer scanlines reclaim 10,920 AVR cycles per video field (about 0.381 ms).
Minimum emulator-measured life-bar update time fell from 1.628 to 0.611 ms;
super-meter updates fell from 0.514 to 0.403 ms. These timings include interrupts
and use the minimum of eight samples to avoid counting active-video waits as
compositing cost. Background beneath the HUD would still require extra SPI
reads and scroll-driven updates; the cached black backing remains cheaper.

Yellow DAC 63 is no longer reserved by the HUD; artwork color 102 occupies its
palette slot. All graphics were re-encoded. Background mean squared RGB error
improves on 11 stages and is unchanged on Ryu's stage. This is an objective
quantization metric, not a guarantee of every individual color's appearance.

Attached throw victims are clipped below logical row 117 (four rows below the
normal foot anchor), without changing their position, timing or collision data.
Vertically flipped victims retain the same source rows at the visible top.
This is a rendering limit, not a claim that all original throw poses and victim
trajectories have been fully recovered. Released victims and grounded KO poses
keep their existing handling. Pixel tests cover 1,145 interaction scenes,
including 120 upside-down scenes and 34 clipped scenes, in both directions.

Measured repeated fight scenarios improved from 54.49 to 55.61 rendered fps
for Birdie, 55.89 to 56.54 for Akuma, and 46.84 to 48.52 for Zangief. These
short emulator measurements are not universal averages; the port remains below
60 rendered fps in these fights. No audio underruns or missed SPI deadlines
were observed.

The title and selection header were fitted to the new scanout mapping. Loading
still draws seven lines and is silent. Flash is 61,064 bytes (376 application
bytes free); static SRAM remains 3,694 bytes. Raster, HUD, menu, frontend,
360 combat-scene, palette/archive, and audio-deadline checks pass. The 31 native
gameplay reports still match the unchanged gameplay source hashes.

---

## HUD cadence, palette and Sagat corrections (2026-10-16)

Life bars are six pixels tall instead of eight: their top and bottom border
rows were removed. The raster remains 124 lines with all 112 fighting-area rows.
Both super meters use red fill on white, with black level separators. Dropping
forced cyan DAC 248 retains artwork color 172 in the shared palette. All twelve
stages were re-encoded; mean squared RGB error decreased or stayed equal on
every stage, including reductions of 32.5% for Sagat and 35.3% for M Bison.
This is a quantization metric, not a claim of perceptually perfect colors.

HUD values now refresh in four successive scene snapshots: P1 life, P2 life,
P1 super, P2 super. Each widget is therefore sampled every four presentations;
actual HP and meter gameplay remain immediate. Character/menu changes refresh
everything immediately, and the timer/round markers retain change detection.
Only the dirty player's 80-pixel half is read, composed and written, except for
shared changes such as the timer. Minimum measured update times were 1.628 ms
for six life rows and 0.514 ms for two meter rows, versus approximately 3.644 /
1.074 ms when both halves were rebuilt. Elapsed timings include interrupts;
a batch that waits for active scanout can take longer. See hud-cost-checks.json.
A scrolling background under the HUD would need extra background reads and
camera-driven refreshes; keeping the cached black backing is cheaper.

Sagat's unescaped hold retains the captured 15 damage. The CPU could escape it
and the generic per-pulse halving reduced that to five. A new original-ROM
escape capture supplies its own 94-update animation, release at update 60,
12 damage and release velocity (426, 1281), instead of halving the 194-update
unescaped sequence (release at update 160). Other throws retain their existing
rules. Reproduce the source capture with capture_throw_probe.py --tech --fighter
sagat. Native tests cover both slots and escaped/unescaped damage explicitly.

The final Sagat resting pose remains original pose 114; its placement now uses
the original origin and viewport clipping. The previous floor clamp lifted the
entire sprite above the floor, including portions that extend behind the SNES
bottom HUD. Other fighters retain their existing placement.

Flash: 61,102 bytes (338 application bytes free). Static SRAM: 3,694 bytes.
The published ROM and validation hashes are in build/audio-fifo/published.json.

---

## Renderer work reduction (2026-10-16)

The display remains 124 lines, including all 112 fighting-area rows. The
compositor now visits only the vertical range covered by changed actors and
projectiles, including their previous positions in the buffer being updated.
Rows outside that range already contain the correct pixels. Background and
announcement changes still invalidate the entire fighting area; draw-order
changes retain the existing overlapping-sprite invalidation.

Gameplay batches can start closer to scanout, using the existing per-transfer
SPI wait guards when they cross the video boundary. The compositor/presentation
safety margin, raster kernel, music mixer and logical gameplay cadence remain
unchanged. This saves work rather than cropping or dropping displayed rows.

Flash is 60,876 bytes (564 application bytes free), up 268 bytes; static SRAM is
3,692 bytes, up two. A separate flash-table sprite blending experiment was
discarded: its small frame-rate gain did not justify another 394 flash bytes.
Matched emulator benchmarks (rendered frames per emulated second):

| Mirror fight | Previous | Optimized |
| --- | ---: | ---: |
| Birdie | 50.14 | 54.52 |
| Akuma | 53.18 | 55.65 |
| Zangief | 44.21 | 46.59 |

These short combat samples are not worst-case guarantees; the large-sprite
Zangief fight still falls well short of 60 fps. Validation provenance is in
`build/audio-fifo/published.json` and `expanded-performance-checks.json`.

---

## Throw, HUD, controls and round timer pass (2026-10-16)

The candidate uses the requested physical layout: Y / X / SL are light / medium /
heavy punch, and B / A / SR are light / medium / heavy kick. Conversion happens
once at controller capture; the historical internal G_B/G_Y/G_A/G_X constants
retain their combat meanings so motion recognition and recovered input tables
stay consistent. `GameController` documents this boundary.

Normal throws preserve the victim's entry pose until the original victim script
starts. Upside-down sprites now reflect their draw origin as well as their rows.
Attached actors bypass ordinary body separation, and release physics starts on
the next update for either player slot instead of advancing slot 1 early.
Captured throw trajectories and damage remain the existing approximations.

A 99-second timer occupies the center of the HUD. One second is 60 active logical
updates, independent of rendered frame rate. Intros, announcements, hitstop,
super pauses and round endings suspend it. At zero, greater remaining life wins;
equal life repeats the round without awarding a point. A timeout preserves HP,
clears projectiles, plays the winner's victory sequence and uses the normal
first-to-two progression. This clock is a port rule, not a recovered SNES clock.

The super meters are two pixels high instead of four. Scanout omits logical HUD
rows 14 and 15, in addition to the existing top-two-line crop: 124 visible lines,
with all 112 fighting-area rows retained. Asset coordinates remain 160 x 128.
Perspective scroll rounds symmetrically around the stage center; horizontal
scrolling still has the packed renderer's two-pixel granularity.

Renamed voice lookup covers 90 named clips, including character-selection
`decision`, intro, victory variants, throw, Psycho Crusher, Raging Demon and
teleport. Menu voices are consumed once; intro calls are staggered on the single
voice channel. Eight ambiguous clips remain unassigned: Chun-Li/Gen/Dan unknown,
Guy special1/2/3, Dan hurricane2 and Akuma stomp. The existing Dan hurricane1
assignment is retained. See `build/audio-fifo/voice-mapping-checks.json`.

Melee temporaries reuse 47 bytes of the existing loader/compositor scratch while
simulation owns it. The selected-fighter records (offset 200) and table cache
(offset 240) are untouched; scanout and audio interrupts do not use this scratch.
Flash: 60,608 bytes, leaving 832 application bytes. Static SRAM: 3,690 bytes.
Measured mirror fights: Birdie 50.14 fps, Akuma 53.18 fps, Zangief 44.21 fps
(previous measurements: 49.69 / 52.78 / 42.92). These are rendered frame rates;
input and simulation retain their queued logical updates.
Validation and the published package hash are in `build/audio-fifo/published.json`.

---

## Command-grab recovery and camera pass (2026-10-16)

Birdie now charges Bull Horn by holding two or three punches/kicks and releasing.
The original 32-count timer requires 33 held logical samples including initialization.
LP+MP / LP+HP / MP+HP / PPP select four distinct captured profiles; kick chords
select the same variants. The original travel parameters are 16, 64, 96 and 181.
Holding longer does not select a duration tier in this SNES build.

Command grabs use 15-byte SPI records containing captured acquisition windows,
facing offsets, horizontal/vertical radii and running-grab alternatives. Ground
checks use the defender's original near pushbox edge; aerial checks use actor
centers. Zangief's close suplex check and later running grab have a real gap
between their acquisition windows. No extra per-frame flash animation tables.

Akuma's Hyakki accepts punch/kick press or release during the original descending
gate. Each branch attempts its original height-specific throw, otherwise playing
the captured palm/kick continuation. Both throw scripts and all three entry
strengths are included. Simultaneous inputs preserve the original punch-grab
priority, with kick overriding only when that grab fails.

A sole hit/falling victim renders behind the other fighter. Air/standing/crouch/
ground priority still resolves other overlaps. Falling/KO fighters can shift the
camera until the grounded fighter reaches the viewport edge, without moving
that fighter's world position; the permitted fall separation is 128 pixels.

Build: 61,060 flash bytes (380 application bytes free), 3,687 static SRAM bytes.
Source evidence: `build/recovered-combat/command-rules.json`; exported grab records:
`build/audio-fifo/command-grab-source.json`. Publication and validation scope are
recorded in `build/audio-fifo/published.json`.

Remaining fidelity limits: Bull Horn travel still uses captured paths, including
an opponent-limited longest variant; dynamic original termination is not yet
ported. Hyakki strike height adaptation uses a captured continuation with a
height offset. Throw damage replays captured outcomes rather than a recovered
random-damage formula. Shared eligibility/cancel/juggle and circular-input logic
retain the existing port approximations. These changes do not deliver 60 fps.

---

# SFA2 extraction study

## Birdie, Akuma and Zangief move recovery (October 16)

The new sequence banks contain 80 executed special/super profiles (21 Birdie,
38 Akuma, 21 Zangief). Per-update poses, movement, hurt/attack boxes and pause
markers come from controller-driven SNES captures, including separate successful
command-grab and whiff recordings. The directory supports 96 profiles and 16-bit
counts, so long grab supers no longer truncate at 255 updates. Captured command
throws replay victim poses, attachment offsets, damage events and release velocity.
Normal throw escapes do not escape these command grabs.

Birdie: Bull Head, Bull Horn, both 360 throws, The Birdie and both Bull Revenger
ranges. Akuma: normal/red/air fireballs, uppercut, ground/air Tatsumaki, four
teleports, roll, base Hyakki Shu, both ground supers, air super and Raging Demon.
Zangief: SPD, Atomic Suplex/running Power Bomb, both lariats, Banishing Flat,
Final Atomic Buster and all three levels of Aerial Russian Slam. Akuma projectiles
use captured vertical speeds and multi-hit counts; effects art remains shared.

Recovery is not yet complete gameplay parity. Command-grab acquisition windows
and reach are measured approximations, not decoded original grab routines.
Bull Horn strength/hold variations and Hyakki follow-up branches still need
recovery. Circular-input recognition and the 10-update landing buffer are port
rules. Air-move height adaptation is provisional. Strike damage, cancel/juggle
eligibility and meter gain still share existing port rules; command-grab damage
is the captured case, not a recovered universal damage formula. Transitional
victim poses before the throw script preserve the opponent's entry pose.

Source tools: `capture_next_specials.py`, `next_special_data.py`,
`import_next_special_art.py`, `export_next_specials.py`, and
`export_command_grabs.py` in tools/. Captures live in build/reference-timing/;
per-move provenance is in build/recovered-combat/{fighter}.json and
build/audio-fifo/command-grab-source.json. Native and AVR regression tools are
check_next_specials.py and check_next_special_rendering.py.

Row bounds now use height-sized blocks in SPI RAM instead of 256 bytes per image.
No fighter pixel data moves into flash. Continue using the packed default/SFA2.uze;
WALK.DAT is appended by PackRom. Candidate builds remain unpublished until their
validation completes.

## Fighter layering correction (October 16)

Fighters now draw back-to-front as lying down, crouching/getting up, standing,
then airborne. Equal priorities retain slot order. Priority is sampled once
per scene; both buffer histories include the order so stationary overlaps
are repainted when it changes. Settled KO and knockdown bodies therefore
stay behind the winner regardless of player slot. Projectile layering is
unchanged. This is a visual rule for the port, not a recovered SNES priority.

Cost: 112 additional flash bytes and one SRAM byte (57,640 / 3,663 total).
The targeted overlap test checks 192 scenes, including order-only changes in
both buffers. Current validation and baseline evidence are distinguished in
build/audio-fifo/published.json.

## Twelve-fighter throws and dizzy build (October 16)

The roster adds Birdie, Akuma and Zangief, with original idle/walk/jump art,
standing/crouching/air normals, reactions, intros, victories, a normal throw,
stages and provisional music assignments. Their specials, supers and command
grabs are NOT implemented yet. Birdie voice clips have not been supplied.
Gen, Akuma and Zangief versus pages fall back to original selection portraits.

At close range, hold toward or away and press medium/heavy punch or kick to
throw. The same input within the first four simulation updates of being
grabbed attempts a defensive fall: reduced damage and airborne recovery.
This is not a separate counterthrow. One standing throw variant per fighter
uses recorded poses, attachment offsets, release timing and damage. Strengths
currently share that variant. Range (24 port pixels), eligibility/protection
and damage calculation remain simplified; victim offsets were captured
against Ryu and launch movement uses the existing reaction engine. Individual
throw variants and command grabs still need recovery.

Unblocked attacks accumulate their recovered dizzy values. Thresholds are 40
for most fighters, 34 for Akuma, 48 for Birdie and 50 for Zangief. Buildup
expires after 210 simulation updates without another hit. Crossing the
threshold forces a knockdown followed by original dizzy poses. Fresh direction
and attack presses shorten recovery; each dizzy raises the threshold by five
for that round. Blocking adds no dizzy. The shrinking guard-break gauge is
an Alpha 3 mechanic, not Alpha 2.

Source addresses: C0:A768-A792 (buildup), C0:AB69 (dizzy knockdown),
C1:C040-C048 (expiry), C1:E2B3-E304 (entry), C1:D9AB-D9D7 (recovery),
BF:A0B8 (thresholds), BF:D894 (duration table), C1:E6B0-E6D2 (defensive fall).
tools/capture_throw_probe.py records both actors at logical update C1:C02F;
tools/export_interactions.py emits the resulting 9,596-byte SPI bank.
Profiles take 14-byte reads; throw updates take 8-byte reads. This is recovered
source data, not a claim of complete engine parity.

Settled knockdowns retain their terminal sequence pose and fit the complete
sprite above the floor baseline, including Guy and Sagat. Sagat's unusual
curled pose also appears in the original SNES capture and is retained.
Thrown victims flip vertically at render time without duplicate graphics.

The 160x126 build uses 57,528 flash bytes, 3,662 static SRAM bytes and
3,651,786 allocated SPI bytes. Its highest SPI address ends at 4,088,832,
below 4 MB. Selection pages temporarily occupy the first fighter bank and
are overwritten for combat. HUD names compose two halves from 12 templates
instead of storing 144 matchup combinations. No image pixels are in flash.
The packed disk archive is 20,189,782 bytes, not all resident in SPI RAM.

Measured loads: title 132,000 bytes / 2.295 emulated seconds; selection
372,853 / 4.579 seconds; first Ryu/Ken fight 2,681,351 / 26.176 seconds;
next Sagat 1,074,786 / 10.940 seconds. Browsing performs no loads. Loading
the next opponent preserves the player bank. Returning to selection reloads
pages overwritten by combat. Hardware SD timing can differ.

Validation reports are in build/audio-fifo/*checks.json. published.json binds
checks to the packed ROM hash. All 29 native gameplay suites passed. The
interaction renderer passed 1,257 pixel-checked scenes, including 116 with
upside-down victims. tools/publish_expanded.py requires the emulator suites
before updating default/SFA2.uze.

Published validation: 33 matchups / 2,970 combat scenes, 2,160 selection scenes,
29 native suites, and the interaction/loader/audio checks all passed. Measured
rendering ranged from 44.42 to 54.07 fps in the expanded-fighter samples;
Zangief measured 46.58 fps. The smallest untouched stack guard was 34 bytes
in the roster stress test, so stack margin remains tight. No audio underruns
or missed SPI deadlines occurred. Published ROM SHA-256:
95f751f47d5b4b26fde30b57f342e1eb8be230ba05d75503f61c912e4aa932e5.

## Previous nine-fighter banked build

Loading is now staged. The title loads only its palette/background and select
music (132,000 bytes), reaching the screen in about 2.1 emulated seconds,
previously 26.6 seconds. Opening selection loads all nine background/portrait
pages plus 44,110 bytes of original idle poses, graphics and bounds (274,510
bytes total). Changing the highlighted fighter does not read SD or restart
music. The small idle cache stays at 0x390000 through the campaign.

The first confirmed fight loads shared combat tables, SFX and graphics metadata
once, then the selected player/opponent banks, stage, stage music and VS page.
Subsequent fights keep the player bank and replace only the new opponent, stage,
stage music and VS page. Returning to selection reuses its resident cache.
Measured Ryu/Ken first-fight loading is 2,385,769 bytes / 23.2 emulated seconds;
the next Sagat bank is 1,037,902 bytes / 10.5 seconds. Selection entry is about
3.5 seconds. These loads are deferred, not eliminated; SD hardware can differ.
Full-size portraits now use the verified Guy/M. Bison source selections;
small Ryu, Chun-Li, Guy and M. Bison icon mappings are also corrected.

Projectiles alternate visible and hidden rendered scenes, independently of
simulation/collision updates. Visible scenes alternate two captured images
from assets/projectile-art.json, with mirrored copies for facing. Dan's sole
captured image is duplicated until a second original image is recovered.
Swept horizontal clash checks include the release offset (also on super pause
exit), preventing close releases from crossing before an endpoint test. Shots
at different heights can pass. Super-versus-projectile durability remains
simplified: a clash removes both shots.

The frontend now loops assets/music/flac/select.flac on title/selection and
plays assets/music/flac/versus.flac once before every new opponent. The versus
screen lasts 423 video ticks (about 7.04 seconds), with the two original
portraits, recovered VS logo and names over the opponent's dimmed stage.
Gen uses the intact recovered menu portrait and a compact replacement name;
his automated VS capture was interrupted by the original screen transition.
Music stops during SD loading and restarts cleanly after a selection change.

The original pre-fight display is ROUND 1/2/3 followed by FIGHT!. The port
uses the recovered BG3 letter shapes, reduced to 96x24 pixels in solid red,
without the horizontal distortion effect. ROUND begins at tick 131 on the
first round and tick 2 on later rounds; FIGHT starts at ticks 254 and 144.
FIGHT remains visible and controls stay locked until its voice finishes
(about 0.9 seconds), removing the original long audio-wait pause.

Original SNES ROUND ONE/TWO/THREE, FIGHT and KO voices are extracted from the
supplied ROM, with isolated SPC playback and BRR source matches recorded in
assets/sfx/Announcer/sources.json. Five mono 15,180 Hz 2-bit ADPCM clips occupy
30,022 SPI bytes plus 40 descriptor bytes. An 11 dB gain boost is applied
before encoding; supplied source WAVs remain unchanged. Announcements queue behind any
current fighter voice without resetting an in-flight SFX ring-buffer fetch.
KO starts after a short defeat-voice allowance. The third-round numeral uses
original BG3 tiles 0x152..0x15d and shares round two's display schedule.

Validation includes 28 native suites, 1,620 menu scenes, and 2,160 combat scenes
across 24 matchups. Frontend checks verify select looping, one-shot versus
music, actual VS/red-banner pixels, all five announcements, voice-completion
input locks and stage-music restoration. Loading retains seven SPI-free
LOADING lines and explicit undersized-RAM errors. Both mixer volumes are zero
during SD reads, with PWM silence verified at 128, fixing the loading buzz.
Emulator reports and ROM hashes accompany build/audio-fifo/published.json.

Player-triggered recovery rolls now use back, down-back, down + punch while
falling from a knockdown, or during the first ground-contact pause. The input
is described in the [SNES manual](https://www.retrogames.cz/manualy/SNES/Street_Fighter_Alpha_2_-_SNES_-_Manual.pdf). All nine
fighters share the input rule; it accepts a command buffered within 12 gameplay
updates of landing. Light/medium/heavy punch give 22/28/34 displayed roll
updates. Rolls use the existing recovered animation and velocity, pass through
the opponent, and remain protected until their terminal pose finishes. The
manual's command is implemented; the input window, strength-dependent duration
and per-attack eligibility are provisional, not an exact SNES recovery. The
automatic roll from reaction 11 remains separate and unchanged. Normal jump
landings and KO do not accept recovery rolls.

Rendering redraws just the changed life/meter/win rows and avoids copying
unchanged sprite-row bounds between buffer histories. Current sampled mirror
fights measure 50.63/51.26/48.24/47.15 fps (Gen/Guy/Dan/Bison). Alternating
projectile visibility reduces projectile drawing work; these mixed combat
scenes do not establish an overall frame-rate improvement.
The display is now 160x126: two decorative top HUD rows are omitted, leaving
14 visible HUD rows and the existing playfield. Buffers remain 128 rows tall.
This fixed crop avoids changing screen height during play. The ADPCM mixer
and independent simulation clock remain; rendering still falls below 60 fps.

Selectable roster: Ryu, Ken, Sagat, Charlie, Chun-Li, Gen, Guy, Dan, M Bison.
The campaign visits Ken, Sagat, Ryu, Charlie, Chun-Li, Gen, Guy, Dan, then
M Bison and returns to selection. Mirror matches use the CPU's alternate
clothing colors only when both fighters are the same character. Ordinary Ken
matches use his red palette. Start opens character select; directions choose, and Start
or an attack button confirms. During a campaign, Start returns to selection.

Each opponent has its own reconstructed static SNES stage and a soundtrack
selected by assets/music-map.json. Track assignments are provisional pending
listening confirmation. Mono listening copies of all 103 supplied tracks are
in assets/music/flac; original GENH files are preserved. Change a map entry and
run tools/build_fifo.py to rebuild the embedded music archive.

The new fighters use captured normal/special/super timing, poses, and collision
records in the existing sequence engine. Gen currently uses his captured
Mantis actions; stance switching, move-specific follow-ups, throw systems,
character-specific cancel rules, and exact projectile range behavior remain
incomplete. Guy's run/flip and Gen's rising kicks use fixed captured sequences;
these are not yet interactive branching moves. Unrecovered action slots are
disabled, not substituted with another fighter's moves. Two captured supers
per new fighter are available at all three levels. These additions are a first
playable implementation, not a claim of complete original move fidelity.

New human controls (P/K use the existing three punch/kick buttons):
- Gen: repeated P, forward/down/down-forward + K; double QCF + P or double QCB + P.
- Guy: QCF + P/K, QCB + P/K; double QCF + P/K.
- Dan: QCF + P, forward/down/down-forward + P, QCB + K; double QCF + P/K.
- M Bison: charge back, forward + P/K; charge down, up + P/K;
  charge back, forward/back/forward + P/K for supers.

Banking replaces the previous all-fighters-resident arrangement. The PackRom
append contains the common data plus all fighter, stage, and soundtrack banks.
Two 512 KiB graphics slots hold the selected fighters. The current stage music
uses 0x280000; both frontend tracks stay resident at 0x340000. One 25,600-byte
VS page loads at 0x380000. All 81 matchup pages remain in the disk archive;
only the current page occupies SPI RAM. Shared tables, SFX, portraits, HUD
pages and four 1,152-byte announcement images remain resident. Each SD load
shows LOADING, discards controller samples, reloads caches and both buffers,
then starts the appropriate music before resuming gameplay.

Current allocation: 54,346 bytes flash, 3,652 bytes static AVR SRAM,
2,594,129 bytes common SPI data, up to 696,096 bytes stage music,
159,820 bytes frontend music, 25,600 bytes VS graphics and 51,200 bytes
framebuffers (3,570,955 bytes used, including the idle cache). The disk archive is 14,493,563 bytes;
that is not the resident RAM requirement. The application has 7,094 flash bytes
remaining. Graphics retain all 954 captured poses plus
mirrored/alternate copies. The banked build requires 4 MB SPI RAM, with 27,311
bytes remaining between common assets and the fixed stage-music slot.
Title startup takes about 2.1 simulated seconds. Four sampled new-fighter mirror
scenes render at 47.15-51.26 fps; this is not a worst-case guarantee. Simulation
and announcement timing continue to use the video clock independently.

The sections below record earlier development milestones and their historical
memory figures. Current machine-readable allocation is build/audio-fifo/memory.json.
The tested default package is default/SFA2.uze; experimental builds stay under build/.

## Larger character select and alternate costumes

Each selectable fighter has a regular background page with a recovered large
SNES portrait, a double-size name, five small roster icons and a live idle
preview. The five pages reuse the existing selection allocation. Portrait
sources and hashes are in assets/select-portraits/sources.json; reproduce the
capture with tools/capture_select_portraits.py.

Player one keeps the default costume; the CPU uses alternate clothing colors,
including mirror matches. These are custom shared-palette recolors, not claimed
as the original alternate palettes. Every captured pose has a precolored second
copy in SPI RAM, with identical transparency and bounds. The renderer adds a
constant address offset for player two; its pixel loop and SRAM are unchanged.
The bank adds 1,243,368 SPI bytes and 36 flash bytes. Complete assets occupy
3,792,695 bytes, leaving 205,001 bytes before the framebuffer region. Including
both framebuffers, SPI storage is 3,843,895 bytes; further fighters will require
revisiting bank allocation or loading only the selected pair.

All 26 native gameplay suites, all 15 matchups (including the three ladder
mirror matches), and raster/deadline checks passed. Every alternate image was
checked for preserved transparency and facing. Final large-portrait changes
were tested with the real menu; executable and all non-menu data are verified
byte-identical to the combat-tested build. The retained reports identify their
actual tested ROM hashes.

## Title screen and anchored knockback

Boot now displays the original ROM's title logo and stone backdrop, simplified
into a shared-palette 160x128 static screen. Its mode menu is replaced by
PRESS START. Start goes directly to character select; holding it cannot also
confirm a fighter. The title uses 25,600 additional SPI bytes and no new SRAM.

Sagat's Tiger Cannon release is processed on the frame that ends the super
pause. All three levels now create traveling, damaging projectiles in either
direction. Sagat's level-two/three supers also spend two/three meter levels.

When a hurt, launched or defeated fighter reaches the shared-screen limit, the
excess movement is removed from that fighter, rather than divided between both
fighters. The grounded opponent stays at its world position and limits midpoint
camera travel. Knockdown landing overlap also preserves that anchor; ordinary
grounded pushbox collisions retain their previous behavior.

## Five selectable fighters

Ryu, Ken, Sagat, Charlie and Chun-Li are selectable with the D-pad; Start or
an attack button begins the fight. Start during a fight returns to selection.
The CPU ladder remains Ken, Sagat, then Ryu, including mirror matches.
Portrait crops are now explicitly mapped in `assets/portraits.json`.

Charlie and Chun-Li add 95 and 109 captured poses, respectively, with original
normal/special/super animation updates, collision records, reactions, intros
and victory sequences. Labeled PS1 voices are mapped; unknown clips stay
unassigned. Graphics, sequence banks and audio remain in SPI RAM. Both selected
fighters' bank descriptors share existing loader workspace, with no increase
in static SRAM. All five banks load at boot.

The added fighters use a first-pass sequence engine. Exact original cancel
gates, human air-normal transitions and Charlie's repeated Sonic Break follow-up
inputs are unfinished. Special effects remain simplified; Kikosho has working
attack collision but no separate energy-dome graphic. Charge recognition uses
60 logical updates and a release window; it is not yet an exact recovery of the
original parser. Original animation/collision data does not imply complete
original gameplay equivalence.

Inputs are relative to facing. B/Y/L are light/medium/heavy punches; A/X/R are
light/medium/heavy kicks. Charlie: hold Back, Forward + punch for Sonic Boom;
hold Down, Up + kick for Somersault Shell. Chun-Li: half-circle forward + punch
for Kikoken, repeated kicks for Hyakuretsukyaku, hold Down then Up + kick for
Tenshokyaku, and half-circle back + kick for Senenshu. Charge supers use
Back (hold), Forward, Back, Forward + button, or Down-Back (hold), Down-Forward,
Down-Back, Up-Forward + kick. Chun-Li's Kikosho uses two quarter-circles forward
+ punch. One/two/three attack buttons select meter levels when available.

This build uses 48,404 bytes of flash (13,036 free), 3,625 bytes of static
SRAM, and 3,843,895 bytes of SPI storage including framebuffers. Adding these two
fighters and their input support cost 1,642 flash bytes in the prior release;
the title and knockback/projectile fixes add another 244 bytes. SPI memory contains 573 unique poses and 78 audio clips.
The established mixed Ryu/Ken benchmark measures 46.63 rendered updates/sec;
simulation continues through the field-paced input queue. This is not 60 fps.
Validation and the exact published-ROM hash are in `build/audio-fifo/published.json`.
The milestone sections below retain historical measurements and limitations.


The current selected ROM is always copied to `default/SFA2.uze`.
The SPI display uses PackRom to append its assets to that UZE, so no separate
`SFA2.DAT` is required at runtime. Current-ROM build scripts publish through
`tools/publish_rom.py`; benchmark candidates remain separate until selected.
The profile-specific outputs remain under `build/`.

Open [the visual report](build/extracted/report.html) for measured storage,
palette requirements, pose geometry, and analytical rendering budgets. The study
now includes flash/SPI still probes and a bootable runtime walking demo.
Run `RunWalkDemo.cmd` for the current ROM. The FIFO build now includes an early playable Ryu-versus-CPU-Ken prototype.

Assumption: a compatible 4 MiB single-bit SPI RAM chip, using the existing
command/address protocol and maximum AVR SPI clock. No additional bank-switch
penalty is included. The supplied ROM is never patched or overwritten.

## Air Tatsumaki and ordinary juggle gates: current build

Jump, then **Down, Down-Back, Back + A/X/R** for light/medium/heavy air
Tatsumaki. Kick release also works. Both fighters retain their original jump
velocity at activation; the move adds a strength-dependent horizontal boost
and changes gravity to 48/256 source pixels per logical update squared.
Forward and backward momentum are preserved. The move cannot restart itself
in mid-air or interrupt an already-started ordinary aerial attack.

This uses original 8.8 physics rather than a fixed-height profile. Recovery
was compared with 2,224 executed source snapshots covering both fighters,
three strengths, three jump directions and four activation times, including
late descent. The spin/recovery animations are stored as six compressed
profiles (96 entries). Ryu spins for 18/30/42 updates and Ken for 20/27/34;
landing interrupts the animation and takes 3-5 updates depending on which
original handler was interrupted. Mirrored momentum, negative-edge controls,
hitstop freezing and the pose/physics sequence pass native tests. Six natural
source contacts also verify air-special damage and hitstop.

Collision eligibility now distinguishes the source's airborne-hit counter
(+4E) from its consecutive-contact counter (+6C). Attacks must meet both their
animation descriptor's launch allowance and their attack record's contact
limit. Blocking clears the contact counter; a newly accepted move resets the
opponent's contact counter; recovery to neutral resets the defender's counters.
Projectiles use their separate launch gate and do not increment the melee
contact counter. The ordinary Hadouken/Shoryuken/Tatsumaki descriptors have
zero launch allowance. Ken's heavy uppercut still gets three contacts because
its first two keep the opponent grounded.

Ryu's diagonal-jump medium punch (Y) has allowance 3 and can hit an already
launched opponent; further hits stop once that allowance is exceeded. The
native suite checks 1,400 ROM-derived eligibility boundaries and collision
integration with an airborne victim. This recovers eligibility rules, not
complete original juggle trajectories: falling movement and reaction poses
still use the prototype behavior, so full original combo reproduction remains
unfinished. The fallback fall routine now preserves an airborne victim's height
instead of snapping it down to 16 pixels; the aerial medium-punch fixture gets
two, one or zero contacts as the recovered juggle limit is approached/exceeded.
Supers, throws, custom combos, dizzy and independent object hitstop are outside
this pass.

The build uses 59,566 bytes of flash (1,874 bytes free), 3,694 bytes of static
SRAM (402 bytes nominal stack headroom), and 1,111,034 bytes of SPI assets plus
51,200 bytes of framebuffers. All 222 unique fighter poses remain in SPI RAM.
Recovery tools are `tools/export_air_specials.py`, `tools/export_juggle_rules.py`
and `tools/check_air_impacts.py`; evidence is under `build/recovered-combat/`.
Publication and validation hashes are in `build/audio-fifo/published.json`.
All 25 checks pass, including 4,120 air-rendering scenes (736 clipped at the
top edge), 1,026 live-gameplay scenes and 4,200 audio fields. The completed normal
and grounded-motion rendering results are retained with byte-level equivalence
evidence for the final three-byte fall-height correction.
The standard gameplay benchmark averages 58.24 rendered updates/sec, with
zero SPI deadline misses, audio underruns and input-queue overruns. This benchmark
is the established mixed-combat sequence; air-move rendering is checked separately.

## Original special impacts and Tatsumaki: previous milestone

Grounded tornado kick (Tatsumaki) is now playable for Ryu and Ken: **Down,
Down-Back, Back + A/X/R** for light/medium/heavy, relative to facing.
The original BF:F168 QCB sequence accepts both kick press and release, shares
the recovered 10-17-update direction timeout, and can be buffered during a
normal's cancellable hitstop. DP and QCF retain priority. Air Tatsumaki is not
implemented yet.

The six Tatsumaki profiles include poses, movement, collision geometry and
contact records. Ryu's light/medium/heavy durations are 38/50/62 logical updates;
Ken's are 40/47/54. Captured hitstop is excluded from the profiles and applied
by the combat runtime. The full set now has 24 profiles, 1,276 frame records,
25 shared collision shapes and 220 unique fighter poses. Pixels remain in SPI
RAM; the profiles and combat tables currently live in flash.

Special damage now uses the original attack records, signed random variance,
low-health branches, special combo-defense banks and chip calculation. The
exporter reproduces 112 executed SNES damage/chip results, including low-health
and extended-combo fixtures, and emits 48 shared impact records. Random values
are drawn from the port's independent stream, so individual damage rolls need
not match a particular SNES playthrough.

Hadouken uses the original strength-dependent 2/2.5/3-source-pixel speeds with
fractional accumulation, fighter-specific spawn offsets, and age-dependent
attack boxes/impact records. Ryu's heavy projectile has its early knockdown
reaction for the first nine logical updates. Projectile strength remains
attached to the projectile after its owner starts another move.

Ken's heavy Shoryuken now keeps its first two contacts grounded and launches
on the third. Repeated-contact tags, distinct-hit limits, original special
pushback streams, and the measured Ken-Tatsumaki hit-reaction hurtboxes are
used. Collision heights retain original source precision instead of reversing
rounded display heights. Grounded Tatsumaki keeps a 16-display-pixel body gap,
fitted to the measured 21-source-pixel separation; this fixes the prototype's
pass-through behavior. Close fixtures reproduce one Ryu Tatsumaki hit and
1/2/3 Ken hits by strength, in both facings, without a move-specific hit cap.
Measured knockdown recoveries use 99 or 112 unpaused updates as appropriate.

Remaining approximations: projectile clash distance, expiry and artwork;
global hitstop rather than independent object pause; authored fall trajectories
and unmeasured reaction-12 recovery; a fitted Tatsumaki separation instead of
the complete source pushbox dispatcher. Full aerial juggle-counter lifecycle,
dizzy, air Tatsumaki and turbo/custom-combo modifiers remain to be recovered.

Validation and publication details are recorded in `build/audio-fifo/published.json`.
The AVR gameplay run verifies 1,026 scenes at 58.07 rendered updates/sec
(previous milestone: 58.68), with zero SPI deadline misses, audio underruns
or input-queue overruns. This is still below a steady 60 updates/sec.
All 22 checks pass, including 518 normal-rendering scenes, 2,552 special/jump
rendering scenes and 4,200 audio fields covering all 28 voice clips.
The native suite includes 24,527 source parser transitions, 112 special damage
vectors, mirrored strengths and negative edges, pause cancels, close Tatsumaki
contacts, Ken's three-hit heavy uppercut and fractional projectile travel.
The build uses 56,998 bytes of flash, 3,674 bytes of static SRAM (422 bytes
nominal stack headroom), and 1,106,962 bytes of SPI assets plus 51,200 bytes of
framebuffers. PackRom appends the data to the UZE as before.

Recovery tools: `tools/export_motion_profiles.py`,
`tools/export_special_impacts.py`, `tools/test_specials.c` and
`tools/check_special_data.py`. Source evidence and explicit recovery limits
are retained in `build/recovered-combat/special-recovery.json`.

## Original motions and jumps: previous milestone

QCF (Down, Down-Forward, Forward) and DP (Forward, Down, Down-Forward)
recognition now follows the original C6:095E-0A47 / C6:1007-106C parser.
It accepts punch presses and releases, prioritizes DP over QCF, retains
in-progress history across intervening directions and facing changes, and
samples inputs during hitstop. Each direction advance draws a 10-17-update
timeout from BF:F2E2. The distribution is original; the port uses an independent
deterministic random stream rather than the SNES global RNG sequence.
All 19,270 captured parser transitions pass the native replay.

Both fighters now use original post-update profiles for all three strengths
of Hadouken and Shoryuken: pose, vertical position, horizontal displacement,
hurt/attack boxes, and Hadouken spawn point in time. The 18 profiles include
neutral/forward/backward jumps and contain 985 frame records and 18 shared
collision shapes. Timings are logical game updates; hitstop freezes progression.
These profiles describe the ordinary zero-extra-update scheduler setting,
not turbo/custom-combo variants. Terminal poses exit to idle on the next update.

| Fighter / move | Light | Medium | Heavy |
| --- | ---: | ---: | ---: |
| Ryu Hadouken duration / spawn age | 52 / 12 | 52 / 11 | 53 / 11 |
| Ken Hadouken duration / spawn age | 52 / 14 | 53 / 14 | 54 / 14 |
| Ryu Shoryuken duration / peak lift | 46 / 26 | 57 / 49 | 68 / 81 |
| Ken Shoryuken duration / peak lift | 52 / 36 | 61 / 58 | 67 / 76 |

Durations and spawn ages above are logical updates; peak lift is display pixels.
These are isolated source profiles before contact pause or arena constraints.

The previous 36-update, 16-pixel jump has been replaced. Neutral/forward/backward
jumps occupy 53/52/54 updates and peak at 46/44/47 display pixels respectively.
Held Up repeats after landing. Attacks are disabled during grounded takeoff;
air normals use their recovered sequences during flight. Signed sprite Y
coordinates now clip tall uppercuts correctly above the viewport.

The build uses 47,892 flash bytes (+6,116) and 3,654 static SRAM bytes (+2),
leaving 442 nominal stack bytes. Motion tables account for 5,317 flash bytes.
Graphics remain in SPI RAM: 213 unique poses, including six newly recovered
jump poses, with 1,089,290 total packed asset bytes. Two display buffers use
another 51,200 bytes. The previous selected ROM is backed up under
`build/audio-fifo-before-original-motions/`.

Evidence: `tools/capture.cpp --motions [visual]`,
`tools/export_motion_profiles.py`, `build/recovered-combat/motion-recovery.json`,
`motion-profiles.json`, and `motion-pose-mapping.json`. The latter records
source-pose mappings and draw origins; recovery provenance hashes the source
traces and selected visual captures. Full captures run 7,350 fields from field
2,400; visual captures run 5,550 fields. Native integration checks all 1,970
profile updates across both facings, strengths, release edges, takeoff,
held-jump repetition, and pause behavior.

The 1,026-scene AVR gameplay test averages 58.68 rendered updates/sec,
versus 59.42 in the previous test build; it reports no missed SPI deadlines or
input queue overruns. Native queued-input replay remains identical with render
delays of one through eight ticks. The 518 normal rendering scenes, linked
motion/impact/cancel/descriptor tables, loading/error/active rasters, and the
4,200-field music/all-28-SFX test pass. Audio has no FIFO underruns.

All 1,970 jump/special frame/facing scenes also pass AVR framebuffer comparison,
including 268 negative-Y clipping cases, with zero SPI deadline misses.
The verified PackRom package is published to `default/SFA2.uze`.

Special damage, hitstop, projectile movement/collision, and multi-hit behavior
remain provisional. In particular, uppercuts still have one-contact suppression.
Tatsumaki, additional command moves, supers, throws, and original per-fighter
pause scheduling are not imported by this milestone.

## Original normal cancels: previous milestone

The ordinary grounded cancel gates for Ryu and Ken now come from the SNES ROM.
Standing light/medium punches and kicks have an eight-update special window;
standing heavy punches/kicks have two. All six crouching normals have eight.
The window starts at normal initialization and freezes during hitstop. It does
not require contact, so early startup/whiff cancels are possible. Air normals
cannot use this grounded cancel path. An accepted special during hitstop remains
latched until the pause ends, even if another command arrives meanwhile.

Standing light punch, crouching light punch, and crouching light kick have
rapid-chain entries. During those entries, a fresh same-strength attack press
can select another punch or kick, including a change of posture. Terminal
entries cannot chain. The selected normal initializes on the following unfrozen
update, matching the original handler. Normal button presses wholly inside
hitstop are not queued as chains. The separate ordinary contact-chain matrices
are zero for both fighters; arbitrary light-to-medium-to-heavy chains are not
added. Simultaneous normal buttons use the original LP/MP/HP/LK/MK/HK priority.

Recovery spans 2,016 controlled fixtures (both fighters, 12 grounded normals,
whiff/hit/block, four follow-ups, seven input offsets). It checks 42,644 original
CPU gate returns, including 766 usable normal-age/input vectors and 46 accepted
rapid-chain transitions. Offset-zero motion fixtures are neutral-special
controls, not normal cancels. Native integration also checks 7,462 cancel/chain
boundaries, both target postures, hitstop latching, and interrupted chains.
Evidence and regeneration tools: `tools/capture.cpp --cancels [offset]`,
`tools/export_cancels.py`, `build/recovered-combat/cancel-recovery.json`,
`tools/test_original_cancels.c`, and `tools/check_cancel_data.py`. The capture
sweep uses offsets 0/2/4/8/14/20/28 with 16,800 fields, starting at field 2,400.

The build uses 41,776 flash bytes (+354) and 3,652 static SRAM bytes (+2), leaving
444 nominal stack bytes. The cancel-window table is only 12 flash bytes; the
normal chain flags already live in the imported animation entries. SPI assets
remain 1,077,074 bytes. The previous ROM is backed up under
`build/audio-fifo-before-original-cancels/`.

AVR validation passed all 518 normal entry/facing scenes and 1,026 gameplay
scenes, averaging 59.42 rendered updates/sec with zero SPI deadline misses or
input overruns. The 4,200-field music-loop test exercised all 28 SFX with no
music/SFX underruns. Loading/error/active rasters and linked tables passed.

These are recovered cancel eligibility and transition rules. Exact motion
recognition/negative edge, special-move timing and damage, command normals,
throws, custom combos, movement, and per-fighter pause behavior still need work
before complete combo sequences can match the original.

## Earlier milestone: original normal impacts

Ryu and Ken's 48 basic normal variants now use recovered impact data as well as
original animation durations and boxes. Damage follows the original table path
for these two fighters at the default damage setting and level-16 modifiers:
base damage, per-attack random variation, low-attacker-health variation,
combo reduction, and low-defender-health defense. Normal attacks do no chip.
Health starts at the original 144 points, with the top HUD scaled accordingly.

Grounded light/medium/heavy normals load 10/12/14 attacker pause ticks. Measured
contact-to-recovery intervals (including pause and defender transition states)
are 25/32/38 logical ticks on ordinary hits and 24/31/37 on blocks. Aerial normals
load 8/10/12 pause ticks and override reaction strength to light. The defender's
extra pause/transition ticks are included in its recovery counter; these numbers
are not just animation durations or video screenshot counts.

Per-entry contact IDs now allow the two contacts in standing medium kicks while
preventing a held active box from hitting repeatedly. Crouching heavy kicks use
the original knockdown reaction; the fall/get-up movement remains provisional.

Recovery evidence covers every normal variant on hit and block for both fighters,
plus controlled low-health and combo fixtures. It verifies 282 original contacts,
564 pause counters, 141 actual CPU damage subtractions, and 252 logical reaction
intervals. Native gameplay matches 126 grounded recovery intervals and passes
both medium-kick contacts, sweep, collision, movement, cancel, and input-queue
regressions. The source and checks are in `tools/export_impacts.py`,
`fifo_display/normal_impact.h`, `tools/test_original_impacts.c`, and
`build/recovered-combat/impact-recovery.json`. Regenerate with
`tools/export_impacts.py`, then run `tools/check_native_gameplay.py` before the
usual AVR build/render/audio checks.

The build uses 41,422 bytes of flash (+2,618) and 3,650 bytes of static SRAM (+3).
The recovered impact tables themselves occupy 1,526 flash bytes. There are 446
nominal bytes left for stack, not a measured worst-case margin. The SPI payload
is unchanged at 1,077,074 bytes; all artwork and audio remain in SPI RAM.
The prior selected build is saved under `build/audio-fifo-before-original-impacts/`.

Final AVR validation averaged **59.42 rendered updates/sec** over 1,026 scenes,
with 143,360 direct video pixels checked and zero SPI deadline misses or input
overruns. All 518 normal entry/facing renderings passed. The full 4,200-field
music-loop run exercised all 28 clips with zero music/SFX underruns.
`tools/check_impact_data.py` also verifies all 1,526 impact-table bytes in the
linked AVR flash image.

Remaining differences: the port uses its own deterministic random sequence;
original lookup-table distributions are preserved, but the complete original
random stream is not synchronized. Damage settings beyond the captured default,
custom combos, counter modifiers, dizzy, original cancels and movement still need
recovery. Global hitstop still merges asymmetric trades and pauses projectiles;
per-fighter pause behavior outside ordinary normal contacts is not yet faithful.
Special-move damage/reactions and knockdown recovery remain prototype rules.

## Earlier milestone: original basic normals

All 48 basic normal variants now use recovered per-entry durations, attack and
hurt boxes, and sprite origins: six standing, six crouching, six neutral-jump,
and six directional-jump attacks for each fighter. Timing advances on queued
video ticks independently of rendering. This imports the basic normal sequences;
command normals, throws, and original turbo/hardware slowdown are not included.

Controls use B/Y/L for light/medium/heavy punches and A/X/R for kicks. Hold Down
for crouching normals; the jump direction at takeoff selects the air variant.
Motion specials accept any punch button. Testing shortcuts are Select+Y for a
fireball and Select+X for an uppercut (pressing Select also toggles music).

The tables contain 259 entries and 70 shared box shapes, using 2,424 flash bytes.
One missing Ken pose was extracted; the SPI artwork library now has 207 poses.
Stable collision-dispatch traces matched all 1,522 sampled records, resolving
apparent descriptor overrides in asynchronous video snapshots. Sprite anchors
come from the original draw calls and matching opaque pixels. Original box
coordinates retain strict edge-contact rules; world/display conversion and
packed pixel-pair placement still introduce quantization.

Validation passed 26,418 independent source-box collision integration cases,
all 48 move selections, and all 24 grounded sequences/exits. Actual AVR checks
verified all 518 entry/facing render combinations, followed by 1,026 gameplay
scenes and 143,360 direct DAC pixels. The gameplay workload averaged **59.36
rendered scene updates/sec**, with zero SPI deadline misses, audio underruns,
or input queue overruns (queue peak 2 of 8). This is a workload measurement,
not a guarantee of 60 unique frames every second. The full music-loop test also
passed with all 28 SFX exercised.

The current build uses **38,804 bytes of flash** (+3,132) and **3,647 bytes of
static SRAM** (+2), leaving 449 nominal bytes for stack (not a measured stack
margin). Its appended SPI payload is **1,077,074 bytes** (+3,552). Graphics and
audio remain in SPI RAM. The previous selected build is retained in
`build/audio-fifo-before-all-normals/`.

Damage, stun, hitstop, cancels, guard rules, jump movement, special-move boxes,
and multi-hit behavior still use prototype rules. These imported normals do
not yet reproduce the complete original combat system. Normal/neutral hurt
shapes are recovered; unrelated action-state hurt regions still use fallbacks.

Recovery: `tools/export_normals.py`; native regression and collision reference:
`tools/check_native_gameplay.py`; build: `tools/build_fifo.py`; AVR validation:
`tools/check_frame_descriptors.py`, `tools/check_normal_rendering.py`,
`tools/check_gameplay_emulator.py`, `tools/check_fifo_playback.py`, and
`tools/check_loading_raster.py`. Evidence is under `build/recovered-combat/`
and `build/audio-fifo/`. The sections below retain earlier milestone details.

## Earlier milestone: first original normal in playable gameplay

Ryu and Ken's standing punch now uses the recovered first standing Y-normal
entry durations (3,2,2,4), followed by the terminal entry and next-dispatch
exit. The prototype B control selects this move. The first attack record is
active on dispatch 4 after initialization on dispatch 1. Neutral/normal
hurtboxes and the normal attack box use original coordinates, including
strict edge contact and facing mirroring. Damage, hit/block pause, cancels,
other moves, and hurt regions for other actions remain authored prototype
rules. This is an incremental import, not complete original combat behavior.

`tools/recover_origins_clock.py` checks 512 original fighter drawing calls and
matches every opaque pixel in six normal/neutral crops against our existing
library. The fighter-specific renderer (C0:5C47-5C79) subtracts a 64-pixel
layout bias; undoing that bias yields the shared world origin. Its ADC carry
is significant: these zero-offset fixtures produce worldY + cameraY - 47,
not -48. Cropped poses 1/2/3 now retain their recovered horizontal anchors,
mirrored around the same fighter origin instead of independently centered.
Vertical placement retains the existing floor baseline. Other pose anchors
remain provisional. Existing movement is still stored in display pixels;
conversion to original collision units introduces at most one source pixel
of quantization, and packed rendering rounds placement to pixel pairs.

The task trace shows double-update work extending across a video interrupt:
25 of the 256 traced iterations cross the NMI counter boundary before returning
to C0:2A32. All 256 then call the unconditional C0:014D cooperative one-pass
wait. This establishes workload spill in the captured scene, not a separate
combat skip mask or a universal slowdown formula. The port starts with the
original raw speed 0 (no extra updates), one simulation update per queued
video tick. Rendering can hold a picture while simulation catches up from
ordered input samples; it does not multiply speed by the original turbo mask.
Other speed settings and SNES hardware slowdown replication are deferred.

The selected packed ROM in `default/SFA2.uze` passed 1,026 gameplay scenes,
143,360 sampled DAC pixels,
270 linked descriptors, raster/loading/error checks, and native original-normal,
combat, and input-queue regressions. The 600-tick replay is identical for
render delays of 1 through 8 ticks. Measured rendering averaged 59.533 scene
updates/sec with zero SPI deadline misses and zero input queue overruns (peak
2 samples). This is an emulator scene rate, not a promise of a new picture on
every field or a physical-hardware measurement.

A 4,200-field playback run completed a music loop and all 28 SFX with zero
music/SFX underruns and zero SPI deadline misses.

Flash is 35,672 bytes (+830); static SRAM remains 3,645 bytes, leaving 451 bytes
nominally for stack. SPI payload remains 1,073,522 bytes. Graphics are still
external. PackRom appends the payload to the UZE. The previous selected build
is backed up under `build/audio-fifo-before-original-normal`.

Reproduce the recovery and candidate checks with:

```powershell
& $py tools/recover_origins_clock.py
& $py tools/check_native_gameplay.py
& $py tools/build_fifo.py
& $py tools/check_frame_descriptors.py
& $py tools/check_gameplay_emulator.py
& $py tools/check_fifo_playback.py
```

Recovery evidence is in `build/recovered-combat/origins-clock-checks.json`
and `origins-clock-disassembly.txt`. Candidate checks are in
`build/audio-fifo`; `published.json` identifies the selected ROM and checks.

## Recovered normal speed scheduler

The original normal-speed routine is C0:6362-6393. RAM 00F4 is a BYTE
OFFSET into the 16-bit mask table at BF:BBA6 (ROM 1FBBA6), including odd
values. RAM 1BA2 visits byte offsets 0,2,...20 in the 11-bit phase table
BF:D667. A selected bit sets RAM 1BA1; the NEXT outer iteration repeats
combat dispatch C1:BD2C through C0:2B45-2B4D and clears the request.
The alternate scheduler entry with a pending request clears it and increments
RAM 1A97 without advancing the phase. Configuration table BF:B222 contains
raw offsets 0,7,10; menu labels have not been decoded.

| Raw configuration value | Mask | Extra updates per 11 logical iterations |
|---|---|---|
| 0 | 0000 | 0 |
| 7 | A500 (effective 0500) | 2 |
| 10 | 01A5 | 5 |

`tools/check_original_scheduler.py` checks six 600-field instruction traces,
including three synthetic coverage values (2,6,20). It verifies mask reads,
phase changes, repeat dispatches, and the request carried to the next
iteration, excluding explicit fixture save-state restores. Each capture has
600 combat dispatches, but nonzero speeds distribute these across zero-,
one-, and two-dispatch fields. At raw 7 the counts are 88,424,88 respectively.
This does NOT establish why the original misses those fields, nor justify
multiplying the Uzebox video tick by 13/11. Slow-motion/freeze gates at 1B9C
and 1D78 and the complete cooperative task/video wait behavior remain outside
this normal-mask model.

`fifo_display/original_rules.h` now contains the portable scheduler, original
normal-entry countdown, and strict original-coordinate overlap primitives.
`tools/export_original_normal.py` generates `original_normal_data.h`: both
fighters' first standing Y-normal entries and shared attack/hurt geometry,
68 bytes of data in AVR PROGMEM. Durations are 3,2,2,4 followed by a terminal
entry; these are interpreter ticks, NOT an independently verified complete
startup/active/recovery table. Terminal action handling and animation branch
scripts still belong to the fighter state machine. Original pose IDs are not
the cropped artwork indices used by the current renderer.

Validation: `tools/check_original_rules.py` builds/runs the native C verifier
against 3,330 scheduler vectors (2,868 traced decisions plus 462 exhaustive
mask/phase/pending combinations), 66 original normal timer transitions, and
636 original collision comparisons. It also compiles PROGMEM access and all
primitives with the ATmega644 compiler under -Wall -Wextra -Werror. Reports,
vectors, and source/evidence hashes are in `build/recovered-combat`, notably
`scheduler-checks.json` and `native-rules-checks.json`.

At this earlier recovery milestone the modules were not connected to gameplay.
The first-normal integration above supersedes that status. Remaining moves need each cropped
pose's original fighter origin (the current renderer centers/bottom-aligns
poses), map original pose IDs, finish the terminal/action gates, and establish
how logical updates map to video time. Keep combat coordinates in original
units and apply display scaling only at rendering; changing box sizes alone
would misalign the recovered geometry. No new linked flash or frame-rate
claim is made by the isolated AVR compile.

Reproduce after capturing each raw speed into its own scheduler-N folder:

```powershell
# For N in 0,2,6,7,10,20, using an instruction-hook capture build:
# capture ROM output_dir 3000 2400 0 1 --scheduler N
& $py tools/check_original_scheduler.py
& $py tools/export_original_normal.py
& $py tools/check_original_rules.py
```

## Recovered original combat data

`tools/recover_combat.py` exports the original loaded data and per-field records
under `build/recovered-combat/`. This is reference extraction; the selected
Uzebox ROM still uses authored combat. The source ROM is unchanged.

The controlled fixtures cover 7,200 video fields: six standing normal buttons
at original spacing, six with an explicitly repositioned opponent, six with the
opponent holding away, and six crouching normals, for each fighter. Each fixture
restores the same neutral save state, then pulses its attack at age 10. Contact
fixtures set opponent X to 241 with P1 at 201. Holding away can move the opponent
out of range, so a zero-damage guard fixture does not alone prove a blocked hit.
Button IDs 1/9/10/0/8/11 are libretro Y/X/L/B/A/R; strength labels are not inferred.

Verified format and code locations:

- Fighter structures start at WRAM $0700 and $0980. Their +EE byte selects
  data bank $7E or $7F; +F6 is the animation-data base.
- +1A is the current four-byte animation-entry pointer; +1E is its countdown,
  +1F its flags. C1:ED3F-EDB7 decrements the timer, advances four bytes, and loads
  duration/flags/pose/descriptor index. Bit 7 changes advancement to a relative
  pointer branch. The literal $FF terminal durations are preserved, not counted
  as 255 ordinary active/recovery ticks.
- C1:EE94 computes a 16-byte frame descriptor from the entry's fourth byte,
  the per-character table at BF:9F92 and the animation-data base. Live state can
  differ from the animation-selected descriptor; the export retains the actual
  pointer and marks these differences instead of silently replacing it.
- Descriptor bytes 0/1/2 select three hurtbox tables at fighter+D6/D8/DA.
  Nonzero indices select four-byte records. Byte 3 selects a 28-byte attack
  record at fighter+DC. Zero indices disable the corresponding box.
- Box bytes are signed X offset, signed Y offset, signed horizontal half-size,
  and unsigned vertical half-size. Horizontal offsets mirror with facing;
  Y offset is subtracted from world Y. Collision requires strict overlap on both
  axes, so edge touching is a miss. See C0:ABD1-ACD3.
- C0:A42B-A445 loads attack byte 13's low five bits into fighter+2E contact-pause
  counters. A nonzero attacker+27 quarters the attacker's pause. These conditions
  and complete pause/reaction semantics still need broader coverage.

The independent geometry checker matches **636 original CPU comparisons** (43
positive overlaps, 593 misses), plus mirrored-geometry and edge-touch tests.
The timer checker matches **13,492 interpreter calls**, including 1,720 entry
transitions and 306 branches. Reports are `collision-checks.json` and
`timer-checks.json`; disassembly is retained beside them. These validate the
interpreter/geometry, not every condition that makes an attack eligible to hit.

Examples below are stored animation ticks before / with / after an attack record,
NOT final published startup/active/recovery frame data:

| Standing button | Ryu | Ken |
|---|---|---|
| Y | 3 / 4 / 4 | 3 / 4 / 4 |
| X | 3 / 9 / 12 | 3 / 9 / 12 |
| L | 7 / 6 / 18 | 7 / 6 / 16 |
| B | 6 / 6 / 10 | 6 / 6 / 10 |
| A | 5 / 16 / 10 | 6 / 9 / 20 |
| R | 9 / 6 / 9 | 13 / 4 / 24 |

Each fighter export includes the 18,432-byte allocated animation/collision region,
30 observed frame descriptors, three sets of hurtboxes, attack records, and all
sampled state/timer/health/geometry data. Allocated region sizes include unused or
unclassified bytes. Ryu contributed 16 observed attack records and Ken 15; this
is not a complete move catalogue. Raw metadata is preserved alongside decoded
fields, with ROM/source hashes and code provenance in `report.json`.

Remaining work before faithful runtime import: decode the speed scheduler (the
interpreter sometimes runs twice per video field), all action-exit and cancel
conditions, damage/stun/reaction flags, guard eligibility, pushboxes, air attacks,
throws and specials. Keep original world coordinates until defining a consistent
render transform; do not scale collision geometry independently of movement.
The bounded input queue remains useful, but authentic engine ticks must follow
the recovered scheduler rather than assuming one animation tick per video field.

Reproduction after `tools/Build-Capture.ps1` (create output folders first):

```powershell
.\build\capture.exe 'assets/Street Fighter Alpha 2 (USA).sfc' build/reference-timing/combat-ryu 7200 3600 0 1 --combat
.\build\capture.exe 'assets/Street Fighter Alpha 2 (USA).sfc' build/reference-timing/combat-ken 7200 3600 1 0 --combat
.\build\capture.exe 'assets/Street Fighter Alpha 2 (USA).sfc' build/reference-timing/combat-ryu 7200 3600 0 1 --collision-check
.\build\capture.exe 'assets/Street Fighter Alpha 2 (USA).sfc' build/reference-timing/combat-ken 7200 3600 1 0 --collision-check
& $py tools/recover_combat.py
& $py tools/check_original_collision.py
& $py tools/check_original_timers.py
```

## Earlier playable prototype milestones

The latest renderer caches opaque bounds for each pose/facing and skips repairs
for actors/effects unchanged in the actual back buffer. Changed overlapping
objects still composite all intersecting sprites. Knockback now enforces the
shared-screen separation limit, fixing a screen-coordinate wrap after repeated hits.

The 1,026-scene emulator run measured **59.48 scene updates/sec**, with zero SPI
deadline misses, 143,360 exact DAC pixel comparisons and 1,384 skipped actor repairs.
The 4,200-frame audio stress test completed a music loop and all 28 clips without
underruns. This is not guaranteed 60 fps: the longest scene interval was 872,069
CPU cycles (30.45 ms). Sampled video-counter gaps were 20 zero, 974 single and 30
double ticks. These are presentation observations, not unique images scanned out;
a scanout-aligned visibility trace remains necessary. The test drives inputs by
presentation count, so the earlier 54.14 result is not an equal-workload comparison.
The prior ROM and sources are preserved in `build/audio-fifo-before-reuse`.

### Original gameplay and refresh strategy

Target the supplied SNES revision, identified by SHA-256 in
`build/reference-timing/audit.json`. The capture harness's new `--timing` mode
restores a neutral two-controller state for each 150-frame trial and records
inputs plus full 128 KiB WRAM. The first 900-frame Ryu trace covers neutral, two
attack buttons, crouching attack, neutral jump and directional jump. Reproduce
the audit with `tools/audit_reference_timing.py`. Its visible pose/bounds runs
are NOT startup/active/recovery data or collision boxes. Ken fixtures and
capture-to-input phase calibration remain to be added.

Recover action timers, world positions/velocities, facing, hitstop and collision
records through controlled WRAM changes and ROM references, retaining provenance
and confidence. Validate one standing normal through whiff, hit and guard, then
expand to movement/jumps, other strengths, specials, knockdowns and cancels. Use
fixed-tick replays including mirrored and corner cases. Current authored values
must not silently become the reference data.

Video refresh, combat ticks and newly drawn scenes are separate. Video runs at
approximately 60.05 Hz: 28,636,360 CPU cycles/sec / (262 lines * 1,820 cycles).
Combat now consumes an eight-sample input ring in order at snapshot time. The
post-vsync callback records controller one after the kernel reads it; combat and
SPI work remain in the foreground. Each sample advances exactly one combat tick.
The queue starts after loading and initial composition, preventing a startup
backlog. Queue indices are byte-sized; the producer publishes a sample only after
both button bytes are written, and never overwrites unread entries.

The queue covers up to eight pending ticks. An exceptional longer stall drops
new samples and increments a saturating diagnostic; exact timing is not preserved
if it overflows. Emulator checks require zero overruns. This is a bounded buffer,
not a promise to survive arbitrary stalls. Current CPU-opponent play records P1;
local two-player support will need both controllers in each queued sample.

Native tests compare 600 ticks of immediate combat against queued replays with
render delays of 1 through 8 ticks, requiring identical complete game state at
every tick. They also cover short presses/releases, index rollover, full queues
and overflow diagnostics. The previous ROM is in
`build/audio-fifo-before-input-queue`. The emulator run retained 59.48 scene
updates/sec, peaked at two queued samples and recorded zero input overruns.
Full-loop audio and all 28 SFX passed without underruns.
This change costs 76 flash and 18 static
SRAM bytes; graphics/audio payloads are unchanged.
Late rendering should hold the previous complete image while preserving every
input and combat tick. Original SNES timing alignment also needs measurement
before claiming exact wall-clock equivalence.

Then profile fixed-tick worst cases with both fighters moving, projectiles and
audio. Measure visible held fields, longest hold, input latency and queue overruns,
not just average throughput. Separate dirty spans for distant objects and fewer
SPI transactions are next renderer candidates. Current reuse mainly helps idle
poses and hitstop. Four MiB increases capacity, not bandwidth. At 128 active lines,
232,960 cycles per field are occupied, leaving 243,880 before blanking/audio costs.
Keep the 128-line display while testing savings; reduce cosmetic update frequency
if needed while preserving combat ticks and fighter correctness. Camera/background
changes still need correct restoration. Physical hardware performance and
worst-case stack usage remain unverified.

The preceding pass addressed movement and contact feel:

- Hits freeze fighter and projectile simulation for seven video ticks; blocks
  freeze it for four. Audio/video keep running. Directions and special-cancel
  inputs continue to be sampled, so a completed command survives release until
  the first unfrozen tick. KO uses the existing round pause instead.
- Jump horizontal velocity is fixed at takeoff (neutral or two pixels/tick in
  either direction). The existing 36-tick arc and 16-pixel lift remain fitted to
  this short viewport. There is no pre-jump or landing recovery yet.
- Airborne melee hurtboxes exclude the tucked feet, letting a sufficiently high
  jump evade low attacks. Air-hit reactions now preserve height and enter the
  fall/down/get-up sequence described below.
- When a wall prevents melee knockback, the unused displacement pushes the
  attacker back. Projectiles never recoil their distant owner.
- Straight punches now use the captured straight-punch poses, replacing the
  rising-punch demo sequence. Punch, kick, and crouching attack extension poses
  follow their active windows, including the pose held during hitstop.

These are prototype mechanics, not recovered original frame data. Hitstop is a
shared pause of both fighters and all projectiles. The prior ROM and sources
are preserved in `build/audio-fifo-before-impact`. This pass adds 564 flash bytes
and five static SRAM bytes; the SPI asset payload is unchanged. The final
1,026-scene run measured **52.97 scene updates/sec**, including 124 scenes in
hitstop and two observed contact cancels. All 143,360 sampled AVR pixels matched;
there were no missed SPI deadlines. The 4,200-frame music/effects stress test
completed a full loop and all 28 clips without underruns. Simulation inputs are
still serviced at approximately 60 Hz; hitstop deliberately freezes combat.
This changed workload is not a direct speed comparison with earlier runs.

Uppercut hits and hits against airborne fighters now enter a knockdown:

- Fall drift follows the impact direction at two pixels/tick, bounded by the
  stage and camera separation limit. The first five fall ticks rise by up to
  two pixels/tick, capped at 16 pixels of lift, then descend two pixels/tick.
  Airborne victims preserve their existing height when struck.
- Landing starts 24 ticks on the ground, then an 8-tick get-up using a crouched
  transition pose. Fall, downed and get-up states reject melee and projectile
  hits; no juggling or ground hits are implemented yet. Controls resume after
  get-up, including ordinary away/down-away guarding. There is no wake-up input
  buffer yet; attacks pressed during recovery must be released and pressed again.
- Blocking an uppercut gives normal guard stun and chip, without a fall. Lethal
  hits still use the existing KO pose and round pause immediately.

Ryu and Ken reuse inspected captured falling, grounded and crouching poses.
This is an authored recovery sequence, not original SFA2 timing or a complete
get-up animation. It adds 418 flash bytes, no static SRAM and no graphics data.
The prior ROM and sources are in `build/audio-fifo-before-knockdowns`.
The final knockdown build measured **54.14 scene updates/sec** over 1,026 scenes,
including all three recovery states, 136 hitstop scenes and three contact cancels.
All 143,360 sampled AVR pixels matched, with no missed SPI deadlines or audio
underruns. The 4,200-frame playback run covered a complete music loop and all
28 clips. The scripted trace now includes isolated normal/crouching attacks and
a lethal strike; fixture state is written immediately before the display
snapshot, never during composition of an already-frozen scene.

Player one controls Ryu; Ken uses a simple deterministic CPU opponent. The CPU
approaches, chooses punches/kicks, sometimes jumps, and sometimes holds away to
block an attack. Normal attacks have startup, active, and recovery time, one
connection per attack, hitstun/blockstun, damage, knockback, and simultaneous
trades. Ground pushboxes prevent walking through an opponent; jumping allows
crossing, with separation on landing. The camera follows the pair while keeping
both fighters within the viewport. The existing floor perspective remains active.

Controls (SNES controller button names):

- Left/Right: move; hold away from the attacker to block while grounded.
- Up: neutral jump; Up+Left/Right: directional jump. Horizontal travel is
  committed at takeoff; direction inputs cannot steer it in midair.
- B/Y/L: light/medium/heavy punch; A/X/R: light/medium/heavy kick.
  These buttons also select aerial attacks.
- Down: crouch without walking; attack buttons select crouching normals.
- Down+away blocks lows; standing away blocks aerial overheads. Mid attacks
  and fireballs can be blocked either way. Attacking prevents guarding.
- Fireball: Down, Down+Forward, Forward+any punch; Select+Y is a testing shortcut.
- Uppercut: Forward, Down, Down+Forward+any punch; Select+X is a testing shortcut.
  Forward is relative to facing. Direction transitions have an 18-tick window.
- Start: restart the match. Select: mute/unmute music.

The custom top HUD shows live health and up to two round markers per fighter.
A KO pauses for 120 video ticks, then starts the next round. First to two wins
ends the match; press Start to restart. A simultaneous KO awards neither side a
point. Jump height is fitted to the 128-line view so the tall pose stays visible.

**Historical baseline before the normal-data import described above.** The
current combat module uses a small flash move table and fixed body/strike boxes;
per-frame descriptor collision fields remain reserved. Crouching has a shorter
28-pixel hurtbox, compared with 48 pixels standing. Standing hit/block reactions
still reuse neutral artwork; crouching guard retains the crouch pose, and KOs use
captured grounded poses. Throws, multiple attack strengths,
original timings/collision boxes, and a finished round/winner presentation remain
to be implemented. Music plays normally. Unidentified PS1 voices are not attached
to moves, and the automatic sound audition is disabled during normal gameplay.

The current build uses **34,842 bytes of flash** (26,598 application bytes free)
and **3,645 bytes of static SRAM** (451 bytes left for stack and future state,
not a measured worst-case stack margin).
Graphics and audio remain in SPI RAM, with a 1,073,522-byte appended payload.
Before specials, the scripted 1,026-scene gameplay run measured **55.44 scene updates/sec**, with
simulation on the approximately 60 Hz video clock and no missed deadlines or
audio underruns. This workload differs from the earlier animation-only demo.
No extra image framebuffer is allocated for the HUD; its four mutable rows share
the compositor's row scratch space and are updated as separate blanking work units.

Crouching punches use 5 startup ticks, 3 active ticks, 20 total ticks, and deal
6 damage. Low kicks use 8 startup ticks, 4 active ticks, 28 total ticks, and deal
10 damage. The CPU can attack low and crouch-block low kicks. These additions
reuse existing SPI artwork and cost 436 flash bytes, with no additional static
SRAM or asset storage. The preceding build is in `build/audio-fifo-before-crouch`.

Standing and crouching punches now cancel into fireballs or uppercuts after
contact, including a blocked punch. The window remains open through the active
phase and four subsequent recovery ticks (standing punch ages 7-12 after its
first hit; crouching punch ages 6-11). Start the motion during punch startup,
then press a punch again to finish it after contact; Select+Y/X shortcuts also work. A close
standing punch into fireball deals 20 total damage, or 24 into uppercut, when
both hits land. Whiffs, kicks, jumps, expired windows, and another active owned
fireball cannot produce a fireball cancel. Uppercut remains available with an
owned fireball in flight. These are authored rules; cancel motions can also be completed during hitstop.
The CPU uses the same cancel windows. This adds **270 flash bytes**, no static
SRAM, and no new graphics. The prior ROM and sources are preserved in
`build/audio-fifo-before-cancels`.

The first specials are implemented with deliberately provisional rules:

- Fireballs launch after 12 ticks and casting recovers after 36 ticks. Each fighter
  may have one active projectile. It moves three world pixels per tick, expires
  after 90 ticks or at the world boundary, deals 12 damage (2 on block), and
  cancels an opposing fireball. Airborne hurtboxes use a tucked-torso shape so
  a well-timed jump can clear the shot within the short viewport.
- Uppercuts have 3 startup ticks, 8 active ticks, a 44-tick total duration, and
  invulnerability during the first 5 ticks. They deal 16 damage (2 on block),
  connect once, rise up to 16 pixels, and leave punishable recovery.
- Ken's CPU uses the same move rules, choosing fireballs at range and occasional
  uppercuts nearby. After a punch connects, it may cancel into a special.
  These rules do not imply accurate SFA2 frame data or buffer through hitstun.

Casting/uppercut artwork reuses inspected captured poses. Ken currently holds a
captured windup pose for the release; no complete Ken casting sequence is claimed.
The compact 24x16 fireball comes from sprite palette 0 of the recorded Ryu frame
005432, reduced to the existing shared palette. Normal and mirrored copies add
**384 SPI bytes**. No projectile pixel data is stored in AVR flash. Two small
projectile rectangles and their backbuffer histories extend dirty-region repair
without adding another full-height sprite-bound cache. Effects are clipped at
both viewport edges and drawn over the fighters.

The preceding special-move stress script measured **51.19 scene updates/sec** with
approximately 60 Hz simulation. It verified 1,026 complete scenes, 111 scenes
with visible projectiles, 90 clipped-effect instances, and 143,360 directly
sampled AVR pixels. The 4,200-video-frame audio run covered a full music loop
and all 28 effects with zero underruns; scene tests recorded no missed deadlines.

The preceding crouching build measured **53.99 scene updates/sec** across 1,026
scripted scenes with approximately 60 Hz simulation, zero missed SPI deadlines,
and zero audio underruns. All three new controllable states appeared in the
rendering trace; 143,360 actual AVR pixel samples matched the reference. The
workload and combat outcomes changed, so this is not a direct speedup benchmark.

The preceding cancel build measured **54.42 scene updates/sec** over 1,026 scenes
with approximately 60 Hz simulation. Four contact-to-special transitions were
observed in the live AVR trace. All scene buffers and 143,360 sampled DAC pixels
matched; no SPI deadlines or audio samples were missed. Changed combat outcomes
mean this is a workload measurement, not a direct speedup comparison.

Compared with the preceding playable build, specials add **1,842 flash bytes**
and **60 static SRAM bytes**. The earlier working build and sources are preserved
in `build/audio-fifo-before-specials`. The remainder of the old static SNES HUD
has also been removed below the custom bars.

`tools/test_game.c` tests the portable combat core (compile with `fifo_display/game.c`).
`tools/check_gameplay_emulator.py` exercises the actual AVR game with scripted
controller input and compares every stage buffer, HUD update, pose and captured
pixel against independent rendering references. Captures now sample the AVR
`VIDEO_BEAM` directly: CUzeBox can clear/drop its GUI buffer during debugger
stepping, so GUI screenshots are not a reliable source for every paused field. The audio stress test explicitly
enables sound auditioning through the debug API, without changing normal controls.
Use this gameplay checker for the default build. The older
`check_fifo_emulator.py` checks the descriptor demonstration instead; build that
profile with `SFA2_PLAYABLE=0`. Builds remain unpublished until selected through
`tools/publish_rom.py`. The preceding working demo is preserved in
`build/audio-fifo-descriptor-demo`.

## Frame descriptors and video-tick animation (preceding demo)

The current FIFO build stores fixed **32-byte frame descriptors in flash**, with
one cached descriptor per fighter (64 SRAM bytes). There are 270 records: 64
steps for the two demonstration sequences and 206 individually addressable
captured library poses. Repeated poses in a sequence can have independent timing
and next-frame links. The records use 8,640 flash bytes plus a 540-byte parallel
opaque-row-bounds index. Graphics and audio remain in SPI RAM.

`fifo_display/frames.h` defines the byte layout: 24-bit graphics address, dimensions,
signed draw offsets, duration in video ticks, next-record ID, flags/counts, two
hurtboxes, two hitboxes, attack-properties ID, and signed movement offsets.
`LoadFrameDescriptor()` currently uses `memcpy_P`; an SPI backend is deferred.
Its separate bounds lookup would also need accounting in an SPI implementation.
All timing is provisional authored demo timing; collision counts are zero and
attack IDs are unset. These are not extracted SNES combat data. The current demo
uses horizontal movement and draw offsets for its jump arc; collision handling,
attack properties, and general vertical physics are still unimplemented.

Animation and camera motion now advance by elapsed video ticks, catching up when
composition takes more than one field. A scene's pose remains frozen until its
buffer is presented. The 16-bit clock is read atomically and subtraction handles
rollover. This keeps animation speed independent of rendering throughput; it
does not make every simulation tick visible or provide a complete combat loop.

The linked build uses **27,982 flash bytes**, leaving **33,458 bytes** within the
60 KiB application budget. Static SRAM is **3,516 bytes**, leaving **580 bytes**
for stack and future state (not a measured worst-case stack margin). Compared with
the preceding build, flash increases by 9,166 bytes and static SRAM by 68 bytes.
SPI payload remains 1,073,138 bytes, appended to the UZE by PackRom.
The 1,026-scene run measured **52.61 scene updates/sec** with approximately
60 Hz video-tick simulation, zero missed deadlines and zero audio underruns.

`tools/check_frame_descriptors.py` checks every linked record and mirrored asset
reference. `tools/check_fifo_emulator.py` checks tick progression, forced clock
rollover, held-frame duration, full composed scenes and captured pixels. Raster
and extended audio checks remain under `build/audio-fifo`.

## Loading and hardware errors

Initial loading displays **LOADING...** in exactly **seven scanlines**, centered
in the gameplay viewport. The 5x7 text uses 140 bytes of the existing inactive
pose-bounds workspace and the SPI-free monochrome raster. This leaves SPI
available for SD and asset transfers. Rendering is briefly disabled before that
workspace is reused, then switches to the normal 128-line view when ready.

The message adds **82 flash bytes** and no static SRAM. The emulator measured
**8.77 s** from main to first scene, versus **8.49 s** with zero loading lines
(about 0.27 s overhead). The previous ROM is preserved in
`build/audio-fifo-before-loading-text`.

The runtime requires **4 MiB SPI RAM** because the two stage buffers live in
banks 61 and 62, even though occupied data totals much less than 4 MiB.
The existing size check now records `walk_spi_banks` and displays a fatal
error instead of leaving a blank screen. For 128 KiB it says:
`SPI RAM TOO SMALL / NEED 4 MB SPI RAM / FOUND 128 KB`.
Missing RAM, 2 MiB RAM, missing ROM files, and SD/read errors have readable
messages. The monochrome renderer and font require no external assets: they
reuse 1,280 bytes of the inactive pose-bounds workspace, with no additional
framebuffer allocation. Its raster preserves normal sync timing.

`tools/check_loader.py` verifies missing/128 KiB/2 MiB RAM errors, a missing
file, exact loading text, successful 4 MiB boot, and the zero-line loading-time comparison.
`tools/check_loading_raster.py` verifies all 1,120 loading pixels, exactly seven
lines, nine-cycle pixels, and normal sync timing with no SPI access.
`tools/check_error_raster.py` verifies the same invariants for the error screen.

## Per-line floor scrolling

[stage_config.json](stage_config.json) contains this stage's cutoff and scroll
rates. Rows through **104** use a uniform rate; below that the rate increases
linearly from Q7 **96** to **128** at row 127. Thus the near floor scrolls
about **33% faster** than the upper scenery. Both are anchored to camera 120;
all offsets are pair-aligned and remain within the 400-pixel source stage.
The cutoff is below the background figures to avoid shearing them.

The scanout still costs nine cycles per pixel. Each row gets its own source
address, and sprite composition compensates for that row's offset so fighters
stay rigid. Both backbuffer histories retain the camera used to draw their
old sprites, ensuring dirty-region restoration remains correct. Uniform upper
scroll values are cached once per pose update. Compositor/address setup adds
some CPU work: the combined build measures **52.87 scene updates/sec**, versus
55.83 before parallax. Video sync remains approximately 60 Hz.

Bottom power bars are removed and replaced with stage graphics through row
127. The existing top HUD is retained for the later custom life/power HUD.
The complete camera sweep passes 1,026 scene comparisons, and an 8,400-frame
combined audio/scrolling run has zero underruns or missed video deadlines.

## Current trial: PS1 Ryu/Ken effects through compressed audio FIFOs

`RunFifoDemo.cmd` opens the full **160x128** trial in `build/audio-fifo`.
After validation, the selected packed ROM is copied to `default/SFA2.uze`.
The renderer averages **52.87 scene updates/sec** with floor parallax, Saturn music and the
supplied PS1 effects, versus 24.43 with direct-SPI audio and 60.08 silent.
Video scanout remains approximately 60 Hz; some scenes need more than one
field to prepare. Fighting mechanics and a CPU opponent are still pending.

All **28 supplied WAVs** are included: Ryu 00–11 and Ken 00–15, totaling
17.356 seconds. They are resampled from their declared 22,050/11,025 Hz rates
to mono 15,180 Hz, then encoded into the existing **2-bit precedent ADPCM**
effects lane. The complete effects bank occupies **65,890 bytes** of SPI RAM.
Sources are untouched and SHA-256 hashes are recorded in
`build/sfx/manifest.json`. Numeric IDs are retained; move/voice labels have
not been identified. No clips are claimed to match the scripted attacks yet.
The old synthetic-impact build is preserved in `build/audio-fifo-placeholder`.

Open [the audition page](build/sfx/audition.html) to compare each original
with its decoded Uzebox conversion. The 2-bit conversion is lossy; these
previews make the quality tradeoff audible. Labels can be entered, saved
locally in the browser where supported, and downloaded as JSON. Preview
samples omit console mixer volume and its field-timing sample holds.

The ROM automatically auditions Ryu 00–11, then Ken 00–15, repeatedly,
with a 15-field gap between clips. Controller 1 sound-test controls:

- Left/Right: select the previous/next clip and queue it; disables auto-play.
- A or B: replay the selected clip; disables auto-play.
- Start: toggle automatic audition.
- Select: mute/unmute music without stopping its decoder.

A queued clip waits for the current clip to finish; only the latest queued
request is retained. Holding a button does not continually retrigger it.
This is an audition mode, not a gameplay sound mapping. The original game
HUD remains; the selected numeric ID is exposed in emulator diagnostics.

All graphics and compressed audio assets remain in SPI RAM. Foreground code
fills a **256-byte music ring and 128-byte effects ring** during blanking.
The scanline mixer reads SRAM and never touches SPI. There is no PCM buffer.
Usable ring capacities are 254 and 126 bytes. Effect prefill happens at the
start of blanking, and five complete scanlines are reserved before video.
VSync only advances music descriptors; bulk refill stays in foreground code.
One effects voice plays alongside one music voice.

Memory: **18,816 bytes flash**, **3,448 bytes static SRAM**, **648 bytes**
remaining for stack and future runtime state. Total occupied SPI memory is
**1,124,338 bytes**, including the two stage buffers. PackRom appends the
1,073,138-byte payload to the UZE. The sound bank/player itself added 716 flash bytes and 10 static SRAM bytes
to the placeholder version; the current totals also include loader diagnostics
and floor-scroll setup.

Validation: 1,026 full scenes, 26,265,600 framebuffer bytes, and 143,360
captured DAC pixels. An 8,400-video-frame run played all 28 IDs (158 total
clip starts), crossed two music loop-backs, and produced zero underruns or
missed video deadlines. Linked-AVR checks cover active/idle/empty ring timing
and compare 3,584 decoded samples across all clips with offline previews.
Controller checks cover selection wrap, queued replay, mute, held buttons,
invalid IDs, and complete FIFO drainage at the end of every clip.

Build: `tools/build_fifo.py`. Tests: `tools/check_fifo_raster.py`,
`tools/check_fifo_emulator.py` (`SFA2_SCENES=1026`),
`tools/check_fifo_playback.py` (`SFA2_AUDIO_CHUNKS=14`),
`tools/check_sfx_decoder.py`, and `tools/check_sfx_controls.py`.
Use `SFA2_FIFO_EMPTY=1` or `SFA2_FIFO_IDLE=1` for alternate raster paths.
Results are in `build/audio-fifo/*checks.json`. Candidate builds do not
publish automatically. `RunAudioDemo.cmd` and `Run128Demo.cmd` retain the
direct-SPI and silent trials.

## Previous trial: direct SPI-RAM scanline audio


`RunAudioDemo.cmd` opens the RcProAm-style audio experiment in `build/audio`.
This earlier trial is preserved separately; the FIFO trial supersedes it.
`Run128Demo.cmd` still runs the preserved approximately 60 fps silent renderer.
This is an audio/renderer feasibility probe, not yet the CPU-opponent game.

The same 160x128 compositor workload measures **24.43 scene updates/sec** with
music and repeated effects, versus **60.08** without audio: about **40.7%** of
its previous throughput. The full 160-pixel back buffers remain unchanged for
this comparison. The initial fused raster displays only their first **152
pixels**: the added audio work shifts the first pixel from cycle 298 to 366,
so eight columns are omitted to retain the output window and normal sync.
This diagnostic crop is not a decision about the final game's dimensions.

Music uses the supplied Saturn `S010.genh` intro followed by looping
`S011.genh`, converted to mono MegaBomber 4-bit ADPCM at nominal 15,180 Hz.
Their track identity is not inferred from the filenames. The effects lane
uses a synthetic impact placeholder encoded with MegaBomber's 2-bit codec;
it is triggered repeatedly to exercise both channels. All graphics and audio
are stored in SPI RAM. Only the existing four-byte music and two-byte effects
staging FIFOs are needed; there is no PCM ring or bulk VSync audio refill.

The active-line mixer completes each audio SPI fetch before starting graphics.
During blanking, the RcProAm timer/ownership gate splits foreground transfers
into bounded runs that cannot collide with the stock scanline mixer's open
transactions. Waiting for those windows substantially reduces compositor
throughput. VSync only advances the next music-segment descriptor. This result
applies to this straightforward integration, not an absolute speed limit for
all possible SPI audio schedulers.

The compressed-FIFO successor and its measured result are documented above.

The probe uses 19,508 bytes of flash, 3,028 bytes of static SRAM (1,068 bytes
left for stack), and 1,060,192 occupied SPI bytes including stage buffers.
PackRom appends the 1,008,992-byte data payload; the UZE totals 1,070,944 bytes.

Validation checks 242 complete scenes, the full embedded asset transfer,
136,192 actual captured pixels and zero missed SPI deadlines. The linked
AVR model verifies 19,456 output pixels, nine-cycle pixels, 1,820-cycle lines,
136-cycle HSync pulses, scanline accounting and no SPI collisions with both
music and effects enabled. A separate playback check exercises 4,200 video
frames through the intro, all loop segments and loop-back, with repeated
effects, and checks PWM writes. A separate live-output test verifies frontend audio
samples while the emulator is running (pausing deliberately mutes that
monitor). Hardware
playback and subjective audio quality still need user evaluation.

The mixer sources and LUTs are copied/adapted from RcProAm's
`scanlineMixer/soundMixerSpiRamAdpcm4{Stock,Vram}.s`, derived from MegaBomber.
`audio_display/bus.c` adapts RcProAm's `rcproam_spimap.c` ownership gate.
The local encoder uses MegaBomber's `adpcm_codec.py` and continuous 4-bit
encoder. Sibling projects and supplied source assets are unchanged.

```powershell
& $py tools/build_audio.py
$env:SFA2_HEIGHT = '128'
$env:SFA2_AUDIO = '1'
& $py tools/check_audio_raster.py
& $py tools/check_audio_emulator.py
& $py tools/check_audio_playback.py
Remove-Item Env:SFA2_HEIGHT, Env:SFA2_AUDIO
```

`build_audio.py` leaves the selected ROM untouched until its results are
validated; publishing uses `tools/publish_rom.py build/audio/SFA2.uze`.

## Optimized silent baseline: 160x128 raster

The **128-line dirty-region renderer** is retained as the silent baseline.
Open `Run128Demo.cmd` to run this preserved build directly. The earlier 192-line
ROM and measurements remain in `build/walk`; the trial is in `build/walk128`.

This trial scales the stage, fighters, HUD and jump height vertically to two
thirds of their previous height. Horizontal dimensions and movement are
unchanged. It displays a centered 128-line raster within the usual video field;
there are larger black borders and the artwork looks vertically compressed.
It does not simply crop the large fighters or stretch 128 lines back to 192.
Walking, attacks, jumping, wall reversals and camera scrolling remain enabled.
All 206 captured poses, their flipped copies and the walking images remain in
SPI RAM.

The latest optimization reaches **60.08 complete scene updates per second** in
CUzeBox over 1,026 verified scenes, up from **30.51 fps** for the initial
128-line build. This is approximately one new scene per video refresh. The
original 128-line ROM, source snapshot and results are preserved in
`build/walk128-baseline`; the earlier 192-line ROM remains in `build/walk`.

| Measurement | Initial 128-line build | Optimized 128-line build |
|---|---:|---:|
| Average complete scene updates/sec | 30.51 | **60.08** |
| Program flash bytes | 10,966 | 11,426 |
| Static SRAM bytes | 1,442 | 2,978 |
| Remaining SRAM for stack | 2,654 | 1,118 |
| SPI asset bytes | 436,924 | 546,492 |
| SPI bytes including both stage buffers | 488,124 | 597,692 |

The visual dimensions, palette, pixel artwork and action sequence are unchanged
by these optimizations. The additional SPI data is 109,568 bytes of per-row
bounds for the 428 stored pose images (including mirrored and walking images).

The compositor now restores and draws only the occupied pixel-pair span on each
sprite row. It retains separate row-bound histories for both stage buffers so
old sprite pixels are always erased, including during overlap and jumping.
A fused AVR routine blends each sprite byte while the next SPI byte arrives.
Only the metadata rows used by the current pose are transferred and copied;
fixed HUD addresses are initialized once. After publishing a scene, unused
blanking time prepares the following back buffer. Publication is limited to
once per video field, preserving every scripted animation step. The 128-line
scheduler leaves four whole scanlines before active video for its next work
unit. The original 192-line profile retains the six-line margin.

Measured intermediate rates were 32.39 fps with row bounds, 38.65 fps with
fused SPI blending, 57.75 fps with the blanking pipeline, and 59.42 fps with
shorter metadata transfers. The final four-line margin reaches approximately
60 fps in the longer run. These are emulator results for the demonstrated
poses and motion script; they do not establish headroom for game logic, audio,
or arbitrary pairs of the 206 captured poses. The null sound mixer remains
in use, and physical hardware has not been tested.

Validation checks all 546,492 embedded asset bytes, 1,026 complete displayed
stage buffers (26,265,600 bytes), seven exact emulator captures (143,360
pixels), and zero missed SPI deadlines. Captures run separately after the
timing pass and stop at the end of active scanout, so capture waits cannot
skip or distort benchmark scene updates. The linked raster model verifies
all 20,480 pixels at nine cycles each and 1,820 cycles per line. The fused
blend test covers all 65,536 source/destination byte combinations, sequential
reads across a 64 KiB bank boundary, SPI timing and AVR register preservation.
The animated preview uses measured presentation intervals rounded to GIF's
10 ms timing units; run the ROM to judge full-rate motion.

PackRom appends the data to the UZE at offset 61,952. The complete ROM is
608,444 bytes and is byte-verified against `default/SFA2.uze`.

```powershell
$env:SFA2_HEIGHT = '128'
& $py tools/build_walk.py
& $py tools/check_walk_blit.py # includes the linked raster check
$env:SFA2_SCENES = '1026'
& $py tools/check_walk_emulator.py
Remove-Item Env:SFA2_HEIGHT, Env:SFA2_SCENES
```

Without `SFA2_HEIGHT`, these scripts select the 192-line profile. The 192-line
reference assets remain supported; its preserved binary predates the latest
shared compositor optimizations. Building either profile publishes it to
`default`. Clear the environment setting before running the separate,
fixed-192-line cache experiment.

## Results and assets

- `build/extracted/rom-bank-measurements.json`: complete main graphics-transfer
  table pools for Ryu and Ken, including shared-stream storage.
- `build/extracted/shared-fighter-pool.snes4bpp`: the combined 209,280-byte
  decompressed main graphics pool; the adjacent JSON maps ROM stream addresses
  to pool offsets.
- `build/extracted/{ryu,ken}/rom-*`: individual pools, transfer tables, frame
  mappings and indexes. The table bases are verified against live player WRAM
  at $0828, with character IDs verified at $07A2 and on screen.
- `build/extracted/{ryu,ken}/pose-*`: captured assembled poses as transparent
  PNGs, packed chunky 4bpp, and row spans. `poses.json` supplies dimensions,
  palettes, provenance frames and tile references. `timeline.json` records
  observed pose changes; it is not a reconstructed game animation program.
- `build/extracted/stage/`: two full 512x256 background layers, the HUD layer,
  raw tilemaps, palette, VRAM snapshot and reference screen for the aircraft
  stage. This is a stage snapshot, not all stage animation phases.
- `build/extracted/palette-budget.json`: RGB332 nearest-level quantization and
  per-cell palette pressure. Transparency is separate from opaque black.
- `build/extracted/rendering-budget.json`: explicit traffic assumptions and
  lower bounds, not an AVR renderer benchmark.
- `build/extracted/verification.json`: independent decompressor comparison and
  selected sprite pixel checks. Non-strict samples also record full-scene
  mismatches where this isolated-sprite decoder does not reproduce visibility
  through all other scene layers. Eight unoccluded samples are strict checks.

Complete **main graphics tables** and **observed assembled poses** are distinct
coverage claims. Separate projectile/effect/portrait tables, all supers,
victory/KO sequences, alternate costumes and all animation logic are not claimed
complete. The 50 input scenarios include CPU interference and can include clipped
poses. Width and height maxima can belong to different poses.

## Reproduce

Python requires NumPy and Pillow. This session used the bundled Python at
`C:\Users\lwebe\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe`.
The capture build uses the installed `C:\mingw32\bin` GCC toolchain.

Dependencies are checked out locally under `tools/vendor`:

- https://github.com/gufranco/snes-street-fighter-alpha-2-nochip at
  `978f49987bb175b0b62e188b113063ece9965d48`, recursively including its pinned
  Python S-DD1 decoder. Its MIT license and individual dependency licenses are
  retained with the checkout.
- https://github.com/snes9xgit/snes9x at tag `1.63`, commit
  `921f9f7b83660eb44ad263022a57a4a029057c37`, under its included Snes9x license.
  `tools/snes9x-visible-frame.patch` adds the capture hook. Apply it to a fresh
  checkout before building; it is already applied in this workspace.

```powershell
.\tools\Build-Capture.ps1
$py = 'C:\Users\lwebe\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe'
New-Item -ItemType Directory -Force build/ryu,build/ken | Out-Null
& ./build/capture.exe 'assets/Street Fighter Alpha 2 (USA).sfc' build/ryu 9900 2400 0 1
& ./build/capture.exe 'assets/Street Fighter Alpha 2 (USA).sfc' build/ken 9900 2400 1 0
& $py tools/decompress.py
& $py tools/analyze.py
& $py tools/export_banks.py
& $py tools/palette_budget.py
& $py tools/prepare_verification.py
& ./build/verify-streams.exe 'assets/Street Fighter Alpha 2 (USA).sfc' build/stream-requests.bin build/reference-streams.bin
& $py tools/verify.py
& $py tools/finalize.py
```

Captures retain every sampled frame's memory and RGB565 screen for inspection,
so intermediate files use much more disk space than the extracted assets.
`tools/match_streams.py` is an optional diagnostic; ROM table extraction supersedes
its heuristic stream matching for the principal storage figures.

## Formats

Chunky 4bpp poses store the first pixel in the high nibble, row-major across the
whole cropped image. One final low nibble is padding when the pixel count is odd.
Palette index zero is transparent. Original SNES pools retain planar 4bpp data.

Span files contain `height + 1` little-endian 16-bit offsets relative to the
payload, followed by each row's runs. A run is `x:u8, length:u8` followed by
`ceil(length/2)` high-nibble-first 4bpp bytes. Each row ends at its next offset.
Dimensions, placement and palette reside in `poses.json`; those metadata bytes
are not included in per-pose pixel-storage comparisons. Finalization decodes
each span file and tile-map representation and checks exact pixel equality.

The 192-line timing model budgets an approximate 262-line frame with 1,820 AVR
cycles per line. Existing bulk SPI loops have 18-cycle steady-state byte periods;
16 cycles is the physical wire floor. Command/address traffic, pixel processing,
audio, sync and gameplay must still be budgeted by the eventual assembly renderer.

## Span-cache and AVR compositor experiment

Run `tools/renderer_probe.py` with the same Python runtime. It uses the installed
Atmel AVR GCC toolchain and the focused linked-instruction interpreter in
`../SpiRamTiles/tools/test_scanout.py`; it does not change the sibling project.
The compiler location is set near the top of the script.

Results are in `build/renderer-probe/report.html` and `measurements.json`.
`tools/span_blit.S` is an isolated packed-opaque-run to RGB332 SRAM conversion
routine, not a C ABI function or complete video mode. Tests execute the linked
AVR instructions for run lengths 1â€“160 and check pixels and pointers. Host
composition tests cover overlap, both priorities, clipping and horizontal flips.

The experiment exports `poses-{width}-{4bpp|rgb332}.bin` for widths 160, 192 and
240 at 192 lines. Matching JSON indexes provide offsets, sizes, dimensions,
palettes and facing. Each cache uses the span format described above; RGB332
caches replace packed nibbles with one byte per opaque pixel. Both formats are
decoded and checked, including occupancy separately from RGB332 color zero.
These archives cover the observed poses, not the complete move set.

At 160 wide, independently maximal current fighter caches total 1,939 bytes
packed or 2,943 bytes expanded. Whole-pose SRAM caching is a promising alternative
to rewriting a SPI framebuffer. Eight-line band refills exceed the modeled
horizontal-gap allowance even though they reduce SRAM requirements. Neither
result proves a full raster schedule: fixed output cadence, source transitions,
background palette handling, audio, stack and gameplay memory remain to be tested.

## Bootable 25% zoom display

Run `RunDisplay.cmd` to open `build/display/SFA2-still.uze` in the local CUzeBox
copy. This is a static 160x192 RGB332 frame with a coherent 25% world/fighter zoom
and a fixed HUD. It scans flash directly at nine cycles per pixel. There is no
sprite animation, gameplay, SPI streaming, or sound synthesis in this probe.

Exact linked cost: **32,364 bytes of flash** (30,720 image + 1,644 code), leaving
29,076 bytes within the usual 61,440-byte application area. Static SRAM is 23
bytes, excluding stack. These costs are for the still-frame test, not a forecast
for the final renderer. Animation assets are still intended for external storage.

Reproduce with the same Python runtime:

```powershell
& $py tools/build_display.py
& $py tools/check_display.py
& $py tools/check_display_emulator.py
```

The build uses installed Atmel AVR GCC and the repository kernel. The instruction
test checks all 30,720 output pixels, nine-cycle spacing, 1,820-cycle lines and
active-video alignment. The CUzeBox check boots the UZE, runs 120 frames and
compares every active pixel against the intended RGB332 image. The actual
emulator capture, reconstructed at nominal 4:3, is
`build/display/emulator-display.png`; its raw capture and JSON reports are adjacent.
Hardware output and a complete audio/SPI animation schedule remain untested.

## Runtime walking, jumping and attack demo (current)

`walk_display/main.c` runs a 32-step automatic sequence for each fighter:
eight walking steps, a five-step punch, a five-step standing kick, a twelve-step
jump with an aerial kick, and two neutral steps. Ken starts half a sequence
ahead of Ryu. Fighters move two pixels per walking/jumping step and reverse
movement at the screen walls. Attacks face the other fighter. Variable-size
sprites are clamped horizontally and clipped to the playfield below the HUD.
The symmetric jump arc peaks 30 pixels above the ground and returns to baseline.
They can cross, with Ken drawn over Ryu where opaque pixels overlap. A separate
camera pans across the 400-pixel stage and reverses at its limits; it does not
yet track world-space fighter positions. The HUD remains fixed. This preserves
the previous coherent 25% zoom of both stage and fighters.

The AVR maintains two 400x192 stage copies in SPI RAM. For each new scene it
restores only the old/new fighter regions in the inactive copy, fetching clean
background pixels and transparently blitting sprite rows through a 256-byte
scratch buffer. Each buffer remembers its own previous sprite positions;
overlapping dirty regions are merged and both fighters are drawn in priority
order. Untouched background pixels stay in place. A 576-byte scanline address
table selects the camera window directly from the stage copy and selects the
fixed HUD from the original assets. Scrolling no longer copies the entire screen.

The raster continues at approximately 60 Hz. Scene updates now average
**14.66 per second**, versus **6.81** for the full-frame compositor: about
**2.15 times faster**, with roughly three to five video frames per update.
Measurements are in `build/walk/emulator-checks.json`; the preceding renderer
and benchmark are preserved in `build/full-frame-baseline`.
This is runtime animation and composition, not a prerecorded animation.

This is still below 60 fps for the action. Analytical traffic for the tested
sequence averages about 9,753 payload bytes and 188,811 minimum SPI wire cycles
per scene (including command/address bytes), before CPU composition and sync
service. A video frame offers only about 125,580 cycles outside the 193-line
scanout routine even before other overhead. See `build/walk/transfer-budget.json`.
Further progress requires avoiding more background transfers/writes, for example
through a sprite cache that can be merged during scanout. Extra SPI capacity
alone does not increase the transfer rate.

The first moving version shares **14 opaque RGB332 colors** across the stage,
HUD and fighters, with index zero reserved for sprite transparency and one
unused palette entry. This reduces color fidelity compared with the earlier
separate-palette still probe. Flipped poses are stored explicitly in SPI RAM.

| Resource | Bytes |
|---|---:|
| AVR program flash | 10,892 |
| Application flash remaining | 50,548 |
| Static SRAM, including alignment | 1,634 |
| SRAM remaining for stack | 2,462 |
| Shared loader/sprite scratch buffer, included above | 256 |
| Palette / 400x192 stage / fixed HUD | 16 / 38,400 / 4,960 |
| Eight walking poses, each stored in both directions | 22,528 |
| All 206 captured poses, each stored in both directions | 580,948 |
| Pose directory: 412 records | 4,944 |
| Total appended asset data | 651,796 |
| Two 400x192 SPI stage buffers | 76,800 |
| Total occupied SPI bytes | 728,596 |
| Complete packaged UZE | 713,748 |

Assets start at SPI address zero. Stage buffers start at `0x3D0000` and `0x3E0000`,
with the second ending at `0x3E9600`; gaps between assets and buffers are unused. Startup
checks for at least 4 MiB using `SpiRamInitGetSize`. The standard SPI functions
already transmit all 24 address bits. The UZE requests 64 banks of 64 KiB and
the emulator is configured for 64 pages (`SpiRamPagesMode=8`). SPI capacity is
ample; the limited blanking-time transfer/composition budget constrains this approach.

The appended pose library contains **129 Ryu poses and 77 Ken poses**, including
all attacks, jumps and reactions observed in the existing captures. Both facing
directions are stored: 412 library images, in addition to the 16 padded images
used by the demonstrated walking sequence. Captured poses include facing and
palette variants; this count is not 206 distinct moves or verified exhaustive
coverage of every animation in the original ROM.

The library retains variable pose dimensions at the current zoom. Its SPI
directory starts at `WALK_DIRECTORY_OFFSET`; each 12-byte little-endian record
contains `u32 offset, u16 byte_count, u16 source_pose_id, u8 padded_width,
u8 height, u8 fighter, u8 flipped`. The JSON manifest also records source frame
and capture scenario. The demo selects grounded punches, kicks and aerial kicks
from this library, then streams their variable-width rows. The full poses never
need to coexist in internal SRAM. Animation timing and the jump arc are scripted
for this prototype, not a reproduction of the SNES combat simulation. There are
no player controls, hitboxes, damage, hit reactions or projectiles yet.

```powershell
& $py tools/build_walk.py
& $py tools/check_walk_raster.py
& $py tools/check_pose_library.py
& $py tools/check_walk_emulator.py
```

The build invokes repository PackRom with `dependency=WALK.DAT`, verifies the
program CRC, padding and appended payload, and publishes `default/SFA2.uze`.
Keep this filename: startup reads `SFA2.UZE` from SD at offset 61,952. There is
no runtime DAT companion. `RunWalkDemo.cmd` launches the CUzeBox copy installed
by the emulator check. Use SPI RAM enabled, staged rendering and frame merging
disabled for the tested presentation.

`tools/export_walk.py` uses Ryu poses 4, 46, 47 and 48 from the existing extraction.
Ken uses clean two-human-player captures 2402, 2407, 2412 and 2417. The updated
capture tool supports `--walk`; recreate those inputs with:

```powershell
./build/capture.exe 'assets/Street Fighter Alpha 2 (USA).sfc' build/walk-capture 2520 2400 1 0 --walk
```

Validation runs the actual AVR program from a directory containing only the UZE
and emulator configuration. It verifies the entire SD-to-SPI asset transfer,
242 consecutive complete 400x192 stage buffers against an independent pixel-array reference,
both walls and camera limits, every action phase, jump placement, variable-size
pose descriptors and transparent overlap. Eight actual video captures are
compared pixel-for-pixel (245,760 pixels), including grounded and airborne attacks.
The instruction-level raster check confirms nine cycles per pixel, 1,820 per
scanline, video alignment and SPI transfer readiness. The runtime deadline
counter must remain zero, including during publication of the scanline address
table. The compositor leaves six scanlines of margin before active video.
Hardware and audio mixing remain untested.

See `build/walk/emulator-checks.json`, `raster-checks.json`, `memory.json` and
`package-checks.json`. `build/walk/action-demo.gif` is a timed excerpt decoded
from the emulator's actual composed SPI frames; `emulator-*.png` images come
from captured video output.

## SRAM strip-cache scanout experiment

`cache_display` and `tools/build_cache.py` implement a second renderer which
switches between live SPI background pixels and SRAM-cached sprite strips during
active video. Run it with `RunCacheDemo.cmd`; its packaged ROM is
`build/cache/SFA2.uze`. It is preserved as an experiment: the faster dirty-region
renderer was retained after that experiment. The later 128-line trial above
is now selected in `default/SFA2.uze`.

Each cached strip contains packed 4bpp sprite pixels with the transparent gaps
already filled from the current background. Rows are trimmed to occupied pair
bounds; overlapping strips are merged in sprite priority order. Small gap cases
are absorbed into the strips so runs have at least two pairs. Three generated
run kernels handle background-to-sprite transitions, cached sprite pixels and
the trailing background. Kernel pointers embedded in the cache select runs at
runtime; there is no self-modifying AVR code. Camera scrolling still reads the
original SPI stage, and the fixed HUD is clipped above the playfield.

The cache uses 3,072 SRAM bytes. The tested animation needs 1,633â€“2,966 bytes per
scene, including pixel data and run pointers. Since two such caches do not fit
in internal SRAM, the next cache is assembled in SPI bank 60, then copied into
SRAM in a blank interval. This staging adds work that the scanout savings do
not recover in this implementation.

| Measured result | Strip cache | Selected dirty-region renderer |
|---|---:|---:|
| Scene updates/sec | 10.64 | 14.66 |
| Video refresh | approximately 60 Hz | approximately 60 Hz |
| Program flash bytes | 17,428 | 10,892 |
| Static SRAM bytes | 3,810 | 1,634 |
| Remaining SRAM for stack | 286 | 2,462 |
| SPI bytes occupied, including assets | 654,868 | 728,596 |

This experiment establishes that mixing the two pixel sources fits the
**nine-cycle pixel / 1,820-cycle scanline** budget. It does not achieve 60 fps
scene updates. Runtime strip construction, SPI staging and SRAM upload remain
the bottleneck. A next design would need to avoid that staging cost and reduce
cache preparation, potentially by retaining transparent sprite data and
precomputed span metadata rather than rebuilding background-filled strips.
The current cache capacity is verified for this demonstration sequence, not
every possible pair of the 206 stored poses. Audio and physical hardware remain
untested.

```powershell
& $py tools/build_cache.py
& $py tools/check_cache_raster.py
& $py tools/check_cache_emulator.py
```

Validation compares 242 actual AVR cache programs against a separate host
compiler, verifies the complete embedded asset transfer, and compares eight
video captures exactly (245,760 pixels). The screenshot checker accepts the two
adjacent raw-capture window origins observed in CUzeBox, requiring a complete
pixel-exact match at either origin. Additional cycle-model fixtures cover both
walls, overlapping fighters, HUD clipping and large poses. No SPI deadlines
were missed. Reports, comparison data and the animation preview are under
`build/cache`. The selected dirty-region ROM was republished to `default` after
the comparison.

## SPI background and packed fighter-cache display (earlier still prototype)

Building this version replaces `default/SFA2.uze` with the still prototype.
`RunSpiDisplay.cmd` opens whichever version is currently published there. The actual AVR startup
code opens `SFA2.UZE` on SD, seeks to its appended dependency, writes it to SPI
RAM, then reads the palettes and current fighter rectangles into SRAM. Keep the
runtime filename `SFA2.uze`: the loader uses that fixed name.
The 160x192 raster streams the packed background from SPI RAM continuously;
fixed screen regions take their pixels from the SRAM cache instead. No image
pixels are stored in flash. All assets in this test fit within the first 128 KiB;
it does not exercise the assumed 4 MiB chip's upper addresses.

Measured linked costs:

| Resource | Bytes |
|---|---:|
| Flash: kernel, SD/SPI loader, fixed raster routines and row dispatch | 14,146 |
| Remaining within 60 KiB application flash | 47,294 |
| Static SRAM, including alignment padding | 3,336 |
| SRAM left for stack and additional state | 760 |
| SPI background: 160x192, packed 4bpp | 15,360 |
| SPI palettes: background, Ryu, Ken | 48 |
| Current packed fighter rectangles, also cached in SRAM | 2,832 |
| Total external asset file / SPI allocation | 18,240 |

Packaging uses `tools/packrom/packrom.exe` from the repository with the generated
`build/spi-display/gameinfo.properties` (`dependency=SFA2.DAT`). PackRom pads the
program area to 61,440 bytes after the 512-byte header, then appends the 18,240
asset bytes at file offset 61,952. The resulting UZE is **80,192 bytes**; only
14,146 bytes are the AVR program. The build verifies the program, CRC, padding,
dependency length and complete appended payload before publishing the UZE to
`default`. The DAT remains a build intermediate, not a runtime companion.

This is a **fixed-layout experiment**, with a necessary change from the proposed
RGB332 opaque-span renderer. Each fighter rectangle already includes its local
background and has its own 16-color palette. Offline palette reduction changes
976 pixels relative to this export's background plus independent RGB332 fighters.
The pose rectangles are separate from the SPI background during scanout, but
runtime transparency, movement, pose switching, overlap and changing stage
content are not implemented. Moving a rectangle would require rebuilding its
background pixels. The HUD is also baked into the background for this test.

Two selected neutral poses fit. This does **not** establish that all animations
fit: at this 25% zoom, the independently largest observed row-padded packed
rectangles are 2,184 bytes for Ryu (pose 9) and 2,697 bytes for Ken (pose 30).
Their 4,881-byte sum already exceeds all internal SRAM before tables or stack.
General animation therefore needs a different cache layout or another renderer
tradeoff; the current generated kernels also assume fixed positions and sizes.

The `spi_display` sources contain the loader and raster. `tools/build_spi_display.py`
generates the external artwork, expected pixels and three fixed scanline routines.
Reproduce with the Python runtime above:

```powershell
& $py tools/build_spi_display.py
& $py tools/check_spi_display.py
& $py tools/check_display_emulator.py --spi
```

Validation covers all 30,720 pixels, nine-cycle output spacing, every 1,820-cycle
line including the final line transition, frame-entry alignment, and SPI transfer
readiness with no collisions. CUzeBox boots the real SD loader from a separate
directory containing no DAT files, verifies all
18,240 SPI bytes plus the 2,832-byte SRAM cache and palettes, runs 120 frames,
and checks every captured active pixel. Reports and the actual emulator image
are in `build/spi-display`. Sound uses the null mixer; real audio and physical
hardware are not validated by this experiment.


## Victim launch and reaction recovery (2026-10-14)

This pass recovers and validates the original data; it does not yet replace the
production fallback fall state. `default/SFA2.uze` remains the verified
`original-air-tatsumaki-and-juggle-gates` build (59,566 bytes flash). The new
recovery adds no flash or SRAM to that build.

Run `tools/check_reactions.py` to regenerate
`build/recovered-combat/reactions/reactions.json` and execute the native physics
replay. The JSON retains ROM/capture hashes, raw reaction animation scripts,
hurtboxes, source pose IDs and draw anchors, contact reaction mappings, and
per-update victim trajectories. `tools/reaction_physics.h` is a reference/test
model; it is deliberately separate from the AVR game state.

The capture harness now accepts `--reactions`: 44 fixtures of 220 fields each,
starting at field 2400, with raw speed byte F4 set to zero. The first 22 have a
grounded defender, the next 22 request a defender jump. Each group exercises
nine specials, twelve ground normals, and diagonal jumping medium punch. A
fixture does not imply a contact: misses are retained, and actual contacts are
recorded separately. Use P1/P2 IDs 1/0 for the Ryu victim and 0/1 for Ken. Capture
folders are `build/reference-timing/reactions-clean-{ryu,ken}`. Rendering samples
wait three stable draw-pose fields and skip fire reaction overlays; canonical
colors come from that fighter's neutral palette. Early experimental captures
in `reactions-*` and `reactions-stable-*` are not the exported evidence.

Recovered source behavior:

- C1:FB54-FB98 selects an eight-byte launch record from BF:A8BC using victim
  byte +45 masked with 0x3f. C1:FBD6-FC0C selects the corresponding bounce from
  BF:AB5C. BF maps to ROM bank 1F here. Record order is VX, AX, VY, AY, signed
  8.8. Ryu and Ken share this ordinary-weight table; custom-combo tables are
  separate and are not validated by these fixtures.
- C1:EF44-EFDE integrates X += VX, Y -= VY, then VX += AX, VY += AY. Source
  position includes a fractional byte plus a 16-bit integer coordinate. Launch
  initialization preserves position, including altitude/fraction on a re-hit.
  Direction byte +25 mirrors VX and AX. C1:F288 tests the resulting integer Y
  against ground Y; the caller performs the landing clamp.
- Four launch indices are observed: 0 = (682,0,1104,-63),
  7 = (170,0,1024,-72), 10 = (341,0,1536,-63),
  40 = (682,0,1536,-63). Divide each component by 256 for source pixel units.
  Bounce 7 = (170,0,192,-54); the other observed bounces = (426,0,480,-54).
  All 42 ordinary launch and 42 bounce records are exported, but only these
  four indices have executed initialization evidence in this fixture set.
- Airborne contact dispatch uses BF:C2EA instead of the grounded BF:C2AE
  dispatch table. Ordinary normals become reaction 3; reaction +B7 controls
  forced knockdown. Do not derive forced knockdown merely from victim lift.
- C1:E144-E17C selects recovery animation 24 on descent when +B7 is clear and
  the other original gates permit it. That path continues physics to landing
  without the bounce/wake-up sequence. Forced knockdowns instead use a four
  update ground hold, bounce, eight update hold, and animation 25 wake-up.
  Reaction 19 has additional attacker-state-dependent animation gating.
- C1:ED13 selects character-specific reaction animation scripts; C1:ED3F
  advances their original duration/flag/loop entries. The export includes
  selectors 0..34, with observed entries verified against live pose and
  descriptor pointers. Hurtboxes use the victim's bank 7F tables, not P1's 7E.
- The Ryu jumping-MP versus airborne-Ken fixture contacts at fields 11887 and
  11900, with pre-contact juggle counters 0 then 1, reaction 3 and no forced
  knockdown. This is source evidence for a two-hit juggle, not a claim that
  the current Uzebox fallback already reproduces the trajectory.

Validation: 52 launch/bounce initializations, 3,197 original physics updates,
4,045 animation-entry observations, and 6,394 native C physics vectors (source
plus mathematically mirrored cases), including explicit arithmetic wrap tests.
`build/recovered-combat/reactions/checks.json` records the exact evidence.

Integration still required: retain the attack's launch modifier and forced-
knockdown result, replace the fallback with launch/recovery/bounce/wake-up states,
wire reaction poses/anchors/hurtboxes into rendering, and validate re-hit and
landing ordering against these traces. Preserve sufficient position range for
high-altitude relaunches; reusing the existing signed 16-bit AirMotion height
without a range audit can overflow. Global hitstop and the shared-screen arena
remain port approximations. Supers, custom-combo launch tables, air recovery
input options, mirrored source playthroughs, and KO-specific reactions have not
been validated by this recovery pass.


## Idle animation and terminal air-normal fix (2026-10-14)

Restored both original idle loops: source poses 0,1,2,1 for 8,7,8,7 simulation
updates, with independent per-fighter clocks, hitstop freezing, and reset on
returning to idle. `tools/export_idle.py` recovers the scripts, maps settled
captured poses to existing SPI images, and exports their original draw anchors.
No new image storage or SRAM is required.

Air normals previously stopped when the age exceeded the sum of their timed
entries. That discarded their terminal entry at total+1. They now present that
entry for one simulation update, matching grounded normals; landing still
interrupts an air attack. Ground normals and jump/special profiles already
retain their final entries, verified by existing full-sequence native tests.

`tools/test_animation_endings.c` checks four complete idle loops per fighter,
idle restart and hitstop behavior, and the terminal entry/exit of all 24 air
normals. The final ROM uses 59,740 bytes flash (+174), 3,694 bytes static SRAM
(unchanged), and the same 1,111,034-byte embedded SPI asset package. Current
validation and publication hashes are in `build/audio-fifo/published.json`.

This fixes animation selection, not the render/simulation rate difference.
The simulation continues consuming every queued 60 Hz input tick. A rendered
snapshot can still omit a one-tick pose when it catches up over two simulation
updates; holding that pose by extending gameplay would change original timings.
Victim launch/reaction recovery from the prior section remains staged.


## Guard, knockdown, wake-up and Ken fireball integration (2026-10-14)

The previously staged reaction recovery is now used by gameplay. Both fighters
use their original standing/crouching guard poses, launch and bounce scripts,
air recovery, and seven-entry get-up sequence (5,5,5,5,4,4,1 updates). The last
wake-up entry remains protected through its collision pass. Ordinary airborne
hits can recover on descent; forced knockdowns land, pause, bounce, pause, and
then get up. Four recovered launch variants replace the old short authored
fall. Reaction height is 32-bit to preserve high-altitude re-launches.

`tools/import_reactions.py` imports 61 script entries and seven hurtbox shapes.
`tools/test_reactions_runtime.c` checks 1,767 captured reaction physics steps,
eight complete knockdown lifecycles, guard poses, and high-altitude recovery.
The earlier 3,197-step source recovery also included 1,430 ordinary fixture-jump
steps, which are excluded from this reaction-only runtime comparison.

Ken's fireball release image was incorrectly mapped to the preceding wind-up
image: the original logical draw ID can precede the settled OAM/tile image.
`tools/export_motion_profiles.py` now selects the most frequent settled image
for each pose. All three fireball strengths use the distinct hands-forward
release pose. The renderer now draws/restores rows below the nominal feet line;
some original anchored poses extend into those rows. Its blanking work guard
leaves seven complete scanlines, after the five-line guard missed one deadline
in the long audio stress run with the expanded gameplay workload.

The library now has 237 poses (Ryu 142, Ken 95), 15 more than the preceding build.
Image data remains in SPI RAM. Linked flash graphics descriptors are 12 bytes,
omitting unused collision placeholders; the export retains its 32-byte wire
format for future SPI metadata. Gameplay collision tables remain separate.
The packed build uses 55,952 flash bytes, 3,682 static SRAM bytes, and 1,143,164
SPI asset bytes, plus 51,200 framebuffer bytes. Flash headroom is 5,488 bytes;
static SRAM leaves 414 bytes for stack. The 1,026-scene emulator run averages
57.208 rendered updates/second, with no missed SPI deadlines or input overruns.
The 4,200-field music/SFX stress test has no underruns or missed deadlines.
Validation/publication provenance is in
`build/audio-fifo/published.json`.

Remaining fidelity limits: exact original handler-transition delays are not all
imported (the measured source totals include two additional transition ticks),
reaction 19's attacker-state animation gate is not reproduced, ordinary jumps
enter a hit reaction with quantized fractional altitude, global hitstop still
freezes both fighters/projectiles, and KO-specific reactions remain authored.
Supers, custom combos, flame overlays and selectable air recovery remain out
of scope. The queued 60 Hz simulation still runs independently of presentation;
a catch-up update can omit a one-tick pose on screen.


## Original reaction timeline replay (2026-10-15)

`tools/export_reaction_timing.py` recovers 30 uninterrupted post-hitstop reaction
sequences from both fighters' original captures. Its 2,535 snapshots include
initial release, every launch/landing/bounce/get-up update, the exit handler,
and the first neutral update. `tools/test_reaction_timing.c` runs the actual
port GameStep and compares state, original pose mapping and full fixed-point
height at each snapshot. Re-hits and fixture resets are excluded from this
complete-sequence test; the existing juggle tests still exercise re-hits.

C1:E144-E17C holds ordinary launch animation while vertical velocity is
nonnegative. On descent it advances forced knockdown animation or starts air
recovery selector 24. Reaction 19 advances during ascent too, and only freezes
on descent if the attacker's +5C gate is nonzero. That gate is zero in every
captured ordinary Ryu/Ken sequence. The branch is retained in the helper; the
runtime supplies zero for its currently supported ordinary moves. Nonzero-gate
behavior has ROM evidence but no executed fixture and is not claimed validated.

The former renderer-age clock advanced launch poses too early. It now follows
the original animation gate, with an initial age of one. Landing holds remain
four and eight updates; bounce timing is unchanged. After the final get-up
entry the source retains its pose through a separate exit-handler update,
then restores input handling. The port now does the same, including the
corresponding exit after ordinary air recovery. Wake-up guard tests cover the
first actionable tick. Existing per-entry scripts and SPI images are reused.

Measured release-to-neutral intervals include 111 updates for the grounded
uppercut fixtures, 98 for ordinary launch-0 knockdowns, and 81 for sweeps;
airborne launches vary with contact altitude. These count updates after the
release snapshot, not rendered fields, and are not extra delays to apply on
top of hitstop. See `build/recovered-combat/reaction-timing-recovery.json` and
`reaction-timing-disassembly.txt` for cases, scope, addresses and source hashes.

This supersedes the reaction animation/exit-timing limitations above. It does
not change global hitstop into independent per-fighter timers, recover KO/
custom-combo/super reactions, or remove the fractional-altitude quantization
when an ordinary jump is first hit. Presentation may still skip a one-update
pose when the 60 Hz simulation catches up between rendered snapshots.

The verified build uses 55,914 flash bytes (5,526 free), 3,682 static SRAM bytes,
and the unchanged 1,143,164-byte SPI asset package. The 1,026-scene emulator
check averages 57.208 rendered updates/second, with no input overruns or missed
SPI deadlines. The simulation still consumes every queued 60 Hz update.


## Air guard, hit reactions, meter and stage alignment (2026-10-15)

Holding away during a non-attacking airborne jump can now guard projectiles
and eligible airborne melee. Grounded melee is excluded; special attack byte
+0E bit 7 is preserved in the unused high bit of the packed launch field to
retain air-unblockable attacks. The fighter keeps the jump trajectory, freezes
during hitstop, displays the captured air-guard pose, and clears guard on landing.
This is a functional integration: exact original air-guard recoil/recovery and
special exceptions are still pending. The runtime uses lift for melee airborne
eligibility. The original rule is at C0:A56A-A591; 20 airborne contact observations
(including five guards) are summarized in airguard-recovery.json.

Ordinary hitstun now selects original head/body/crouching hurt scripts instead
of falling back to the neutral demo pose. A separate per-fighter hit-animation
clock preserves the existing recovered recovery countdown. Imported reaction
selectors 1..9 and 18 expand the table to 20 scripts per fighter, 118 entries,
and 18 shapes. Capture fixtures --reactions 5/6 supply air-guard/crouching-hit
art; existing launch/get-up scripts retain their indexes. The full library is
242 unique poses (145 Ryu, 97 Ken), with image data still in SPI RAM.

A blue three-level meter sits directly below each life bar. Contact-based gain
is provisional: attacker +2 on block or damage+2 on hit, defender +1 on block
or floor(damage/2)+1 on hit, capped at 96 with level boundaries at 32/64. It
persists across rounds and resets with GameReset. Super attacks/spending are
not implemented yet. Six small HUD row writes update life and power together;
names moved below the meters without increasing the 32-line HUD region.

The floor perspective boundary moved from line 104 to 108, below both soldiers'
feet/platform, keeping the upper background rigid. Fireball art moved up ten
screen lines: its top is now feet-42, so the 16-line image's center agrees with
the existing source-space collision center at -48 (scaled by 5/7). Projectile
collision height has not changed.

Validation includes mirrored projectile guard/chip versus unguarded damage,
wrong-way input, grounded-melee rejection, hitstop, landing cleanup, meter
saturation, all 18 hurt scripts, and 236 AVR reaction entry/facing scenes.
The build uses 57,260 bytes flash (4,180 free), 3,690 static SRAM bytes (406
left for stack), and 1,152,854 bytes of packed SPI assets plus 51,200 bytes of
framebuffers. Publication and test hashes are in build/audio-fifo/published.json.

Final gameplay validation: 1,026 scenes at 57.315 rendered updates/second,
143,360 DAC pixels verified, zero SPI deadlines missed, and zero input overruns.
The 4,200-field audio stress run passed with all 28 clips and no underruns.


## Original air-block recoil and meter gains (2026-10-15)

This supersedes the provisional jump-preserving air guard and 96-unit meter
above. C1:E3E8-E47F starts recoil with source 8.8 velocities vx=+/-875,
vy=222 and gravity=-90. The guard animation lasts 20 simulation updates
(Ryu 20; Ken 12+8), followed by the original exit-handler update. The victim
also retains the guard-initialization pause tick and recoil-setup tick.
Hitstop freezes the arc. After guard recovery, remaining flight retains its
recoil velocity and allows aerial normals, another air guard, or air Tatsumaki;
Tatsumaki inherits the recoil momentum. Landing still uses the existing
three-update jump adapter rather than the full original landing-input handler.

C1:1129-11B6 and C0:AAA2-AAFF establish a 144-unit cap, 48 units per level.
Normal startup gives 0/1/2 for light/medium/heavy, including crouching and air
normals. Hadouken gives 4, Shoryuken 9, and ground/air Tatsumaki 6 on startup.
A hit gives the attacker attack-record byte 15; blocking halves that amount
with integer truncation. The victim receives 3 on a hit and 0 on a block.
Meter is awarded before damage, including finishing contacts; attempts after
an opponent is already defeated give nothing. Each linked impact now retains
its source meter byte. No meter gain depends on damage dealt. Meter still
carries across rounds, and GameReset clears it. Super moves/spending and
custom-combo/alternate-mode gain modifiers are not enabled yet.

New captures log both entry and return of the original meter routine.
export_airguard_meter.py verifies 226 calls and exports five recoil arcs
containing 86 snapshots. test_airguard_meter.c replays those arcs in both
facings (172 checks), tests the victim-only initialization delay, startup and
contact gains, blocked/finishing contacts, round carry, and reset. Existing
combat regressions pass. Source hashes and disassembly are retained in
build/recovered-combat/airguard-meter-recovery.json and
build/recovered-combat/airguard-meter-disassembly.txt.

The build uses 58,652 bytes flash (2,788 free), 3,690 static SRAM bytes
(406 remaining for stack), and the unchanged 1,152,854-byte SPI asset pack.

Final verification: 1,026 AVR scenes averaged 58.128 rendered
updates/second, with 143,360 DAC pixels verified and no SPI deadline misses
or input overruns. All 236 reaction-entry/facing scenes and the 4,200-field
audio stress test passed without underruns. The simulation remains queued
at 60 Hz. The complete PackRom UZE is published to default/SFA2.uze.


## Mapped fighter voices and animated round endings (2026-10-15)

Renamed Ryu/Ken PS1 WAVs now map to Hadouken, Shoryuken, Tatsumaki,
three cycling damage reactions, and defeat. The stable SHA-256 catalog in
assets/sfx/voice_catalog.json preserves the original 28 clip IDs when filenames
change. Super voices are reserved. Ryu's recover clip is tentatively labeled
throw escape and remains untriggered; it is not a get-up or air-recovery cue.
Numbered unknown clips remain available in build/sfx/audition.html.

Simulation ticks emit small semantic voice events. The existing foreground
audio service starts the compressed SPI-RAM clip, keeping SPI reads out of
combat updates and the audio ISR. The single effects channel lets its current
clip finish: damage/defeat outrank pending move calls, ordinary pending events
expire after eight video fields, and defeat can wait up to sixty. Simultaneous
voices are therefore not mixed. Damage variants cycle without consuming the
combat random generator. The packed sample data is unchanged.

The old unconditional round-delay return and fixed KO pose have been removed.
The first 64 ticks after defeat run fighter updates at half speed; subsequent
updates run at normal speed. This scheduler is provisional, not recovered from
the SNES round-end code. Defeat reuses recovered launch/fall, ground contact,
and bounce poses/physics and remains down after the bounce. Airborne lethal
hits preserve height. The winner finishes their current move and returns to
animated idle, including after the match ends. Fresh commands and further hits
are suppressed, points are awarded once, and Start still resets the match.
Original KO-specific trajectories and victory celebrations remain to recover.

This combined build uses 59,798 bytes of flash (1,642 free) and 3,694 bytes of
static SRAM (402 bytes left for the stack). Graphics, music, and voice samples
remain in SPI RAM. Build output is packaged by PackRom with appended assets;
only verified builds are copied to default/SFA2.uze.


## Super character animations and recovered KO slowdown (2026-10-15)

All three levels of four super character sequences are now selectable:
Ryu double QCF + punch (Shinkuu Hadouken), double QCB + kick (Shinkuu
Tatsumaki); Ken double QCF + punch (Shoryureppa), double QCF + kick
(Shinryuken). One/two/three simultaneous attack buttons request levels 1/2/3,
limited by available meter, spending 48 per level. Select+L and Select+R are
level-one animation shortcuts, still requiring meter. Punches are B/Y/L;
kicks are A/X/R. Directions are relative to facing.

This is explicitly the requested character-animation pass. Super-specific
contacts, damage, projectile behavior, invulnerability, flash freezes, original
super parser/cancel gates, and CPU super selection are not yet implemented.
The CPU continues using its working normal/special attacks. The new super
sequences therefore do not damage the opponent. Their animation snapshots and
movement come from original-ROM execution; the double-quarter-circle parser
uses a provisional extension of the existing direction recognizer. Existing
regular-special combat remains unchanged.

There are 1,599 imported super animation updates (3,198 checked with both
facings), stored in 6,396 SPI-RAM bytes. Each active super reads one four-byte
pose/lift/displacement record per fighter update inside the existing safe work
window. Pixels also remain in SPI RAM. Seven new images and one separate
origin variant bring the pose library to 250 entries. Reused pixels with a
different super origin get a separate entry, preserving existing move origins.
The exporter records source hashes in super-animations.json. Brief one-update
transition images use their actual presented capture; below-ground coordinate
rounding is clamped to the floor. Full flash/effect timing is not claimed.

ROM C0:3030-303A loads a 90-count slowdown with a divisor of three;
C0:2AE4-2B07 implements it. Both captured lethal HP punches confirm 89 combat
updates at three-pass intervals before the final gated exit. The port now uses
that gate, retains lethal-contact hitstop during the slowdown, and then keeps
its existing 120-tick round hold. The captured extra 57-field interruption is
not imposed on the port: streaming/presentation stalls have not been separated
from intentional timing. Victory animations and the remaining original round
transition are still pending. See build/recovered-combat/round-end-recovery.json.

Verified candidate: 60,812 flash bytes (628 free); 3,712 static SRAM bytes
(384 stack headroom); 1,182,112 SPI asset bytes plus 51,200 framebuffer bytes.
The 1,026-scene combat test measures 58.1275 presented scenes/second. All 244
super pose/terminal-frame rendering fixtures passed in both facings without
missed SPI deadlines. Final publication remains gated on the audio/raster and
existing combat regressions, recorded in build/audio-fifo/published.json.


## Super startup pause and stationary backdrop (2026-10-15)

Super frame flag bit 0 now follows captured WRAM $1D7F in special-steps.bin. The existing animation records contain the startup hold: do not add a second delay. During flagged startup, only the caster startup record advances; the opponent, projectiles, combat timers, collision and CPU decisions stop. Controller sampling and ADPCM audio continue. The captured intervals are 55 ticks for Ryu Shinkuu Hadouken, 54 for Ryu Shinkuu Tatsumaki/Ken Shoryureppa, and 66 for Ken Shinryuken, across all levels. Caster startup pose changes and Ken's final charge movement are retained.

The display switches to a custom stationary radial backdrop in SPI RAM during this interval, then restores the scrolling stage. This is provisional effect art, not an extracted SNES effect. It uses the existing palette and 25,600 additional SPI bytes, with no image pixels in AVR flash. Both buffer histories are fully replaced in 50-byte spans, including offscreen pixels so subsequent scrolling cannot expose stale effects. Snapshot work reserves 23 whole scanlines before active video to accommodate the queued ticks from a backdrop replacement. The HUD remains visible.

Build memory: 61,230 flash bytes (210 free), 3,716 static SRAM bytes (380 stack headroom), and 1,207,712 SPI asset bytes. Super damage, super projectiles and CPU super selection remain pending from the prior animation pass.


## Shinkuu projectile, CPU super selection, and meter cue (2026-10-15)

Ryu Shinkuu Hadouken emits a projectile on captured animation update 63 at each level. Super frame flag bit 1 is the release event; bit 0 remains the startup pause. The projectile uses the three initial SNES Shinkuu impact descriptors and the original variance/damage tables. The current playable approximation permits 3/4/5 contacts, five moving simulation updates between contacts, and a final launch. It reuses ordinary fireball graphics and the existing clash behavior; the complete original per-contact descriptors, super-specific artwork, and cadence are not recovered yet. This is not a claim of fully original super projectile behavior.

Ken CPU chooses either existing super animation at close/mid range with sufficient meter and can cancel a connected normal into a super. CPU selection spends one level. Ken melee super hit detection/damage and Ryu super Tatsumaki contacts remain unimplemented from the earlier animation-only pass. Normal-to-super motion cancels use the recovered grounded normal cancel windows, including buffering a completed double quarter circle during hitstop. Native fixtures now exercise actual motion inputs for Ryu and Ken, both facings, on hit and block, plus a CPU normal hit-confirm.

Meter threshold crossings at 48/96/144 enqueue one authored ascending chime (clip 28, 1,138 SPI bytes) through the existing ADPCM SFX channel. It waits for the current voice to finish; it does not interrupt speech. Spending meter, saturation at level 3, and reset do not produce the cue. Audio audition mode ignores gameplay cues so clip iteration remains ordered.

Shared AVR function prologues (-mcall-prologues) recover space without changing the mixer ISR. Current build: 61,126 program bytes (314 free), 3,719 static SRAM bytes, 377 bytes stack headroom, 1,208,850 SPI asset bytes. Current ROM is packed with its assets into default/SFA2.uze after validation.


## Melee super combat and SPI metadata (2026-10-15)

Ken Shoryureppa and Shinryuken now use captured active boxes, hurtboxes, contact IDs, juggle allowances, damage/chip records, hitstop, and launch selectors. The same runtime imports Ryu super Tatsumaki records. Each animation entry is now five bytes (pose, lift, dx, flags, combat record index). The 65 deduplicated combat records are 31 bytes each in SPI RAM, read in one bounded burst when the record changes and cached for each fighter. Ordinary special damage/variance/combo lookup tables (1,565 bytes) also moved to SPI RAM. Pixel art and ADPCM audio stay in SPI RAM.

The initial full-cache build exposed a real stack collision in emulator testing. The final build reuses walk_cache, the 256-byte SD loading scratch buffer, as the compositor row buffer after loading ends. Scanout does not use this buffer. This saves 200 static SRAM bytes without reducing row capacity. Final static SRAM is 3,583 bytes, leaving 513 bytes for stack; program flash is 60,118 bytes (1,322 free). SPI assets total 1,214,029 bytes.

Validation includes 36 mirrored hit/guard fixtures across all melee super levels and nine original Ken melee-super damage dispatches, plus the normal combat and rendering suites. In the current corner fixture, Shoryureppa connects 4/6/7 times and Shinryuken 4/5/5 times by level. These are port observations, not claims of exact original full-combo counts: move-specific victim trajectories and whole-sequence comparison still need recovery. Ryu super Tatsumaki currently connects only once in the same fixture; its remaining combo behavior is incomplete. Super projectile-specific damage scaling also remains provisional; a captured projectile impact differed by one damage point from the shared special formula. Ken melee damage dispatches matched.


## Super victim trajectories and Tatsumaki chains (2026-10-15)

Recovered C0:A3E0-A409 recoil direction independently of guard facing. Super frame flags retain the original attack byte 7 direction override (including position-based recoil), without growing the 5-byte record. Ryu super Tatsumaki now pulls and pushes the victim through its alternating kicks instead of pushing away on every hit.

Recovered Shinryuken launch index 1: vx +/-170, vy 1248, gravity -63 in original 8.8 units. Reaction 11 now launches and lands into selector 31: 22 displayed roll updates, 21 movements at +/-875, terminal exit hold, then neutral. Both fighters have the original roll sprites in SPI RAM. This is a landing roll, not a wall rebound or ordinary knockdown/bounce.

Evidence: tools/export_super_victims.py validates 25 original launch initializations, 675 executed integration steps, and 62 original recoil-direction dispatches. Character-ID assertions restrict accepted captures to Ryu (0) and Ken (1). Native tests cover mirrored physics, full landing rolls, and all levels/facings. The Ryu-vs-Ken captured contact counts and port fixtures are Tatsumaki 4/8/12, Shoryureppa 4/6/7, Shinryuken 6/7/8. These depend on spacing and defender; they are not universal counts. Exploratory captures using character ID 5 are excluded from the evidence.

Validation: complete native gameplay suite, 316 super-rendering scenes, 252 reaction-rendering scenes, 1026 gameplay scenes and 4200 audio fields passed. Gameplay average 56.47 scenes/sec; no SPI deadline misses, input overruns or music/SFX underruns. At least 128 bytes above static SRAM remained untouched. Flash 60612 bytes (828 free), static SRAM 3583 (513-byte stack budget), SPI assets 1224645 bytes. The image remains a PackRom standalone UZE with concatenated assets. Global hitstop, shared-screen separation and super projectile impact sequencing remain approximations; this does not claim a frame-perfect full-game reproduction.


## Selectable Sagat CPU (2026-10-15)

Start + Right selects Sagat; Start + Left selects Ken. Plain Start restarts
against the selected opponent. Ryu remains the human-controlled fighter.
The opponent name updates in the top HUD. Selection persists across round
and match resets, but a fresh boot defaults to Ken.

Sagat now uses his own 81 captured ROM poses, 72 action/reaction profiles,
3,090 animation-update records, and 142 combat records in a 20,239-byte SPI
bank. Standing/crouching normals, jumping attacks, high/low Tiger Shot,
Tiger Uppercut, Tiger Knee, and the three super sequences are available to
the CPU. The CPU currently chooses level-one Tiger Cannon, Tiger Genocide
or Tiger Raid; captured higher-level timelines are retained in the bank.
High/low shots use different original collision heights and velocities.
Tiger Shot artwork is captured from the original ROM and reduced to the
existing 24 x 16 shared-palette effect slot.

Seventeen supplied Sagat PS1 clips are packed. The labeled tiger, uppercut,
knee, super, defeat and hit1/2/3 clips map to runtime events. Escape is mapped
to the existing throw-escape event but awaits throw gameplay. Victory, haha
and the six numbered clips remain available in the audition library without
invented gameplay assignments. Ryu/Ken clip IDs and meter cue 28 remain stable.
The audition stress mask now supports more than 32 clips.

All fighter graphics descriptors now live in SPI RAM as 14-byte records;
the descriptor cache loads only when a pose changes. Sprite, background,
effect, music and voice payloads remain in SPI RAM. PackRom concatenates the
complete payload into default/SFA2.uze; no companion data file is needed.
The existing 4 MB hardware requirement and loading/error display remain.

Final resource use: 58,724 flash bytes (2,716 application bytes free),
3,601 static SRAM bytes (495 bytes available for stack), 1,583,848 packed
SPI asset bytes plus 51,200 framebuffer bytes. The framebuffer allocation
still uses the upper SPI banks, so a smaller RAM chip is not supported.

Validation: 752 Sagat pose/facing renderer fixtures, 600 live Sagat match
scenes, 1,026 existing Ryu/Ken scenes, 316 existing super render scenes,
252 existing reaction render scenes, native combat regressions, loading
and error rasters, all 46 audio clips, and 24 gameplay voice dispatches.
The live Sagat benchmark rendered 53.28 updates/sec; the existing Ryu/Ken
benchmark rendered 54.57 updates/sec. These are rendered scene rates, not
a claim of 60 fps. Simulation still consumes queued video-tick inputs.
No SPI misses, music/SFX underruns or input overruns were observed. The
Sagat run left the entire 128-byte stack guard untouched; Ryu/Ken left 118.

This is a first playable Sagat integration. CPU decisions, arena constraints,
shared hitstop, victim physics and projectile impact sequencing retain the
port's approximations. Sagat close-normal selection, original cancel rules,
exact super combo counts and character-specific victim trajectories have
not been independently recovered. His captured action timings and collision
records should not be read as a claim of complete original gameplay fidelity.
Missing reaction artwork was captured by substituting pose IDs into the
original idle animation script, allowing the original graphics loader to
run; those art-only captures do not supply gameplay timing.


## SPI fighter tables and fight presentation (2026-10-16)

The 38 remaining ROM-derived fighter arrays (16,505 payload bytes) now live
in the packed SPI asset bank. Native tests retain the source arrays, while
AVR accesses use bank-relative 16-bit references and a 32-byte read cache.
The cache reuses loader scratch bytes 224..255; the 22-byte selected fighter
record uses bytes 200..221. The compositor only uses bytes 0..199.
Music boundary descriptors remain in flash because the audio interrupt
needs them without touching SPI. Fighter voice mappings and the 46 clip
descriptors are fetched in foreground from SPI RAM.

assets/fighters.json defines the roster, animation engine, voice row, shot
heights and projectile artwork. The generic sequence engine consumes bank
addresses from that registry. Its canonical 72-profile layout and six-byte
action attributes (meter gain/cost, voice, level, projectile ID and contact
limit) replace Sagat-specific runtime dispatch. To add another compatible
CPU fighter, supply its extracted pose library, sequence/combat bank, action
attributes, presentation sequences, anchors and audio mappings, then add
the registry entry. This is not a universal engine for every unique move:
Ryu/Ken retain recovered legacy execution paths, and new mechanics still
require code. The current character-select screen and ladder are described below.

Ryu, Ken and Sagat now have first-round intros and a recovered victory
sequence each. Intro scripts and original pose IDs come from executed
SNES actor states; stable artwork is captured by substituting pose IDs in
the original idle script, allowing its graphics loader to run. Combat pose
IDs are preserved when appending the 30 additional images. There are now
162 Ryu, 116 Ken and 91 Sagat poses. tools/recover_presentation.py and
tools/import_presentation.py retain the capture-to-runtime mapping.

A four-byte presentation record contains duration, 16-bit pose and next
record index. The roster directory and records are stored in SPI RAM; live
presentation state uses ten SRAM bytes. Intros lock both fighters and play
only on boot or a user-started new fight, not between rounds. Victories
begin after KO slowdown and the defeated fighter has settled. The winner
plays the original loop or held pose until the next round or restart.
The celebration lasts 180 simulation ticks before the next round. This
overall choreography is authored; alternate victory variants and exact
SNES round-transition scheduling are not claimed recovered. GameReset is
the bare combat-fixture reset; GameStartFight is the visible fight entry.

The super backdrop now applies the original clamp(channel - 12, 0) rule
to 5-bit stage RGB, then quantizes to the shared Uzebox palette. Recovery
checks 112 background colors across 12 Ryu/Ken super captures. The original
stage remains dark; it does not alternate bright colors. Caster colors are
preserved in the captures. The port keeps both fighters unchanged and uses
a precomputed 25,600-byte dark stage, replacing the former authored radial
effect at no additional SPI capacity cost. Index 15 supplies one exclusive
dark shade; the post-vsync callback changes only that palette entry. Stage
geometry and floor scrolling match the normal scene. Full-buffer transition
latency is measured separately; precomputation does not make it instantaneous.

SPI transfers now check their own scanline deadline as well as the outer
renderer budget. Catch-up simulation refills compressed audio between
ticks. Neither change adds an audio buffer or an SPI operation to the
audio interrupt.

The HUD is now 16 lines tall, reclaiming 16 stage rows. Life is red on yellow,
with black 3x5 names inside each bar. The separate RYU/VS/CPU name line is
removed. Player-one super is cyan, player-two super is yellow, with white
level separators. Compact per-matchup HUD templates remain in SPI RAM.
Sagat's laugh is still an unmapped taunt; an intro voice is not assigned
without evidence that this is the intended clip.


Character selection and three-fight ladder (October 16)
-----------------------------------------------------
The normal boot now opens a regular packed-background selection screen.
Choose Ryu, Ken, or Sagat with the D-pad; Start or an attack button confirms.
The preview plays the selected fighter's idle loop. Portraits are cropped
from the original captured SNES character-selection screen. Names remain
black inside the red/yellow life bars; super bars remain cyan and yellow.

Win two rounds against Ken, then Sagat, then Ryu. Mirror matches are allowed
and currently share the same costume palette. Losing a match or clearing
the ladder returns to selection. Start during a fight returns to selection.
Every new opponent gets first-round introductions; subsequent rounds do not.

Identity now selects poses, legacy timing/collision tables, voices and
projectile art independently of controller slot. Sagat instances have
independent live action records. Human Sagat supports QCF+P/K shots,
DP+P uppercut, DP+K knee, double QCF+P/K supers, double QCB+K super,
ground normals and neutral/directional jump sequences. Sagat remains a
sequence-based first implementation: air-normal input transitions, exact
cancel gates, alternate victory variants and full original-game parity
still require work. This selection change does not claim those recovered.

All three full fighter banks still load once at boot. The menu adds three
25,600-byte background pages and reuses the fighter pose library. All nine
HUD templates occupy 11,520 SPI bytes. Selection-only boot loading followed
by loading just the chosen pair is a future optimization, not implemented.
The current total fits comfortably within the assumed 4 MB SPI RAM.

The super treatment is a simple precomputed dark stage, without a gradual
fade or cycling whole-screen colors. It adds no extra framebuffer or audio
buffer. The measured entry/exit transitions take 6/7 video fields in the
presentation fixture; this is a visible approximation, not an instant
palette fade. Combat simulation still catches up using queued video ticks.
