# Pass 69: quieter gameplay PCM loop-length fix

The replacement `data/pcm/map.raw` is 512,256 samples long and already ends
with the low-discontinuity tail needed to return to the post-prefix loop start.
The EX player was still using the old track's 126,064-byte compressed length,
which stopped playback 2,000 packed bytes (8,000 samples) early and skipped the
new loop tail.

`TOR_ADPCM_LEVEL_BYTES` now matches the replacement track's full 128,064-byte
2-bit stream. The decoded loop-boundary jump falls from about 46 sample levels
at the stale cutoff to about 7 at the actual end.

`prepare_tor_pcm.py` now cross-checks every generated stream length against its
declared playback-length macro, so replacing a PCM source cannot silently leave
the player using a stale cutoff again.
