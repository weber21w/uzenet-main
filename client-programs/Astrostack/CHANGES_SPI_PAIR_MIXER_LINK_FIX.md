# SPI pair mixer link fix

The EX Makefile previously used `-DSOUND_MIXER=0`. In the Uzebox kernel, 0 is
`MIXER_TYPE_VSYNC`, so `Initialize()` still references the legacy
`mix_buf`, `mix_pos`, and `mix_bank` symbols. Those symbols are intentionally
absent from the new four-byte SPI pair mixer.

EX now builds with `-DSOUND_MIXER=MIXER_TYPE_CUSTOM` with explicit audio cycle counts.
This describes the actual architecture: audio is generated during HSync by the
custom `update_sound`, while the stock channel engine remains removed. No
compatibility `mix_buf` allocation is reintroduced.
