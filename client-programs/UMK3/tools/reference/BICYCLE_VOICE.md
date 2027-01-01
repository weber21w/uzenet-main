# Bicycle voice and impact routing

The native-bike-voice candidate changes only `actor_video/audio.inc` from
the verified native-contact-cache runtime. The original routing protected
the primary announcer lane, but paired bicycle impacts could replace Sonya's
long voice (effect 66). The full bicycle capture fixture reproduced this
failure on both the contact-cache and stance-clock baselines.

An ordinary effect targeting an active bicycle voice now tries the other
lane. If that lane holds an active announcer or bicycle voice, the impact
yields. New announcer requests retain their previous priority and queuing;
an explicit bicycle voice request may restart the voice. Inactive lanes
remain available regardless of their stale effect identity. The protection
applies to either lane and to both pending and playing effects.

`check_audio_priority_avr.py --diagnostic` runs linked routing, cancellation,
effect-table publication and queue predicates. Its semantic oracle identifies
voices and announcers independently from the runtime predicate. It covers
all effect IDs with primary-lane states, then both occupied lanes with
ordinary impacts, announcers and bicycle voices. Ring refill is intercepted;
the full bicycle, round-ending and music-loop emulator fixtures separately
exercise live playback, exact process pictures and recovery. The HSync
mixer instruction model checks the unchanged three-channel decoder against
its C reference, including sync edges, PWM phase and register preservation.

The fix costs 70 program bytes and no static SRAM. It changes no gameplay
clock, asset bank, controller mapping or interrupt mixer. The candidate is
still oversized and has remaining CPU and performance gaps. These focused
checks do not establish complete gameplay parity or release readiness.

Final distribution requires one fitting padded `.uze` with its full asset
payload concatenated using packrom `dependency=`. The diagnostic HEX and
data carrier are internal test inputs, not a distributable release.
