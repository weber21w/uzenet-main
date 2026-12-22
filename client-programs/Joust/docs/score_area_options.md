# Score-area proposals after public build 56

The current score renderer fills columns 4..15 at tile row 21 black: x32..127,
y168..175, 96x8 pixels. It then emits P1/P2, six BCD score glyphs in tens and
L plus up to three life digits. Leading score spaces and unused life cells stay
black because the whole span is cleared. Native sprite coverage clips the same
whole row so all world objects remain below it.

Preview A restores rock under unused cells, leaving black backing only behind
actual visible character tiles. Same readable font; no new HUD compositing RAM
tiles required. At score zero with L4 only five cells need black backing (40x8),
versus twelve now. At large scores/lives this grows toward the current width.
The disconnected small plaques and restored texture are visible in the preview.
Implementation must restore source rock tiles currently omitted by the native
flash builder and make sprite clipping track actual occupied HUD cells. Actual
flash fit and timing are not built or claimed. Previously clipped world objects
may need additional ordinary compositor tiles in recovered gaps.

Preview B uses a compact 3x5 fixed-pitch HUD in a small inset plaque. A six-digit
score plus P1 and L4 needs 48 pixels of width and seven pixels of black backing,
with room for up to three life digits extending to 56 pixels. It preserves more
base art and consistent score alignment but uses a smaller font. Packing runtime
score combinations into destination background tiles requires approximately six
RAM tiles for one-digit lives and seven for longer lives at aligned x=56. These
come from the existing 49-slot pool (192..224 bytes already allocated), reducing
available sprite tiles; they are not extra permanently allocated SRAM. Changed
text packing/stack/deadline behavior would need implementation and measurement.

Recommendation: A first, given the preference for readable new font shapes and
retaining sprite tile capacity. B remains a possible visual/renderer tradeoff.
Both proposals preserve score values, omit the units digit as before, and keep
all text white. The preview examples use current source rock behind an actual
build-56 emulator scene; overlays are mockups, not a new ROM.

Artifacts: default/native/score-area-previews/score-options.png, individual
current/occupied-only/compact-scene.png and report.json.
Regenerate with tools/preview_score_area.py. Public/local ROM remains build 56;
SHA256 8212a106362efc719feefb9836d44e1e596e4787e15749a67a692366abfa12c0.
