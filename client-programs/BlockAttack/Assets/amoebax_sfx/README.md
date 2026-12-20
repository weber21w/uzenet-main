# Temporary Amoebax SFX reference

These raw 8 kHz effects were copied from the Amoebax project as temporary Block Attack sound references:

- `move-8khz.raw`
- `score1-8khz.raw`
- `select-8khz.raw`
- `small-stone-8khz.raw`
- `stick-8khz.raw`
- `stone-large-8khz.raw`
- `clear-8khz.raw`

The current Block Attack release profile uses the four-channel inline Uzebox mixer with
`SOUND_CHANNEL_5_ENABLE=0`, so these PCM recordings are intentionally not linked yet.
`ba_sound.c` temporarily adopts Amoebax's compact wave/noise patch vocabulary for the
runtime effects instead: menu, land, clear, send, counter and pause timbres are mapped
onto Block Attack's existing event IDs.  The raw files are retained here so a later
channel-5 or streamed-SFX pass can use the original Amoebax samples without finding the
source archive again.

This is temporary sound design; gameplay event routing and music are unchanged.
