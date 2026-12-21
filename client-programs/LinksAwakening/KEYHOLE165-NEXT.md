Source165: complete private shake renderer
=========================================

Goal ACTIVE: entire playable game, ONE padded dependency `.UZE`, normal
controller progression and eventual hardware validation. Previous goal turn
was progress: native transient storage5624cases and isolated shake emitter.
This turn integrates that emitter into the complete Field/Plain video ISR
and verifies its actual output. It does not install a playable keyhole gate.
No subagents; all own tools/processes terminal after native-video5 PASS.

Private renderer and staged Plain159
-----------------------------------

New `keyhole-videoMode14/` is a copy of the normal unpacked Field video mode.
Only its core and SPI renderer differ. The existing `videoMode14`, packed
`genie-videoMode14`, and shared/local kernel remain byte-identical to frozen
158. `default/Makefile` now selects the private mode for5:26 only. Other
program owners retain their existing renderer. Never rebuild frozen158.

`live_shake` selects SCX+1 or-2 for the128playfield lines;0/other values and
all16HUD lines use normal output. Full scroll and banner behavior remains.
Its one explicit state byte fits existing alignment padding: the staged
Plain159 total is59074flash/3756SRAM, compared to57986/3756 before, an
increase1088flash bytes. Free flash2366; this is before all actual gate IO,
source edge history, collision, room/file status and entrance hooks. It is
not a complete native gate fit claim.

Three direct edge DACs per line occupy432 bytes at the END of the existing
57-tile pixel cache, offset1392..1823. Layout per line is right, left0,
left1. These pixels are caller-provided, not fabricated from visible pixels.
The ISR reads144triples; HUD triples are ignored. Loading them consumes an
existing nine-cycle command wait, so no permanent margin SRAM is added and
the normal80-byte framebuffer format is unchanged.

Publication contract still needs actual game hooks: finish tile flushing,
then populate the idle cache tail before clearing live_busy and exposing
nonzero live_shake. Cover AI/cache writers with live_busy while shaking.
Every subsequent composition may overwrite the tail and must republish it.
Menus, transitions and room loads must disable shake first. The diagnostic
proves its own published-cache lifetime, not this uninstalled game lifecycle.
MusicService/TrackId use at most the FIRST512 cache bytes, below offset1392;
they do not by themselves overwrite the edge tail. Audit all active writers
when installing the gate; do not generalize that fact to arbitrary loaders.

Linked full-frame verification
-----------------------------

`tools/test_keyhole165_full_scanout.py` PASS36complete frames/829440DAC
pixels: shifts0,+1,-2,invalid2; ordinary framebuffer, horizontal scroll
originA02C/stride160, vertical originBE00/stride80; banners0,F1,F4.
All144lines, every9-cycle DAC interval,1820-cycle HSYNC periods, first active
offset298, and initial HSYNC equal frozen158. All8palette pages retained,
HUD unshifted,432margin bytes read-only/in-bounds. Blank145HSYNC path passes.
Result `default/keyhole165/full-scanout.json`.

Integration failures caught BEFORE native execution and corrected:
-Trimming the command wait by2 allowed only15cycles between SPI writes.
 A balanced15-cycle selector plus OUT supplies16, with the other saved
 cycle taken from a different wait.
-The end-of-frame path needed2cycles removed to match the added active
 path jump. Nonzero banner selection needed a shorter pointer load and
 fallthrough, rather than an unremovable padding subtraction.
-The odd stream needs byte1 prefetched during the porch. Starting that
 transfer at the active entry reads it8cycles too early.
Build/model logs are retained under `default/keyhole165/`.

Staged `default/chain-plain159` has NEVER been executed as a game and has NOT
been frozen as a game release. It remains editable for actual gate
integration. Do not mistake its video proof for game159 gameplay proof.

Frozen full-IRQ diagnostic and actual emulator output
----------------------------------------------------

`tools/build_keyhole165_video_harness.py` builds a DISTINCT diagnostic with
copies of the real private video core, kernel, mixer and SPI driver objects,
plus autonomous source rumble223 and a synthetic multicolor framebuffer.
It freezes all headers, objects, sources and binaries BEFORE execution.
`default/keyhole165/video-harness/VIDEO165.UZE`:61952padded bytes,
SHA256 `337d552461cbabf29ecbdf8f6afbe1a42751dcff44791e3da2608d2727950ce3`.
Its linked program is9560bytes; it is NOT a game candidate. Never rebuild or
modify this frozen diagnostic; use another directory/version for changes.
The initial duplicate game_vsync_enabled definition was a link-only failure,
retained in `video-harness-build1-failed`; no failed binary was executed.

`tools/check_keyhole165_native_video.py` native-video5 PASS:
-223 autonomous original-timer updates and one explicit display-drain field.
-Each update waits through the real full video interrupt with32 register
 patterns; all32 match after it, including r1zero and saved main registers.
-No missed preparation/error; actual full128KiB SPI remains unchanged,
 watched for any write after initial setup;938-byte free-SRAM guard prefix
 intact. Loaded FLASH and every frozen diagnostic file rehashed exact.
-20 actual complete captured images,460800DAC pixels exact, including
 plus/minus transitions, all tile palettes, supplied edges and fixed HUD.
-The captured complete image is published TWO preparation markers later
 than the IRQ counter change. The checker uses one fixed delay and verifies
 the exact expected pixels across both direction changes; it never accepts
 either old/current output as interchangeable. The one drain field allows
 the final requested images to be published. This also validates frame0.
Result `default/keyhole165/native-video5/results.json`; tool36371 terminal0.

Host observation failures native-video1..4 are retained: unsupported WATCH
LIST key, then captures requested at IRQ completion/one preparation later
showing black startup or the previous unshifted field. A separate unmodified
diagnostic observation confirms stable nonblank output. Correcting capture
publication timing required NO ROM/header/object rebuild. Actual runtime
checks through these branches did not establish gameplay and are not added
to the final223 count.

Verified game unchanged
-----------------------

All2169 frozen native158 files rehashed exact. ONE padded
`default/chain-bundle158/LINKAWAK.UZE`,22263906bytes,29programs83assets111entries,
SHA256 `b413caf747f029f4938625d287c101d068778b9678dc0a76b64a6fcbbb690b69`.
No separate runtime SD files. Existing5125 targeted controller/active-video
preparations remain the latest GAME progression evidence. Public release
unchanged. Source Makefile now intentionally selects the NEW private Plain
renderer for future builds; frozen158 source and binary are unchanged.

Next: actual gate, original margins and playable traversal
---------------------------------------------------------

1. Establish original B5 offscreen edge pixels for real incoming room/scroll
   history. The32-column Game Boy BG ring may retain preceding room data;
   the exporter currently redraws only80visible objects. A canonical clean
   extractor frame does NOT prove real history at columns31/20. Also qualify
   clipped offscreen sprites if BowWow/carried actors can reach those edges
   while Link is at the keyhole. Do not substitute zero, visible-edge repeats,
   or a single16-color palette for source margins.
2. Install the source16465-byte separate transient store and native223 gate
   update. Bind actual B5 C0 solid collision and nativeUP1->sourceUP2, Slime
   Key exactly6, per-file room status and opened reentry. Input/menu blocking
   must follow source global busy and gates; preserve carried/Bow state.
3. Stage1313-byte KEYHOLE.DAT patches/text231/sounds inside one.UZE as entry112.
   Load real margins into an audited SPI region and republish cache after
   composition while shaking. Apply source patches24/8 and C2->E3 plus
   BackupObjectInRAM2 at8. Original audio immediately resets active music;
   noise4frame0/noise42frame62/jingle35frame214; global default5 resumes
   frame292,70after rumble ends222. Do not cut the sound/global scheduler.
4. Rebuild/freeze full game159 BEFORE gameplay; route normally from the
   actual native158 earned Slime Key checkpoint via physical SPM into new
   Plain. Verify gate, full video/audio, real entrance and reentry without
   patching player/key/room state. Current private renderer proof includes
   no gate controller or Key Cavern gameplay claim.
5. Implement Key Cavern/rest game, full generic entity lifecycles, durable
   saves/new files/EEPROM/power cycles and newgame-to-ending progression.
   Physical SD latency/seeks/SPM/returns/audio/video/controls/long sessions
   remain unverified hardware requirements. Goal is nowhere near complete.
