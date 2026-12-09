# Pass 224: opt-in bounded Room INFO

- The only automatic pre-game broadcast remains the two-byte `!N` seat beacon.
- Added generic `INFO` command `0x21`; it returns exactly one `!I` snapshot.
- `!I` is self-delimiting: `!`, `I`, one-byte length, payload.
- v1 payload is 10 bytes; this metadata class is capped at 16 payload bytes.
- INFO is accepted before ROM identification and after seating, but never emits a reply during fixed gameplay.
- v1 includes protocol version, connection epoch, server capabilities, seat, RSVP state, connected humans, open slots, policy/status flags, and a reserved byte.
- MegaBomber deliberately sends no INFO request and contains no `!I` parser.
- Fixed PAD_DATA/FRAME_DATA gameplay remains unchanged.
