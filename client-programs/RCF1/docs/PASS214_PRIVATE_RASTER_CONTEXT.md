# Pass 214 - private raster context recovery

Pass 213 loaded the audio image but reset when the MegaBomber-derived private
scanline raster took over.  The private mixer/render loop intentionally treats
r2..r31 as persistent per-line state.  Pass 129 preserved the interrupted
kernel context with one frame-level push/pop, but that protection was lost when
the mixer was reconnected to the later Pass-205/212 video shell.

Pass 214 restores r2..r31 save/restore around the whole 192-line private field.
The 30 pushes cost 60 clocks, so the first-line alignment waits are shortened by
exactly 60 clocks to preserve the Pass-213 HSync phase.  OCF1A, OCF1B and TOV1
are all cleared before returning, matching the older private-raster cleanup.

For hardware isolation, music activation is delayed by 60 visible fields.  The
track and four direct-color cars should therefore run silently for about one
second before the ADPCM stream starts.  A failure before that boundary points
to the private raster itself; a failure exactly when music starts points to the
audio/SPI state machine instead.
