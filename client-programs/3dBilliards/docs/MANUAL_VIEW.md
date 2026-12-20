# Manual camera and deeper table (historical)

The current preview supports a full circle. See [ORBIT_360.md](ORBIT_360.md).

While aiming or setting spin/elevation:

- Hold **R + Left/Right** to move the viewpoint.
- Hold **R + Up** to center the view.
- Hold **R + Down** to restore automatic aim-following.
- With a mouse, hold **right button and drag horizontally** to move the view.
  Right-drag **up** to center, or **down** to restore automatic following.
  A right-click without a drag still opens/cycles spin and elevation.
- R can also be held on a joypad while moving a mouse. Both mouse buttons
  retain the existing pause behavior.

There are nine cached viewpoints, not a full 360-degree orbit. Manual movement
stays selected after releasing the controls. The wider depth-dependent shift
makes the near rail and far cushion move differently. The table is framed to
keep the pockets visible at both extremes, with a deeper front apron, lighter
lip and floor shadow. Balls, pockets, shadows, cue and aiming guides share the
same projection. The camera holds still through the stroke and physics.

The shared gameplay sources, simulation flags, and wire protocol remain pinned
to power-r1 (`0x9f9e1acd`). A presentation adapter is force-included only for
`billiards_game.o`: it removes camera gestures before gameplay consumes or
transmits a packet. Ordinary controls pass through; a right-click is deferred
until release so that dragging does not also open spin or alter the shot.
No Ball or Match fields are read or written by the camera adapter.

The table cache uses the existing 128 KiB SPI RAM. Identical raster rows share
ROM span sequences. The manual mouse state adds one SRAM byte, leaving the
64-byte static guard intact and the existing 400-byte main stack reservation.
The source still builds one padded `.uze` with its concatenated dependency
payload. No runtime sidecar file is needed.

All nine cached images are checked pixel by pixel against the independent
polygon raster. The framebuffer oracle checks dirty restoration, both banks,
interrupted SPI operations, pocket registration and completed-frame publication.
Native AVR tests check manual left/right/center/auto, mouse dragging and normal
clicks, preserved shot setup and ball records, and shot freeze, with static and
main-stack watches. Exact cartridge hashes and timing receipts accompany this
preview. This local candidate has not been published to uzenet.us.

Final native timing at maximum power: 204 physics ticks, with 9.224 simulated
seconds completed in 9.217 video seconds. Peak transient backlog was 17 fields;
average real-time progression is preserved, with the existing uneven pacing
during the busiest part of a break. Camera redraws in the controller test
completed within three video fields. Program usage is 61,148 / 61,440 bytes;
static SRAM is 3,264 bytes. The padded cartridge is 61,992 bytes.

The private Room/Identity match fixture requires an emulator built with
`FLAG_OPENSSL=1`; the default emulator configuration disables native TLS.
This test setup uses fresh local identities and the pinned service revision.

A final six-shot mixed 3D/2D match passed over verified private TLS, including
manual movement of only the 3D camera while ball and match records stayed
unchanged. Each shot ended with identical game state on both clients.
See `docs/validation/manual-view.json` for the final cartridge identity.
