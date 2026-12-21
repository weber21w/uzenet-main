# B5 owner space and original animation lifecycle — stage 1

Whole-game goal ACTIVE. This is progress toward the gate, not a completed gate,
new playable dungeon, or promoted game package. The cleanup exchange did not
advance gameplay; this continuation verified the pending AVR diagnostic and
staged routing. Authoritative worktree is M14Test-kiki-bridge-work.

## Current playable continuation

Frozen174 remains unchanged: default/keyhole174/LINKAWAK.UZE,
SHA256 8dc2a143f3bd80af44eca8b1d843fe8f45ec02783e1c5379c65603e38fe473c6.
Latest earned checkpoint: default/keyhole174/native-game1/checkpoints/
Link_s_Awakening_DX/slot_5.czs, SHA256
589bf205cb0854bdc6d5eb3d938bfa5c588bd358663832346eaf30a353dbb9d4.
B5(104,88), facing UP, HP5, key/leaves6, B sword/A Feather. Gate still closed.
Do not rebuild174 or any executed historical image/diagnostic.

## Staged code, not packaged or executed as a game

Eight Field owners now route B5 to dedicated owner30/GATE.UZE, preserving the
existing8-ID/128-code resident lookup ABI. chain.h recognizes owner30 and its
constructor rejects any other room/interior. There is NO175 gameplay bundle.
All eight changed Field programs plus GATE must be bundled together before
normal-controller execution can qualify this routing.

KEYHOLE_ONLY prunes B5's unreachable placed-NPC AI/draw/dialogue/intro handlers
and Meow routines. Inventory, ordinary player actions, BowWow, carried objects,
dynamic drops/poofs/fairies remain in source. Source constructors at B5 status0
and16 have no placed actors. Unexpected placed actors are rejected explicitly.
This does not prove complete behavioral equivalence for every dynamic effect.

Compiled all256 room choices in both normal and KEY_ONLY branches:512 checks,
only B5 changes26->30. default/keyhole175/owner-audit.json. KEY_ONLY branch uses
host table reads here, not actual native resident SPI proof.

Nine compiled profiles in default/keyhole175/programs (unexecuted/unfrozen,
editable): FIELD61092/3756, WILD61208/3756, ROAM61348/3756,
FERAL61376/3756, PLAIN60916/3756, GUARD61320/3756,
LEAP61030/3756, ITEMS61264/3754, GATE56708/3751 (flash/SRAM bytes).
GATE has4732 flash bytes free. Root probe61428/3765 has12 bytes free.
All previous full-game images are inherited; this builder does NOT rebuild
all30 images. Report wording corrected accordingly.

Private keyhole-videoMode14 selected for owner30; assembly flush/UART dispatch
lists include30. Full linked GATE instruction/SPI scanout model passed36 cases,
829440 DAC pixels: ordinary/shift0/+1/-2/invalid2, scroll/stride/HUD/banner,
9cycles/pixel,1820HSYNC, active offset298. This is a timing model, not actual
new owner30 IRQ/controller pixels, edge publication, OBJ margins or hardware.
See default/keyhole175/scanout/full-scanout.json.

## Correction to earlier animation assumptions

Prior166 wording that the clock is never reset on B5 entry was too broad:
- Original02:7989 and01:4460 room/warp completion set count255, retain offset.
- Original00:2D50 tileset reload resets BOTH count and offset to0 and dispatches
  without increment. Village/group3 therefore loads frame at offset64.
- Room completion is not itself proof of a tileset reload.
- Eligible original Vblank increments the count even for group0; shared offset
  masks are15 for2/3/5/11/12,7 for8/14/15/16,3 for9/10/13.
- Other groups can copy graphics without advancing that shared offset.
- Eligibility uses gameplay>=11, windowY128 and all five busy/load flags clear.

world_animation_phase.h implements only these pure clock/lifecycle operations.
Host21672 original-instruction comparisons pass (18432 dispatch,2048 across
both completion prefixes,72 reload,1120 eligibility). Full graphics copies,
actual native event mapping and globally transported clock remain unfinished.
The174 WorldBgState animation bytes0,0 are UNQUALIFIED and must not seed this.

Distinct frozen diagnostic default/keyhole175/phase-harness/PHASE175.UZE
61952 bytes, SHA256
f64ac5af2a32919c668e9eb2150a79ec104b271b1249754af15c8894f29dd0cd.
Frozen BEFORE execution; NEVER rebuild it. Native-phase1 passed20648 comparisons
against executed original instructions:18432 fields,1024 room-ready,72 reload,
1120 eligibility. Every21 sample RET was explicitly advanced; mode and output
length checked each time, R1zero, equal sample SP,129024 SPI bytes outside the
2048-byte result region unchanged and write-watched,3823 free-SRAM guard bytes.
All frozen files rehashed after execution. The single native room-ready helper
is compared to02:7989; the host also checks01:4460. This isolated CLI/SPI fixture
has no live IRQ/graphics/game controller flow. No hardware claim.

## Continue the actual gate, then the whole game

Next install source-qualified clock/lifecycle and raw B5 BG166 graphics/frame
selection, known incoming history and fully composed shake margins (including
possible offscreen OBJ), republish432 tail bytes after HideoutFinish. Audit all
writers and file/session reset policy before assigning transient/status/clock
SPI regions. Integrate original C0 contact with exactkey6 (do not consume),
16-slot transient scheduler223, blocked input/shake/BG patches/status/audio and
70-frame music tail. Apply source object backup/native physics/history patches
at their real times; implement normal KeyCavern entrance and dungeon content.

Candidate KEYHOLE payload bank0:12408..18104 inclusive, edges18105..18488;
transients bank1:5FB0..5FF0; clock gap4FA0..4FFF and status18D0 area are only
candidates, not audited/reserved. Other room loaders reuse scene space.
Do not silently manufacture a source clock from the old checkpoint or room ID.

Embed GATE and KEYHOLE.DAT INSIDE one padded dependency .UZE. No loose runtime
files or per-dungeon downloads. Keep174 checkpoint and all failed lineage;
normal controller/SPM validation still required. Full game/newgame/save fidelity
and physical SD/FAT latency, SPM/reset/powerloss, EEPROM, video/audio/controller
and long-session hardware checks remain unfinished. Public release unchanged.
