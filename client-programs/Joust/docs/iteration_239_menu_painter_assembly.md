# Local build 109: shipped menu painter in standalone assembly

`tools/native_frontend_draw_avr.S` now implements the shipped menu renderer,
including text expansion, skill labels, title options and cursor, pause menu,
wait-screen messages and player names, connection/error messages, local high
scores, initials editing and startup sound notice. It retains the ordinary
tile-callback interface. Text remains ROM background tiles, without sprite
text or additional RAM-tile allocations. All strings, coordinates, glyphs,
callback ordering and menu layering match the retained C implementation.

The original C painter remains available on the host and behind
`JOUST_C_MENU_DRAW_REFERENCE`. The unreleased online leaderboard painter stays
C behind its existing disabled feature flag. This iteration does not enable
that screen. The default native renderer and startup notice are assembly.
The fixed native callback wrapper is also assembly, while the generic entry
still accepts other callbacks for tests and callers.

The painter preserves the callback pointer and loop state across ordinary ABI
calls. It re-reads mutable mode, selection and table fields at the same callback
boundaries as C. Local high-score digits remain packed BCD with the same trailing
zero. Initials, editing cursor, SD status, names and unknown-character behavior
are unchanged. No persistent SRAM is added.

Application flash falls from 61,286 to 61,160 bytes: 126 bytes recovered and
280 application bytes free. The exported draw body occupies 812 bytes, with
shared text/skill/callback helpers in its same section; the startup entry is
32 bytes and fixed-callback wrapper is six. The game retains 56 RAM tiles,
2,128 fixed SRAM bytes and 176 stack bytes. Appended audio and SD score sectors
are unchanged. No shared kernel or firmware is edited.

`tools/check_frontend_draw_assembly.py` compares the exact ordered tile stream,
callback arguments, gameplay RAM and frontend state with the retained C.
There are 1,920 cases in each online/offline and future-leaderboard setting,
7,680 total. Cases exercise the generic draw entry, fixed-callback wrapper and
startup entry; callbacks clobber caller registers and deliberately mutate modes,
selection, score-table bytes and editing state. This catches stale reads as
well as misplaced or incorrect glyphs. The largest shipped-network reference
case falls from 43,150 to 42,629 cycles, a 521-cycle saving. These timings
include synthetic callback work, not physical video drawing costs.

Host menu regressions, an offline ROM build, real-ROM attract/high-score/menu
transitions, SD/sample and synth startup, full-pool video fixtures with both
audio backends and paired networking are checked. Stack canaries run from
application `main`. Evidence is in `default/native/iteration239-verification.json`
and `default/native/iteration239-build109`.

All 9,220 video fields pass without sync failures, compositor overruns,
cadence misses, image-hold failures or source-pixel mismatches. Worst preparation
is 79,291 cycles and worst composition is 100,954. Stack peaks at 150 bytes,
leaving 26 untouched. The paired test matches 138 completed states at 178 steps
per peer, with names, both-seat re-entry, BACK/QUIT and prediction isolation
verified. Both consoles retain the same stack margin and report zero UART
errors, with maximum scanline deviation of two cycles.

Build 109 remains local development; published build is 106. Hardware testing
is not claimed. Remaining C includes networking, preview construction, boot
setup, score I/O wrappers, the offline glyph mapper and the disabled future
leaderboard painter.
