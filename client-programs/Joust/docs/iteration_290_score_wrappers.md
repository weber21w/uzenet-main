# Build 160: local score wrappers in assembly

Build 160 removes the production C translation unit for local SD score load
and save. The previous implementation is preserved as a noncompiled reference
in `docs/reference/sd_score_wrappers_build159.c.txt`. Both public entry points
now share one path in `tools/native_sd_scores_avr.S`.

The common path borrows the existing score workspace, waits for vertical
blank, disables rendering and sampled audio, then calls the existing
transfer on the tile stack. It releases the SD and SPI RAM chip selects,
restores the saved audio state, clears VRAM, and restores rendering in
vertical blank before publishing the status. A failed load clears the 30-byte
table; a failed save retains it. The sector layout and lower-level transfer
code are unchanged.

Program flash drops from 61,290 to 61,266 bytes, leaving 174 free. The 62 RAM
tiles and 176-byte stack reserve are unchanged. No shared firmware or kernel
was changed.

The CUEX SD tests exercise save and reload across reset with and without SPI
RAM, score ordering, controller entry, and isolation of the four difficulty
sectors. Missing loader, bad CRC, bad header and truncated-data cases reject
without writes and leave gameplay available. Runtime tests use a 16-byte
guard. The archive also records video, gameplay replay, paired play,
attract, audio, and both offline compile profiles (with and without sampled
audio). The video suite covers 21,820 fields with no missed deadlines.

Evidence: `default/native/iteration290-verification.json` and
`default/native/iteration290-build160/`. Use the single padded
`default/JOUST78.UZE` with all assets embedded. Both online peers need build
160. Nothing was published; public build 147 is unchanged.
