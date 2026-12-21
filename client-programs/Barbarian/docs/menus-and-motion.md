# Build 12: menus and consistent motion

The game still advances at the original 50 Hz. Animation selection, hit boxes,
damage, random numbers and rollback state are unchanged. Presentation now
approaches canonical positions across walking, attacks, recovery and landing
instead of snapping when leaving a walking state. Normal combat movement is
limited to two screen pixels per simulation tick; vertical movement to four.
The gnome uses a fractional seven-sixteenths pixel step. Existing corpse
dragging retains its nine-sixteenths step. Wounds follow the displayed fighter
position, including vertical movement. Original sprite-frame timing remains.

Scene changes, rewinds, large teleports and death poses still reset to their
canonical anchors. Presentation variables never enter collision calculations
or network snapshots. A render with no elapsed game ticks cannot advance a
position. Direction reversals can settle without the old forced cell snap.

The title opens explicit mode selection: Solo, Local Versus, UzeNet Online,
and Controls. Up/Down chooses; A or Start confirms; B goes back. Offline Start
returns to the mode menu. Start+Select joins/leaves UzeNet. Online screens show
link initialization, connection/wait status and errors, with A/Start to retry
and B to cancel. Held Start cannot select repeatedly or restart a new game.
The existing offline L/BTN_SL decapitation shortcut remains available.

Connection cancellation is latched in the VSYNC callback, including while the
retry screen is loading. Closing consumes the cancellation key, preventing an
extra Back action when returning to the menu. The status screen is drawn
before starting the ESP entry pulse, then the adapter is polled immediately.
The intermittent pre-game backend ticket timeout is not claimed fixed; it now
has an explicit error/retry path.

Menus use a small flash-resident 3x5 font and the existing SPI framebuffers.
They do not add a framebuffer or change the raster/mixer assembly. SD loads
run from the main loop rather than nested drawing calls. The two timeline
caches now use their actual maximum lengths (113 and 112 bytes), with bounded
reads, saving 15 SRAM bytes. The connection's 25-byte START packet borrows the
large small-actor cache while composition is suspended; START owns it until
its reply/TX finish, and scene loading invalidates sprite-cache IDs before
play resumes. This removes a duplicate 25-byte allocation.

Application flash: 60,206 / 61,440 bytes. Static SRAM: 3,576 / 4,096 bytes,
leaving 520 bytes for the stack. SPI reservations remain 126,028 bytes.
This is a local development build; published build 11 remains unchanged.

Checks: `make check-frontend`, `make check-motion`, `make check-spi-logic`,
and the AVR smoke harness's `--menus --consistent-motion` flags. The frontend
host check covers online/offline builds, held keys, mode selection, controls,
cancel/retry and entry ordering. The motion host check covers 21,046 immutable
renders. The SPI logic comparison covers 2,642,784 source-equivalent passes.
Native reports and screenshots are under `build/menu-motion-*`.

Validated ROM SHA256:
`d3d0872c43453691d69f71f25af0020614373db831e361fc93e812442aadfb97`.
The authoritative full AVR report is `build/menu-motion-validated/results.json`:
113 gameplay/render fixtures, 24 motion-transition cases, menu flows, original
endings, dragging and the decapitation shortcut all pass. The observed stack
watermark leaves 158 bytes untouched. The combat clock averaged 50.1 Hz with
no raster deadline misses or music/SFX underruns.

The paired contact profiles (`build/menu-motion-contact-before/results.json`
and `build/menu-motion-contact-measured/results.json`) run the same close-range
sword-hit harness against published build 11 and the new ROM. The largest
visible knockback step drops from 10 to 6 pixels; both sustain a 50.0 Hz game
clock. This measures visible movement, not a promise of 50 distinct animation
poses per second. Walking keeps the two-idle-field/three-tick catch-up limit.
The current two-console report is
`build/network-room/20261027-142024/results.json`: five settled checks over 320
updates, with matching state and zero music underruns.
