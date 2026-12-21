# Decapitation range correction — 23 November 2026

The port now preserves the original sound-only outer band against late high
guard, middle preparation/exit and neck windup. These contacts play the clash
sequence without damage, points, hurt counters, pose replacement or phase reset.
Close fatal contacts remain fatal; held middle guard takes ordinary damage.
The same rules apply to both public and full editions.

The reference is the original collision/reaction code, not the remake. The
280 captured original-routine calls in `data/amiga-decap-distance.json` were
reaudited, including 64 sound-only results where all 64 defender-record bytes
remain unchanged. Original next-state zero returns after sound at 0x2ddc8,
before score/health handling, despite the raw row containing points=100 and
health-mode=1. This pass reuses those captured original calls; it does not claim
a new natural-input Amiga replay. Original source/probe/code hashes are retained.

Distances are normalized per shared guard-body origin: original headbutt range
zero corresponds to port actor gap four. The resulting ranges are:

| Target | Fatal port gaps | Ordinary port gaps | Sound-only port gaps |
|---|---|---|---|
| First high guard | 1–5 | — | — |
| Late high preparation | 1–5 | — | 6–7 |
| Held high guard | 1–6 | — | — |
| Middle preparation | 1–5 | — | 6–7 |
| Held middle guard | — | 1–7 | — |
| Middle exit | 1–5 | — | 6–7 |
| Neck windup | 1–5 | — | 6–7 |

Gaps beyond these bands miss. The original captured gaps 0..4 map to port 4..8;
closer port contacts are retained controls. `data/amiga-decap-distance-port.json`
records the normalized seven-pose scope. Other attack/target classes are not
certified by this correction.

`barbarian_contacts.inc` adjusts only the local active decapitation weapon tip
by one cell for first-high and held-middle pictures, preserving canonical actor
coordinates/hurtboxes. The other guard picture returns its unchanged phase for
the outer band. Existing callers request the clash for results below 64 and
retain the current phase. The held-high state is explicitly excluded. Neutral
weapons, other heights/classes and crouch-entry ordinary reactions retain their
separate gates. No new state byte, synthetic damage state or score award is used.

To fit the correction, `tools/outline_logic.py` places its existing shared
instruction pool before the PostB logic section, between the two largest
passes. The full edition now relaxes 339 of 1,026 helper calls to RCALL; the
public edition relaxes 333 of 1,020. These sites each save two flash bytes and
one CPU clock. All 114 full / 117 public helpers have exactly the preceding
instructions/operands. Calls still use two transient stack bytes and preserve
SREG. The instruction whitelist and guarded zero-frame Contact return remain.
This changes placement, not the gameplay algorithms in the helpers.

Final flash: 60,832 bytes full / 58,214 public, leaving 608 / 3,226 bytes.
Static SRAM stays 3,654; SPI RAM stays 129,397 reserved / 1,675 free. Canonical
state/snapshot remain 133/139 bytes. Contact has a zero-byte local frame and
15 saved registers; no hardware access, CLI/SEI or new interrupt exclusion.
The linked fixtures observe 74..447 clocks for Contact; this is not a full-frame
worst-case timing guarantee or a whole-game FPS improvement claim.

Evidence is frozen in `build/amiga-decap-fix/verified/final-check.json`:

- 616 source-derived helper cases with active/neutral weapons and complete
  state checks; 150,896 linked AVR comparisons across both editions, including
  the previous standing/crouch/guard/roll controls.
- 2,642,784 complete host logic/state/ordered-sound comparisons with the
  expanded per-actor reference; frozen reference files remain untouched.
- 392 native decapitation cases per edition plus 168 phase-boundary cases per
  edition: 1,120 total. Seven poses, both actors/facings, health 1/12 and near/far
  boundaries; health/score/clash/hurt counters and fatal/public reactions agree.
- Previous overhead, headbutt/knee, crouch, full/public corpse and fatal-HUD
  checks; all resident media, pause/hash and renderer-facing controls.
- Both editions: 128 exact music parameter frames / 1,200 combat fields, zero
  gameplay SD reads/seeks/underruns. Observed stack margin 147/155 bytes.
- All 24 effects DAC-exact, plus controlled music/two-looping-effect stress:
  1,200 fields, 1,000 renders, 12,080 decoder calls, zero SD/underruns and 165
  bytes observed untouched stack margin. Existing rollback sound suppression
  isolates the stress controls; FIFO/SPI media are not injected.
- Continuous 262-sample audio, exact sync, both Timer1 deadlines/nested exit,
  UART forced pause/resume/cancel/disconnect, 18/17-clock SPI cadence and five
  two-console settled checksums. Network uses the audited network emulator;
  media checks use the separate native media emulator.

Both 243,101-byte packages embed the same 181,149-byte asset payload with
PackRom `dependency=` after the 512-byte header and padded 60 KiB program.
Original PNGs/assets and the continuous 15.734 kHz audio implementation are
preserved. Deploy only the chosen UZE, keeping its filename:

- `default/BARBARIN.UZE` full:
  `62c21bcfe645057e0ddd5bed5e684d559aa7c7873dba6ac2d311b8f60eba5bea`
- `default/BARBCENS.UZE` public:
  `b4c506ffeb59fb4bc4394ae100fb98c7fd44513600822db3340dabbcd8e03c99`

No separate DAT or manifest is required at runtime. This resolves the previously
recorded seven-pose decapitation-distance follow-up. Hardware listening/scope
validation remains outstanding; the measurements above are emulator/model
results and do not certify every Amiga gameplay aspect.
