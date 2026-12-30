# Pass 12 - direct-link pacing

The previous Doom link loop synchronized one 8-byte packet per 60 Hz simulation
tick. Although 9600 baud can carry that nominal load, 60 packets/sec consumes
50% of the raw 8N1 serial capacity before retries and gives each input packet
only one 16.7 ms simulation interval to arrive. A missed deadline stalls the
lockstep simulation, producing visible slow motion even when rendering itself is
fast.

Pass 12 separates network sampling from physics:

- direct-link input packet cadence: 30 Hz
- deterministic game physics: 60 Hz
- rendering: unchanged, normally capped at 30 Hz
- link packet: unchanged at 8 bytes
- default baud: unchanged at 9600

Each accepted link frame is cached. Its input/state is applied for two 60 Hz
simulation ticks. The signed four-bit fine yaw delta is divided between those
ticks; all other button/state bits are held. Then the link frame counter advances
and the next packet is requested on a later VSYNC rather than immediately.

This changes input sampling latency, not game speed. Projectiles, gravity,
doors, hurt floors and cooldowns still update twice per 30 Hz link frame.
