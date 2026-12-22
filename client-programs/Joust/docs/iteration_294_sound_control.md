# Build 164 sound scheduling in assembly

The sample-enabled native ROM links `ScheduleSFX`, `SilenceSFXIfPlaying`,
and `MuteAudio` from `tools/native_schedule_sfx_avr.S`. Their flash tables
use the same data as the portable C. The selection order, interrupt
priorities, Pterry arrival mapping, skid release and voice timer reset
follow build 163. The sampled and synthesized playback backends use the
same assembly scheduler, including the fallback on systems without
SPI RAM.

`src/platform_stub.c` drops out of the sample-enabled build. The separate
`SAMPLE_AUDIO=0` development configuration and the portable oracle still
compile it. The build 163 scheduling logic is preserved in
`docs/reference/sound_control_build163.c.txt`.

The program uses 60,548 bytes, saving 498 bytes and leaving 892 free.
The 60 Hz video cadence, 62 RAM tiles and 176-byte stack reserve are
preserved. Runtime verification uses a 16-byte guard. Keep
`default/JOUST78.UZE` as the single padded cartridge with embedded data.

Verification is in `default/native/iteration294-verification.json`.
Both Room peers need build 164. Published build remains 147.
