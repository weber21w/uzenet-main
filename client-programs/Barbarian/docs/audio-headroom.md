# Music and effects headroom

The final mixer uses a wide biased sum and saturates to 0 or 255 on overload;
it never discards the carry and wraps a loud signal to the opposite rail.
Saturation still distorts, so the normal gains also prevent overload.

`platform/audio.h` defines Q0.8 gains of 32 for music and 88 for each of two
effects. Music is half the build 9 level (about 6 dB quieter); effect levels
are unchanged. The sum is 208; a compile-time guard rejects gains above 240.
All effect starts use that same effect gain, and the native producer tests
verify it. The music-start test verifies the shared music gain as well.

For unsigned sample `x` and gain `g`, each lane contributes
`floor(x*g/256) - floor(g/2)` around the final midpoint of 128. Every lane is
monotone. At three simultaneous minimum samples the output is 24; at three
simultaneous maximum samples it is 229. Those endpoints prove that all
16,777,216 possible sample triples remain inside the DAC range without clipping
at the production gains. The actual SID PCM4 signal has a narrower range.

`tests/check_mix_headroom.py` executes the linked AVR mix routine across full
input ramps with the other lanes at low/mid/high values, both at normal gains
and deliberately excessive gains. It checks wide signed reference arithmetic,
output saturation, the AVR zero register and return-stack balance. Results are
in `build/audio-check/mix-headroom.json`. The existing linked mixer timing test
continues to check the 240-cycle HSync budget and no SPI accesses.

The first unscaled SID preview ranged from 32 to 208 and the initial captured
music/effect output ranged from 91 to 157, with no samples at either rail.
Those recordings did not demonstrate clipping. Pulse-wave edges and PCM4
quantization remain audible; gain staging does not remove those timbral limits.
The generated music preview now applies the real music gain so its level
matches the device's music-only output rather than a full-volume synth tap.
