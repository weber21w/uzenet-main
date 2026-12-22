# Foreground audio runtime in assembly, local build 66

`tools/native_audio_runtime_avr.S` implements JoustAudio_Service, Play, Stop and
EndSkid as standalone AVR assembly. The scanline mixer is unchanged. Service
holds one voice pointer across both channels and reads compact SFX RAM offsets
directly, avoiding dynamic address translation. Only Y needs saving; no
permanent RAM or temporary descriptors are added.

Sample mode retains the mixer handoff: a pending clip is copied only after mode
is acknowledged as zero, its five cursor/count bytes precede the pending reset,
and armed mode is published last. Synth mode retains invalid-ID silencing,
new-note cursor-zero behavior, cached sound/cursor skips and end-of-recipe
silencing. Increment and noise flag precede amplitude publication. Foreground
never changes synth phase or LFSR. Stop, retrigger and EndSkid retain their
backend-specific behavior, including invalid channel/sound checks. A generated
state-variant flag selects assembly's EndSkid behavior to match the sound pack.

Audio/synth generators expose the same tables through a storage-class macro.
Production emits one externally visible flash copy, while portable reference
tests retain private tables. Table bytes and appended sample data are unchanged.
Kernel and shared firmware are unchanged this iteration.

The actual AVR fixture compares all 18 voice/pending bytes with retained C.
196,864 service cases cover all 256 game states/cursors, cache hits/misses,
new-note flags, every pending-ID pair, busy/stopped modes and disabled/unknown
backends. 330,240 control operations cover all channel/sound byte arguments,
five backend values, Stop and EndSkid. All comparisons pass and r1 remains zero.
The fixture has no audio interrupts; actual-ROM playback tests separately check
interaction with the scanline mixer.

Service corpus totals are 16,794,130 assembly cycles versus 35,127,058 C cycles,
52.2% fewer. Worst calls are 185 versus 338 measured cycles. These include
fixture call/marker overhead and describe helper calls, not frame-wide savings.

Program is 61,072 bytes, saving 158 from build 65 and leaving 368 application
bytes. Fixed SRAM including alignment is unchanged at 2,282 bytes; 49 RAM tiles
and 246 bytes available stack remain, against a 240-byte requirement. UZE size
stays 187,904 bytes with the same audio and four preallocated score sectors.
Development build is 66; public UzeNet remains build 59. Not hardware-tested.

Final evidence is in `default/native/iteration195-verification.json` and
`default/native/iteration195-build66`.

Actual-ROM audio testing passes SD-to-SPI image verification, concurrent streams,
supplemental/arcade variant clips, all 19 synth recipes, silence and starting
fallback gameplay without BL5. Both backends retain the watched 48-byte stack
guard and at most two cycles of video-line deviation.

Paired actual-ROM testing matches 123 completed states (163 steps per console).
Late join at step 40 preserves the host, transferring in 58 video fields. Both
seats exercise BACK/QUIT and re-entry; solo game over resets to wave 1. Local
prediction leaves shared gameplay state untouched. Sample and synth backends
run together with no UART errors and at most two cycles of line deviation.

All five audio lookup tables (877 total bytes) were compared directly between
the build 65 and build 66 ELFs and are byte-identical. The appended audio and
four score sectors are also identical.

The first rendering run stopped when C: filled while writing captures. The
completed build/audio checks were unaffected. That pass's four temporary raw
captures were removed; the full rendering rerun uses WSL temporary storage.

The full rendering rerun passes 15 scenes and 6,020 video fields: zero DAC/source
pixel mismatches, sync errors, deadline overruns, cadence misses, exact-admission
mismatches or retained-image errors. Minimum untouched stack guard is 58 bytes.
