# Normal 128K rendering feasibility studies

These files are experimental. The normal Makefile does not link them.
These studies use baseline `23c69e298b7b13b88fb317815f4bebb557ad8300733dc3c9ee71afd52366098e`.
See HANDOFF.md for the current playable build and resource budget; these
clipping prototypes are not integrated.

## Read only the drawable hero rows

`hero-art-clip.S` reads the contiguous span of sixteen-pixel hero artwork
needed by the prepared three-band slot list. A band is drawable when any
slot is below254. Missing bands at either end trim the SPI transfer; an
internal missing band stays in the single contiguous transfer. The helper
handles all-clipped heroes without issuing an illegal zero-length SPI read.
It ignores the third band when fine Y is zero. Timer artwork is outside this
prototype's scope.

Run from the repository root:

```sh
CUZEBOX_HEADLESS=1 python3 tools/check_hero_art_clip_study.py
```

The study runs6144 native AVR output comparisons against the retained
arithmetic compositor with the complete original artwork: every fine X/Y,
all eight band masks, each of three possible drawable columns, all four hurt
color settings, mixed254/255 clipping, last sprite slots and cache/art guards.
It also checks that each requested SPI span is exactly the first through last
needed source row. Each individual-call measurement checks the ordinary ABI.

Timing is a component estimate, not a gameplay benchmark: measured helper
instruction overhead with a mock reader is combined with native calls to
the unchanged game's actual SPI reader. It includes the extra caller
instruction, but excludes linker relaxation/call-distance changes from a
future integration. Results are in `build/128k-hero-art-clip-study/result.json`.

The helper occupies102flash bytes; replacing the existing immediate byte
count with fine-Y setup adds another2bytes. The game has4bytes free, so this
prototype needs at least100additional bytes recovered elsewhere. It adds
about80..82cycles for a full128-byte read. Representative clipped transfers
save about1067cycles for64bytes or2077cycles for8bytes. The implementation
is **not retained in the playable build**: clipping wins alone do not justify
slowing full reads and exceeding the flash budget. Next exploration, if
pursued, should first investigate a much cheaper boundary-only fast path and
measure how often real gameplay takes it.

## Reuse unchanged sprite work

The normal renderer already reuses fireball artwork within DrawShots and
caches raw/expanded background tiles in SpriteBackground. Its128-byte hero
frames are already in packed4bpp form in SPI RAM. A raw-art cache in the same
SPI RAM would still need the same128-byte transfer. The shared SRAM artwork
buffer is deliberately borrowed from the pair LUT and reconstructed after
composition/publication, so it cannot retain hero artwork across frames.

Reusing a finished hero composite is a different, larger change. Its key
must cover pose, player/palette/hurt color, fine X/Y, footprint clipping,
background content/phase and overlapping sprites. It also needs cache
storage plus fill/readback and invalidation code. The256K word renderer's
packet cache cannot be linked into the packed-pair renderer as-is. This
study does not establish a net benefit or implement a composite cache.

## Cheaper boundary-only fast path

`hero-art-boundary.S` uses the viewport-relative Y that the caller can derive
from its existing bounds calculation. Its precondition is a sixteen-pixel
hero that has already passed the vertical visibility checks: relative top
must be-15..191. It deliberately does not handle timer artwork, fully hidden
heroes, horizontal clipping or capacity-only exclusions.

```sh
CUZEBOX_HEADLESS=1 python3 tools/check_hero_art_clip_study.py --boundary
python3 tools/link_hero_art_boundary_study.py
CUZEBOX_HEADLESS=1 python3 tools/study_hero_art_boundary_workload.py
```

The caller prototype derives the relative byte from the still-live low bytes
of `py+15` and the upper viewport boundary using SUB/SUBI, then stores it in
existing stack slotY+1. The prior preview has finished using that slot; the
pose remains inY+5. Replacing LDI count with LDD retrieves the byte at artwork
load time. This uses no additional SRAM. The three setup instructions also
execute for the timer in the trial caller (three extra timer cycles); the
timer overwrites that stack slot before reading it.

The boundary fixture checks26496 native AVR output cases: all207 accepted
relative positions, eight fine X values, four hurt colors, all three drawable
columns and all-slots-exhausted, including source/destination page carries
and complete artwork/cache guards. The independent full-art arithmetic row
compositor remains the pixel oracle. It is a geometric boundary test, not
an assertion that the capacity-aware slot and boundary prototypes read the
same spans.

With linker relaxation the helper is48bytes. Measured component overhead
for a full hero read is about10cycles including caller setup (previous slot
scanner about80..82). A half-image read saves about1130cycles, and an
8-byte read saves about2130cycles. These remain component estimates, not
full-game timing. The separate real-object trial link grows flash by56bytes
to61492,52over the application limit; SRAM stays3903. Its control link is
byte-identical to the canonical executable image. Additional address/layout
effects make final growth slightly larger than standalone helper arithmetic.
The oversized trial ELF is intentionally never packaged or boot-tested.

The workload observer samples actual artwork-call registers after local
preview during controller-driven level1 movement/fire in all four directions.
It verifies movement in both axes and live shots. All128 sampled main-hero
draws are vertically inside the viewport, so this sample saves zero artwork
bytes. The observer uses breakpoints and is not a deadline benchmark. It
also does not establish clipping frequency for two-player play or other
levels. There is no evidence here to promote the fast path into the playable
single-player build. Both canonical cartridges remain unchanged.

Final boundary reports are under `build/128k-hero-art-boundary-study/`:
`result.json` for the native fixture/component timings, `link/result.json`
for actual flash cost and7445 caller-coordinate checks, and
`workload/result.json` for actual draw inputs.
