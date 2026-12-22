# Build 161: core gameplay glue in assembly

The production build now links standalone assembly for Cpu_GetCarry,
Cpu_SetCarry, DisplayRoutineInit, CommitRenderListToDisplayLists, and
Video_AddSpriteStub. The native build flag excludes those C definitions;
portable/reference builds keep them. The prior behavior is preserved in
`docs/reference/core_glue_build160.c.txt`.

The setter normalizes any nonzero byte to one and still uses the existing
linker-reserved carry byte. Native display-list initialization sets the
dirty byte; commit runs score popups only if dirty, clearing it after the
callback. The native sprite stub remains a no-op. No shared kernel or
firmware was changed.

Program flash drops six bytes to 61,260 (180 free). The build keeps 62 RAM
tiles, 177 bytes of available stack and the 176-byte minimum reserve.
CUEX tests use an explicit 16-byte guard. The video suite covers 12,220
fields on sampled and synthesized audio. The archive records gameplay
replay, paired play, attract, audio, and both offline build profiles.

Evidence: `default/native/iteration291-verification.json` and
`default/native/iteration291-build161/`. Both online peers need build 161.
Distribute only the padded `default/JOUST78.UZE` with embedded assets.
Nothing was published. More production C remains to be converted.
