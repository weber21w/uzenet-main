# Radio build 5 recovery and browser throughput

Published UZRADIO1 build 5 to uzenet.us. UZE SHA-256:
`1873f656f66bf07ce1c66904fe1b0d3dd196a5be6561dcbd21a1d282266db118`.
AVR build: 58,124 bytes flash, 3,636 bytes static SRAM, 460 bytes linked
headroom. Host tests passed; no new physical-console validation.

Changes:
- Main footer includes decoded PCM buffer occupancy in decimal KB.
- Station startup and recovery deadlines tolerate slow upstream connections.
- Adaptive quality no longer treats small decreases in a healthy reserve as
  congestion; low-buffer and loss fallback remain enabled.
- Browser retries transient Radio disconnects and restarts the cartridge only
  after the new transport is ready. A new guest may need to select a station again.
- Emulator receives successive UART characters on the wire clock rather than
  adding AVR processing latency to each character, and resets its transmit
  clock when reconnecting a restarted cartridge.

Live browser verification used Edge, the public game library's Radio entry,
guest access, and Rainwave Chiptunes. Over 24 observations at five-second
intervals, quality ramped 1/2/3/4 and then remained 4. Buffered audio stayed
roughly 47–51 KB, with zero underruns, packet drops, or local reconnects.
A simulated WebSocket disconnect closed the actual old connection, obtained a
new guest connection, and completed cartridge bootstrap/capability negotiation.
Evidence: `build/radio-recovery/published-test.log` and `live-4bit.png`.

UART C regression covers continuous reception despite CPU service latency,
bounded catch-up after long stalls, empty queue timing, cycle rollover, and
transmit readiness after resetting the AVR clock. Browser mock regression covers
guest mode, fresh bootstrap, policy-close exclusions, and cancellation on ROM
change. Server adaptation regression includes healthy buffer oscillations.

Deployed emulator WASM SHA-256:
`3d2ca3f8fb2217f56e4e863de095b7c4227d70d2019826bb609708c92366593f`.
Built using Emscripten 6.0.12 from the previously deployed source archive plus
the UART changes. Matching GPL source and build metadata were published.

Spectrum feasibility only (not implemented): a 512-point windowed FFT with
16 logarithmic power bands measured 22.02 microseconds per update on the live
server, about 0.132% of one core at 60 Hz per listener. Sixteen four-bit levels
consume 8 bytes/update, 480 bytes/sec before framing and synchronization.
Spectrum data should travel with audio sample positions and be queued until
the corresponding buffered PCM is played.
