# Iteration 277: 62 RAM tiles (local build 147)

Build 147 recovers 16 SRAM bytes by removing four obsolete Atari display
objects. Together with build 146's 17 spare bytes above the stack reserve,
this fits a 62nd 32-byte RAM tile and leaves one spare byte. Local development
only; public build 142 is unchanged.

| Measure | Build 146 | Build 147 |
| --- | ---: | ---: |
| Game RAM | 988 | 972 |
| Fixed SRAM | 1951 | 1935 |
| RAM tiles | 61 | 62 |
| Available stack | 193 | 177 |
| Required stack reserve | 176 | 176 |
| Measured peak stack | 145 | 145 |
| Minimum untouched stack | 48 | 32 |
| Program bytes | 61294 | 61272 |
| Free program bytes before assets | 146 | 168 |
| Room state plus carry/frame | 991 | 975 |
| Room wire bytes / chunks | 992 / 62 | 976 / 61 |

The removed objects occupy logical addresses 0x1c30..33, 0x1c82..85,
0x1c86..89, and 0x1f5c..5f. They formerly stored graphics, palette/width,
graphics-page and X-coordinate descriptors for Atari scenery. Native static
scenery is built from flash and does not read these objects. Original background
initialization was their only native writer. Live spawn-platform, lava sparkle,
bridge, flame, shake and dissolving-platform state remains. The original
spawn/sparkle pointer tables are checked independently for overlap with the
deleted ranges. No live timer or flag representation changes in this build.

The assembly initializer now copies 29 rows instead of 33; its count is emitted
from the generated table. The generator rejects removed rows that still have
mapped bytes and validates every retained four-byte span. This also saves 24
table bytes; changed instruction distances account for the final 22-byte program
saving. The old map remains in `include/joust7800_native146_ram_layout.h` and
Python selects it with `RamLayout(True, revision=146)`. Current HUD/object-flag/
wave-flag offsets are 878/940/971. Room padding remains one zero byte on the
wire, without allocating SRAM. Both online peers must use build 147.

Validation uses the current user's CUEX fork at commit
`70a80ad5dff491d4dab2b171fa5c2160883f5085`; remote HEAD was checked and matches.
The isolated OpenSSL-enabled executable SHA-256 is
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
AVR GCC 7.3.0 built the ROM. All runtime stack probes explicitly use guard 16.

- 19,200 portable frames and 384 AVR updates across 96 live-state fixtures
  match build 146, comparing every surviving physical RAM byte and emulated
  carry. The replay's initially copied report-size literals were corrected
  from 998/988 to 988/972 after completion; its startup assertions and actual
  replay used the correct maps throughout. The retained script reports the
  corrected sizes directly.
- 1,024 background initializer comparisons cover all initial byte values in
  four pattern families, complete physical RAM, both guards, carry and r1.
  Original C and tables are the oracle, omitting only the four deleted objects
  and the already removed RenderListCount write. Final SRAM dumps are also
  reconstructed and independently checked by the finalizer.
- All 972 live translator addresses and 66 rejected addresses pass. These
  include the 16 newly deleted bytes and all prior rejected addresses. The
  complete guarded RAM canary is independently checked in all 67 dumps.
- Join upload passes 15,872 cases and reply passes 10,832 cases with the new
  976-byte wire size. Full game-state guards, callbacks, carry/frame and
  padding remain covered. Final memory dumps are independently checked.
- All 9,220 video fields pass cadence, synchronization, image hold and overrun
  checks. All 18 scenes match source pixels. Both sampled and synthesized
  audio runs independently exercise all 62 sprite tile slots, 0..61, without
  weakening the full-pool assertions. Observed suite maxima are 75,488
  preparation and 97,930 composition cycles; these are observations, not
  exhaustive worst-case guarantees.
- Paired play covers late join, state matching, menus, both-seat reentry,
  prediction, BACK/QUIT and UART error checks. Attract mode, sample loading,
  fallback sound, explicit no-SPI boots and all 19 synthesized effects pass.
  An offline build with 62 tiles also passes. Physical hardware is untested.

`tools/finalize_ram147.py` checks the complete build-146 archive manifest,
old/current source provenance, exact map deletion, original pointer tables,
73 machine fixture dumps, final ROM/HEX agreement, payload identity, runtime
reports, CUEX revision/hash and unchanged shared/private kernel implementations.
It archives source, final ROM, test fixtures and logs under
`default/native/iteration277-build147/`, with manifest and results in
`default/native/iteration277-verification.json`. Existing build archives remain
immutable. No shared firmware or kernel was edited; no production C added.
The larger all-assembly conversion remains ongoing.

Distribute only `default/JOUST78.UZE`, 187904 bytes, SHA-256
`955e903daec70ae02d1151d03a7339eeb3080c3184f3863b03f18045f74726ca`.
Packrom's `dependency=` embeds all assets/data in this single padded file.
The asset payload is unchanged and byte-identical to legacy packaging for the
same HEX. Asset and score-sector offsets remain 61952 and 185856 respectively;
no separate runtime data files are required. Nothing was published. Current
live TLS and end-to-end authenticated scores were not retested; the existing
score-service adapter limitation remains recorded in the evidence.
